// Run: node --test
const test = require('node:test');
const assert = require('node:assert');
const L = require('../src/logic.js');
const MINUTE = 60 * L.TICKS;
const wanted = m => L.digitsOf(m % 1440).map(d => L.DIGIT_MASK[d]);

test('every change completes on the exact tick the minute starts, all day', t => {
  const w = L.createWorld(0);
  let longest = 0;
  for (let m = 0; m < 1440; m++) {
    const now = wanted(m), next = wanted(m + 1);
    for (let k = 1; k <= MINUTE; k++) {
      L.step(w);
      assert.ok(!w.crews.some(c => c && c.late), `late crew in minute ${m}`);
      if (k === MINUTE - 1) next.forEach((mask, d) => {
        if (mask !== now[d]) assert.notEqual(w.masks[d], mask, `digit ${d} early in minute ${m}`);
      });
    }
    assert.deepEqual(w.masks, next, `end of minute ${m}`);
    const foreman = w.workers.find(x => x.role === 'foreman');
    assert.ok(foreman.check > 0 && !foreman.moving && foreman.lookUp, `foreman not on site, minute ${m}`);
    longest = Math.max(longest, L.leadSeconds(m));
  }
  assert.equal(w.tick, 0); // wrapped at midnight
  t.diagnostic(`earliest start: ${longest.toFixed(1)}s before the minute`);
});

test('the upper half is done by crane, the rest by ladder, and they keep out of each other\'s way', () => {
  const UPPER = [0, 1, 5], seen = new Set();
  for (let minute = 0; minute < 1440; minute++) {
    const pairs = L.digitsOf(minute).map((d, i) => [i, d, L.digitsOf((minute + 1) % 1440)[i]]).filter(p => p[1] !== p[2]);
    if (pairs.every(p => seen.has(p.join()))) continue;
    pairs.forEach(p => seen.add(p.join()));
    const w = L.createWorld(minute * 60 + 1);
    while (w.tick !== (minute + 1) % 1440 * MINUTE) {
      const before = [...w.masks], crews = w.crews.map(c => c && { c, at: c.rigger && c.rigger.phase === 'work' ? c.craneJobs[c.craneJob].seg : -1 });
      L.step(w);
      w.masks.forEach((mask, d) => {
        for (const s of UPPER) if ((mask ^ before[d]) >> s & 1) assert.equal(crews[d].at, s);
      });
      for (const c of w.crews) if (c) {
        assert.ok(c.jobs.every(j => !UPPER.includes(j.seg)) && c.craneJobs.every(j => UPPER.includes(j.seg)));
        const r = c.rigger, l = c.climber;
        if (r) assert.ok(r.load >= 0 && r.load <= 2);
        if (r && l && Math.abs(r.x - l.x) < 12) assert.ok(l.y - 17 > r.y, `they bump into each other in minute ${minute}`);
      }
    }
    for (let k = 0; k < 10 * L.TICKS; k++) L.step(w);
    assert.ok(!w.workers.some(x => x.role === 'rigger'));
  }
  const w = L.createWorld(601 * 60); // clock set from ...1 to ...7: only the top bar is missing
  w.tick = 607 * MINUTE;
  for (let k = 0; k < 4 * L.TICKS; k++) L.step(w);
  assert.deepEqual(w.masks, wanted(607));
});

test('crane and ladder crew do not finish at the same moment', () => {
  const UPPER = 0b100011, first = { crane: 0, ladder: 0 }, seen = new Set();
  for (let minute = 0; minute < 1440; minute++) {
    const next = wanted(minute + 1), both = [0, 1, 2, 3].filter(d => {
      const change = wanted(minute)[d] ^ next[d], key = [d, wanted(minute)[d], next[d]].join();
      return change & UPPER && change & ~UPPER && !seen.has(key) && seen.add(key);
    });
    if (!both.length) continue;
    const w = L.createWorld(minute * 60 + 1), crane = {}, ladder = {};
    while (w.tick !== (minute + 1) % 1440 * MINUTE) {
      L.step(w);
      for (const d of both) {
        const open = w.masks[d] ^ next[d];
        if (!(open & UPPER)) crane[d] ??= w.tick || 1440 * MINUTE;
        if (!(open & ~UPPER)) ladder[d] ??= w.tick || 1440 * MINUTE;
      }
    }
    for (const d of both) {
      const gap = Math.abs(crane[d] - ladder[d]) / L.TICKS;
      assert.ok(gap > 1.2 && gap < 4, `gap ${gap}, digit ${d}, minute ${minute}`);
      first[crane[d] < ladder[d] ? 'crane' : 'ladder']++;
    }
  }
  assert.ok(first.crane > 4 && first.ladder > 4, JSON.stringify(first));
});

