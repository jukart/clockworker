// Clockworker for the ESP32-2432S028R: display, touch, sound, Wi-Fi and time.
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <esp_random.h>
#include <sys/time.h>

#include "dimmer.h"
#include "display.h"
#include "memory.h"
#include "scene.h"
#include "sim.h"
#include "weather.h"

// --- Settings -------------------------------------------------------------
constexpr char TIME_ZONE[] = "CET-1CEST,M3.5.0,M10.5.0/3";  // Germany, Austria, Switzerland
constexpr char NTP_1[] = "de.pool.ntp.org", NTP_2[] = "pool.ntp.org";
constexpr int NIGHT_FROM = 22, NIGHT_TO = 6;                // hours; used until the light sensor has seen darkness
constexpr int ROTATION = 3;                                 // USB on the left, as in the case; 1 turns the picture upside down
constexpr char HOTSPOT[] = "CLOCKWORKER";
// --------------------------------------------------------------------------

constexpr int SPEAKER_PIN = 26, LIGHT_PIN = 34, LED_PINS[] = {4, 16, 17};
constexpr uint32_t HOLD_MS = 800, PAGE_TIMEOUT_MS = 30000, WIFI_RESET_MS = 3000, WIFI_RETRY_MS = 60000, TAP_MS = 1000;

static Display lcd;
static WiFiManager wifi;
static Preferences prefs;
static World world;
static Alarm alarmClock;
static Timer timer;
static Surprises surprises;  // about every one to three hours
static Light light;
static Dimmer dimmer;
static bool running = false;  // the time is known and the world has been set up
static char hotspotPassword[9];

// --- Display ---------------------------------------------------------------

static void showFrame() {  // send only the rows that changed
  static uint32_t shown[SCREEN_H];  // checksum per row; a second frame would not fit in RAM
  static bool first = true;
  static lgfx::rgb565_t colors[16], line[SCREEN_W];
  if (first)
    for (int i = 0; i < 16; i++)
      colors[i] = lgfx::rgb565_t(PALETTE[i] >> 16, PALETTE[i] >> 8 & 0xff, PALETTE[i] & 0xff);
  lcd.startWrite();
  for (int y = 0; y < SCREEN_H; y++) {
    uint32_t sum = 2166136261u;
    for (uint8_t b : frame[y]) sum = (sum ^ b) * 16777619u;
    if (!first && shown[y] == sum) continue;
    shown[y] = sum;
    for (int x = 0; x < ROW_BYTES; x++) {
      line[2 * x] = colors[frame[y][x] >> 4];
      line[2 * x + 1] = colors[frame[y][x] & 15];
    }
    lcd.pushImage(0, y, SCREEN_W, 1, line);
  }
  lcd.endWrite();
  first = false;
}

template <int N>
static void showMessage(const char* const (&lines)[N]) {
  drawMessage(lines, N);
  showFrame();
}

static void setLight(int percent) {
  static int current = -1;
  if (percent == current) return;
  current = percent;
  // The eye notices steps in dim light more, hence the square
  lcd.setBrightness(max(3, percent * percent * 255 / 10000));
}

static bool roomIsDark(bool nightByClock) {
  static uint32_t readAt = 0;
  static bool dim = nightByClock;
  const uint32_t now = millis();
  if (now - readAt < 200) return dim;
  readAt = now;
  dim = dimmer.update(analogRead(LIGHT_PIN), light.darkAbove, now, nightByClock);
  return dim;
}

// --- Sound: its own task, so drawing cannot make the tune stumble ------------

enum Sound { Silence, AlarmTune, TimerBeeps };
static volatile Sound sound = Silence;

