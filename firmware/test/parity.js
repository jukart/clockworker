// Prints fingerprints of the browser version; parity.cpp prints the same for the firmware.
const fs = require('fs'), path = require('path'), vm = require('vm');
const L = require('../../src/logic.js');
const context = vm.createContext({ Clockworker: L });
vm.runInContext(fs.readFileSync(path.join(__dirname, '../../src/render.js'), 'utf8'), context);

// The firmware has 16 colours: three near-duplicates are merged.
const PALETTE = ['#14508f', '#124a86', '#fff1bd', '#e0b954', '#d9f0e4', '#7fc4f2', '#0b2f5c', '#7df06a',
  '#ffc72e', '#d98d12', '#f2b98a', '#1a1a26', '#f0642c', '#8a9bd8', '#4a2b1a', '#c9d4de'];
const MERGED = { '#8fc7e8': '#7fc4f2', '#fff1d6': '#fff1bd', '#ffffff': '#d9f0e4' };
const pixels = new Uint8Array(320 * 240);
function rect(x, y, w, h, color) {
  const c = PALETTE.indexOf(MERGED[color] || color);
  if (c < 0) throw new Error('colour not in firmware palette: ' + color);
  const x0 = Math.max(0, x), x1 = Math.min(320, x + w);
  for (let j = Math.max(0, y); j < Math.min(240, y + h); j++) if (x1 > x0) pixels.fill(c, j * 320 + x0, j * 320 + x1);
}

let hash = 0;
const add = v => { hash = Math.imul(hash ^ v, 16777619) >>> 0; };
const ROLES = ['foreman', 'climber', 'carrier', 'banger', 'lurer', 'rigger', 'searcher', 'kicker', 'witness', 'sleeper', 'porter', 'dozer', 'dancer', 'walker', 'guest', 'timekeeper', 'cleaner', 'medic', 'tidier', 'fixer'];
const PHASES = ['shift', 'fetch', 'extend', 'up', 'work', 'down', 'collapse', 'handoff', 'queue', 'leave', 'lower', 'hoist'];
function addState(w) {
  add(w.tick);
  w.masks.forEach(add);
  for (const k of w.workers) {
    add(ROLES.indexOf(k.role)); add(PHASES.indexOf(k.phase)); add(k.dir + 1);
    add(+k.holding + 2 * +k.moving + 4 * +!!k.lookUp + 8 * +!!k.inside + 16 * (k.plan || 0) + 64 * +!!k.hidden);
    for (const v of [k.x, k.y, k.ladder, k.timer, k.hop || 0, k.check || 0]) add(Math.floor(v * 4096));
  }
}
const SCENE_PHASES = ['walk', 'call', 'lower', 'eat', 'warn', 'raise',
  'up', 'perch', 'sleep', 'awake', 'down', 'follow', 'startled', 'off', 'sulk', 'run',
  'flicker', 'dark', 'kick', 'relight', 'arrive', 'lift', 'gone', 'away', 'return', 'lower', 'drop', 'flee',
  'carry', 'fall', 'ouch', 'pick', 'enter', 'ladder', 'climb', 'nap', 'caught', 'jump', 'gather', 'dance', 'cloud', 'rain', 'clear', 'bring', 'toast', 'treat', 'come', 'set', 'scrub', 'pack', 'glide', 'sit', 'splat', 'shoo', 'flit', 'hurt', 'load', 'fail', 'hurry', 'rig', 'mount', 'mend', 'test', 'stow'];
const SCENE_NAMES = ['break', 'cat', 'night', 'ufo', 'drop', 'doze', 'dance', 'rain', 'pigeon', 'fix', 'beer', 'cake', 'clean'];
function addScene(w) {
  const s = w.scene, u = w.surprises;
  add(u.seed); add(u.wait); add(u.gagWait); add(u.treat ? 1 + SCENE_NAMES.indexOf(u.treat) : 0);
  u.dirt.forEach(add); u.marks.forEach(add); add(+u.dusty + 2 * +u.cleaning); add(u.dust ? Math.floor(u.dust.timer * 4096) : -1); add(u.dust ? u.dust.target : 0);
  add(s ? 1 + SCENE_NAMES.indexOf(s.name) : 0);
  if (!s) return;
  add(s.name === 'ufo' && s.phase === 'lower' ? 25 : SCENE_PHASES.indexOf(s.phase)); add(Math.floor(s.timer * 4096));
  if (s.name === 'break') { add(Math.floor(s.beam * 4096)); return; }
  add(+!!s.helper);
  if (s.name === 'night') return;
  if (SCENE_NAMES.indexOf(s.name) > 3) { add(s.side + 1); if (s.name === 'pigeon') { add(s.digit); add(s.dir + 1); add(Math.floor(s.x * 4096)); add(Math.floor(s.y * 4096)); } if (s.name === 'clean') { add(s.digit); add(s.spot + 1); } if (s.name === 'fix') { add(s.digit); add(s.spot); add(+s.loose); } return; }
  if (s.name === 'ufo') { for (const v of [s.x, s.y, w.workers[0].dizzy]) add(Math.floor(v * 4096)); add(+w.workers[0].hidden); return; }
  add(s.digit); add(s.dir + 1); add(+s.moving);
  for (const v of [s.nap, s.x, s.y, s.anim]) add(Math.floor(v * 4096));
}
function addFrame(w, day) {
  // months, weekdays and dates vary so that every name gets drawn
  const date = { year: 2026, month: day % 12, day: day % 31 + 1, weekday: day % 7 };
  context.renderClockworker(rect, w, Math.floor(w.tick / 60), date);
  for (let i = 0; i < pixels.length; i += 4)
    add(pixels[i] << 12 | pixels[i + 1] << 8 | pixels[i + 2] << 4 | pixels[i + 3]);
}
const report = name => { console.log(name, hash.toString(16)); hash = 0; };