test('recovers after the clock is changed mid-job', () => {
  const w = L.createWorld(0);
  for (let i = 1; i < 300; i++) {
    w.tick = (i * 577 % 1440) * MINUTE + i * 131 % MINUTE;
    for (let k = 0; k < i * 7 % 900; k++) L.step(w);
  }
  for (let k = 0; k < 5 * MINUTE; k++) L.step(w);
  while (w.tick % MINUTE) L.step(w);
  assert.deepEqual(w.masks, wanted(w.tick / MINUTE));
});

const run = (w, ticks) => { for (let k = 0; k < ticks; k++) L.step(w); };
function worldWithAlarm(seconds, minute) {
  const w = L.createWorld(seconds);
  w.alarm = L.createAlarm(minute, true);
  return w;
}

test('alarm rings on time, snoozes, rings again and can be switched off', () => {
  const w = worldWithAlarm(419 * 60 + 50, 420);
  run(w, 10 * L.TICKS);
  assert.equal(w.alarm.state, 'idle');
  run(w, 1);
  assert.equal(w.alarm.state, 'ringing');
  assert.ok(L.alarmTone(w) > 0);
  run(w, 10 * L.TICKS);
  L.snoozeAlarm(w);
  assert.equal(L.alarmTone(w), 0);
  run(w, 5 * MINUTE);
  assert.equal(w.alarm.state, 'snoozed');
  run(w, 1);
  assert.equal(w.alarm.state, 'ringing');
  L.dismissAlarm(w);
  run(w, 10 * MINUTE);
  assert.equal(w.alarm.state, 'idle');
  assert.ok(!w.workers.some(x => x.role === 'banger'));
  assert.equal(w.alarm.enabled, false); // one-time: used up
  for (let k = 0; k < 1440 * MINUTE; k++) { L.step(w); assert.equal(w.alarm.state, 'idle'); }
});

test('alarm works across midnight, gives up after five minutes, stays silent when off', () => {
  const w = worldWithAlarm(1439 * 60 + 59, 0);
  run(w, L.TICKS + 1);
  assert.equal(w.alarm.state, 'ringing');
  run(w, 5 * MINUTE);
  assert.equal(w.alarm.state, 'idle');
  const off = worldWithAlarm(419 * 60 + 59, 420);
  off.alarm.enabled = false;
  run(off, 2 * L.TICKS);
  assert.equal(off.alarm.state, 'idle');
});

test('digits still change on time while the alarm rings', () => {
  const w = worldWithAlarm(1199 * 60, 1199);
  for (let m = 1200; m < 1204; m++) {
    run(w, MINUTE);
    assert.equal(w.alarm.state, 'ringing');
    assert.deepEqual(w.masks, wanted(m));
  }
});

function worldWithSurprises(seconds, seed = 1) {
  const w = L.createWorld(seconds);
  w.surprises = L.createSurprises(seed);
  return w;
}

test('surprises come every few hours, take turns and never delay a change', t => {
  const w = worldWithSurprises(0, 4711);
  const starts = [], gags = [];
  const awake = m => Math.floor(m / 1440) * 960 + Math.min(960, Math.max(0, m % 1440 - 360)); // minutes outside the night rest
  let last = null;
  for (let m = 0; m < 7 * 1440; m++) {
    for (let k = 1; k <= MINUTE; k++) {
      L.step(w);
      if (w.scene && !last && !['beer', 'clean'].includes(w.scene.name)) (['drop', 'doze', 'dance', 'rain', 'pigeon', 'fix'].includes(w.scene.name) ? gags : starts).push({ at: m, name: w.scene.name });
      last = w.scene;
      if (w.crews.some(c => c && c.late)) assert.fail(`late crew in minute ${m}`);
    }
    assert.deepEqual(w.masks, wanted(m + 1), `end of minute ${m}`);
    const foreman = w.workers.find(x => x.role === 'foreman');
    const abducted = w.scene && w.scene.name === 'ufo';
    assert.ok(foreman.hidden ? abducted : foreman.check > 0 && foreman.lookUp, `foreman not on site, minute ${m}`);
  }
  starts.forEach((s, i) => {
    if (!i) return;
    const gap = awake(s.at) - awake(starts[i - 1].at);
    assert.ok(gap >= 59 && gap < 200, `gap of ${gap} minutes`);
    assert.notEqual(s.name, starts[i - 1].name);
  });
  assert.ok(starts.length > 45);
  const night = m => m % 1440 < 360 || m % 1440 >= 1320;
  assert.ok(!starts.some(s => night(s.at)), 'no big surprises at night');
  assert.ok(gags.some(g => night(g.at)) && gags.every(g => !night(g.at) || g.name === 'doze'), 'only naps at night');
  gags.forEach((g, i) => {
    if (i) assert.ok(g.at - gags[i - 1].at >= 19 && g.at - gags[i - 1].at < 50, `gag gap ${g.at - gags[i - 1].at}`);
  });
  t.diagnostic(`${gags.length} gags in a week`);
  t.diagnostic(`${starts.length} surprises in a week`);
});

