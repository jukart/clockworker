// Clockworker simulation: no DOM, no drawing, no wall clock. Ports to C++ as-is.
// Coordinates are pixels on a 320x240 display; a worker's (x, y) is centre/feet.
(function (root) {
  'use strict';

  const SCREEN_W = 320, FLOOR_Y = 222, OFFSCREEN = 30;
  const DIGIT_X = [22, 86, 180, 244], DIGIT_Y = 85; // each 54x107
  const WALK = 55, CLIMB = 50, EXTEND = 170, CRANE = 40; // px/s
  const WORK_TIME = 0.8, PASS_TIME = 0.35;        // s
  const HURRY = 1.8;                              // speed-up for a crew that is behind the clock
  const DOOR = 11;                                // x of the door of the foreman's office
  const EARLY = 4, CHECK_TIME = 1.6;              // s: foreman's head start, and ticking off the job
  const CRANE_TOP = -12;                          // feet of a crane worker who is out of sight
  const TICKS = 60, DT = 1 / TICKS;               // fixed simulation rate, ticks per second
  const MINUTE = 60 * TICKS, DAY = 1440 * MINUTE;

  const SNOOZE = 5 * MINUTE, RING_MAX = 5 * MINUTE; // ticks
  const WAKE = 5 * MINUTE;                          // the gentle wake-up starts this long before the alarm
  const SLEEPERS = [                                // who shuffles in, in this order, and where they stand
    { digit: 1, x: 152 }, { digit: 2, x: 168 }, { digit: 0, x: 12 }, { digit: 3, x: 308 },
  ];
  const HOP = 32;                                   // ticks per jump while ringing

  // Alarm tune: Hz per 8-tick step, 0 = silence, WHISTLE = the foreman's whistle
  const NOTE_TICKS = 8, WHISTLE = -1;
  const TUNE = [
    523, 0, 659, 0, 784, 0, 1047, 1047, 0, 784, 0, 1047, 0, 0, 0, 0,
    587, 0, 698, 0, 880, 0, 1175, 1175, 0, -1, -1, -1, -1, 0, 0, 0,
  ];

  // bit 0..6 = segments a..g
  const DIGIT_MASK = [0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f];
  // centre relative to digit origin, orientation, and where the ladder stands
  const SEGMENTS = [
    { cx: 27, cy: 5,   vertical: false, ladder: 27 }, // a
    { cx: 49, cy: 29,  vertical: true,  ladder: 36 }, // b
    { cx: 49, cy: 77,  vertical: true,  ladder: 36 }, // c
    { cx: 27, cy: 101, vertical: false, ladder: 27 }, // d
    { cx: 5,  cy: 77,  vertical: true,  ladder: 18 }, // e
    { cx: 5,  cy: 29,  vertical: true,  ladder: 18 }, // f
    { cx: 27, cy: 53,  vertical: false, ladder: 27 }, // g
  ];

  // Who does what, in this order. The ladder crew does the middle bar first, to be out of the way
  // when the crane worker comes down.
  const CRANE_SEGS = [0, 1, 5], LADDER_SEGS = [6, 2, 3, 4];

  // Alternate removals and additions so a removed piece is reused right away.
  function planJobs(from, to, segs) {
    const removes = [], adds = [], jobs = [];
    for (const s of segs) {
      const had = from >> s & 1, wants = to >> s & 1;
      if (had && !wants) removes.push({ seg: s, add: false });
      if (!had && wants) adds.push({ seg: s, add: true });
    }
    while (removes.length || adds.length) {
      if (removes.length) jobs.push(removes.shift());
      if (adds.length) jobs.push(adds.shift());
    }
    return jobs;
  }

  function digitsOf(minutes) {
    const h = Math.floor(minutes / 60), m = minutes % 60;
    return [Math.floor(h / 10), h % 10, Math.floor(m / 10), m % 10];
  }

  function approach(value, target, step) {
    return value < target ? Math.min(target, value + step) : Math.max(target, value - step);
  }

  function makeWorker(role, side, x) {
    return { role, side, x, y: FLOOR_Y, dir: -side, phase: 'shift', timer: 0,
             moving: false, holding: false, ladder: 0, hasLadder: role === 'climber', anim: 0 };
  }

  // World at a given second of the day, with any work in progress already under way.
  function createWorld(seconds) {
    const minutes = Math.floor(seconds / 60);
    const foreman = makeWorker('foreman', -1, 160);
    foreman.target = 160;
    foreman.lookUp = false;
    foreman.hidden = false; // aboard the UFO
    foreman.dizzy = 0; // seconds left with his helmet on backwards
    foreman.inside = false; // in his office
    foreman.plan = 0; // with nothing else to do: 0 undecided, 1 on his round, 2 taking notes, 3 back to the office
    foreman.check = 0; // seconds left of ticking off a finished change
    const world = {
      tick: minutes * MINUTE,                           // time of day
      weekday: 1,                                       // 0-6 from Sunday; set it for a repeating alarm
      masks: digitsOf(minutes).map(d => DIGIT_MASK[d]), // what is physically on the wall
      crews: [null, null, null, null],
      workers: [foreman],
      alarm: null, // attach one from createAlarm()
      timer: null, // attach one from createTimer()
      weather: null,
      surprises: null, // attach some from createSurprises()
      scene: null,     // the surprise being played
      seed: 7,
    };
    const end = Math.floor(seconds * TICKS);
    while (world.tick < end) step(world);
    return world;
  }

  function random(world) { // small LCG, 0..1
    world.seed = (world.seed * 1103 + 12345) % 65536;
    return world.seed / 65536;
  }

  // Delays = ticks before the crane worker and the ladder crew set off
  function startCrew(world, digit, goal, late, craneDelay, ladderDelay) {
    const side = digit < 2 ? -1 : 1; // which edge this crew uses
    const edge = side < 0 ? -OFFSCREEN : SCREEN_W + OFFSCREEN;
    const jobs = planJobs(world.masks[digit], goal, LADDER_SEGS), craneJobs = planJobs(world.masks[digit], goal, CRANE_SEGS);
    const crew = { digit, goal, late, jobs, job: 0, side, climber: null, carriers: [], ladderDelay,
                   craneJobs, craneJob: 0, rigger: null, craneDelay };
    if (jobs.length) {
      crew.climber = makeWorker('climber', side, edge);
      world.workers.push(crew.climber);
    }
    if (craneJobs.length) {
      const r = crew.rigger = makeWorker('rigger', side, craneSpot(digit, craneJobs[0].seg).x);
      r.y = CRANE_TOP;
      r.phase = 'lower';
      r.load = 0; // pieces in his slings; he brings all those that he cannot reuse
      let have = 0;
      for (const j of craneJobs) { have += j.add ? -1 : 1; r.load = Math.max(r.load, -have); }
      world.workers.push(r);
    }

    // One carrier for every piece that cannot be reused inside this digit.
    let net = 0;
    for (const j of jobs) net += j.add ? 1 : -1;
    crew.gap = net > 0 ? 46 : 20; // room for the pieces held overhead
    for (let i = 0; i < Math.abs(net); i++) {
      const c = makeWorker('carrier', side, edge + side * crew.gap * (i + 1));
      c.holding = net > 0;
      c.phase = 'queue';
      crew.carriers.push(c);
      world.workers.push(c);
    }
    world.crews[digit] = crew;
  }

  // Where the crane worker's feet are for a piece: on the top bar, or inside the digit next to a side piece.
  function craneSpot(digit, s) {
    return { x: DIGIT_X[digit] + SEGMENTS[s].ladder, y: s === 0 ? DIGIT_Y : DIGIT_Y + SEGMENTS[s].cy + 12 };
  }

  function walkTo(w, x, dt) {
    if (w.x === x) return true;
    w.dir = x < w.x ? -1 : 1;
    w.x = approach(w.x, x, WALK * dt);
    w.moving = true;
    return w.x === x;
  }

  function passPiece(crew, dt) { // true once the piece has changed hands
    const w = crew.climber, c = crew.carriers[0];
    w.dir = crew.side;
    if (!c.ready) return false;
    w.timer += dt;
    if (w.timer < PASS_TIME) return false;
    w.timer = 0;
    w.holding = !w.holding;
    c.holding = !c.holding;
    c.phase = 'leave';
    crew.carriers.shift();
    return true;
  }

  function stepClimber(world, crew, dt) {
    const w = crew.climber, job = crew.jobs[crew.job];
    const seg = SEGMENTS[job.seg], left = DIGIT_X[crew.digit];
    const footY = DIGIT_Y + seg.cy + 12;

    switch (w.phase) {
      case 'shift':
        if (walkTo(w, left + seg.ladder, dt)) w.phase = job.add && !w.holding ? 'fetch' : 'extend';
        break;
      case 'fetch':
        if (passPiece(crew, dt)) w.phase = 'extend';
        break;
      case 'extend': {
        const full = FLOOR_Y - footY + 14;
        w.ladder = approach(w.ladder, full, EXTEND * dt);
        if (w.ladder === full) w.phase = 'up';
        break;
      }
      case 'up':
        w.moving = true;
        w.y = approach(w.y, footY, CLIMB * dt);
        if (w.y === footY) { w.phase = 'work'; w.timer = 0; }
        break;
      case 'work':
        if (seg.vertical) w.dir = seg.cx < 27 ? -1 : 1;
        w.timer += dt;
        if (w.timer < WORK_TIME) break;
        world.masks[crew.digit] ^= 1 << job.seg;
        if (job.add) raiseDust(world, crew.digit, job.seg);
        w.holding = !job.add;
        w.timer = 0;
        w.phase = 'down';
        break;
      case 'down':
        w.moving = true;
        w.y = approach(w.y, FLOOR_Y, CLIMB * dt);
        if (w.y === FLOOR_Y) w.phase = 'collapse';
        break;
      case 'collapse': {
        w.ladder = approach(w.ladder, 0, EXTEND * dt);
        if (w.ladder > 0) break;
        const next = crew.jobs[crew.job + 1];
        if (w.holding && !(next && next.add)) w.phase = 'handoff';
        else nextJob(world, crew);
        break;
      }
      case 'handoff':
        if (passPiece(crew, dt)) nextJob(world, crew);
        break;
    }
  }

  function nextJob(world, crew) {
    crew.job++;
    if (crew.job < crew.jobs.length) { crew.climber.phase = 'shift'; return; }
    crew.climber.phase = 'leave';
    crew.climber = null;
    finishCrew(world, crew);
  }

  function finishCrew(world, crew) {
    if (!crew.climber && !crew.rigger) world.crews[crew.digit] = null;
  }

  // Rides down on the crane hook, does the upper half and is pulled up again.
  function stepRigger(world, crew, dt) {
    const w = crew.rigger;
    if (crew.craneDelay > 0) { crew.craneDelay--; return; }
    const job = crew.craneJobs[crew.craneJob], spot = craneSpot(crew.digit, job.seg);
    if (w.phase === 'lower') { // down, or across to the next piece
      w.x = approach(w.x, spot.x, CRANE * dt);
      w.y = approach(w.y, spot.y, CRANE * dt);
      if (w.x !== spot.x || w.y !== spot.y) return;
      w.phase = 'work';
      w.timer = 0;
      if (SEGMENTS[job.seg].vertical) w.dir = SEGMENTS[job.seg].cx < 27 ? -1 : 1;
      if (job.add) w.load--;
      return;
    }
    w.timer += dt;
    if (w.timer < WORK_TIME) return;
    world.masks[crew.digit] ^= 1 << job.seg;
    if (job.add) raiseDust(world, crew.digit, job.seg); else w.load++;
    w.phase = 'lower';
    if (++crew.craneJob < crew.craneJobs.length) return;
    w.phase = 'hoist';
    crew.rigger = null;
    finishCrew(world, crew);
  }

  function stepCrew(world, crew) {
    const dt = crew.late ? DT * HURRY : DT;
    if (crew.rigger) stepRigger(world, crew, dt);
    if (!crew.climber) return;
    if (crew.ladderDelay > 0) { crew.ladderDelay--; return; }
    const ladderX = DIGIT_X[crew.digit] + SEGMENTS[crew.jobs[crew.job].seg].ladder;
    crew.carriers.forEach((c, i) => {
      c.ready = walkTo(c, ladderX + crew.side * (26 + crew.gap * i), dt);
      if (c.ready) c.dir = -crew.side;
    });
    stepClimber(world, crew, dt);
  }

  // Ticks from a crew's start until its last piece is on or off the wall.
  // Found by a dry run, which is exact because the simulation is deterministic.
  // Crane and ladder do not finish together, that would look rehearsed: one of them is done 1.3 to 3.7 s
  // earlier. Who and how much depends on the change, so it stays predictable.
  const leadCache = {};
  function planLead(digit, from, to) { // { ticks, craneDelay, ladderDelay }
    if (from === to) return { ticks: 0, craneDelay: 0, ladderDelay: 0 };
    const key = digit + ':' + from + ':' + to;
    if (!leadCache[key]) {
      const scratch = { masks: [0, 0, 0, 0], crews: [null, null, null, null], workers: [] };
      scratch.masks[digit] = from;
      startCrew(scratch, digit, to, false, 0, 0);
      const upper = CRANE_SEGS.reduce((mask, s) => mask | 1 << s, 0);
      let n = 0, craneDone = 0, ladderDone = 0;
      while (scratch.masks[digit] !== to) {
        stepCrew(scratch, scratch.crews[digit]);
        n++;
        const open = scratch.masks[digit] ^ to;
        if (!craneDone && !(open & upper)) craneDone = n;
        if (!ladderDone && !(open & ~upper)) ladderDone = n;
      }
      if ((from ^ to) & upper && (from ^ to) & ~upper) {
        const mix = digit * 5 + from * 3 + to, gap = 80 + mix % 5 * 35;
        if (mix % 2) craneDone += gap; else ladderDone += gap;
        n = Math.max(craneDone, ladderDone);
      }
      leadCache[key] = { ticks: n, craneDelay: n - craneDone, ladderDelay: n - ladderDone };
    }
    return leadCache[key];
  }
  const leadTicks = (digit, from, to) => planLead(digit, from, to).ticks;

  // Seconds before the end of this minute at which the first crew sets off.
  function leadSeconds(minutes) {
    const now = digitsOf(minutes), next = digitsOf((minutes + 1) % 1440);
    return Math.max(...now.map((d, i) => leadTicks(i, DIGIT_MASK[d], DIGIT_MASK[next[i]]))) / TICKS;
  }

  // --- Alarm. A one-time alarm is used up by ringing; snoozing still works. state: 'idle', 'ringing' or 'snoozed' ---
  // repeat: which days it rings on
  const ONCE = 0, DAILY = 1, WEEKDAYS = 2, WEEKEND = 3;
  function createAlarm(minute, enabled, repeat = ONCE) {
    return { minute, enabled, repeat, state: 'idle', ticks: 0, until: 0 }; // ticks = ringing for, until = snooze end
  }

  function ringsOn(alarm, weekday) { // weekday = 0-6 from Sunday
    const weekend = weekday === 0 || weekday === 6;
    return alarm.repeat === WEEKDAYS ? !weekend : alarm.repeat === WEEKEND ? weekend : true;
  }

  // True if the alarm is on and will ring within the next 24 hours.
  function ringsSoon(world) {
    const a = world.alarm, tomorrow = world.tick > a.minute * MINUTE;
    return a.enabled && ringsOn(a, (world.weekday + (tomorrow ? 1 : 0)) % 7);
  }

  const untilAlarm = world => (world.alarm.minute * MINUTE - world.tick + DAY) % DAY; // ticks

  // True during the last minutes before the alarm.
  function waking(world) {
    return !!world.alarm && world.alarm.state === 'idle' && ringsSoon(world) && untilAlarm(world) <= WAKE;
  }

  // 0..1: how far the screen has come from its night to its day brightness.
  function wakeLevel(world) {
    if (world.alarm && world.alarm.state !== 'idle') return 1;
    return waking(world) ? 1 - untilAlarm(world) / WAKE : 0;
  }

  // One sleepy worker a minute comes in with a cup of coffee.
  function stepWake(world) {
    if (!waking(world)) {
      for (const w of world.workers) if (w.role === 'sleeper') w.phase = 'leave';
      return;
    }
    SLEEPERS.forEach(({ digit, x }, i) => {
      if (untilAlarm(world) > WAKE - (i * 60 + 5) * TICKS) return;
      if (world.workers.some(w => w.role === 'sleeper' && w.digit === digit && w.phase !== 'leave')) return;
      const w = addHelper(world, 'sleeper', digit < 2 ? -1 : 1, x);
      w.digit = digit;
    });
  }

  function startRinging(world) {
    world.alarm.state = 'ringing';
    if (world.alarm.repeat === ONCE) world.alarm.enabled = false;
    world.alarm.ticks = 0;
    for (let d = 0; d < 4; d++) { // one extra worker per digit to bang on it: wide awake now, or a new one
      const side = d < 2 ? -1 : 1;
      const sleeper = world.workers.find(x => x.role === 'sleeper' && x.digit === d && x.phase !== 'leave');
      if (sleeper) { sleeper.role = 'banger'; sleeper.hop = 0; continue; }
      const w = makeWorker('banger', side, side < 0 ? -OFFSCREEN : SCREEN_W + OFFSCREEN);
      w.digit = d;
      w.hop = 0;
      world.workers.push(w);
    }
  }

  function stopRinging(world, state) {
    world.alarm.state = state;
    for (const w of world.workers) if (w.role === 'banger') { w.phase = 'leave'; w.hop = 0; }
  }

  function snoozeAlarm(world) {
    if (world.alarm.state !== 'ringing') return;
    world.alarm.until = (world.tick + SNOOZE) % DAY;
    stopRinging(world, 'snoozed');
  }

  const TOO_LATE = 30 * 60; // s
  // After a power cut or a reload: carry on with a snoozed or ringing alarm that was to ring in
  // `seconds`, less than 0 if that moment has passed. More than half an hour late it is pointless.
  function resumeAlarm(world, seconds) {
    if (world.alarm.state !== 'idle' || seconds * TICKS > SNOOZE + TICKS || seconds < -TOO_LATE) return false;
    world.alarm.until = (world.tick + Math.max(0, Math.floor(seconds * TICKS))) % DAY;
    world.alarm.state = 'snoozed'; // if it is due, it rings on the next tick
    return true;
  }
  // Rings now if the alarm came due while the clock was off. `handled` = seconds since it last rang
  // or was set, so that nothing rings twice or for a time before it was set. Needs world.weekday.
  function ringMissedAlarm(world, handled) {
    const a = world.alarm, due = a.minute * MINUTE, late = (world.tick - due + DAY) % DAY;
    const weekday = world.tick < due ? (world.weekday + 6) % 7 : world.weekday; // it may have been yesterday
    if (!a.enabled || a.state !== 'idle' || late === 0 || late > TOO_LATE * TICKS || late >= handled * TICKS || !ringsOn(a, weekday)) return false;
    return resumeAlarm(world, 0);
  }
  // The other way round: seconds until it rings (again); 0 while it rings, null if nothing is pending.
  function alarmPending(world) {
    const a = world.alarm;
    return a.state === 'idle' ? null : a.state === 'ringing' ? 0 : (a.until - world.tick + DAY) % DAY / TICKS;
  }
  function dismissAlarm(world) { stopRinging(world, 'idle'); }

  function stepAlarm(world) {
    const a = world.alarm;
    if (!a) return;
    if (a.state === 'ringing' && ++a.ticks >= RING_MAX) dismissAlarm(world);
    const due = a.enabled && world.tick === a.minute * MINUTE && ringsOn(a, world.weekday);
    const again = a.state === 'snoozed' && world.tick === a.until;
    if (a.state !== 'ringing' && (due || again)) startRinging(world);
  }

  // Frequency to play right now in Hz, 0 for silence.
  function alarmTone(world) {
    const a = world.alarm;
    if (!a || a.state !== 'ringing') return 0;
    const note = TUNE[Math.floor(a.ticks / NOTE_TICKS) % TUNE.length];
    return note === WHISTLE ? (a.ticks % 4 < 2 ? 2350 : 2100) : note;
  }

  // 0..1, swelling over the first 20 seconds.
  function alarmVolume(world) { return Math.min(1, 0.2 + world.alarm.ticks / (25 * TICKS)); }

  // --- Timer: a worker at the left edge holds up a sign with the time left. He is not part of
  // world.workers, so he disturbs neither the crews nor the surprises. ---
  const TIMER_X = 64, TIMER_RING = 3 * MINUTE; // it gives up after this long

  function createTimer(minutes = 5) {
    return { minutes, state: 'idle', left: 0, ticks: 0, man: makeWorker('timekeeper', -1, -OFFSCREEN) }; // state: idle, running, ringing
  }
  function startTimer(timer) { timer.state = 'running'; timer.left = timer.minutes * MINUTE; timer.ticks = 0; }
  function stopTimer(timer) { timer.state = 'idle'; }

  function stepTimer(world) {
    const t = world.timer;
    if (!t) return;
    if (t.state === 'running' && --t.left <= 0) { t.left = 0; t.ticks = 0; t.state = 'ringing'; }
    else if (t.state === 'ringing' && ++t.ticks >= TIMER_RING) stopTimer(t);
    const m = t.man, beat = t.ticks % 30 / 30;
    m.moving = false;
    if (walkTo(m, t.state === 'idle' ? -OFFSCREEN : TIMER_X, DT)) m.dir = 1;
    m.anim = m.moving ? m.anim + DT : 0;
    m.hop = t.state === 'ringing' ? 4 * 4 * beat * (1 - beat) : 0;
  }

  // Like alarmTone and alarmVolume: three short beeps every second.
  function timerTone(timer) {
    const t = timer.ticks % 60;
    return timer.state === 'ringing' && t < 30 && t % 10 < 5 ? 1760 : 0;
  }
  function timerVolume(timer) { return Math.min(1, 0.4 + timer.ticks / (15 * TICKS)); }

  function stepBanger(world, w, dt) {
    if (!walkTo(w, DIGIT_X[w.digit] + 27, dt * 1.6)) return;
    const p = ((world.alarm.ticks + (w.digit % 2) * HOP / 2) % HOP) / HOP;
    w.hop = 8 * 4 * p * (1 - p); // px above the floor; peaks as the hammer hits
  }

  // --- Surprises: rare scenes for the quiet part of a minute. They never touch the digits. ---
  const HOUR = 60 * MINUTE;
  const BREAK = { stand: 84, walk: 4, call: 1.2, lower: 4, eat: 12, warn: 1.6, raise: 2.4 }; // px, then s
  const BEAM_Y = 207, BEAM_TOP = -20;               // where the beam hangs, and out of sight
  const SCENES = ['break', 'cat', 'night', 'ufo'];  // in this order, over and over
  const GAGS = ['drop', 'doze', 'dance', 'rain', 'pigeon', 'fix']; // small ones, more often, also in turn
  const TREATS = ['beer', 'cake'];                  // on certain days, on the hour
  const DIRTY = [9, 6, 3, 1], MAX_DIRT = 3, WIPE_TIME = 1.1, ADMIRE = 2; // a digit gets cleaned from this on, by surprises.cleanliness; per piece; s
  const WIPES = [0, 5, 1, 6, 4, 2, 3];              // from top to bottom
  const EXTRAS = ['porter', 'medic', 'tidier', 'dancer', 'walker', 'guest']; // walk to their place and wait there
  const GAG_ROOM = { pigeon: 16, clean: 22, beer: 17, cake: 17, drop: 12, doze: 19, dance: 14, rain: 14, fix: 19 }; // s
  const FAIL = 2.5, MEND = 3.5, TEST = 1.2; // s: a piece breaks, is repaired and tried out
  const DUST_TIME = 2.6, PAWS = 1, SPLAT = 3;       // s; how dirty the cat and the pigeon leave the top of a digit
  const PIGEON = { fly: 1.8, sit: 2.4, splat: 1, shoo: 1.4, flit: 1.4, high: 50 }; // s; px
  const COLON_TOP = DIGIT_Y + SEGMENTS[2].cy - 5;   // the lower dot makes a good seat
  const SHOCK = 28; // px the foreman keeps away from somebody struck by lightning
  const OUCH = 2, BACK_OFF = 24, LOAD = 1.6, DOZE = 7, DANCE = 10, SHOWER = 9, STRIKE = 4.5, ZAP = 0.7, BRING = 3, TOAST = 4, TREAT = 8; // s
  const NIGHT = { flicker: 1.2, search: 3, kick: 3.3, relight: 2.2, room: 14 }; // s
  const UFO = { far: 24, hover: 65, hatch: 78, fall: FLOOR_Y - 40, tow: 45,     // px, px/s
                fly: 2, off: 1.6, room: 11, backRoom: 9, dizzy: 45 };           // s
  const CAT_ROOM = 14;                              // s a cat needs to get up there in peace
  const NAP_MIN = 10, NAP_MAX = 45, LURE_TIME = 3; // s

  // wanted: a scene to play next, instead of waiting. birthday, names: whoever knows the date sets them.
  // Weather on site: world.weather = { kind, temp: whole degrees Celsius, day: true or false }, or null.
  function weatherKind(code) { // from the WMO weather code
    if (code <= 1) return 'clear';
    if (code <= 3) return 'cloudy';
    if (code >= 95) return 'thunder';
    if (code === 45 || code === 48) return 'fog';
    return (code >= 71 && code <= 77) || code === 85 || code === 86 ? 'snow' : 'rain';
  }
  const isWet = world => !!world.weather && ['rain', 'snow', 'thunder'].includes(world.weather.kind);

  // Who has a birthday? list: { name, day, month: 1-12 }; date: { year, month: 0-11, day }.
  // null = nobody, '' = somebody without a name. The 29th of February moves to the 1st of March if need be.
  function birthdayNames(list, { year, month, day }) {
    const leap = year % 4 === 0 && (year % 100 !== 0 || year % 400 === 0);
    const today = list.filter(b => (b.day === day && b.month === month + 1) ||
                                   (b.day === 29 && b.month === 2 && !leap && day === 1 && month === 2));
    if (!today.length) return null;
    const names = today.map(b => b.name).filter(Boolean);
    return names.length < 2 ? names.join('') : `${names.slice(0, -1).join(', ')} UND ${names[names.length - 1]}`;
  }

  function createSurprises(seed) {
    const s = { seed: seed % 65536, wait: 0, last: '', gagWait: 0, lastGag: '', treat: '', birthday: false, names: '', wanted: '',
                cleanliness: 2, // 0 low, 1 normal, 2 high, 3 spotless: the higher, the less dirt until somebody cleans
                dirt: new Array(28).fill(0), // 0-3 for every piece, digit * 7 + segment
                marks: [0, 0, 0, 0],         // on the top of a digit: 0, PAWS or SPLAT; part of its dirt
                loose: false,                // what breaks next: false = the light of a piece, true = it comes loose
                cleaning: false,             // the cleaner has begun and not got through all digits yet
                dusty: false, dust: null };  // the next piece put on raises dust; { timer, x, y, target } while it drifts
    s.wait = pause(s);
    s.last = SCENES[Math.floor(random(s) * SCENES.length)];
    s.gagWait = gagPause(s);
    s.lastGag = GAGS[Math.floor(random(s) * GAGS.length)];
    return s;
  }

  function pause(s) { return Math.floor((1 + 2 * random(s)) * HOUR); } // one to three hours
  function gagPause(s) { return Math.floor((20 + 20 * random(s)) * MINUTE); }

  const ringing = world => !!world.alarm && world.alarm.state === 'ringing';

  // Seconds of peace a scene needs before the foreman has to be back at work.
  function sceneRoom(name) {
    return GAG_ROOM[name] ? GAG_ROOM[name] : name === 'cat' ? CAT_ROOM : name === 'night' ? NIGHT.room : name === 'ufo' ? UFO.room
      : BREAK.walk + BREAK.call + BREAK.lower + BREAK.eat + BREAK.warn + BREAK.raise;
  }

  // Digits with a top for the cat to sleep on.
  function catBeds(world) { return [0, 1, 2, 3].filter(d => world.masks[d] & 1); }

  // True if the scene can start on this tick and be over before work begins.
  function canPlay(world, name) {
    if (world.scene || ringing(world) || waking(world)) return false;
    if (world.workers.length > 1 || world.workers[0].check > 0 || world.crews.some(c => c)) return false;
    if ((name === 'cat' || name === 'pigeon') && !catBeds(world).length) return false;
    const minutes = Math.floor(world.tick / MINUTE), ticksLeft = MINUTE - world.tick % MINUTE;
    const { ticks } = biggestJob(digitsOf(minutes), digitsOf((minutes + 1) % 1440));
    return ticksLeft >= ticks + (EARLY + sceneRoom(name)) * TICKS;
  }

  function addHelper(world, role, side, target) {
    const w = makeWorker(role, side, side < 0 ? -OFFSCREEN : SCREEN_W + OFFSCREEN);
    w.target = target;
    world.workers.push(w);
    return w;
  }

  // --- Dirt: pieces that stay on the wall for long get dirty; one that is swapped is clean. ---
  function stepDirt(world, rest) {
    const s = world.surprises;
    if (s.dust && (s.dust.timer += DT) >= DUST_TIME) { soil(world, s.dust.target, 1); s.dust = null; }
    if (world.tick % TICKS) return;
    for (let i = 0; i < 28; i++) if (!(world.masks[Math.floor(i / 7)] >> i % 7 & 1)) wipe(s, i);
    if (!rest && world.tick % (2 * MINUTE) === 0) s.dusty = true;
  }
  function wipe(s, i) {
    s.dirt[i] = 0;
    if (i % 7 === 0) s.marks[i / 7] = 0;
  }
  function soil(world, i, amount) {
    const s = world.surprises;
    if (world.masks[Math.floor(i / 7)] >> i % 7 & 1) s.dirt[i] = Math.min(MAX_DIRT, s.dirt[i] + amount);
  }
  function soilTop(world, digit, mark) { // paw prints or worse
    soil(world, digit * 7, mark);
    world.surprises.marks[digit] = Math.max(world.surprises.marks[digit], mark);
  }
  function raiseDust(world, digit, seg) { // it drifts to any other place on the wall
    const s = world.surprises;
    if (!s || !s.dusty || s.dust) return;
    s.dusty = false;
    s.dust = { timer: 0, x: DIGIT_X[digit] + SEGMENTS[seg].cx, y: DIGIT_Y + SEGMENTS[seg].cy, target: Math.floor(random(s) * 28) };
  }
  function dirtiest(world) { // { digit, sum }
    const best = { digit: 1, sum: 0 };
    for (let d = 0; d < 4; d++) {
      let sum = 0;
      for (let k = 0; k < 7; k++) sum += world.surprises.dirt[d * 7 + k];
      if (sum > best.sum) { best.digit = d; best.sum = sum; }
    }
    return best;
  }
  function nextWipe(world, digit) { // segment, or -1 if all are clean
    const k = WIPES.findIndex(s => world.surprises.dirt[digit * 7 + s] && world.masks[digit] >> s & 1);
    return k < 0 ? -1 : WIPES[k];
  }
  function nextDirty(world, from, step) { // digit, or -1
    for (let d = from; d >= 0 && d < 4; d += step) if (nextWipe(world, d) >= 0) return d;
    return -1;
  }
  function cleanTime(world, digit, x) { // seconds for a digit, coming from x
    const cy = SEGMENTS[nextWipe(world, digit)].cy;
    let spots = 0;
    for (let k = 0; k < 7; k++) if (world.surprises.dirt[digit * 7 + k]) spots++;
    return Math.abs(DIGIT_X[digit] + 27 - x) / WALK + 2 * (139 - cy) / EXTEND + 2 * (125 - cy) / CLIMB + spots * WIPE_TIME + ADMIRE + 1;
  }

  function startGag(world, name) {
    const side = random(world.surprises) < 0.5 ? -1 : 1;
    const s = world.scene = { name, side, phase: '', timer: 0, helper: null, fromX: 0, fromY: 0 };
    if (name === 'pigeon') {
      const beds = catBeds(world);
      s.digit = beds[Math.floor(random(world.surprises) * beds.length)];
      s.phase = 'glide';
      s.x = side < 0 ? -OFFSCREEN : SCREEN_W + OFFSCREEN;
      s.y = PIGEON.high;
      s.dir = -side;
    } else if (name === 'clean') {
      const { digit, sum } = dirtiest(world), dirt = world.surprises.dirt;
      if (!sum) for (let i = 0; i < 28; i++) { // asked for: then there has to be something to do
        const d = Math.floor(i / 7), k = i % 7;
        if (world.masks[d] >> k & 1 && k % 2 === d % 2) dirt[i] = 1 + k % 3;
      }
      world.surprises.cleaning = true;
      s.side = digit < 2 ? -1 : 1;
      s.digit = nextDirty(world, s.side < 0 ? 0 : 3, -s.side); // from there across to the other side
      s.spot = nextWipe(world, s.digit);
      s.phase = 'come';
      s.helper = addHelper(world, 'cleaner', s.side, DIGIT_X[s.digit] + 27);
      s.helper.hasLadder = true;
    } else if (TREATS.includes(name)) {
      s.phase = 'bring';
      [142, 118, 188, 210].forEach((x, i) => { // the first one pushes the trolley
        const w = addHelper(world, 'guest', x < 160 ? -1 : 1, x);
        w.digit = i;
        w.cake = name === 'cake';
      });
    } else if (name === 'drop') {
      s.phase = 'carry';
      s.helper = addHelper(world, 'porter', side, side < 0 ? 75 : 245);
      s.helper.holding = true;
    } else if (name === 'doze') {
      s.phase = 'enter';
      s.helper = addHelper(world, 'dozer', side, 160);
      s.helper.hasLadder = true;
    } else if (name === 'fix') {
      s.phase = 'fail';
      s.digit = Math.floor(random(world.surprises) * 4);
      const lit = SEGMENTS.map((_, k) => k).filter(k => world.masks[s.digit] >> k & 1);
      s.spot = lit[Math.floor(random(world.surprises) * lit.length)];
      s.side = s.digit < 2 ? -1 : 1;
      s.loose = world.surprises.loose;
      world.surprises.loose = !s.loose;
      s.helper = addHelper(world, 'fixer', s.side, 0);
      s.helper.target = s.helper.x; // he is called once it is broken
      s.helper.hasLadder = true;
    } else if (name === 'dance') {
      s.phase = 'gather';
      [34, 80, 126, 194, 240, 286].forEach((x, i) => { addHelper(world, 'dancer', x < 160 ? -1 : 1, x).digit = i; });
    } else {
      s.phase = 'cloud';
      [60, 262, 170].forEach((x, i) => { // the last one has bad luck
        s.helper = addHelper(world, 'walker', x < 160 ? -1 : 1, x);
        s.helper.digit = i;
      });
    }
  }

  function endGag(world) {
    const s = world.scene;
    if (s.name === 'drop' && s.phase !== 'carry') // nobody leaves the piece lying around
      (world.workers.find(w => w.role === 'tidier') || s.helper).holding = true;
    for (const w of world.workers) {
      if (['porter', 'medic', 'tidier', 'dozer', 'dancer', 'walker', 'guest', 'cleaner', 'fixer'].includes(w.role)) { w.phase = 'leave'; w.ladder = 0; }
      if (w.role !== 'banger') w.hop = 0;
    }
    world.scene = null;
  }

  // A pigeon lands on a digit, leaves something behind and is chased away by the foreman.
  const pigeonStand = s => DIGIT_X[s.digit] + 27 - s.side * 24;
  function stepPigeon(world, busy, dt) {
    const s = world.scene, perch = DIGIT_Y + SEGMENTS[0].cy - 5, centre = DIGIT_X[s.digit] + 27;
    const go = phase => { s.phase = phase; s.timer = 0; };
    const flit = () => { s.fromX = s.x; s.fromY = s.y; s.dir = -s.side; go('flit'); };
    s.timer += dt;
    if (busy && s.phase !== 'flit') flit();
    switch (s.phase) {
      case 'glide': {
        const p = Math.min(1, s.timer / PIGEON.fly), from = s.side < 0 ? -OFFSCREEN : SCREEN_W + OFFSCREEN;
        s.x = from + (centre - from) * p;
        s.y = PIGEON.high + (perch - PIGEON.high) * p * p;
        if (p === 1) go('sit');
        break;
      }
      case 'sit':
        s.dir = Math.floor(s.timer / 0.8) % 2 ? s.side : -s.side;
        if (s.timer < PIGEON.sit) break;
        soilTop(world, s.digit, SPLAT);
        go('splat');
        break;
      case 'splat': if (s.timer >= PIGEON.splat) go('shoo'); break;
      case 'shoo':
        if (world.workers[0].x !== pigeonStand(s)) s.timer = 0;
        else if (s.timer >= PIGEON.shoo) flit();
        break;
      case 'flit': {
        const p = Math.min(1, s.timer / PIGEON.flit), to = s.side < 0 ? SCREEN_W + OFFSCREEN : -OFFSCREEN;
        s.x = s.fromX + (to - s.fromX) * p;
        s.y = s.fromY - 50 * p;
        if (p === 1) world.scene = null;
        break;
      }
    }
  }

  const fixStand = s => DIGIT_X[s.digit] + SEGMENTS[s.spot].ladder - s.side * 26; // across the ladder from the toolbox
  function stepGag(world, busy, spare, dt) { // spare: ticks until the foreman is needed
    const s = world.scene, w = s.helper, foreman = world.workers[0];
    const go = phase => { s.phase = phase; s.timer = 0; };
    const jumpOff = () => { w.phase = 'shift'; w.ladder = 0; s.fromX = w.x; s.fromY = w.y; go('jump'); };
    const jump = (beats, height) => { const p = beats % 1; return height * 4 * p * (1 - p); };
    s.timer += dt;
    if (busy && s.phase !== 'jump') {
      if (!['doze', 'clean', 'fix'].includes(s.name) || w.y === FLOOR_Y) { endGag(world); return; }
      jumpOff();
    }
    switch (s.phase) {
      // A worker drops the piece he carries on his foot. Two medics take him away, another one clears up.
      case 'carry': if (w.x === w.target) { w.holding = false; s.x = w.x; go('fall'); } break;
      case 'fall': if (s.timer >= 0.25) go('ouch'); break;
      case 'ouch':
        w.hop = jump(s.timer * 3, 5);
        w.x = w.target = s.x + s.side * BACK_OFF * Math.min(1, s.timer / OUCH); // on one leg, away from the piece
        if (s.timer < OUCH) break;
        w.hop = 0;
        for (const k of [0, 1]) { // the first one walks behind, and in front on the way back
          const medic = addHelper(world, 'medic', s.side, w.x + s.side * (18 - 36 * k));
          if (!k) medic.x += s.side * 36;
          medic.digit = k;
        }
        go('hurt');
        break;
      case 'hurt': { // sits on the ground until the stretcher is there
        const medic = world.workers.find(m => m.role === 'medic' && m.digit === 1);
        if (medic.x !== medic.target) break;
        medic.load = 1;
        w.hidden = true; // drawn with the stretcher from now on
        addHelper(world, 'tidier', -s.side, s.x - s.side * 18);
        go('load');
        break;
      }
      case 'load':
        if (s.timer < LOAD) break;
        for (const m of world.workers) if (m.role === 'medic' || m === w) m.phase = 'leave';
        go('pick');
        break;
      case 'pick': {
        const tidier = world.workers.find(m => m.role === 'tidier');
        if (tidier.x !== tidier.target) s.timer = 0;
        if (s.timer < 0.6) break;
        tidier.side = s.side; // after the others
        endGag(world);
        break;
      }

      // One climbs onto the colon for a nap, until the foreman finds him.
      case 'enter': if (w.x === w.target) go('ladder'); break;
      case 'ladder': {
        const full = FLOOR_Y - COLON_TOP + 14;
        w.ladder = approach(w.ladder, full, EXTEND * dt);
        if (w.ladder === full) { w.phase = 'up'; go('climb'); }
        break;
      }
      case 'climb':
        w.y = approach(w.y, COLON_TOP, CLIMB * dt);
        if (w.y === COLON_TOP) { w.phase = 'shift'; go('nap'); }
        break;
      case 'nap':
        w.ladder = approach(w.ladder, 0, EXTEND * dt);
        if (s.timer >= DOZE) go('caught');
        break;
      case 'caught':
        if (foreman.x !== 160 - s.side * 22) s.timer = 0;
        else if (s.timer >= 1.2) jumpOff();
        break;
      case 'jump': {
        const p = Math.min(1, s.timer / 0.5);
        w.x = s.fromX + s.side * 16 * p;
        w.y = s.fromY + (FLOOR_Y - s.fromY) * p - 40 * p * (1 - p);
        if (p === 1) { w.y = FLOOR_Y; endGag(world); }
        break;
      }

      // The cleaner puts up his ladder and wipes all dirty pieces of a digit, from top to bottom. Then the next digit.
      case 'come': if (w.x === w.target) go('set'); break;
      case 'set': {
        const full = FLOOR_Y - DIGIT_Y - SEGMENTS[s.spot].cy + 2;
        w.ladder = approach(w.ladder, full, EXTEND * dt);
        if (w.ladder === full) { w.phase = 'up'; go('scrub'); }
        break;
      }
      case 'scrub': {
        const y = DIGIT_Y + SEGMENTS[s.spot].cy + 12;
        if (w.y !== y) { w.y = approach(w.y, y, CLIMB * dt); w.timer = 0; break; }
        w.phase = 'work';
        w.dir = SEGMENTS[s.spot].cx < 27 ? -1 : 1;
        w.timer += dt;
        if (w.timer < WIPE_TIME) break;
        wipe(world.surprises, s.digit * 7 + s.spot);
        w.timer = 0;
        w.phase = 'down';
        s.spot = nextWipe(world, s.digit);
        if (s.spot < 0) go('pack');
        break;
      }
      case 'pack':
        w.y = approach(w.y, FLOOR_Y, CLIMB * dt);
        if (w.y !== FLOOR_Y) break;
        w.phase = 'shift';
        w.ladder = approach(w.ladder, 0, EXTEND * dt);
        if (w.ladder !== 0) break;
        {
          const next = nextDirty(world, s.digit - s.side, -s.side);
          if (next >= 0 && spare >= cleanTime(world, next, w.x) * TICKS) {
            s.digit = next;
            s.spot = nextWipe(world, next);
            w.target = DIGIT_X[next] + 27;
            go('come');
          } else if (s.timer >= ADMIRE) { // a look at the sparkling digit
            world.surprises.cleaning = next >= 0; // the rest in the next minute
            w.side = s.digit < 2 ? -1 : 1;
            endGag(world);
          }
        }
        break;

      // A piece flickers and goes dark, or comes loose. Somebody with a toolbox repairs it while the foreman watches.
      case 'fail':
        if (s.timer < FAIL) break;
        w.target = DIGIT_X[s.digit] + SEGMENTS[s.spot].ladder;
        go('hurry');
        break;
      case 'hurry': if (w.x === w.target) go('rig'); break;
      case 'rig': {
        const full = FLOOR_Y - DIGIT_Y - SEGMENTS[s.spot].cy + 2;
        w.ladder = approach(w.ladder, full, EXTEND * dt);
        if (w.ladder === full) { w.phase = 'up'; go('mount'); }
        break;
      }
      case 'mount': {
        const y = DIGIT_Y + SEGMENTS[s.spot].cy + 12;
        w.y = approach(w.y, y, CLIMB * dt);
        if (w.y !== y) break;
        w.phase = 'work';
        w.timer = 0;
        if (SEGMENTS[s.spot].vertical) w.dir = SEGMENTS[s.spot].cx < 27 ? -1 : 1;
        go('mend');
        break;
      }
      case 'mend':
        w.timer += dt;
        if (s.timer >= MEND) { w.phase = 'shift'; go('test'); }
        break;
      case 'test': if (s.timer >= TEST) { w.phase = 'down'; go('stow'); } break;
      case 'stow':
        w.y = approach(w.y, FLOOR_Y, CLIMB * dt);
        if (w.y !== FLOOR_Y) break;
        w.phase = 'shift';
        w.ladder = approach(w.ladder, 0, EXTEND * dt);
        if (w.ladder !== 0) break;
        if (foreman.x === fixStand(s)) foreman.check = CHECK_TIME; // ticks it off
        endGag(world);
        break;

      // The colon turns into a disco light.
      case 'gather': if (s.timer >= 2) go('dance'); break;
      case 'dance':
        for (const d of world.workers) {
          if (d.role !== 'dancer' && d !== foreman) continue;
          d.dir = (Math.floor(s.timer * 2) + (d.role === 'dancer' ? d.digit : 0)) % 2 ? 1 : -1;
          d.hop = jump(s.timer * 2, 4);
        }
        if (s.timer >= DANCE) endGag(world);
        break;

      // Beer for the weekend, or a birthday cake.
      case 'bring': if (s.timer >= BRING) go('toast'); break;
      case 'toast':
        if (s.name === 'cake') for (const g of world.workers) if (g.role === 'guest' || g === foreman)
          g.hop = jump(s.timer * 1.5 + (g.role === 'guest' ? g.digit * 0.25 : 0.4), 4);
        if (s.timer < TOAST) break;
        for (const g of world.workers) g.hop = 0;
        go('treat');
        break;
      case 'treat': if (s.timer >= TREAT) endGag(world); break;

      // Umbrellas up; lightning strikes one of them.
      case 'cloud': if (s.timer >= 2) go('rain'); break;
      case 'rain':
        if (s.timer >= STRIKE) { // it throws him into the air, then he sits there dazed
          const p = Math.min(1, (s.timer - STRIKE) / ZAP);
          w.sooty = true;
          w.hop = 28 * p * (1 - p);
        }
        if (s.timer >= SHOWER) go('clear');
        break;
      case 'clear': if (s.timer >= 1.5) endGag(world); break;
    }
  }

  function startScene(world, name) {
    if (name === 'break') {
      world.scene = { name, phase: 'walk', timer: 0, beam: BEAM_TOP };
      return;
    }
    if (GAG_ROOM[name]) { startGag(world, name); return; }
    if (name === 'night') {
      world.scene = { name, phase: 'flicker', timer: 0, helper: null };
      return;
    }
    if (name === 'ufo') { // comes for the foreman, while a colleague looks on
      const x = Math.max(world.workers[0].x, 48), side = x < 160 ? 1 : -1; // not in front of his office
      const helper = addHelper(world, 'witness', side, x + side * 40);
      world.scene = { name, phase: 'arrive', timer: 0, helper, minute: 0, x: 370, y: UFO.far,
                      fromX: 370, fromY: UFO.far, toX: x, toY: UFO.hover };
      return;
    }
    const beds = catBeds(world);
    // Every other time the last digit, if it has a top: the next change will chase the cat away
    const doomed = beds.includes(3) && random(world.surprises) < 0.5;
    const digit = doomed ? 3 : beds[Math.floor(random(world.surprises) * beds.length)];
    const side = digit < 2 ? -1 : 1;
    const x = side < 0 ? -OFFSCREEN : SCREEN_W + OFFSCREEN;
    const nap = doomed ? 60 : NAP_MIN + random(world.surprises) * (NAP_MAX - NAP_MIN);
    world.scene = { name, digit, side, nap, phase: 'walk', timer: 0, x, y: FLOOR_Y, dir: -side,
                    leap: 0, fromX: 0, fromY: 0, toX: 0, toY: 0, helper: null, moving: false, anim: 0 };
  }

  // Night rest: nightcaps and slippers, no big surprises, and napping is the only gag.
  const REST_FROM = 22, REST_TO = 6; // hours
  function resting(world) { return world.tick >= REST_FROM * HOUR || world.tick < REST_TO * HOUR; }

  function stepSurprises(world) {
    const s = world.surprises;
    if (!s) return;
    const rest = resting(world);
    if (s.wait > 0 && !rest) s.wait--;
    if (s.gagWait > 0) s.gagWait--;
    if (world.tick % HOUR === 0) {
      const hour = world.tick / HOUR;
      if (s.birthday && hour >= 8 && hour <= 20) s.treat = 'cake';
      else if (world.weekday === 5 && hour >= 16 && hour <= 18) s.treat = 'beer';
    }
    stepDirt(world, rest);
    const { sum } = dirtiest(world);
    if (!sum) s.cleaning = false;
    const dirty = !rest && (s.cleaning || sum >= DIRTY[s.cleanliness]);
    const due = s.wait < 0 || (s.wait === 0 && !rest); // below 0: asked for, even at night
    if (!due && s.gagWait > 0 && !s.wanted && !s.treat && !dirty) return;
    const next = (list, last) => list[(list.indexOf(last) + 1) % list.length];
    if (s.lastGag === 'dance' && isWet(world)) s.lastGag = 'rain'; // no shower gag in real rain
    // Cleaning comes last: only when nothing else is due
    const name = s.wanted || s.treat || (due ? next(SCENES, s.last) : s.gagWait > 0 ? 'clean' : rest ? 'doze' : next(GAGS, s.lastGag));
    if (!canPlay(world, name)) return;
    startScene(world, name);
    s.wanted = '';
    if (TREATS.includes(name)) s.treat = '';
    else if (GAGS.includes(name)) {
      if (!rest) s.lastGag = name;
      s.gagWait = gagPause(s);
    } else if (name !== 'clean') {
      s.last = name;
      s.wait = pause(s);
    }
  }

  // Everybody sits down on a steel beam for a snack.
  function stepBreak(world, busy, dt) {
    const s = world.scene, foreman = world.workers[0];
    const next = phase => { s.phase = phase; s.timer = 0; };
    if (busy && s.phase !== 'raise') next('raise');
    s.timer += dt;
    switch (s.phase) {
      case 'walk':
        if (foreman.x === BREAK.stand && !foreman.moving) next('call');
        break;
      case 'call': if (s.timer >= BREAK.call) next('lower'); break;
      case 'lower':
        s.beam = approach(s.beam, BEAM_Y, (BEAM_Y - BEAM_TOP) / BREAK.lower * dt);
        if (s.beam === BEAM_Y) next('eat');
        break;
      case 'eat': if (s.timer >= BREAK.eat) next('warn'); break;
      case 'warn': if (s.timer >= BREAK.warn) next('raise'); break;
      case 'raise':
        s.beam = approach(s.beam, BEAM_TOP, (BEAM_Y - BEAM_TOP) / BREAK.raise * dt);
        if (s.beam === BEAM_TOP) world.scene = null;
        break;
    }
  }

  // Height of the next lit bar above y that a cat can jump to on this digit; y itself at the top.
  function nextPerch(world, digit, y) {
    for (const seg of [3, 6, 0]) {
      const top = DIGIT_Y + SEGMENTS[seg].cy - 5;
      if (world.masks[digit] >> seg & 1 && top < y) return top;
    }
    return y;
  }

  function catLeap(s, x, y, phase) {
    s.fromX = s.x; s.fromY = s.y; s.toX = x; s.toY = y;
    s.leap = 0; s.timer = 0; s.phase = phase;
    s.dir = x < s.x ? -1 : 1;
  }

  // A cat naps on a digit until it is lured down with a fish, or until its bed is taken apart.
  function stepCat(world, dt) {
    const s = world.scene, centre = DIGIT_X[s.digit] + 27;
    const edge = s.side < 0 ? -OFFSCREEN : SCREEN_W + OFFSCREEN;
    const go = (phase) => { s.phase = phase; s.timer = 0; };
    s.moving = false;
    s.timer += dt;

    const crew = world.crews[s.digit];
    const calm = s.phase === 'walk' || s.phase === 'perch' || s.phase === 'sleep' || s.phase === 'awake';
    const noise = ringing(world) || (crew &&
      ((crew.rigger ? crew.rigger.y > CRANE_TOP : !crew.climber) || (crew.climber && (crew.job > 0 || crew.climber.phase !== 'shift'))));
    if (calm && (noise || !(world.masks[s.digit] & 1))) {
      if (s.helper) { s.helper.phase = 'leave'; s.helper = null; }
      go(s.y === FLOOR_Y ? 'run' : 'startled');
    }

    switch (s.phase) {
      case 'walk':
        if (walkTo(s, centre + s.side * 34, dt * 0.6)) catLeap(s, centre + s.side * 10, nextPerch(world, s.digit, s.y), 'up');
        break;
      case 'up': case 'down': case 'off': {
        s.leap = Math.min(1, s.leap + dt / (s.phase === 'up' ? 0.55 : 0.7));
        const p = s.leap;
        s.x = s.fromX + (s.toX - s.fromX) * p;
        s.y = s.fromY + (s.toY - s.fromY) * p - (s.phase === 'up' ? 56 : 72) * p * (1 - p);
        if (p < 1) break;
        s.x = s.toX; s.y = s.toY;
        if (s.phase === 'up' && nextPerch(world, s.digit, s.y) === s.y) soilTop(world, s.digit, PAWS); // it has been through the mud
        go(s.phase === 'up' ? 'perch' : s.phase === 'down' ? 'follow' : 'sulk');
        break;
      }
      case 'perch': {
        if (s.timer < 0.4) break;
        const up = nextPerch(world, s.digit, s.y);
        if (up < s.y) catLeap(s, s.x < centre ? centre + 10 : centre - 10, up, 'up');
        else if (s.x !== centre) walkTo(s, centre, dt * 0.4);
        else if (s.timer > 2) go('sleep');
        break;
      }
      case 'sleep':
        if (s.timer < s.nap) break;
        s.helper = addHelper(world, 'lurer', s.side, centre + s.side * 40);
        go('awake');
        break;
      case 'awake': // the fish has to be in place for a while before the cat gives in
        s.dir = s.side;
        if (s.helper.x !== s.helper.target) s.timer = 0;
        else if (s.timer >= LURE_TIME) {
          s.helper.phase = 'leave';
          s.helper = null;
          catLeap(s, centre + s.side * 24, FLOOR_Y, 'down');
        }
        break;
      case 'startled':
        if (s.timer >= 0.4) catLeap(s, centre + s.side * 46, FLOOR_Y, 'off');
        break;
      case 'sulk': // one offended look back
        s.dir = -s.side;
        if (s.timer >= 0.8) go('run');
        break;
      case 'follow': case 'run':
        if (walkTo(s, edge, s.phase === 'run' ? dt * 1.7 : dt)) { world.scene = null; return; }
        break;
    }
    s.anim = s.moving ? s.anim + dt : 0;
  }

  // Power cut: helmet lamps search the dark until somebody kicks the generator.
  function stepNight(world, busy, dt) {
    const s = world.scene;
    const go = phase => { s.phase = phase; s.timer = 0; };
    s.timer += dt;
    if (busy || (s.phase === 'relight' && s.timer >= NIGHT.relight)) { // lights on, everybody out
      for (const w of world.workers) if (w.role === 'searcher' || w.role === 'kicker') w.phase = 'leave';
      world.scene = null;
      return;
    }
    if (s.phase === 'flicker' && s.timer >= NIGHT.flicker) {
      addHelper(world, 'searcher', -1, 70);
      addHelper(world, 'searcher', 1, 240);
      go('dark');
    } else if (s.phase === 'dark') {
      if (!s.helper && s.timer >= NIGHT.search) s.helper = addHelper(world, 'kicker', -1, 138);
      else if (s.helper && s.helper.x === s.helper.target) go('kick');
    } else if (s.phase === 'kick' && s.timer >= NIGHT.kick) go('relight');
  }

  function stepSearcher(world, w, dt) { // look around, then somewhere else
    if (w.timer > 0) { w.timer -= dt; return; }
    if (!walkTo(w, w.target, dt * 0.8)) return;
    w.timer = 0.4 + random(world) * 0.6;
    w.dir = -w.dir;
    w.target = Math.round(30 + random(world) * 260);
  }

  function flyTo(s, x, y, phase) {
    s.fromX = s.x; s.fromY = s.y; s.toX = x; s.toY = y;
    s.phase = phase; s.timer = 0;
  }

  function fly(s, seconds) { // true on arrival
    const p = Math.min(1, s.timer / seconds);
    s.x = s.fromX + (s.toX - s.fromX) * p;
    s.y = s.fromY + (s.toY - s.fromY) * p;
    return p === 1;
  }

  // True while the UFO has the foreman, or he is busy staring at it.
  function heldByUfo(world, foreman) {
    const s = world.scene;
    return !!s && s.name === 'ufo' && (s.phase !== 'flee' || foreman.y < FLOOR_Y);
  }

  // A UFO takes the foreman away and brings him back in the next minute.
  function stepUfo(world, busy, job, ticksLeft, dt) {
    const s = world.scene, foreman = world.workers[0];
    const go = phase => { s.phase = phase; s.timer = 0; };
    const dismiss = () => { if (s.helper) s.helper.phase = 'leave'; s.helper = null; };
    s.timer += dt;
    if (s.phase !== 'flee' && (ringing(world) || (busy && s.phase !== 'away'))) { // needed at once
      dismiss();
      if (foreman.hidden) { // walks in from the side
        foreman.hidden = false;
        foreman.x = foreman.x < 160 ? -OFFSCREEN : SCREEN_W + OFFSCREEN;
        foreman.y = FLOOR_Y;
      }
      flyTo(s, -50, UFO.far, 'flee');
    }
    switch (s.phase) {
      case 'arrive':
        s.helper.lookUp = true;
        if (fly(s, UFO.fly)) go('lift');
        break;
      case 'lift':
        s.helper.lookUp = true;
        if (s.timer < 0.6) break;
        foreman.y = approach(foreman.y, UFO.hatch, UFO.tow * dt);
        if (foreman.y > UFO.hatch) break;
        foreman.hidden = true;
        flyTo(s, -50, UFO.far, 'gone');
        break;
      case 'gone': // the witness shrugs
        s.helper.lookUp = false;
        if (!fly(s, UFO.off)) break;
        dismiss();
        s.minute = Math.floor(world.tick / MINUTE);
        go('away');
        break;
      case 'away': // the crew manages without him
        if (Math.floor(world.tick / MINUTE) === s.minute || world.crews.some(c => c)) break;
        if (ticksLeft < job.ticks + (EARLY + UFO.backRoom) * TICKS) break;
        s.x = 370;
        flyTo(s, foreman.x, UFO.hover, 'return');
        break;
      case 'return':
        if (!fly(s, UFO.fly)) break;
        foreman.hidden = false;
        foreman.dizzy = UFO.dizzy;
        go('lower');
        break;
      case 'lower':
        foreman.y = approach(foreman.y, UFO.fall, UFO.tow * dt);
        if (foreman.y === UFO.fall) flyTo(s, -50, UFO.far, 'drop');
        break;
      case 'drop': case 'flee': {
        foreman.y = approach(foreman.y, FLOOR_Y, 220 * dt);
        if (fly(s, UFO.off) && foreman.y === FLOOR_Y) world.scene = null;
        break;
      }
    }
  }

  // The digit with the biggest upcoming change, and the ticks it takes.
  function biggestJob(now, next) {
    let digit = -1, ticks = 0;
    for (let d = 0; d < 4; d++) {
      const lead = leadTicks(d, DIGIT_MASK[now[d]], DIGIT_MASK[next[d]]);
      if (lead > ticks) { ticks = lead; digit = d; }
    }
    return { digit, ticks };
  }

  // The digit the foreman supervises: the biggest upcoming change, or a repair. -1 if none.
  function foremanSite(world, job, ticksLeft) {
    if (ticksLeft <= job.ticks + EARLY * TICKS) return job.digit;
    return world.crews.findIndex(c => c && c.late);
  }

  function stepForeman(world, w, site, next, dt) {
    const inside = w.inside, plan = w.plan;
    w.lookUp = w.inside = false; // whatever comes up, he storms out
    w.plan = 0;
    if (w.dizzy > 0) w.dizzy -= dt;
    if (heldByUfo(world, w)) {
      if (world.scene.phase === 'arrive') w.lookUp = walkTo(w, world.scene.toX, dt);
      w.timer = 1;
      w.target = w.x;
      return;
    }
    if (w.check > 0) { // ticking off the job: stand still
      w.check -= dt;
      w.timer = 1;
      return;
    }
    if (world.alarm && world.alarm.state === 'ringing') { // blow the whistle, centre stage
      if (walkTo(w, 160, dt)) w.dir = Math.floor(world.alarm.ticks / TICKS) % 2 ? 1 : -1;
      w.timer = 1;
      return;
    }
    if (site >= 0) {
      const crew = world.crews[site];
      const goal = DIGIT_MASK[next[site]];
      if (!crew && world.masks[site] === goal) return;
      const job = crew ? crew.jobs[crew.job] : planJobs(world.masks[site], goal, LADDER_SEGS)[0];
      const side = site < 2 ? -1 : 1;
      const ladderX = DIGIT_X[site] + SEGMENTS[job ? job.seg : 0].ladder;
      if (walkTo(w, ladderX - side * 26, dt)) { // across the ladder from the carriers
        w.dir = side;
        w.lookUp = !!crew && ((!!crew.climber && crew.climber.y < FLOOR_Y - 12) || (!!crew.rigger && crew.rigger.y > CRANE_TOP));
      }
      w.timer = 1;
      w.target = w.x;
      return;
    }
    const scene = world.scene;
    if (scene && scene.name === 'rain' && scene.helper.sooty) { // stops in his tracks and stares at him, not too close
      const man = scene.helper, side = w.x < man.x ? -1 : 1, p = Math.min(1, (scene.timer - STRIKE) / 0.3);
      if (Math.abs(w.x - man.x) < SHOCK) walkTo(w, man.x + side * SHOCK, dt);
      w.dir = -side;
      w.hop = scene.phase === 'rain' ? 24 * p * (1 - p) : 0;
      w.timer = 1;
      w.target = w.x;
      return;
    }
    if (scene && scene.name === 'doze' && (scene.phase === 'caught' || scene.phase === 'jump')) { // wake him up
      if (walkTo(w, 160 - scene.side * 22, dt)) { w.dir = scene.side; w.lookUp = true; }
      w.timer = 1;
      w.target = w.x;
      return;
    }
    if (scene && (scene.phase === 'splat' || scene.phase === 'shoo')) { // shoo!
      if (walkTo(w, pigeonStand(scene), dt * 1.3)) { w.dir = scene.side; w.lookUp = true; }
      w.timer = 1;
      w.target = w.x;
      return;
    }
    if (scene && scene.name === 'fix') { // what has happened here?
      if (walkTo(w, fixStand(scene), dt * 1.3)) { w.dir = scene.side; w.lookUp = true; }
      w.timer = 1;
      w.target = w.x;
      return;
    }
    if (scene && TREATS.includes(scene.name)) {
      if (walkTo(w, 94, dt * 1.6)) w.dir = 1;
      w.timer = 1;
      w.target = w.x;
      return;
    }
    if (scene && scene.name === 'dance') {
      walkTo(w, 160, dt * 1.6);
      w.timer = 1;
      w.target = w.x;
      return;
    }
    if (world.scene && world.scene.name === 'break') { // stand by the beam
      if (walkTo(w, BREAK.stand, dt)) w.dir = 1;
      w.timer = 1;
      w.target = w.x;
      return;
    }
    if (scene && scene.name === 'night') { // where has the light gone?
      w.lookUp = walkTo(w, 100, dt);
      w.timer = 1;
      return;
    }
    // Nothing to do: sometimes a round to inspect a digit, then into the office
    if (inside) { w.inside = true; return; }
    w.plan = plan;
    if (w.timer > 0) { w.timer -= dt; w.lookUp = plan === 2; return; }
    if (plan === 0 && !resting(world) && !isWet(world) && random(world) < 0.4) {
      w.plan = 1;
      w.target = DIGIT_X[Math.floor(random(world) * 4)] + 27;
    } else if (plan === 0 || plan === 2) {
      w.plan = 3;
      w.target = DOOR;
    }
    if (!walkTo(w, w.target, dt * (w.plan === 1 ? 0.6 : 0.8))) return;
    if (w.plan === 1) { w.plan = 2; w.timer = 3; return; }
    w.plan = 0;
    w.inside = true;
  }

  // Advance one tick (1/60 s).
  function step(world) {
    const dt = DT;
    const minutes = Math.floor(world.tick / MINUTE);
    const ticksLeft = MINUTE - world.tick % MINUTE;
    const now = digitsOf(minutes), next = digitsOf((minutes + 1) % 1440);
    const building = world.crews.some(c => c && !c.late); // a crew may break up as it fits the last piece
    for (const w of world.workers) w.moving = false;
    stepAlarm(world);
    stepTimer(world);
    stepWake(world);

    for (let d = 0; d < 4; d++) {
      if (!world.crews[d]) {
        const have = world.masks[d], current = DIGIT_MASK[now[d]], coming = DIGIT_MASK[next[d]];
        if (have !== current) {
          startCrew(world, d, current, true, 0, 0); // the clock was changed: repair at once
        } else if (have !== coming) {
          const lead = planLead(d, have, coming), late = ticksLeft < lead.ticks;
          if (ticksLeft <= lead.ticks) startCrew(world, d, coming, late, late ? 0 : lead.craneDelay, late ? 0 : lead.ladderDelay);
        }
      }
      if (world.crews[d]) stepCrew(world, world.crews[d]);
    }

    const job = biggestJob(now, next), site = foremanSite(world, job, ticksLeft);
    const busy = site >= 0 || ringing(world);
    stepSurprises(world);
    for (const w of world.workers) {
      if (w.phase === 'hoist') w.y = approach(w.y, CRANE_TOP, CRANE * dt);
      else if (w.phase === 'leave') walkTo(w, w.side < 0 ? -OFFSCREEN : SCREEN_W + OFFSCREEN, w.sooty ? dt * 0.5 : dt); // struck by lightning: staggers
      else if (w.role === 'banger') stepBanger(world, w, dt);
      else if (EXTRAS.includes(w.role)) {
        if (walkTo(w, w.target, w.role === 'porter' ? dt : w.role === 'medic' ? dt * 1.5 : dt * 1.6) && w.role !== 'porter') w.dir = -w.side;
      } else if (w.role === 'dozer' || w.role === 'cleaner' || w.role === 'fixer') {
        if (w.phase === 'up' || w.phase === 'down') w.moving = true;
        else if (w.y === FLOOR_Y) walkTo(w, w.target, dt);
      }
      else if (w.role === 'sleeper') { if (walkTo(w, w.target, dt * 0.5)) w.dir = w.target < 160 ? 1 : -1; }
      else if (w.role === 'searcher') stepSearcher(world, w, dt);
      else if (w.role === 'lurer' || w.role === 'kicker' || w.role === 'witness') {
        if (walkTo(w, w.target, w.role === 'witness' ? dt * 1.4 : dt)) w.dir = -w.side;
      }
      if (w.role === 'foreman') {
        stepForeman(world, w, site, next, dt);
        // The last piece has just gone on, right on time
        if (ticksLeft === 1 && !heldByUfo(world, w) && building) { w.check = CHECK_TIME; w.lookUp = true; }
      }
      w.anim = w.moving ? w.anim + dt : 0;
    }
    switch (world.scene && world.scene.name) {
      case 'break': stepBreak(world, busy, dt); break;
      case 'cat': stepCat(world, dt); break;
      case 'night': stepNight(world, busy, dt); break;
      case 'ufo': stepUfo(world, busy, job, ticksLeft, dt); break;
      case 'pigeon': stepPigeon(world, busy, dt); break;
      case 'clean': case 'beer': case 'cake': case 'drop': case 'doze': case 'dance': case 'rain': case 'fix': stepGag(world, busy, ticksLeft - job.ticks - EARLY * TICKS, dt); break;
    }
    world.workers = world.workers.filter(w =>
      !(w.phase === 'leave' && (w.x <= -OFFSCREEN || w.x >= SCREEN_W + OFFSCREEN)) &&
      !(w.phase === 'hoist' && w.y === CRANE_TOP));
    world.tick = (world.tick + 1) % DAY;
    if (world.tick === 0) world.weekday = (world.weekday + 1) % 7;
  }

  const api = { DOOR, SCREEN_W, SCREEN_H: 240, FLOOR_Y, DIGIT_X, DIGIT_Y, DIGIT_MASK, SEGMENTS,
                TICKS, digitsOf, leadSeconds, createWorld, step,
                createAlarm, ringsOn, ringsSoon, waking, wakeLevel, WAKE, snoozeAlarm, dismissAlarm, resumeAlarm, ringMissedAlarm, alarmPending, alarmTone, alarmVolume,
                createTimer, startTimer, stopTimer, timerTone, timerVolume,
                createSurprises, resting, birthdayNames, weatherKind, canPlay };
  if (typeof module !== 'undefined') module.exports = api;
  else root.Clockworker = api;
})(this);