const mode = process.argv[2];
if (mode === 'day') { // state of every worker at every tick
  const w = L.createWorld(0);
  for (let m = 0; m < 1440; m++) { for (let k = 0; k < 3600; k++) { L.step(w); addState(w); } report('minute ' + m); }
} else if (mode === 'surprises') { // each scene from many minutes, some cut short by the alarm; then two days at random
  let frames = 0;
  for (let i = 0; i < 60; i++) {
    const w = L.createWorld((i * 577 % 1440) * 60 + 1);
    w.surprises = L.createSurprises(i * 7919);
    w.surprises.wanted = SCENE_NAMES[i % 13];
    w.surprises.loose = i % 2 === 1;
    w.surprises.cleanliness = i % 4;
    w.surprises.dirt[i % 28] = 3;
    for (let k = 0; k < 5400; k++) {
      if (i % 5 === 4 && k === 100 + i * 20) {
        w.alarm = L.createAlarm(0, false);
        w.alarm.state = 'snoozed';
        w.alarm.until = w.tick;
      }
      L.step(w); addState(w); addScene(w);
      if (k % 6 === 0) addFrame(w, frames++);
    }
    report('scene ' + i);
  }
  const w = L.createWorld(0);
  w.surprises = L.createSurprises(4711);
  for (let k = 0; k < 2 * 1440 * 3600; k++) { L.step(w); addState(w); addScene(w); }
  report('two days');
  [299.7, 12.3, 0, -90, -1799, -1801, 302].forEach((seconds, n) => { // snooze after a power cut
    const s = L.createWorld(86390 + 1.5);
    s.alarm = L.createAlarm(420, false);
    add(L.resumeAlarm(s, seconds) ? 1 : 0);
    for (let k = 0; k < 19000; k++) {
      L.step(s); addState(s);
      const left = L.alarmPending(s);
      add(left === null ? -1 : Math.round(left * 60)); add(['idle', 'ringing', 'snoozed'].indexOf(s.alarm.state));
    }
    report('resumed ' + n);
  });
  for (const minute of [420, 1435]) for (const enabled of [true, false]) for (const repeat of [0, 1, 2, 3]) // missed alarms
    for (const after of [0, 1, 600, 1800, 1801, 86000]) for (const handled of [0, 600, 601, 90000]) for (let weekday = 0; weekday < 7; weekday++) {
      const s = L.createWorld((minute * 60 + after) % 86400);
      s.weekday = weekday;
      s.alarm = L.createAlarm(minute, enabled, repeat);
      add(L.ringMissedAlarm(s, handled) ? 1 : 2);
    }
  report('missed');
  const d = L.createWorld(15 * 3600 + 3590); // Friday, then a birthday
  d.weekday = 5;
  d.surprises = L.createSurprises(5);
  for (let k = 0; k < 5 * 3600 * 60; k++) {
    if (k === 3 * 3600 * 60) d.surprises.birthday = true;
    L.step(d); addState(d); addScene(d);
  }
  report('special days');
} else {              // pictures: normal changes, clock jumps, alarm
  let frames = 0;
  for (const start of [0, 3540, 35940, 51900, 71940, 86340]) {
    const w = L.createWorld(start + 25.5);
    for (let k = 0; k < 2700; k++) { L.step(w); if (k % 5 === 0) addFrame(w, frames++); }
    report('from ' + start);
  }
  [[0, 24, true], [0, -9, false], [3, 8, true], [45, 0, true], [63, 12, true], [73, -12, true], [95, 19, false]].forEach(([code, temp, day], n) => {
    const s = L.createWorld(35970 + n * 660); // each kind of weather, with a scene
    s.weather = { kind: L.weatherKind(code), temp, day };
    s.wifi = n % 4;
    s.surprises = L.createSurprises(n);
    s.surprises.wanted = ['break', 'rain', 'night', 'cat', 'rain', 'rain', 'ufo'][n];
    for (let k = 0; k < 5400; k++) { L.step(s); addState(s); if (k % 7 === 0) addFrame(s, frames++); }
    report('weather ' + n);
  });
  for (const n of [0, 1, 2, 3]) { // the accident, from both sides
    const s = L.createWorld(36121 + n * 660);
    if (n === 3) s.weather = { kind: 'rain', temp: 9, day: true };
    s.surprises = L.createSurprises(n);
    s.surprises.wanted = 'drop';
    for (let k = 0; k < 1200; k++) { L.step(s); addState(s); if (k % 3 === 0) addFrame(s, frames++); }
    report('accident ' + n);
  }
  [['', null, 11], ['night', null, 4], ['ufo', { kind: 'rain', temp: 9, day: true }, 4]].forEach(([scene, weather, month], n) => { // the timer
    const s = L.createWorld(36121 + n * 660);
    s.weather = weather;
    s.surprises = L.createSurprises(n);
    s.surprises.wanted = scene;
    s.timer = L.createTimer(1);
    for (let k = 0; k < 6600; k++) {
      if (k === 60) L.startTimer(s.timer);
      if (k === 4500 && n) L.stopTimer(s.timer);
      L.step(s);
      addState(s); add(s.timer.left); add(Math.round(s.timer.man.x * 1000)); add(L.timerTone(s.timer)); add(Math.round(L.timerVolume(s.timer) * 1000));
      if (k % 9 === 0) { frames++; addFrame(s, month * 28); }
    }
    report('timer ' + n);
  });
  for (let n = 0; n < 4; n++) { // night rest, also with a surprise asked for by the BOOT button
    const s = L.createWorld((n % 2 ? 5 * 3600 : 22 * 3600) + 6 * 60 + 38);
    s.surprises = L.createSurprises(n);
    s.surprises.gagWait = 1500;
    if (n > 1) s.surprises.wait = -1;
    for (let k = 0; k < 5400; k++) { L.step(s); addState(s); addScene(s); if (k % 8 === 0) { frames++; addFrame(s, n === 3 ? 11 : 4); } }
    report('rest ' + n);
  }
  const people = [{ name: 'ANNA', day: 24, month: 5 }, { name: 'JÖRG-X', day: 24, month: 5 }, { name: 'YÜ Q.Ä', day: 29, month: 2 }];
  const long = ['MAXIMILIANE1', 'MAXIMILIANE2', 'MAXIMILIANE3'].map(name => ({ name, day: 24, month: 5 }));
  const trio = [...people.slice(0, 2), { ...people[2], day: 24, month: 5 }], nameless = [{ name: '', day: 24, month: 5 }];
  [[people, 2027, 4, 24], [people, 2028, 1, 29], [people, 2027, 2, 1], [people, 2028, 2, 1], [people, 2100, 2, 1],
   [trio, 2027, 4, 24], [long, 2027, 4, 24], [nameless, 2027, 4, 24]].forEach(([list, year, month, day], n) => {
    const s = L.createWorld(36121), names = L.birthdayNames(list, { year, month, day });
    s.surprises = L.createSurprises(1);
    s.surprises.wanted = 'cake';
    s.surprises.birthday = names !== null;
    s.surprises.names = names || '';
    add(names === null ? 0 : 1);
    for (let k = 0; k < 600; k++) { L.step(s); if (k % 60 === 0) addFrame(s, frames++); }
    report('birthday ' + n);
  });
  const w = L.createWorld(100);
  for (let i = 1; i < 40; i++) {
    w.tick = (i * 577 % 1440) * 3600 + i * 131 % 3600;
    for (let k = 0; k < i * 53 % 900; k++) { L.step(w); addState(w); if (k % 15 === 0) addFrame(w, frames++); }
  }
  report('jumps');
  const a = L.createWorld(419 * 60 + 50);
  a.alarm = L.createAlarm(420, true);
  for (let k = 0; k < 6 * 3600; k++) {
    if (k === 2000) L.snoozeAlarm(a);
    if (k === 21000) L.dismissAlarm(a);
    L.step(a); addState(a); add(L.alarmTone(a));
    if (k % 12 === 0) addFrame(a, frames++);
  }
  report('alarm');
  const g = L.createWorld(414 * 60); // the whole wake-up, then one that is called off
  g.alarm = L.createAlarm(420, true, 1);
  for (let k = 0; k < 12 * 3600; k++) {
    if (k === 23000) { L.dismissAlarm(g); g.alarm.minute = 427; }
    if (k === 36000) g.alarm.enabled = false;
    L.step(g); addState(g); add(Math.floor(L.wakeLevel(g) * 4096));
    if (k % 15 === 0) addFrame(g, frames++);
  }
  report('wake-up');
  for (let repeat = 0; repeat < 4; repeat++) { // eight days, jumping from alarm to midnight
    const r = L.createWorld(0);
    r.alarm = L.createAlarm(repeat * 400, true, repeat);
    for (let day = 0; day < 8; day++) {
      r.tick = repeat * 400 * 3600;
      for (let k = 0; k < 300; k++) { L.step(r); addState(r); if (k % 20 === 0) addFrame(r, frames++); }
      add(+(r.alarm.state === 'ringing')); add(+r.alarm.enabled);
      L.dismissAlarm(r);
      r.tick = 1440 * 3600 - 30;
      for (let k = 0; k < 30; k++) { L.step(r); addState(r); if (k % 10 === 0) addFrame(r, frames++); }
      add(r.weekday);
    }
    report('repeat ' + repeat);
  }
}