test('all scenes play to the end from many different minutes', t => {
  const cat = {};
  for (let m = 0; m < 1440; m += 7) for (const name of ['break', 'cat', 'night', 'ufo', 'drop', 'doze', 'dance', 'rain', 'pigeon', 'fix', 'beer', 'cake', 'clean']) {
    const w = worldWithSurprises(m * 60 + 1, m);
    w.surprises.wanted = name;
    const seen = [];
    for (let k = 0; k < 4 * MINUTE; k++) {
      L.step(w);
      const phase = w.scene && w.scene.phase;
      if (phase && seen.at(-1) !== phase) seen.push(phase);
      if (seen.length && !w.scene) w.surprises.dirt.fill(0); // nobody has to clean up afterwards
      if (w.scene && w.scene.name !== 'cat' && w.scene.phase !== 'raise' && w.scene.phase !== 'away') // never interrupted by work
        assert.ok(!w.crews.some(c => c), `work during ${name} ${phase}, minute ${m}`);
    }
    assert.equal(w.scene, null, `${name} stuck, minute ${m}: ${seen}`);
    assert.equal(w.workers.filter(x => !['foreman', 'climber', 'carrier', 'rigger'].includes(x.role)).length, 0);
    assert.ok(!w.workers[0].hidden && w.workers[0].y === L.FLOOR_Y);
    if (name === 'break') assert.deepEqual(seen, ['walk', 'call', 'lower', 'eat', 'warn', 'raise']);
    else if (name === 'night') assert.deepEqual(seen, ['flicker', 'dark', 'kick', 'relight']);
    else if (name === 'ufo') assert.deepEqual(seen, ['arrive', 'lift', 'gone', 'away', 'return', 'lower', 'drop']);
    else if (name === 'drop') assert.deepEqual(seen, ['carry', 'fall', 'ouch', 'hurt', 'load', 'pick']);
    else if (name === 'doze') assert.deepEqual(seen, ['enter', 'ladder', 'climb', 'nap', 'caught', 'jump']);
    else if (name === 'dance') assert.deepEqual(seen, ['gather', 'dance']);
    else if (name === 'rain') assert.deepEqual(seen, ['cloud', 'rain', 'clear']);
    else if (name === 'pigeon') assert.deepEqual(seen, ['glide', 'sit', 'splat', 'shoo', 'flit']);
    else if (name === 'fix') assert.deepEqual(seen, ['fail', 'hurry', 'rig', 'mount', 'mend', 'test', 'stow']);
    else if (name === 'clean') assert.match(seen.join(' '), /^(come set scrub pack ?)+$/);
    else if (name === 'beer' || name === 'cake') assert.deepEqual(seen, ['bring', 'toast', 'treat']);
    else if (seen.length) cat[seen.at(-2)] = (cat[seen.at(-2)] || 0) + 1;
  }
  assert.ok(cat.down && cat.sulk, 'the cat should sometimes be lured, sometimes chased');
  t.diagnostic(`cat endings: ${JSON.stringify(cat)}`);
});

test('lightning throws a worker into the air, and he staggers off slowly', () => {
  const w = worldWithSurprises(600 * 60 + 1);
  w.surprises.wanted = 'rain';
  let hop = 0;
  while (!w.workers.some(x => x.sooty)) L.step(w);
  const man = w.workers.find(x => x.sooty), x = man.x;
  while (w.scene) { hop = Math.max(hop, man.hop); L.step(w); if (w.scene) assert.equal(man.x, x); }
  assert.ok(hop > 6 && man.hop === 0);
  const other = w.workers.find(o => o.role === 'walker' && o !== man), from = man.x, start = other.x;
  run(w, 30);
  assert.ok(Math.abs(Math.abs(other.x - start) - 2 * Math.abs(man.x - from)) < 1e-6);
});