static void soundTask(void*) {
  uint32_t start = 0;
  int playing = 0;
  Sound was = Silence;
  while (true) {
    const Sound now = sound;
    if (now != was) start = millis();
    was = now;
    const int32_t ticks = (millis() - start) * TICKS / 1000;
    const int hz = now == AlarmTune ? alarmToneAt(ticks) : now == TimerBeeps ? timerToneAt(ticks) : 0;
    const double volume = now == TimerBeeps ? timerVolumeAt(ticks) : alarmVolumeAt(ticks);
    if (hz != playing) {
      if (hz) ledcChangeFrequency(SPEAKER_PIN, hz, 10);
      // A narrower pulse is quieter; 512 of 1024 is the loudest
      ledcWrite(SPEAKER_PIN, hz ? static_cast<uint32_t>(512 * volume * volume) : 0);
      playing = hz;
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

// --- Alarm settings ----------------------------------------------------------

// Up to when the alarm has been taken care of: when it last rang or was set, seconds since 1970
static void alarmHandled() { prefs.putLong64("handled", time(nullptr)); }

static void saveAlarmIfChanged() {
  static int minute = -1;
  static bool enabled = false;
  static Repeat repeat = Repeat::Once;
  if (minute == alarmClock.minute && enabled == alarmClock.enabled && repeat == alarmClock.repeat) return;
  const bool first = minute < 0;  // just loaded, nothing to write
  minute = alarmClock.minute;
  enabled = alarmClock.enabled;
  repeat = alarmClock.repeat;
  if (first) return;
  prefs.putInt("minute", minute);
  prefs.putBool("enabled", enabled);
  prefs.putInt("repeat", static_cast<int>(repeat));
  alarmHandled();
}

// A snoozed or ringing alarm survives a power cut: the moment it is to ring is stored as seconds
// since 1970, 0 = nothing pending. Written only when the state changes, to spare the flash.
static AlarmState storedState = AlarmState::Idle;

static void resumeRing(int64_t now, bool forward) {  // forward: time has passed, so an alarm may have been missed
  const int64_t ringAt = prefs.getLong64("ringAt", 0);
  if (ringAt && !resumeAlarm(world, static_cast<double>(ringAt - now))) prefs.putLong64("ringAt", 0);
  const int64_t handled = prefs.getLong64("handled", 0);
  if (handled && forward) ringMissedAlarm(world, static_cast<double>(now - handled));
  else if (!handled) alarmHandled();
  storedState = alarmClock.state;
}

static void rememberRing(int64_t now) {
  if (storedState == alarmClock.state) return;
  storedState = alarmClock.state;
  if (storedState == AlarmState::Ringing) alarmHandled();
  const double seconds = alarmPending(world);
  prefs.putLong64("ringAt", seconds < 0 ? 0 : now + static_cast<int64_t>(seconds + 0.5));
}

static void loadLight() {
  light.day = constrain(prefs.getInt("day", light.day), 10, 100);
  light.night = constrain(prefs.getInt("night", light.night), 10, 100);
  light.darkAbove = constrain(prefs.getInt("darkAbove", light.darkAbove), 20, 4000);
}

static void saveLight() {  // unchanged values are not written again
  if (prefs.getInt("day", -1) != light.day) prefs.putInt("day", light.day);
  if (prefs.getInt("night", -1) != light.night) prefs.putInt("night", light.night);
  if (prefs.getInt("darkAbove", -1) != light.darkAbove) prefs.putInt("darkAbove", light.darkAbove);
}

static Birthday birthdays[BIRTHDAYS];

static void loadBirthdays() {
  Birthday stored[BIRTHDAYS];
  if (prefs.getBytes("birthdays", stored, sizeof stored) != sizeof stored) return;
  for (int i = 0; i < BIRTHDAYS; i++) {
    Birthday& b = stored[i];
    b.name[sizeof b.name - 1] = 0;
    if (b.month >= 1 && b.month <= 12 && b.day <= daysIn(b.month)) birthdays[i] = b;
  }
}

static void saveBirthdays() { prefs.putBytes("birthdays", birthdays, sizeof birthdays); }

// --- Touch ---------------------------------------------------------------------

static Page page = Page::Clock;
static uint32_t nightPreviewUntil = 0, usedAt = 0;

static void startWifiSetup();
static void endWifiSetup();
static Button pressed = Button::None;
static char pressedKey = 0;
static char typed[TOWN_LENGTH + 1];
static bool typingName = false;  // the keyboard is for a name, not for the town
static Birthday draft;           // being edited; stored with FERTIG
static int draftIndex = 0;

static void closePage() {
  if (page == Page::Light) saveLight();
  if (page == Page::WifiSetup) endWifiSetup();
  page = Page::Clock;  // the alarm is saved by the main loop
}

static void pressButton(Button b, bool fast) {
  const int minuteStep = fast ? 5 : 1;
  const int limitStep = fast ? 100 : 20;
  int& m = alarmClock.minute;
  switch (b) {
    case Button::HourUp: m = (m + 60) % 1440; break;
    case Button::HourDown: m = (m + 1380) % 1440; break;
    case Button::MinuteUp: m = m / 60 * 60 + (m % 60 + minuteStep) % 60; break;
    case Button::MinuteDown: m = m / 60 * 60 + (m % 60 + 60 - minuteStep) % 60; break;
    case Button::Days: alarmClock.repeat = static_cast<Repeat>((static_cast<int>(alarmClock.repeat) + 1) % 4); break;
    case Button::Toggle: alarmClock.enabled = !alarmClock.enabled; return;
    case Button::OpenAlarm: page = Page::Alarm; return;
    case Button::OpenLight: page = Page::Light; return;
    case Button::OpenWifi: page = Page::Wifi; return;
    case Button::OpenWeather: page = Page::Weather; return;
    case Button::ChangeTown:
      typingName = false;
      strcpy(typed, storedTown());
      page = Page::Keyboard;
      return;
    case Button::KeyCancel: page = typingName ? Page::Birthday : Page::Weather; return;
    case Button::KeyErase:
      if (typed[0]) typed[strlen(typed) - 1] = 0;
      return;
    case Button::KeyOk: {
      int length = strlen(typed);
      while (length && typed[length - 1] == ' ') typed[--length] = 0;
      if (typingName) strlcpy(draft.name, typed, sizeof draft.name);
      else setTown(typed);
      page = typingName ? Page::Birthday : Page::Weather;
      return;
    }
    case Button::Cleanliness:
      surprises.cleanliness = (surprises.cleanliness + 1) % 4;
      prefs.putInt("cleanliness", surprises.cleanliness);
      return;
    case Button::OpenTimer: page = Page::Timer; return;
    case Button::TimerStart:
      if (timer.state == TimerState::Idle) {
        startTimer(timer);
        if (prefs.getInt("timer", 5) != timer.minutes) prefs.putInt("timer", timer.minutes);
        closePage();  // to watch the worker with the sign
      } else {
        stopTimer(timer);
      }
      return;
    case Button::TimerDown:
    case Button::TimerUp:
    case Button::Timer3:
    case Button::Timer5:
    case Button::Timer10:
    case Button::Timer15:
    case Button::Timer30: {
      static const int presets[] = {3, 5, 10, 15, 30};
      if (timer.state != TimerState::Idle) return;  // not shown while it runs
      if (b == Button::TimerDown) timer.minutes = max(1, timer.minutes - minuteStep);
      else if (b == Button::TimerUp) timer.minutes = min(99, timer.minutes + minuteStep);
      else timer.minutes = presets[static_cast<int>(b) - static_cast<int>(Button::Timer3)];
      return;
    }
    case Button::OpenBirthdays: page = Page::Birthdays; return;
    case Button::Birthday1:
    case Button::Birthday2:
    case Button::Birthday3:
      draftIndex = static_cast<int>(b) - static_cast<int>(Button::Birthday1);
      draft = birthdays[draftIndex];
      if (!draft.day) draft.day = 1;
      page = Page::Birthday;
      return;
    case Button::BirthName:
      typingName = true;
      strcpy(typed, draft.name);
      page = Page::Keyboard;
      return;
    case Button::BirthDayUp: draft.day = draft.day % daysIn(draft.month) + 1; return;
    case Button::BirthDayDown: draft.day = draft.day > 1 ? draft.day - 1 : daysIn(draft.month); return;
    case Button::BirthMonthUp:
    case Button::BirthMonthDown:
      draft.month = (draft.month - 1 + (b == Button::BirthMonthUp ? 1 : 11)) % 12 + 1;
      draft.day = min<int>(draft.day, daysIn(draft.month));
      return;
    case Button::BirthDelete:  // for a new one: cancel
      if (birthdays[draftIndex].day) {
        birthdays[draftIndex] = Birthday();
        saveBirthdays();
      }
      page = Page::Birthdays;
      return;
    case Button::BirthSave:
      birthdays[draftIndex] = draft;
      saveBirthdays();
      page = Page::Birthdays;
      return;
    case Button::StartSetup: startWifiSetup(); return;
    case Button::CancelSetup: endWifiSetup(); return;
    case Button::Done: closePage(); return;
    case Button::DayUp: light.day = min(100, light.day + 5); return;
    case Button::DayDown: light.day = max(10, light.day - 5); return;
    case Button::NightUp: light.night = min(100, light.night + 5); nightPreviewUntil = millis() + 2000; return;
    case Button::NightDown: light.night = max(10, light.night - 5); nightPreviewUntil = millis() + 2000; return;
    case Button::LimitUp: light.darkAbove = min(4000, light.darkAbove + limitStep); return;
    case Button::LimitDown: light.darkAbove = max(20, light.darkAbove - limitStep); return;
    case Button::None: return;
  }
  alarmClock.enabled = true;  // changing the time or the days also switches the alarm on
}

static void typeKey(char key) {
  const int length = strlen(typed);
  if (!key || length >= (typingName ? static_cast<int>(sizeof draft.name) - 1 : TOWN_LENGTH) || (key == ' ' && !length)) return;
  typed[length] = key;
  typed[length + 1] = 0;
}

static void handleTouch() {
  static bool down = false, consumed = false;
  static uint32_t downAt = 0, seenAt = 0, repeatAt = 0;
  const uint32_t now = millis();
  int32_t x = 0, y = 0;
  const bool touching = lcd.getTouch(&x, &y);
  if (touching) seenAt = now;

  if (touching && !down) {  // finger down
    down = true;
    consumed = false;
    downAt = now;
    usedAt = now;
    if (timer.state == TimerState::Ringing && alarmClock.state != AlarmState::Ringing) {  // a tap anywhere stops it
      stopTimer(timer);
      consumed = true;
    } else if (page != Page::Clock) {
      consumed = true;
      pressedKey = page == Page::Keyboard ? keyAt(x, y) : 0;
      typeKey(pressedKey);
      pressed = buttonAt(page, x, y);
      pressButton(pressed, false);
      repeatAt = now + 500;
    }
  } else if (down && !touching && now - seenAt > 80) {  // finger up; ignore short dropouts
    down = false;
    pressed = Button::None;
    pressedKey = 0;
    if (!consumed) {
      if (alarmClock.state == AlarmState::Ringing) snoozeAlarm(world);
      else if (alarmClock.state == AlarmState::Idle) {
        page = Page::Menu;
        usedAt = now;
      }
    }
  } else if (down) {  // still held
    usedAt = now;
    if (!consumed && alarmClock.state != AlarmState::Idle && now - downAt >= HOLD_MS) {
      dismissAlarm(world);
      consumed = true;
    }
    const bool repeats = (pressed >= Button::HourUp && pressed <= Button::MinuteDown) ||
                         (pressed >= Button::DayDown && pressed <= Button::LimitUp) || pressed == Button::KeyErase ||
                         pressed == Button::TimerDown || pressed == Button::TimerUp ||
                         (pressed >= Button::BirthDayDown && pressed <= Button::BirthMonthUp);
    if (repeats && static_cast<int32_t>(now - repeatAt) >= 0) {
      pressButton(pressed, now - downAt > 1500);
      repeatAt = now + 180;
    }
  }
  // The Wi-Fi setup takes longer and has its own time limit
  const bool idle = page != Page::WifiSetup && millis() - usedAt > PAGE_TIMEOUT_MS;
  const bool timeUp = timer.state == TimerState::Ringing && page != Page::WifiSetup;
  if (page != Page::Clock && (idle || timeUp || alarmClock.state == AlarmState::Ringing)) closePage();
}

// --- Wi-Fi and time ---------------------------------------------------------------

static WifiInfo wifiInfo() {
  WifiInfo n = {};
  n.connected = WiFi.status() == WL_CONNECTED;
  const String name = n.connected ? WiFi.SSID() : wifi.getWiFiSSID();
  int length = 0;
  for (char c : name) {
    if ((c & 0xc0) == 0x80) continue;  // rest of a multi-byte character
    if (length < 32) n.name[length++] = c > ' ' && c < '~' ? c : c == ' ' ? ' ' : '?';
  }
  n.signal = n.connected ? constrain(2 * (WiFi.RSSI() + 100), 0, 100) : 0;
  return n;
}

static int wifiLevel() {  // for the symbol; the signal is only read now and then, so that it does not flicker
  static int level = 0;
  static uint32_t readAt = 0;
  if (WiFi.status() != WL_CONNECTED) return level = 0;
  if (level && millis() - readAt < 5000) return level;
  readAt = millis();
  const int rssi = WiFi.RSSI();
  return level = rssi >= -67 ? 3 : rssi >= -78 ? 2 : 1;
}

// Changing the network while the clock runs. A new network overwrites the stored one as soon
// as it is entered, even with a wrong password, so the old one is kept here to go back to.
static String oldName, oldPassword;

static void startWifiSetup() {
  oldName = wifi.getWiFiSSID();
  oldPassword = wifi.getWiFiPass();
  page = Page::WifiSetup;
  drawWifiSetupPage(hotspotPassword, true, Button::None);
  showFrame();
  wifi.startConfigPortal(HOTSPOT, hotspotPassword);
}

static void endWifiSetup() {  // connected, cancelled or timed out
  if (wifi.getConfigPortalActive()) wifi.stopConfigPortal();
  if (WiFi.status() != WL_CONNECTED && oldName.length()) {
    WiFi.mode(WIFI_STA);
    WiFi.persistent(true);
    WiFi.begin(oldName.c_str(), oldPassword.c_str());
    WiFi.persistent(false);
  }
  oldPassword = "";
  page = Page::Wifi;
  usedAt = millis();
}

static void checkWifi() {
  static bool wasConnected = false;
  static uint32_t offlineSince = 0;
  pauseWeather(wifi.getConfigPortalActive());
  if (wifi.getConfigPortalActive()) wifi.process();
  if (page == Page::WifiSetup && !wifi.getConfigPortalActive()) endWifiSetup();
  const bool connected = WiFi.status() == WL_CONNECTED;
  if (connected && !wasConnected) configTzTime(TIME_ZONE, NTP_1, NTP_2);
  if (connected || wifi.getConfigPortalActive()) offlineSince = millis();
  wasConnected = connected;
  // After a power cut the router may start slower than we do: try again from scratch
  if (!running && millis() - offlineSince > 5000) ESP.restart();
  // The Wi-Fi library reconnects by itself, but gives up for good after some kinds of interruption
  if (running && millis() - offlineSince > WIFI_RETRY_MS) {
    offlineSince = millis();
    Serial.println("Wi-Fi: trying again");
    WiFi.disconnect();
    WiFi.begin();  // with the stored network
  }
}

static void checkBootButton() {  // tap: play the next surprise; hold: forget the network
  static uint32_t downAt = 0;
  static bool down = false;
  const uint32_t now = millis();
  const bool was = down;
  down = digitalRead(BOOT_PIN) == LOW;
  if (down && !was) downAt = now;
  if (was && !down && now - downAt < TAP_MS) surprises.wait = -1;  // starts in the next quiet moment
  if (!down || now - downAt < WIFI_RESET_MS) return;
  showMessage({"WLAN VERGESSEN", "NEUSTART"});
  wifi.resetSettings();
  delay(1000);
  ESP.restart();
}

static void showWaiting() {
  if (wifi.getConfigPortalActive()) {
    drawWifiSetupPage(hotspotPassword, false, Button::None);
    showFrame();
  } else {
    showMessage({"BITTE WARTEN", "UHRZEIT WIRD GEHOLT"});
  }
}

// --- Main ----------------------------------------------------------------------------

void setup() {
  Serial.begin(115200);
  memory::watch();
  memory::report("start");
  for (int pin : LED_PINS) {  // status LED off (active low)
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);
  }
  pinMode(BOOT_PIN, INPUT_PULLUP);
  analogSetPinAttenuation(LIGHT_PIN, ADC_0db);  // most sensitive range
  if (!lcd.begin()) Serial.println("Display not found");
  lcd.setRotation(ROTATION);
  prefs.begin("clockworker");
  loadLight();
  loadBirthdays();
  timer.minutes = constrain(prefs.getInt("timer", 5), 1, 99);
  setLight(light.day);
  showMessage({"CLOCKWORKER", "WLAN WIRD VERBUNDEN"});

  ledcAttach(SPEAKER_PIN, 1000, 10);
  ledcWrite(SPEAKER_PIN, 0);
  xTaskCreate(soundTask, "sound", 3072, nullptr, 3, nullptr);

  alarmClock.minute = constrain(prefs.getInt("minute", 420), 0, 1439);
  alarmClock.enabled = prefs.getBool("enabled", false);
  alarmClock.repeat = static_cast<Repeat>(constrain(prefs.getInt("repeat", 0), 0, 3));
  saveAlarmIfChanged();

  startWeather();
  startSurprises(surprises, esp_random());
  surprises.cleanliness = constrain(prefs.getInt("cleanliness", surprises.cleanliness), 0, 3);

  snprintf(hotspotPassword, sizeof hotspotPassword, "%08lu", static_cast<unsigned long>(esp_random() % 100000000));
  wifi.setDebugOutput(false);  // it would print the Wi-Fi password
  wifi.setConnectTimeout(20);
  wifi.setConfigPortalBlocking(false);
  wifi.setConfigPortalTimeout(180);
  wifi.setAPClientCheck(true);  // no timeout while a phone is connected
  WiFi.setAutoReconnect(true);
  WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t info) {
    Serial.printf("[%lu s] Wi-Fi: connection lost, reason %d\n", millis() / 1000, info.wifi_sta_disconnected.reason);
  }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  memory::report("before Wi-Fi");
  wifi.autoConnect(HOTSPOT, hotspotPassword);
}

void loop() {
  checkWifi();
  memory::report(wifi.getConfigPortalActive() ? "Wi-Fi setup" : weatherLoading() ? "loading weather"
                 : WiFi.status() == WL_CONNECTED ? "online" : "offline");
  checkBootButton();

  timeval tv;
  gettimeofday(&tv, nullptr);
  if (tv.tv_sec < 1700000000 || (!running && WiFi.status() != WL_CONNECTED)) {  // not set yet
    showWaiting();
    delay(20);
    return;
  }
  tm local;
  localtime_r(&tv.tv_sec, &local);
  const int seconds = local.tm_hour * 3600 + local.tm_min * 60 + min(local.tm_sec, 59);
  const int32_t tick = seconds * TICKS + tv.tv_usec * TICKS / 1000000;

  surprises.birthday = birthdayNames(birthdays, local.tm_year + 1900, local.tm_mon, local.tm_mday, surprises.names, sizeof surprises.names);

  int32_t behind = tick - world.tick;
  if (behind < -DAY / 2) behind += DAY;  // midnight
  if (!running || behind > 600 * TICKS || behind < -TICKS) {  // start, or the clock was changed
    if (alarmClock.state != AlarmState::Idle) alarmClock.state = AlarmState::Idle;
    resetWorld(world, tick / static_cast<double>(TICKS));
    world.alarm = &alarmClock;
    world.surprises = &surprises;
    world.timer = &timer;
    world.weekday = local.tm_wday;
    resumeRing(tv.tv_sec, !running || behind > 0);
    running = true;
  } else {
    for (; behind > 0; behind--) stepWorld(world);
  }

  world.weekday = local.tm_wday;
  const WeatherInfo weather = weatherInfo();
  world.weather = weather.now;
  world.wifi = wifiLevel();

  handleTouch();
  rememberRing(tv.tv_sec);
  const bool timeUp = timer.state == TimerState::Ringing;
  sound = alarmClock.state == AlarmState::Ringing ? AlarmTune : timeUp ? TimerBeeps : Silence;
  if (page == Page::Clock) saveAlarmIfChanged();
  const bool night = local.tm_hour >= NIGHT_FROM || local.tm_hour < NIGHT_TO;
  const bool dim = roomIsDark(night);
  const bool previewNight = page == Page::Light && static_cast<int32_t>(nightPreviewUntil - millis()) > 0;
  int percent = light.day;
  if (previewNight) percent = light.night;
  else if (dim && page == Page::Clock && !timeUp)  // slowly up to the day brightness before the alarm
    percent = light.night + static_cast<int>((light.day - light.night) * wakeLevel(world));
  setLight(percent);

  if (page == Page::Menu) drawMenuPage(alarmClock, timer, light, wifiInfo(), weather, birthdays, surprises.cleanliness, pressed);
  else if (page == Page::Timer) drawTimerPage(timer, pressed);
  else if (page == Page::Birthdays) drawBirthdaysPage(birthdays, pressed);
  else if (page == Page::Birthday) drawBirthdayPage(draft, !birthdays[draftIndex].day, pressed);
  else if (page == Page::Weather) drawWeatherPage(weather, pressed);
  else if (page == Page::Keyboard) drawKeyboardPage(typingName ? "NAME" : "ORT ODER POSTLEITZAHL", typed, pressedKey, pressed);
  else if (page == Page::Wifi) drawWifiPage(wifiInfo(), pressed);
  else if (page == Page::WifiSetup) drawWifiSetupPage(hotspotPassword, true, pressed);
  else if (page == Page::Alarm) drawAlarmPage(alarmClock, pressed);
  else if (page == Page::Light) drawLightPage(light, dimmer.level(), pressed);
  else drawClock(world, seconds, {local.tm_year + 1900, local.tm_mon, local.tm_mday, local.tm_wday});
  showFrame();
  delay(1);
}
