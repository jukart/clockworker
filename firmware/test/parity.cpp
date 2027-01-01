// The firmware side of parity.js. Build and run with parity.sh.
#include <cmath>
#include <cstdio>
#include <cstring>

#include "../src/scene.h"

static uint32_t hash = 0;
static void add(int64_t v) { hash = (hash ^ static_cast<uint32_t>(v)) * 16777619u; }
static void addState(const World& w) {
  add(w.tick);
  for (int m : w.masks) add(m);
  for (const Worker& k : w.workers) {
    add(static_cast<int>(k.role));
    add(static_cast<int>(k.phase));
    add(k.dir + 1);
    add(k.holding + 2 * k.moving + 4 * k.lookUp + 8 * k.inside + 16 * k.plan + 64 * k.hidden);
    for (double v : {k.x, k.y, k.ladder, k.timer, k.hop, k.check}) add(static_cast<int64_t>(std::floor(v * 4096)));
  }
}
static void addScene(const World& w) {
  const Scene& s = w.scene;
  const auto fixed = [](double v) { add(static_cast<int64_t>(std::floor(v * 4096))); };
  add(w.surprises->seed);
  add(w.surprises->wait);
  add(w.surprises->gagWait);
  add(static_cast<int>(w.surprises->treat));
  for (auto& digit : w.surprises->dirt) for (int dirt : digit) add(dirt);
  for (int mark : w.surprises->marks) add(mark);
  add(w.surprises->dusty + 2 * w.surprises->cleaning);
  const auto& dust = w.surprises->dust;
  if (dust.timer >= 0) fixed(dust.timer); else add(-1);
  add(dust.timer >= 0 ? dust.target : 0);
  add(static_cast<int>(s.kind));
  if (s.kind == SceneKind::None) return;
  add(static_cast<int>(s.phase));
  fixed(s.timer);
  if (s.kind == SceneKind::Break) { fixed(s.beam); return; }
  add(s.helper != nullptr);
  if (s.kind == SceneKind::Night) return;
  if (s.kind >= SceneKind::Drop) {
    add(s.side + 1);
    if (s.kind == SceneKind::Pigeon) { add(s.digit); add(s.dir + 1); fixed(s.x); fixed(s.y); }
    if (s.kind == SceneKind::Clean) { add(s.digit); add(s.spot + 1); }
    if (s.kind == SceneKind::Fix) { add(s.digit); add(s.spot); add(s.loose); }
    return;
  }
  if (s.kind == SceneKind::Ufo) {
    for (double v : {s.x, s.y, w.workers.front().dizzy}) fixed(v);
    add(w.workers.front().hidden);
    return;
  }
  add(s.digit); add(s.dir + 1); add(s.moving);
  for (double v : {s.nap, s.x, s.y, s.anim}) fixed(v);
}
static void addFrame(const World& w, int day) {
  drawClock(w, w.tick / 60, {2026, day % 12, day % 31 + 1, day % 7});
  for (auto& row : frame)
    for (int i = 0; i < ROW_BYTES; i += 2) add(row[i] << 8 | row[i + 1]);
}
static void report(const char* name, int n) {
  if (n < 0) printf("%s %x\n", name, hash);
  else printf("%s %d %x\n", name, n, hash);
  hash = 0;
}