test('the foreman stops and stares at the one struck by lightning', () => {
  for (const x of [11, 100, 160, 169, 171, 185, 300]) {
    const w = worldWithSurprises(600 * 60 + 1), foreman = w.workers[0];
    w.surprises.wanted = 'rain';
    while (!w.workers.some(m => m.sooty)) L.step(w);
    const man = w.workers.find(m => m.sooty);
    foreman.x = x;
    run(w, L.TICKS);
    const stand = foreman.x;
    assert.ok(Math.abs(stand - man.x) >= 28 && (Math.abs(x - man.x) < 28 || stand === x));
    assert.equal(foreman.dir, stand < man.x ? 1 : -1);
    while (w.scene) { assert.ok(foreman.x === stand && !foreman.inside && foreman.hop === 0); L.step(w); }
  }
});

test('a broken piece: in turn dark or loose, always one that is there, repaired in time and ticked off', () => {
  const seen = new Set();
  for (let m = 0; m < 1440; m += 11) {
    const w = worldWithSurprises(m * 60 + 1, m);
    for (const loose of [false, true]) {
      w.surprises.wanted = 'fix';
      while (!w.scene || w.scene.name !== 'fix') L.step(w);
      const { digit, spot } = w.scene, masks = [...w.masks];
      assert.equal(w.scene.loose, loose);
      assert.ok(masks[digit] >> spot & 1);
      seen.add(digit * 7 + spot);
      while (w.scene) { assert.deepEqual(w.masks, masks); L.step(w); }
      assert.ok(w.workers[0].check > 0, `not ticked off, minute ${m}`);
      run(w, 5 * L.TICKS);
    }
  }
  assert.ok(seen.size > 20);
});

test('the alarm ends a surprise and none starts while it rings', () => {
  for (const [name, after] of [['break', 12], ['cat', 12], ['night', 9], ['ufo', 1], ['ufo', 4], ['ufo', 12], ['ufo', 64],
    ['drop', 1], ['drop', 3], ['drop', 4.6], ['drop', 6], ['doze', 2], ['doze', 4.5], ['doze', 8], ['dance', 5], ['rain', 8], ['beer', 5], ['cake', 5], ['pigeon', 1], ['pigeon', 3], ['pigeon', 6], ['fix', 1], ['fix', 4], ['fix', 9], ['fix', 12], ['clean', 1], ['clean', 3], ['clean', 8]]) {
    const w = worldWithSurprises(420 * 60 + 1);
    w.surprises.wanted = name;
    run(w, after * L.TICKS);
    assert.equal(w.scene.name, name);
    w.alarm = L.createAlarm(420, false);
    w.alarm.state = 'snoozed';
    w.alarm.until = w.tick;
    run(w, 10 * L.TICKS);
    assert.equal(w.alarm.state, 'ringing');
    assert.equal(w.scene, null);
    assert.ok(!w.workers[0].hidden && w.workers[0].y === L.FLOOR_Y);
    w.surprises.wanted = name;
    run(w, 2 * MINUTE);
    assert.equal(w.scene, null);
  }
});

test('a repeating alarm rings on the right days and stays on', () => {
  const days = { 1: [0, 1, 2, 3, 4, 5, 6], 2: [1, 2, 3, 4, 5], 3: [0, 6] };
  for (const [repeat, expected] of Object.entries(days)) for (const minute of [0, 420, 1439]) {
    const w = L.createWorld(0);
    w.weekday = 0;
    w.alarm = L.createAlarm(minute, true, Number(repeat));
    const rang = [];
    for (let day = 0; day < 7; day++) {
      assert.equal(w.weekday, day);
      w.tick = minute * MINUTE;
      const soon = L.ringsSoon(w);
      L.step(w);
      assert.equal(soon, w.alarm.state === 'ringing');
      if (w.alarm.state === 'ringing') rang.push(day);
      L.dismissAlarm(w);
      assert.ok(w.alarm.enabled);
      // Afterwards the next chance is tomorrow
      if (w.weekday === day) assert.equal(L.ringsSoon(w), expected.includes((day + 1) % 7));
      while (w.weekday === day) { w.tick = Math.max(w.tick, 1440 * MINUTE - 5); L.step(w); }
    }
    assert.deepEqual(rang, expected);
  }
});

