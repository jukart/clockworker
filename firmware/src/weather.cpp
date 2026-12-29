#include "weather.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <Preferences.h>
#include <WiFi.h>

#include "weather_text.h"

namespace {
constexpr uint32_t REFRESH_MS = 15 * 60 * 1000, RETRY_MS = 60 * 1000, TOO_OLD_MS = 2 * 3600 * 1000;

SemaphoreHandle_t lock;  // guards town, request, info and updatedAt
TaskHandle_t task;
char town[TOWN_LENGTH + 1];
uint32_t request = 0;  // counts changes of the town
WeatherInfo info;
uint32_t updatedAt = 0;
volatile bool paused = false, loading = false;

struct Locked {
  Locked() { xSemaphoreTake(lock, portMAX_DELAY); }
  ~Locked() { xSemaphoreGive(lock); }
};

bool get(const char* url, String& answer) {
  NetworkClientSecure client;
  client.useBuiltinCACertBundle();
  client.setHandshakeTimeout(15);
  HTTPClient http;
  http.setConnectTimeout(10000);
  http.setTimeout(10000);
  if (!http.begin(client, url)) return false;
  const bool ok = http.GET() == HTTP_CODE_OK && http.getSize() < 8192;
  if (ok) answer = http.getString();
  http.end();
  return ok;
}

// The town goes to the service once to find its position; after that only the position is sent.
WeatherState lookUp(const char* typed, Place& place) {
  char encoded[TOWN_LENGTH * 6 + 1], url[300];
  toUrlText(typed, encoded, sizeof encoded);
  snprintf(url, sizeof url, "https://geocoding-api.open-meteo.com/v1/search?count=1&language=de&format=json&name=%s", encoded);
  String answer;
  if (!get(url, answer)) return WeatherState::Offline;
  return parsePlace(answer.c_str(), place) ? WeatherState::Ok : WeatherState::NotFound;
}

bool fetch(const Place& place, Weather& weather) {
  char url[200];
  snprintf(url, sizeof url, "https://api.open-meteo.com/v1/forecast?latitude=%s&longitude=%s&current=temperature_2m,weather_code,is_day",
           place.latitude, place.longitude);
  String answer;
  return get(url, answer) && parseWeather(answer.c_str(), weather);
}

void run(void*) {
  Place place = {};
  uint32_t placeFor = UINT32_MAX;  // the request the place belongs to
  while (true) {
    char typed[TOWN_LENGTH + 1];
    uint32_t mine;
    {
      Locked l;
      strcpy(typed, town);
      mine = request;
    }
    uint32_t wait = REFRESH_MS;
    if (typed[0]) {
      const bool online = WiFi.status() == WL_CONNECTED && !paused && time(nullptr) > 1700000000;
      loading = online;
      WeatherState state = online ? WeatherState::Ok : WeatherState::Offline;
      Weather weather;
      if (online && placeFor != mine) {
        state = lookUp(typed, place);
        if (state == WeatherState::Ok) placeFor = mine;
      }
      if (state == WeatherState::Ok && !fetch(place, weather)) state = WeatherState::Offline;
      loading = false;
      Locked l;
      if (request != mine) continue;  // changed meanwhile: start again
      if (online || info.state != WeatherState::Searching) info.state = state;
      if (state == WeatherState::Ok) {
        info.now = weather;
        strcpy(info.place, place.name);
        updatedAt = millis();
      }
      wait = state == WeatherState::NotFound ? portMAX_DELAY : state == WeatherState::Ok ? REFRESH_MS : online ? RETRY_MS : 5000;
    } else {
      wait = portMAX_DELAY;
    }
    ulTaskNotifyTake(pdTRUE, wait == portMAX_DELAY ? portMAX_DELAY : pdMS_TO_TICKS(wait));
  }
}
}  // namespace

void startWeather() {
  lock = xSemaphoreCreateMutex();
  Preferences prefs;
  prefs.begin("weather", true);
  prefs.getString("town", town, sizeof town);
  prefs.end();
  if (town[0]) info.state = WeatherState::Searching;
  xTaskCreate(run, "weather", 12288, nullptr, 1, &task);
}

void setTown(const char* typed) {
  {
    Locked l;
    strlcpy(town, typed, sizeof town);
    request++;
    info = WeatherInfo();
    if (town[0]) info.state = WeatherState::Searching;
  }
  Preferences prefs;
  prefs.begin("weather");
  prefs.putString("town", typed);
  prefs.end();
  xTaskNotifyGive(task);
}

const char* storedTown() { return town; }

WeatherInfo weatherInfo() {
  Locked l;
  WeatherInfo copy = info;
  if (millis() - updatedAt > TOO_OLD_MS) copy.now = Weather();
  return copy;
}

bool weatherLoading() { return loading; }

void pauseWeather(bool on) { paused = on; }