int main(int, char** argv) {
  if (!strcmp(argv[1], "day")) {
    World w;
    resetWorld(w, 0);
    for (int m = 0; m < 1440; m++) {
      for (int k = 0; k < 3600; k++) { stepWorld(w); addState(w); }
      report("minute", m);
    }
    return 0;
  }
  int frames = 0;
  if (!strcmp(argv[1], "surprises")) {
    for (int i = 0; i < 60; i++) {
      World w;
      Surprises surprises;
      Alarm alarm;
      resetWorld(w, (i * 577 % 1440) * 60 + 1);
      startSurprises(surprises, i * 7919);
      surprises.wanted = static_cast<SceneKind>(i % 13 + 1);
      surprises.loose = i % 2;
      surprises.cleanliness = i % 4;
      surprises.dirt[i % 28 / 7][i % 7] = 3;
      w.surprises = &surprises;
      for (int k = 0; k < 5400; k++) {
        if (i % 5 == 4 && k == 100 + i * 20) {
          alarm.minute = 0;
          alarm.state = AlarmState::Snoozed;
          alarm.until = w.tick;
          w.alarm = &alarm;
        }
        stepWorld(w);
        addState(w);
        addScene(w);
        if (k % 6 == 0) addFrame(w, frames++);
      }
      report("scene", i);
    }
    World w;
    Surprises surprises;
    resetWorld(w, 0);
    startSurprises(surprises, 4711);
    w.surprises = &surprises;
    for (int k = 0; k < 2 * 1440 * 3600; k++) { stepWorld(w); addState(w); addScene(w); }
    report("two days", -1);
    const double late[7] = {299.7, 12.3, 0, -90, -1799, -1801, 302};
    for (int n = 0; n < 7; n++) {  // snooze after a power cut
      World s;
      Alarm alarm;
      resetWorld(s, 86390 + 1.5);
      s.alarm = &alarm;
      add(resumeAlarm(s, late[n]) ? 1 : 0);
      for (int k = 0; k < 19000; k++) {
        stepWorld(s);
        addState(s);
        const double left = alarmPending(s);
        add(left < 0 ? -1 : static_cast<int>(std::floor(left * 60 + 0.5)));
        add(static_cast<int>(alarm.state));
      }
      report("resumed", n);
    }
    for (int minute : {420, 1435}) for (bool enabled : {true, false}) for (int repeat = 0; repeat < 4; repeat++)  // missed alarms
      for (int after : {0, 1, 600, 1800, 1801, 86000}) for (int handled : {0, 600, 601, 90000}) for (int weekday = 0; weekday < 7; weekday++) {
        World s;
        Alarm alarm;
        resetWorld(s, (minute * 60 + after) % 86400);
        s.weekday = weekday;
        alarm.minute = minute;
        alarm.enabled = enabled;
        alarm.repeat = static_cast<Repeat>(repeat);
        s.alarm = &alarm;
        add(ringMissedAlarm(s, handled) ? 1 : 2);
      }
    report("missed", -1);
    World d;
    Surprises special;
    resetWorld(d, 15 * 3600 + 3590);
    d.weekday = 5;
    startSurprises(special, 5);
    d.surprises = &special;
    for (int k = 0; k < 5 * 3600 * 60; k++) {
      if (k == 3 * 3600 * 60) special.birthday = true;
      stepWorld(d);
      addState(d);
      addScene(d);
    }
    report("special days", -1);
    return 0;
  }
  for (int start : {0, 3540, 35940, 51900, 71940, 86340}) {
    World w;
    resetWorld(w, start + 25.5);
    for (int k = 0; k < 2700; k++) { stepWorld(w); if (k % 5 == 0) addFrame(w, frames++); }
    report("from", start);
  }
  const int weathers[7][3] = {{0, 24, 1}, {0, -9, 0}, {3, 8, 1}, {45, 0, 1}, {63, 12, 1}, {73, -12, 1}, {95, 19, 0}};
  const SceneKind scenes[7] = {SceneKind::Break, SceneKind::Rain, SceneKind::Night, SceneKind::Cat, SceneKind::Rain, SceneKind::Rain, SceneKind::Ufo};
  for (int n = 0; n < 7; n++) {
    World s;
    Surprises surprises;
    resetWorld(s, 35970 + n * 660);
    s.weather.kind = weatherKind(weathers[n][0]);
    s.weather.temp = weathers[n][1];
    s.weather.day = weathers[n][2];
    s.wifi = n % 4;
    startSurprises(surprises, n);
    surprises.wanted = scenes[n];
    s.surprises = &surprises;
    for (int k = 0; k < 5400; k++) { stepWorld(s); addState(s); if (k % 7 == 0) addFrame(s, frames++); }
    report("weather", n);
  }
  for (int n = 0; n < 4; n++) {  // the accident, from both sides
    World s;
    Surprises surprises;
    resetWorld(s, 36121 + n * 660);
    if (n == 3) s.weather.kind = WeatherKind::Rain, s.weather.temp = 9;
    startSurprises(surprises, n);
    surprises.wanted = SceneKind::Drop;
    s.surprises = &surprises;
    for (int k = 0; k < 1200; k++) { stepWorld(s); addState(s); if (k % 3 == 0) addFrame(s, frames++); }
    report("accident", n);
  }
  for (int n = 0; n < 3; n++) {  // the timer
    World s;
    Surprises surprises;
    Timer timer;
    timer.minutes = 1;
    resetWorld(s, 36121 + n * 660);
    if (n == 2) s.weather.kind = WeatherKind::Rain, s.weather.temp = 9;
    startSurprises(surprises, n);
    surprises.wanted = n == 1 ? SceneKind::Night : n == 2 ? SceneKind::Ufo : SceneKind::None;
    s.surprises = &surprises;
    s.timer = &timer;
    for (int k = 0; k < 6600; k++) {
      if (k == 60) startTimer(timer);
      if (k == 4500 && n) stopTimer(timer);
      stepWorld(s);
      addState(s);
      add(timer.left);
      add(static_cast<int>(std::floor(timer.man.x * 1000 + 0.5)));
      add(timer.state == TimerState::Ringing ? timerToneAt(timer.ticks) : 0);
      add(static_cast<int>(std::floor(timerVolumeAt(timer.ticks) * 1000 + 0.5)));
      if (k % 9 == 0) { frames++; addFrame(s, (n ? 4 : 11) * 28); }
    }
    report("timer", n);
  }
  for (int n = 0; n < 4; n++) {  // night rest, also with a surprise asked for by the BOOT button
    World s;
    Surprises surprises;
    resetWorld(s, (n % 2 ? 5 * 3600 : 22 * 3600) + 6 * 60 + 38);
    startSurprises(surprises, n);
    surprises.gagWait = 1500;
    if (n > 1) surprises.wait = -1;
    s.surprises = &surprises;
    for (int k = 0; k < 5400; k++) { stepWorld(s); addState(s); addScene(s); if (k % 8 == 0) { frames++; addFrame(s, n == 3 ? 11 : 4); } }
    report("rest", n);
  }
  const auto person = [](const char* name, int day, int month) {
    Birthday b;
    snprintf(b.name, sizeof b.name, "%s", name);
    b.day = day;
    b.month = month;
    return b;
  };
  const Birthday people[3] = {person("ANNA", 24, 5), person("J{RG-X", 24, 5), person("Y} Q.~", 29, 2)};
  const Birthday trio[3] = {people[0], people[1], person("Y} Q.~", 24, 5)};
  const Birthday longNames[3] = {person("MAXIMILIANE1", 24, 5), person("MAXIMILIANE2", 24, 5), person("MAXIMILIANE3", 24, 5)};
  const Birthday nameless[3] = {person("", 24, 5)};
  const struct { const Birthday* list; int year, month, day; } parties[8] = {
      {people, 2027, 4, 24}, {people, 2028, 1, 29}, {people, 2027, 2, 1}, {people, 2028, 2, 1}, {people, 2100, 2, 1},
      {trio, 2027, 4, 24}, {longNames, 2027, 4, 24}, {nameless, 2027, 4, 24}};
  for (int n = 0; n < 8; n++) {
    World s;
    Surprises surprises;
    resetWorld(s, 36121);
    startSurprises(surprises, 1);
    surprises.wanted = SceneKind::Cake;
    surprises.birthday = birthdayNames(parties[n].list, parties[n].year, parties[n].month, parties[n].day, surprises.names, sizeof surprises.names);
    s.surprises = &surprises;
    add(surprises.birthday ? 1 : 0);
    for (int k = 0; k < 600; k++) { stepWorld(s); if (k % 60 == 0) addFrame(s, frames++); }
    report("birthday", n);
  }
  World w;
  resetWorld(w, 100);
  for (int i = 1; i < 40; i++) {
    w.tick = (i * 577 % 1440) * 3600 + i * 131 % 3600;
    for (int k = 0; k < i * 53 % 900; k++) { stepWorld(w); addState(w); if (k % 15 == 0) addFrame(w, frames++); }
  }
  report("jumps", -1);
  World a;
  Alarm alarm;
  alarm.enabled = true;
  resetWorld(a, 419 * 60 + 50);
  a.alarm = &alarm;
  for (int k = 0; k < 6 * 3600; k++) {
    if (k == 2000) snoozeAlarm(a);
    if (k == 21000) dismissAlarm(a);
    stepWorld(a);
    addState(a);
    add(alarm.state == AlarmState::Ringing ? alarmToneAt(alarm.ticks) : 0);
    if (k % 12 == 0) addFrame(a, frames++);
  }
  report("alarm", -1);
  World g;
  Alarm early;
  resetWorld(g, 414 * 60);
  early.enabled = true;
  early.repeat = Repeat::Daily;
  g.alarm = &early;
  for (int k = 0; k < 12 * 3600; k++) {
    if (k == 23000) { dismissAlarm(g); early.minute = 427; }
    if (k == 36000) early.enabled = false;
    stepWorld(g);
    addState(g);
    add(static_cast<int64_t>(std::floor(wakeLevel(g) * 4096)));
    if (k % 15 == 0) addFrame(g, frames++);
  }
  report("wake-up", -1);
  for (int repeat = 0; repeat < 4; repeat++) {
    World r;
    Alarm days;
    resetWorld(r, 0);
    days.minute = repeat * 400;
    days.enabled = true;
    days.repeat = static_cast<Repeat>(repeat);
    r.alarm = &days;
    for (int day = 0; day < 8; day++) {
      r.tick = repeat * 400 * 3600;
      for (int k = 0; k < 300; k++) { stepWorld(r); addState(r); if (k % 20 == 0) addFrame(r, frames++); }
      add(days.state == AlarmState::Ringing);
      add(days.enabled);
      dismissAlarm(r);
      r.tick = DAY - 30;
      for (int k = 0; k < 30; k++) { stepWorld(r); addState(r); if (k % 10 == 0) addFrame(r, frames++); }
      add(r.weekday);
    }
    report("repeat", repeat);
  }
}