test('a snoozed weekday alarm still rings after midnight into the weekend', () => {
  const w = L.createWorld(1439 * 60);
  w.weekday = 5;
  w.alarm = L.createAlarm(1439, true, 2);
  run(w, 2 * L.TICKS);
  assert.equal(w.alarm.state, 'ringing');
  L.snoozeAlarm(w);
  run(w, 5 * MINUTE + 1);
  assert.equal(w.weekday, 6);
  assert.equal(w.alarm.state, 'ringing');
});

test('gentle wake-up: brighter bit by bit, sleepy workers, silence until the alarm', () => {
  const w = L.createWorld(414 * 60);
  w.surprises = L.createSurprises(1);
  w.alarm = L.createAlarm(420, true, 1);
  const sleepers = () => w.workers.filter(x => x.role === 'sleeper' && x.phase !== 'leave').length;
  run(w, MINUTE - 1);
  assert.equal(L.wakeLevel(w), 0);
  assert.equal(sleepers(), 0);
  w.surprises.wanted = 'cat'; // has to wait
  let level = 0;
  for (let m = 1; m <= 5; m++) {
    for (let k = 0; k < MINUTE; k++) {
      L.step(w);
      assert.ok(L.wakeLevel(w) >= level);
      level = L.wakeLevel(w);
      assert.equal(L.alarmTone(w), 0);
      assert.equal(w.scene, null);
      if (w.tick % MINUTE === 0) assert.deepEqual(w.masks, wanted(w.tick / MINUTE));
    }
    assert.equal(sleepers(), Math.min(4, m));
  }
  run(w, 1);
  assert.deepEqual(w.masks, wanted(420));
  run(w, 1);
  assert.equal(w.alarm.state, 'ringing');
  assert.equal(sleepers(), 0);
  assert.equal(w.workers.filter(x => x.role === 'banger').length, 4);
  L.snoozeAlarm(w);
  assert.equal(L.wakeLevel(w), 1);
  L.dismissAlarm(w);
  assert.equal(L.wakeLevel(w), 0);

  const off = L.createWorld(417 * 60); // switched off in time: everybody goes home
  off.alarm = L.createAlarm(420, true);
  run(off, 30 * L.TICKS);
  assert.ok(off.workers.some(x => x.role === 'sleeper'));
  off.alarm.enabled = false;
  run(off, 10 * L.TICKS);
  assert.equal(L.wakeLevel(off), 0);
  assert.ok(!off.workers.some(x => x.role === 'sleeper'));
});

test('beer on Friday afternoon and cake on a birthday, on the hour', () => {
  const treats = (weekday, birthday) => {
    const w = worldWithSurprises(0, 3), seen = [];
    w.weekday = weekday;
    w.surprises.birthday = birthday;
    let last = null;
    for (let k = 0; k < 1440 * MINUTE; k++) {
      L.step(w);
      if (w.scene && !last && ['beer', 'cake'].includes(w.scene.name)) {
        seen.push(w.scene.name + Math.floor(w.tick / MINUTE / 60));
        assert.ok(Math.floor(w.tick / MINUTE) % 60 < 3, 'soon after the hour');
      }
      last = w.scene;
    }
    return seen;
  };
  assert.deepEqual(treats(5, false), ['beer16', 'beer17', 'beer18']);
  assert.deepEqual(treats(4, false), []);
  assert.deepEqual(treats(5, true), Array.from({ length: 13 }, (_, i) => `cake${i + 8}`));
});

test('weather codes, and no shower gag in real rain', () => {
  const kinds = { 0: 'clear', 1: 'clear', 2: 'cloudy', 3: 'cloudy', 45: 'fog', 48: 'fog', 51: 'rain', 67: 'rain', 71: 'snow',
                  77: 'snow', 80: 'rain', 82: 'rain', 85: 'snow', 86: 'snow', 95: 'thunder', 97: 'thunder', 99: 'thunder' };
  for (const [code, kind] of Object.entries(kinds)) assert.equal(L.weatherKind(Number(code)), kind);
  const gags = weather => {
    const w = worldWithSurprises(0, 9), seen = new Set();
    w.weather = weather;
    for (let k = 0; k < 600 * MINUTE; k++) { L.step(w); if (w.scene) seen.add(w.scene.name); }
    return seen;
  };
  assert.ok(gags(null).has('rain'));
  const wet = gags({ kind: 'rain', temp: 9, day: true });
  assert.ok(!wet.has('rain') && wet.has('drop') && wet.has('doze') && wet.has('dance'));
});

test('birthday names', () => {
  const list = [{ name: 'ANNA', day: 24, month: 5 }, { name: 'BEN', day: 24, month: 5 }, { name: '', day: 29, month: 2 }];
  const on = (year, month, day, l = list) => L.birthdayNames(l, { year, month: month - 1, day });
  assert.equal(on(2027, 5, 24), 'ANNA UND BEN');
  assert.equal(on(2027, 5, 24, [...list.slice(0, 2), { name: 'CARO', day: 24, month: 5 }]), 'ANNA, BEN UND CARO');
  assert.equal(on(2027, 5, 25), null);
  assert.equal(on(2028, 2, 29), '');
  assert.equal(on(2028, 3, 1), null);
  assert.equal(on(2027, 3, 1), ''); // no 29th of February in 2027
  assert.equal(on(2027, 2, 28), null);
});

test('the timer is exact, gives up by itself and changes nothing else', () => {
  const plain = worldWithSurprises(36000, 4), timed = worldWithSurprises(36000, 4), timer = timed.timer = L.createTimer(5);
  const both = () => { L.step(plain); L.step(timed); };
  L.startTimer(timer);
  for (let k = 1; k < 5 * MINUTE; k++) both();
  assert.equal(timer.state, 'running');
  assert.equal(timer.left, 1);
  assert.equal(L.timerTone(timer), 0);
  both();
  assert.equal(timer.state, 'ringing');
  assert.ok(L.timerTone(timer) > 0);
  for (let k = 0; k < 3 * MINUTE; k++) both();
  assert.equal(timer.state, 'idle');
  for (let k = 0; k < 60 * MINUTE; k++) {
    if (k % (7 * MINUTE) === 0) L.startTimer(timer);
    both();
    assert.equal(timed.workers.length, plain.workers.length);
    timed.workers.forEach((w, i) => assert.equal(w.x, plain.workers[i].x));
  }
  assert.deepEqual(timed.masks, plain.masks);
  L.stopTimer(timer);
  for (let k = 0; k < 10 * 60; k++) both();
  assert.ok(timer.man.x < -20, 'he has left');
});

test('a surprise can still be asked for at night', () => {
  const w = worldWithSurprises(2 * 3600);
  run(w, 5 * MINUTE);
  const { last, wait } = w.surprises;
  assert.ok(L.resting(w) && wait > 0);
  run(w, 60 * MINUTE);
  assert.deepEqual([w.surprises.last, w.surprises.wait], [last, wait]); // the waiting time stands still
  w.surprises.wait = -1;
  run(w, 2 * MINUTE);
  assert.notEqual(w.surprises.last, last);
  assert.ok(w.surprises.wait > 0);
  for (const [hour, rest] of [[21, false], [22, true], [5, true], [6, false]]) assert.equal(L.resting(L.createWorld(hour * 3600)), rest);
});

test('a snoozed or ringing alarm survives a power cut', () => {
  // The power fails `before` seconds into the snooze (or while it rings) and is back `gap` seconds later
  const restart = (snoozed, before, gap) => {
    const w = worldWithAlarm(86100, 1436); // rings shortly before midnight
    run(w, 60 * L.TICKS + 1);
    assert.equal(w.alarm.state, 'ringing');
    if (snoozed) L.snoozeAlarm(w);
    run(w, before * L.TICKS);
    const pending = L.alarmPending(w);
    assert.equal(pending, snoozed ? 300 - before : 0);
    const again = L.createWorld((w.tick / L.TICKS + gap) % 86400);
    again.alarm = L.createAlarm(1436, w.alarm.enabled);
    const resumed = L.resumeAlarm(again, pending - gap);
    let wait = 0;
    while (resumed && again.alarm.state !== 'ringing' && wait < 400) { run(again, 1); wait += 1 / L.TICKS; }
    return resumed ? Math.round(wait) : null;
  };
  assert.equal(restart(true, 100, 50), 150);   // in time: rings exactly when it should
  assert.equal(restart(true, 100, 500), 0);    // too late: rings at once
  assert.equal(restart(false, 20, 60), 0);     // it was ringing: goes on
  assert.equal(restart(true, 0, 3600), null);  // an hour later it stays silent
  const w = worldWithAlarm(3600, 420);
  assert.equal(L.alarmPending(w), null);
  assert.equal(L.resumeAlarm(w, 7200), false); // nonsense, for example after a clock change
});

test('an alarm missed during a power cut rings late, but never twice', () => {
  const back = (minute, after, handled, { repeat = 1, enabled = true, weekday = 3 } = {}) => {
    const w = L.createWorld((minute * 60 + after) % 86400);
    w.weekday = weekday;
    w.alarm = L.createAlarm(minute, enabled, repeat);
    const missed = L.ringMissedAlarm(w, handled);
    run(w, 2);
    assert.equal(w.alarm.state, missed ? 'ringing' : 'idle');
    assert.equal(w.alarm.enabled, enabled && !(missed && repeat === 0)); // a one-time alarm is used up
    return missed;
  };
  const day = 86400;
  assert.ok(back(420, 600, day));                           // off from 6:50 to 7:10
  assert.ok(back(420, 600, day, { repeat: 0 }));
  assert.ok(!back(420, 1900, day));                         // more than half an hour late
  assert.ok(!back(420, 600, 590));                          // rang at 7:00 and was switched off, or set after 7:00
  assert.ok(!back(420, -600, day));                         // still to come
  assert.ok(!back(420, 600, day, { enabled: false }));
  assert.ok(!back(420, 600, day, { repeat: 2, weekday: 6 })); // not on a Saturday
  assert.ok(back(1435, 600, day, { repeat: 2, weekday: 6 })); // due on Friday, back on Saturday after midnight
  assert.ok(!back(1435, 600, day, { repeat: 3, weekday: 6 }));
});

test('pieces get dirty with time and a cleaner wipes them', t => {
  const w = worldWithSurprises(8 * 3600, 5), dirt = w.surprises.dirt;
  const perDigit = [0, 0, 0, 0];
  let last = null, most = 0;
  for (let k = 0; k < 7 * 1440 * MINUTE; k++) {
    L.step(w);
    if (w.scene && w.scene.name === 'clean' && !last) { perDigit[w.scene.digit]++; assert.ok(!L.resting(w)); }
    if (!w.scene && last && last.name === 'clean' && !w.surprises.cleaning) assert.equal(dirt.slice(last.digit * 7, last.digit * 7 + 7).reduce((a, b) => a + b), 0);
    last = w.scene;
    if (w.tick % MINUTE === 1800) dirt.forEach((n, i) => {
      most = Math.max(most, n);
      assert.ok(n === 0 || w.masks[Math.floor(i / 7)] >> i % 7 & 1, 'dirt without a piece');
    });
  }
  assert.ok(most <= 3 && perDigit[0] + perDigit[1] > 70, `cleanings: ${perDigit}`);
  assert.ok(perDigit[3] < perDigit[0] / 3); // swapped too often to get dirty; 10 to 26 % depending on the seed
  t.diagnostic(`cleanings in a week, per digit: ${perDigit}`);
});

test('the cleaner the site has to be, the earlier somebody cleans', t => {
  const measure = cleanliness => {
    const w = worldWithSurprises(8 * 3600, 5);
    w.surprises.cleanliness = cleanliness;
    let n = 0, dirt = 0, last = null;
    for (let k = 0; k < 2 * 1440 * MINUTE; k++) {
      L.step(w);
      if (w.scene && w.scene !== last && w.scene.name === 'clean') n++;
      last = w.scene;
      if (k % MINUTE === 0) dirt += w.surprises.dirt.reduce((a, b) => a + b) / 2880;
    }
    return { n, dirt };
  };
  const levels = [0, 1, 2, 3].map(measure);
  for (let i = 1; i < 4; i++) assert.ok(levels[i].n > levels[i - 1].n * 1.4 && levels[i].dirt < levels[i - 1].dirt * 0.8, `level ${i}`);
  t.diagnostic(`cleanings in two days, dirt on average: ${levels.map(l => `${l.n} (${l.dirt.toFixed(1)})`).join(', ')}`);
});

test('gags and surprises come before the cleaning', () => {
  const first = change => {
    const w = worldWithSurprises(8 * 3600 + 60, 5);
    w.surprises.cleanliness = 3;
    w.surprises.wait = w.surprises.gagWait = 1e6;
    w.surprises.dirt.fill(3);
    change(w.surprises);
    for (let k = 0; k < 10 * MINUTE; k++) { L.step(w); if (w.scene) return w.scene.name; }
  };
  assert.equal(first(() => {}), 'clean');
  assert.notEqual(first(s => { s.gagWait = 1; }), 'clean');
  assert.notEqual(first(s => { s.wait = 1; }), 'clean');
  assert.equal(first(s => { s.treat = 'cake'; }), 'cake');
});

test('all dirt has a cause: dust, the pigeon or the cat', () => {
  const w = worldWithSurprises(8 * 3600, 5), causes = { dust: 0, pigeon: 0, cat: 0 };
  let before = w.surprises.dirt.slice(), dust = null, scene = null;
  for (let k = 0; k < 2 * 1440 * MINUTE; k++) {
    L.step(w);
    const s = w.surprises;
    s.dirt.forEach((n, i) => {
      if (n <= before[i]) return;
      if (dust && dust.target === i && !s.dust) { causes.dust++; return; }
      assert.ok(scene && ['pigeon', 'cat'].includes(scene.name) && i === scene.digit * 7, `dirt out of nowhere on ${i}`);
      causes[scene.name]++;
    });
    s.marks.forEach((mark, d) => assert.ok(mark <= s.dirt[d * 7], 'mark without dirt'));
    before = s.dirt.slice(); dust = s.dust; scene = w.scene;
  }
  assert.ok(causes.dust > 100 && causes.pigeon > 5 && causes.cat > 1, JSON.stringify(causes));
});

test('the foreman has a plan: on site, on his round or in his office', t => {
  const share = (from, hours) => {
    const w = L.createWorld(from * 3600), n = { inside: 0, round: 0 };
    for (let k = 0; k < hours * 3600 * L.TICKS; k++) {
      L.step(w);
      const f = w.workers[0];
      if (f.inside) { n.inside++; assert.ok(f.x === L.DOOR && !w.crews.some(c => c && c.late), 'in the office'); }
      if (f.plan === 1 || f.plan === 2) n.round++;
    }
    return { inside: n.inside / (hours * 3600 * L.TICKS), round: n.round / (hours * 3600 * L.TICKS) };
  };
  const day = share(8, 6), night = share(0, 5);
  assert.ok(day.inside > 0.3 && day.round > 0.03, JSON.stringify(day));
  assert.ok(night.inside > day.inside && night.round === 0, JSON.stringify(night));
  t.diagnostic(`in the office: ${Math.round(day.inside * 100)} % by day, ${Math.round(night.inside * 100)} % at night; on his round: ${Math.round(day.round * 100)} %`);
});

test('after the accident two medics carry him off and somebody clears up the piece', () => {
  const sides = new Set();
  for (let seed = 0; seed < 8; seed++) {
    const w = worldWithSurprises(36001, seed);
    w.surprises.wanted = 'drop';
    let most = 0, hidden = false, side = 0;
    while (!w.scene) L.step(w);
    side = w.scene.side;
    sides.add(side);
    while (w.scene) {
      L.step(w);
      most = Math.max(most, w.workers.filter(x => x.role === 'medic').length);
      hidden = hidden || w.workers.some(x => x.role === 'porter' && x.hidden);
    }
    assert.ok(most === 2 && hidden);
    const tidier = w.workers.find(x => x.role === 'tidier');
    assert.ok(tidier.holding && tidier.side === side);
    run(w, 6 * L.TICKS);
    assert.ok(!w.workers.some(x => ['porter', 'medic', 'tidier'].includes(x.role)), 'all gone');
  }
  assert.equal(sides.size, 2);
});

test('once he has begun, the cleaner gets all four digits clean', t => {
  const waits = [];
  for (const start of [10 * 3600 + 1, 12 * 3600 + 58 * 60 + 40, 20 * 3600 + 30]) {
    const w = worldWithSurprises(start);
    w.surprises.wait = w.surprises.gagWait = 1e7;
    w.masks.forEach((m, d) => { for (let k = 0; k < 7; k++) if (m >> k & 1) w.surprises.dirt[d * 7 + k] = 1; });
    w.surprises.cleanliness = 0;
    w.surprises.wanted = 'clean';
    let n = 0;
    while (n < 10 * MINUTE && (w.scene || w.surprises.wanted || w.surprises.cleaning)) { L.step(w); n++; }
    assert.equal(w.surprises.dirt.reduce((a, b) => a + b), 0, `still dirty: ${w.surprises.dirt}`);
    waits.push(Math.round(n / L.TICKS));
  }
  t.diagnostic(`seconds until all is clean: ${waits}`);
});
