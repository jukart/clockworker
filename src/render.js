// Draws the world using only rect(x, y, w, h, color), i.e. fillRect on a TFT.
(function (root) {
  'use strict';
  const L = root.Clockworker;
  const C = {
    wall: '#14508f', wallLine: '#124a86', lit: '#fff1bd', shade: '#e0b954',
    small: '#d9f0e4', ladder: '#7fc4f2', floor: '#0b2f5c', check: '#7df06a', alert: '#ffc72e', stripe: '#8fc7e8',
  };
  const PAL = { Y: '#ffc72e', O: '#d98d12', S: '#f2b98a', K: '#1a1a26', V: '#f0642c',
                W: '#fff1d6', B: '#8a9bd8', N: '#4a2b1a', R: '#ffffff', G: '#c9d4de' };

  // 12px wide, facing right
  const HEAD = [
    '...YYYYY....',
    '..YYYYYYY...',
    '..OOOOOOOOO.',
    '...SSSSSS...',
    '...SSSKSS...',
    '...SSSSSS...',
  ];
  const HEAD_UP = [ // looking up at the climber
    '...YYYY.....',
    '..YYYYYSO...',
    '..YYYSSKSO..',
    '..YSSSSSS...',
    '...SSSSSS...',
    '...SSSSS....',
  ];
  const HEAD_BACK = ['...YYYYY....', '..YYYYYYY...', '.OOOOOOOO...', '...SSSSSS...', '...SSSKSS...', '...SSSSSS...'];
  const HEAD_SLEEPY = ['...YYYYY....', '..YYYYYYY...', '..OOOOOOOOO.', '...SSSSSS...', '...SSKKSS...', '...SSSSSS...'];
  const KICK = ['...BBBBB....', '...BB.BBBB..', '...BB...BBN.', '...BB.....N.', '...NN.......'];
  const TORSO_DOWN = [
    '..WVVVVVW...',
    '.WWVWWVVWW..',
    '.W.VVVVV.W..',
    '.S.VWWVV.S..',
    '...VVVVV....',
    '...KKKKK....',
  ];
  const TORSO_UP = [
    '...VVVVV....',
    '...VWWVV....',
    '...VVVVV....',
    '...VWWVV....',
    '...VVVVV....',
    '...KKKKK....',
  ];
  // Raincoat down to the knees; sitting down only the first 6 rows show. The hood hangs from under the helmet.
  const COAT_DOWN = ['..OYYYYYO...', '.YYYYOYYYY..', '.YOYYKYYOY..', '.SOYYOYYOS..', '..YYYKYYY...', '..YYYOYYY...', '.YYYYKYYYY..', '.OOOOOOOOO..'];
  const COAT_UP = ['...YYYYY....', '..YYYOYYY...', '..YYYKYYY...', '..YYYOYYY...', '..YYYKYYY...', '..YYYOYYY...', '.YYYYKYYYY..', '.OOOOOOOOO..'];
  const HOOD = ['.Y..........', '.YY.........', '.YYO........', '.YYO........', '.YYO........'];
  const STAND = ['...BBBBB....', '...BB.BB....', '...BB.BB....', '...BB.BB....', '...NN.NNN...'];
  const WALK = [
    ['...BBBBB....', '..BBB.BBB...', '..BB...BB...', '.NB.....BB..', '.N......NN..'],
    ['...BBBBB....', '....BBB.....', '....BBB.....', '...NBBB.....', '....NNN.....'],
  ];
  const CLIMB = [
    ['...BBBBB....', '...BB.BB....', '...BB.NN....', '...BB.......', '...NN.......'],
    ['...BBBBB....', '...BB.BB....', '...NN.BB....', '......BB....', '......NN....'],
  ];

  // 5x7 font, one number per row, bit 4 = leftmost pixel. Only what the date needs.
  const FONT = {
    0: [14, 17, 19, 21, 25, 17, 14], 1: [4, 12, 4, 4, 4, 4, 14], 2: [14, 17, 1, 2, 4, 8, 31],
    3: [31, 2, 4, 2, 1, 17, 14], 4: [2, 6, 10, 18, 31, 2, 2], 5: [31, 16, 30, 1, 1, 17, 14],
    6: [6, 8, 16, 30, 17, 17, 14], 7: [31, 1, 2, 4, 8, 8, 8], 8: [14, 17, 17, 14, 17, 17, 14],
    9: [14, 17, 17, 15, 1, 2, 12],
    A: [14, 17, 17, 31, 17, 17, 17], B: [30, 17, 17, 30, 17, 17, 30],
    D: [28, 18, 17, 17, 17, 18, 28], E: [31, 16, 16, 30, 16, 16, 31], F: [31, 16, 16, 30, 16, 16, 16],
    G: [14, 17, 16, 23, 17, 17, 15], I: [14, 4, 4, 4, 4, 4, 14],
    J: [7, 2, 2, 2, 2, 18, 12], L: [16, 16, 16, 16, 16, 16, 31], M: [17, 27, 21, 21, 17, 17, 17],
    N: [17, 17, 25, 21, 19, 17, 17], O: [14, 17, 17, 17, 17, 17, 14], P: [30, 17, 17, 30, 16, 16, 16],
    R: [30, 17, 17, 30, 20, 18, 17], S: [15, 16, 16, 14, 1, 1, 30], T: [31, 4, 4, 4, 4, 4, 4],
    U: [17, 17, 17, 17, 17, 17, 14], V: [17, 17, 17, 17, 17, 10, 4],
    K: [17, 18, 20, 24, 20, 18, 17], Z: [31, 1, 2, 4, 8, 16, 31], 'Ä': [10, 0, 14, 17, 31, 17, 17],
    C: [14, 17, 16, 16, 16, 17, 14], H: [17, 17, 17, 31, 17, 17, 17], W: [17, 17, 17, 21, 21, 21, 10],
    ':': [0, 12, 12, 0, 12, 12, 0], '.': [0, 0, 0, 0, 0, 12, 12], ',': [0, 0, 0, 0, 12, 4, 8],
  };
  FONT['!'] = [4, 4, 4, 4, 0, 0, 4];
  Object.assign(FONT, {
    Q: [14, 17, 17, 17, 21, 18, 13], X: [17, 17, 10, 4, 10, 17, 17], Y: [17, 17, 17, 10, 4, 4, 4],
    'Ö': [10, 0, 14, 17, 17, 17, 14], 'Ü': [10, 0, 17, 17, 17, 17, 14],
  });
  FONT['-'] = [0, 0, 0, 31, 0, 0, 0];
  FONT['°'] = [12, 18, 18, 12, 0, 0, 0];
  FONT['?'] = [14, 17, 1, 2, 4, 0, 4];
  const DAYS = ['SONNTAG', 'MONTAG', 'DIENSTAG', 'MITTWOCH', 'DONNERSTAG', 'FREITAG', 'SAMSTAG'];
  const MONTHS = ['JÄNNER', 'FEBRUAR', 'MÄRZ', 'APRIL', 'MAI', 'JUNI', 'JULI', 'AUGUST',
                  'SEPTEMBER', 'OKTOBER', 'NOVEMBER', 'DEZEMBER'];

  const BELL = ['....#....', '...###...', '..#####..', '..#####..', '..#####..', '.#######.', '#########', '....#....'];

  // Wi-Fi: each part lights up from that signal level on; x = the cross when there is no connection
  const WIFI = ['...33333...', '.33.....33.', '3...222...3', '..22...22..', '.....1.....', '....111....', '.....1.....'];
  const WIFI_OFF = ['x...x', '.x.x.', '..x..', '.x.x.', 'x...x'];

  // 16px wide, facing right; C = coat, T = stripes, W = white, K = eye
  const CAT = {
    walk: [
      ['.T..........C.C.', '.C.........CCCC.', '.C.........CKCCW', '..CTCCTCCTCCCWW.', '..CCCCCCCCCCCW..', '..CCCCCCCCCCC...', '..CC.C...C.CC...', '..C...C.C...C...'],
      ['T...........C.C.', 'C..........CCCC.', 'C..........CKCCW', '.CCTCCTCCTCCCWW.', '..CCCCCCCCCCCW..', '..CCCCCCCCCCC...', '...CC......CC...', '...CC......CC...'],
    ],
    leap: ['............C.C.', '...........CCCC.', 'T..........CKCCW', '.CCTCCTCCTCCCWW.', '..CCCCCCCCCCCW..', '.CCCCCCCCCCCCCC.', 'CC...........CCC', 'C...............'],
    sit: ['.......C.C......', '.......CCCC.....', '.......CKCCW....', '.......CCWW.....', '.....CTCCW......', '....CTCCWW......', '....CCCCCW......', 'TCCCCCCCCWW.....'],
    sleep: ['................', '................', '................', '................', '....CTCCTCC.....', '..CTCCTCCTCC.C.C', '.CCCCCCCCCCCCKKC', '.TCTCCCCCCCCCCWW'],
  };
  const COAT = { C: PAL.O, T: PAL.N, W: PAL.W, K: PAL.K };
  const CREW_SEATS = [112, 134, 186, 208]; // on the beam, either side of the cables
  const SNACKS = [ // 5px wide: sandwich, pretzel, beer, apple
    { rows: ['NNNNN', 'WVWVW', 'NNNNN'] }, { rows: ['OO.OO', 'O.O.O', '.OOO.'] },
    { rows: ['WWWW.', 'YYYYY', 'YYYYY', 'YYYY.'] }, { rows: ['..N..', '.VVV.', '.VVV.'] },
  ];
  // Power cut: what each colour looks like in the dark. The date and the small clock have their own light.
  const NIGHT = '#1a1a26', GLOOM = '#0b2f5c';
  const DARK = {};
  for (const c of [C.wall, C.wallLine, C.floor, PAL.K, PAL.N]) DARK[c] = NIGHT;
  for (const c of [C.lit, C.shade, C.ladder, C.stripe, PAL.W, PAL.B, PAL.G]) DARK[c] = GLOOM;
  for (const c of [C.check, C.alert, PAL.O, PAL.S, PAL.V]) DARK[c] = PAL.N;
  DARK[C.small] = C.small; DARK[PAL.R] = PAL.R;
  const DISCO = [C.alert, C.check, PAL.V, C.ladder, PAL.S];
  const RAYS = [[32, 0], [30, 12], [23, 23], [12, 30], [0, 32], [-12, 30], [-23, 23], [-30, 12],
                [-32, 0], [-30, -12], [-23, -23], [-12, -30], [0, -32], [12, -30], [23, -23], [30, -12]];
  const PIGEON = { // 12x8, facing right
    sit: ['.......GGG..', '.......GKGO.', '.......BGG..', '...GGGGBGG..', '.GGGBBBGGG..', 'GGGGGGGGG...', '...GGGGG....', '....O..O....'],
    fly: [
      ['...BB.......', '...GBB......', '....GGB.GGG.', 'GG..GGGGGKGO', '.GGGGGGGBGG.', '...GGGGGG...', '............', '............'],
      ['............', '............', '........GGG.', 'GG.GGGGGGKGO', '.GGGGGGGBGG.', '...GGBGGG...', '....BBG.....', '....BB......'],
    ],
  };
  const TURN = [256, 252, 241, 222, 196, 165, 128, 88, 44, 0]; // cosine of 0, 10 .. 90 degrees, times 256
  const SWING = [0, 1, 3, 5, 4, 2, 2, 3, 4, 3]; // steps of 10 degrees, every tenth of a second, after a piece has come loose
  const PAW = ['N.N.', 'NNN.', '.N..'];
  const SOOT = { ...PAL, Y: PAL.K, O: PAL.N, V: PAL.K, W: PAL.N, B: PAL.K, N: PAL.K }; // scorched helmet and clothes
  const WEATHER_ICONS = { // 9x8
    sun: [C.alert, '....#....', '.#.....#.', '...###...', '#.#####.#', '..#####..', '...###...', '.#.....#.', '....#....'],
    moon: [C.lit, '...###...', '..###....', '.###.....', '.###.....', '.###.....', '.####...#', '..######.', '...####..'],
    cloudy: [PAL.G, '.........', '...###...', '..#####..', '.#######.', '#########', '#########', '.#######.', '.........'],
    fog: [PAL.G, '.........', '#######..', '.........', '..#######', '.........', '#######..', '.........', '..#######'],
    rain: [C.ladder, '...###...', '.#######.', '#########', '.........', '.#..#..#.', '.#..#..#.', '#..#..#..', '#..#..#..'],
    snow: [C.small, '....#....', '.#..#..#.', '..#.#.#..', '...###...', '#########', '...###...', '..#.#.#..', '.#..#..#.'],
    thunder: [C.alert, '....###..', '...###...', '..###....', '.#######.', '....###..', '...##....', '..##.....', '..#......'],
  };
  const MEDIC = { ...PAL, Y: PAL.R, O: PAL.G, V: PAL.R, W: PAL.G, B: PAL.G };
  const NIGHTCAP = { ...PAL, Y: PAL.B, O: PAL.R }, SLIPPERS = { ...PAL, N: PAL.V };
  const SANTA = { ...PAL, Y: PAL.V, O: PAL.R };
  const FLICKER = '1011010010110'; // tenths of a second

  // How much light there is: 0-4 = only that many digits, 5 = all
  function lightLevel(s) {
    if (s.phase === 'flicker') return FLICKER[Math.min(12, Math.floor(s.timer * 10))] === '1' ? 5 : 0;
    if (s.phase === 'kick') return s.timer > 1.2 && s.timer < 1.4 ? 2 : 0; // the second kick nearly does it
    if (s.phase === 'relight') return Math.min(5, Math.floor(s.timer / 0.4));
    return 0;
  }

  // seconds = shown time in whole seconds since midnight
  // date = { year, month: 0-11, day, weekday: 0-6 from Sunday }
  function render(rect, world, seconds, date) {
    const level = world.scene && world.scene.name === 'night' ? lightLevel(world.scene) : 5;
    const show = rect, pixels = level < 5 ? new Array(L.SCREEN_W * L.SCREEN_H) : null;
    if (pixels) rect = (x, y, w, h, color) => { // collect the picture first, darken it at the end
      const x1 = Math.min(L.SCREEN_W, x + w), y1 = Math.min(L.SCREEN_H, y + h);
      x = Math.max(0, x);
      for (y = Math.max(0, y); y < y1; y++) if (x < x1) pixels.fill(color, y * L.SCREEN_W + x, y * L.SCREEN_W + x1);
    };

    function lampLight(px, py) { // true if a helmet lamp shines there
      if (py < L.FLOOR_Y - 50) return false; // out of reach
      return world.workers.some(w => {
        if (w.inside) return false;
        const x = Math.round(w.x), y = Math.round(w.y), dx = (px - x) * w.dir, dy = Math.abs(py - (y - 13));
        const near = (px - x) * (px - x) + (py - y + 9) * (py - y + 9) <= 130;
        return near || (dx >= 0 && dx * dx + dy * dy <= 3600 && dy * 8 <= dx * 3 + 16);
      });
    }

    function darken() {
      for (let y = 0; y < L.SCREEN_H; y++) {
        let from = 0, last = null;
        for (let x = 0; x <= L.SCREEN_W; x++) {
          let c = null;
          if (x < L.SCREEN_W) {
            c = pixels[y * L.SCREEN_W + x];
            const digit = y >= L.DIGIT_Y && y < L.DIGIT_Y + 107 && (c === C.lit || c === C.shade)
              ? L.DIGIT_X.findIndex(d => x >= d - 1 && x < d + 56) : -1;
            if (!(digit >= 0 && digit < level) && !lampLight(x, y)) c = DARK[c];
          }
          if (c === last) continue;
          if (last) show(from, y, x - from, 1, last);
          from = x; last = c;
        }
      }
    }
    function grime(cx, cy, vertical, level, seed) { // specks and smears on a piece
      for (let i = 0; i < level * 4; i++) {
        const along = (i * 17 + seed * 7) % 33 - 16, across = (i * 5 + seed * 3) % 7 - 4, long = i % 3 === 0 ? 4 : 2;
        const color = i % 4 === 1 ? PAL.O : PAL.N;
        if (vertical) rect(cx + across, cy + along, 2, long, color); else rect(cx + along, cy + across, long, 2, color);
      }
    }

    function mark(cx, cy, kind) { // on the top of a digit
      if (kind === 1) for (let i = 0; i < 4; i++) sprite(PAW, cx - 15 + i * 8, cy - 4 + i % 2 * 4, false);
      if (kind !== 3) return;
      rect(cx - 5, cy - 5, 10, 3, PAL.G); rect(cx - 3, cy - 6, 6, 1, PAL.R); rect(cx - 4, cy - 2, 2, 5, PAL.G); // with drips
      rect(cx, cy - 2, 2, 8, PAL.G); rect(cx + 3, cy - 2, 1, 3, PAL.G); rect(cx - 2, cy - 4, 3, 1, PAL.N);
    }

    function dust() { // from the new piece to where it settles
      const s = world.surprises.dust, d = Math.floor(s.target / 7), g = L.SEGMENTS[s.target % 7];
      const dx = L.DIGIT_X[d] + g.cx - s.x, dy = L.DIGIT_Y + g.cy - s.y;
      for (let i = 0; i < 24; i++) {
        const p = Math.min(1, Math.max(0, s.timer / 2 - i * 0.012)), wide = 1 + 4 * p * (1 - p);
        const x = s.x + dx * p + (i * i * 5 % 17 - 8) * wide, y = s.y + dy * p - 60 * p * (1 - p) + (i * 7 % 13 - 6) * wide;
        rect(Math.round(x), Math.round(y), 2 + i % 2, 2 + i % 2, [PAL.G, PAL.O, PAL.N][i % 3]);
      }
    }

    function pigeon() {
      const s = scene, x = Math.round(s.x), y = Math.round(s.y), flying = s.phase === 'glide' || s.phase === 'flit';
      sprite(flying ? PIGEON.fly[Math.floor(s.timer * 9) % 2] : PIGEON.sit, x - 6, y - 8, s.dir < 0);
      if (s.phase === 'sit' && s.timer > 0.5) text5x7('GURR', x - 11, y - 18, C.small);
    }

    // Bucket, sponge on a pole, foam. The sponge stands in the bucket, until he puts that down and takes the sponge up the ladder.
    function cleaning(w, x, y, top) {
      const s = scene && scene.name === 'clean' && scene.helper === w ? scene : null, t = world.tick;
      const between = (a, b, p) => a + (b - a) * p, part = v => Math.min(1, Math.max(0, v));
      const put = part(w.ladder / 18), taken = part((w.ladder - 18) / 18); // while the ladder goes up, and back as it comes down
      const bx = Math.round(between(x + (w.dir < 0 ? -12 : 5), x + 14, put)), by = Math.round(between(y - 9, L.FLOOR_Y - 8, put));
      const hx = between(bx + 4, x + w.dir * 4, taken), hy = between(by, top - 1, taken); // lower end of the pole
      let sx = between(bx + 4, x + w.dir * 9, taken), sy = between(by - 15, top - 9, taken);
      let wiping = 0;
      if (s && s.phase === 'scrub' && w.phase === 'work') {
        const g = L.SEGMENTS[s.spot], p = t % 40, sway = Math.round(p < 20 ? p * 1.6 - 16 : 48 - p * 1.6);
        wiping = part(Math.min(w.timer, 1.1 - w.timer) / 0.2); // reaches over, and back at the end
        sx = between(sx, L.DIGIT_X[s.digit] + g.cx + (g.vertical ? 0 : sway), wiping);
        sy = between(sy, L.DIGIT_Y + g.cy + (g.vertical ? sway : 0), wiping);
      }
      for (let i = 0; i <= 12; i++) rect(Math.round(hx + (sx - hx) * i / 12), Math.round(hy + (sy - hy) * i / 12), 2, 2, PAL.N);
      sx = Math.round(sx); sy = Math.round(sy);
      if (wiping === 1) for (let i = 0; i < 7; i++) rect(sx - 8 + (i * 5 + Math.floor(t / 8)) % 16, sy - 5 + (i * 7 + Math.floor(t / 5)) % 14, 2, 2, PAL.R);
      rect(sx - 4, sy - 3, 8, 6, C.alert); rect(sx - 4, sy + 2, 8, 1, PAL.O);
      rect(bx, by + 1, 8, 7, PAL.G); rect(bx, by + 3, 8, 1, PAL.B); // bucket with foam
      rect(bx + 1, by - 1, 3, 2, PAL.R); rect(bx + 4, by, 3, 1, PAL.R);
    }

    function toolbox(w, x, y, top, flip) { // in his hand, or beside the ladder; on top he hammers or screws
      const put = Math.min(1, w.ladder / 18), from = x + (flip ? -9 : 9), to = x + w.side * 18;
      const bx = Math.round(from + (to - from) * put) - 5, by = Math.round(y - 8 + (L.FLOOR_Y - y + 1) * put);
      rect(bx, by, 10, 7, PAL.V); rect(bx, by + 2, 10, 1, PAL.K); rect(bx + 3, by - 2, 4, 1, PAL.G); rect(bx + 3, by - 1, 1, 1, PAL.G); rect(bx + 6, by - 1, 1, 1, PAL.G);
      if (!scene || scene.phase !== 'mend') return;
      const hx = x + (flip ? -5 : 4), up = Math.floor(w.timer * 6) % 2 * 3;
      if (scene.loose) { rect(hx, top - 8 - up, 1, 8, PAL.N); rect(hx - 2, top - 11 - up, 5, 3, PAL.G); }
      else { rect(hx, top - 5, 2, 4, PAL.V); rect(hx, top - 9, 1, 4, PAL.G); }
    }

    function sparks(x, y) {
      for (let i = 0; i < 7; i++) {
        const p = (world.tick + i * 7) % 26;
        rect(x + Math.round((i * 5 % 11 - 5) * p / 12), y - 3 + Math.floor(p * p / 20), i % 2 + 1, i % 2 + 1, i % 3 ? C.alert : PAL.R);
      }
    }

    // The broken piece of digit d: lit, dark, or hanging down from one end
    function brokenBar(s, cx, cy, vertical) {
      const at = s.phase, t = s.timer, mending = at === 'mend';
      if (!s.loose) {
        const on = at === 'fail' ? '11011010011000100100'[Math.min(19, Math.floor(t * 8))] === '1' : at === 'test' ? '0110010111'[Math.min(9, Math.floor(t * 8))] === '1' : at === 'stow';
        bar(cx, cy, vertical, !on);
        if ((at === 'fail' && t > 0.3) || (mending && Math.floor(t * 2) % 2 === 0)) sparks(cx, cy);
        return;
      }
      const tilt = at === 'fail' ? SWING[Math.min(9, Math.floor(t * 10))] : mending ? Math.max(0, 3 - Math.floor(t / 0.3)) : at === 'test' || at === 'stow' ? 0 : 3;
      const hit = mending && !tilt ? Math.floor(t * 6) % 2 : 0;
      const k = vertical ? 9 - Math.floor((tilt * 2 + 1) / 3) : tilt, half = vertical ? 23 : 21; // the upper or the right end holds
      const px = vertical ? cx : cx + 21, py = vertical ? cy - 23 : cy;
      turningBar(px - Math.round(half * TURN[k] / 256), py + Math.round(half * TURN[9 - k] / 256) + hit, k);
    }

    function gleam() { // the clean digit sparkles
      for (let s = 0; s < 7; s++) {
        if (!(world.masks[scene.digit] >> s & 1) || (Math.floor(world.tick / 8) + s) % 3) continue;
        const x = L.DIGIT_X[scene.digit] + L.SEGMENTS[s].cx + s % 3 * 3 - 3, y = L.DIGIT_Y + L.SEGMENTS[s].cy;
        rect(x - 3, y, 7, 1, PAL.R); rect(x, y - 3, 1, 7, PAL.R); rect(x - 1, y - 1, 3, 3, PAL.R);
      }
    }

    // Horizontal and vertical bevelled bars, 11px thick, centred on cx,cy
    function bar(cx, cy, vertical, dark = false) { // dark = its light is broken
      const len = vertical ? 47 : 43;
      for (let i = 0; i < 11; i++) {
        const inset = Math.abs(i - 5), n = len - 2 * inset, color = dark ? C.floor : i > 8 ? C.shade : C.lit;
        const start = -(len >> 1) + inset;
        if (vertical) rect(cx - 5 + i, cy + start, 1, n, color);
        else rect(cx + start, cy - 5 + i, n, 1, color);
      }
    }

    // The same bar on its way from lying (k = 0) to standing (k = 9), 10 degrees per step
    function turningBar(cx, cy, k) {
      if (k === 0 || k === 9) { bar(cx, cy, k === 9); return; }
      const cos = TURN[k], sin = TURN[9 - k], half = (21 + Math.floor(k * 2 / 9)) * 256 + 128;
      for (let dy = -24; dy <= 24; dy++) {
        let from = 0, last = 0; // runs of one colour: 0 = nothing, 1 = lit, 2 = shade
        for (let dx = -24; dx <= 25; dx++) {
          const along = Math.abs(dx * cos - dy * sin), across = dx * sin + dy * cos;
          const now = dx === 25 || Math.abs(across) > 1408 || along + Math.abs(across) > half ? 0 : across >= 896 ? 2 : 1;
          if (now === last) continue;
          if (last) rect(cx + from, cy + dy, dx - from, 1, last === 2 ? C.shade : C.lit);
          from = dx; last = now;
        }
      }
    }

    // How far a piece is from the worker's hands (0) to its place on the digit (1). It is wobbled in, or loose, at the place.
    function onItsWay(timer, add) {
      const p = Math.min(1, Math.max(0, add ? timer / 0.55 : (0.8 - timer) / 0.55));
      return p * p * (3 - 2 * p);
    }

    function sprite(rows, x, y, flip, colors = PAL) {
      rows.forEach((row, j) => {
        for (let i = 0; i < row.length; i++) {
          const p = row[flip ? row.length - 1 - i : i];
          if (p !== '.') rect(x + i, y + j, 1, 1, colors[p]);
        }
      });
    }

    const weather = world.weather, sky = weather ? weather.kind : '';
    const raincoats = sky === 'rain' || sky === 'thunder';
    const rest = L.resting(world);
    const december = date.month === 11;
    const treat = world.scene && (world.scene.name === 'beer' || world.scene.name === 'cake');
    const timer = world.timer, timeUp = !!timer && timer.state === 'ringing';
    const alarm = world.alarm, ringing = !!alarm && alarm.state === 'ringing';
    const scene = world.scene;

    function text5x7(text, x0, y0, color) {
      [...text].forEach((ch, k) => (FONT[ch] || []).forEach((bits, j) => {
        for (let i = 0; i < 5; i++) if (bits >> (4 - i) & 1) rect(x0 + k * 6 + i, y0 + j, 1, 1, color);
      }));
    }

    function alarmStatus() { // bell and alarm time, right of the small clock
      if (!alarm || (!alarm.enabled && alarm.state === 'idle')) return;
      const active = alarm.state !== 'idle';
      const minutes = alarm.state === 'snoozed' ? Math.floor(alarm.until / (60 * L.TICKS)) : alarm.minute;
      const d = L.digitsOf(minutes), color = active ? C.alert : L.ringsSoon(world) ? C.small : PAL.B; // muted: not in the next 24 hours
      const swing = ringing ? Math.floor(alarm.ticks / 5) % 3 - 1 : 0;
      BELL.forEach((row, j) => [...row].forEach((p, i) => {
        if (p === '#') rect(262 + i + swing, 40 + j, 1, 1, color);
      }));
      text5x7(`${d[0]}${d[1]}:${d[2]}${d[3]}`, 275, 41, color);
    }

    function wifiStatus(level) { // between the small clock and the alarm; 0 = no connection, 1-3 = signal
      WIFI.forEach((row, j) => [...row].forEach((p, i) => { if (p !== '.') rect(232 + i, 40 + j, 1, 1, p <= level ? C.small : C.floor); }));
      if (!level) WIFI_OFF.forEach((row, j) => [...row].forEach((p, i) => { if (p === 'x') rect(239 + i, 43 + j, 1, 1, PAL.V); }));
    }

    function congratulations() {
      const names = world.surprises ? world.surprises.names : '', text = `ALLES GUTE, ${names}!`;
      return names && text.length <= 53 ? text : 'ALLES GUTE ZUM GEBURTSTAG!';
    }

    function dateLine() {
      const text = ringing ? 'TIPPEN: SCHLUMMERN  HALTEN: AUS'
        : timeUp ? 'ZEIT IST UM!  TIPPEN: AUS'
        : treat ? (scene.name === 'beer' ? (scene.phase === 'toast' ? 'PROST!' : 'FEIERABEND!') : congratulations()) : `${DAYS[date.weekday]}, ${date.day}. ${MONTHS[date.month]} ${date.year}`;
      const x0 = Math.round((L.SCREEN_W - (text.length * 6 - 1)) / 2);
      text5x7(text, x0, 18, ringing || timeUp || treat ? C.alert : C.small);
    }

    function smallTime() {
      const sec = seconds % 60;
      const show = [...L.digitsOf(Math.floor(seconds / 60)), Math.floor(sec / 10), sec % 10];
      const x0 = 120;
      [0, 12, 30, 42, 60, 72].forEach((dx, k) => {
        const m = L.DIGIT_MASK[show[k]], x = x0 + dx, y = 36;
        const parts = [[1, 0, 7, 2], [7, 1, 2, 7], [7, 8, 2, 7], [1, 14, 7, 2],
                       [0, 8, 2, 7], [0, 1, 2, 7], [1, 7, 7, 2]];
        parts.forEach((p, s) => { if (m >> s & 1) rect(x + p[0], y + p[1], p[2], p[3], C.small); });
      });
      for (const dx of [24, 54]) { rect(x0 + dx, 40, 2, 2, C.small); rect(x0 + dx, 47, 2, 2, C.small); }
    }

    function ladder(x, bottom, height) {
      const top = bottom - height;
      rect(x - 6, top, 1, height, C.ladder);
      rect(x + 5, top, 1, height, C.ladder);
      for (let y = bottom - 4; y > top; y -= 6) rect(x - 5, y, 10, 1, C.ladder);
    }

    function crane(w, x, y) { // cable, and what hangs from it: pieces or just the hook ball
      const onTop = w.phase === 'work' && y === L.DIGIT_Y, hook = y - 27; // at the top bar the slings hold it
      if (w.load || onTop) {
        rect(x, 0, 1, Math.max(0, hook), PAL.G);
        rect(x - 1, hook, 3, 3, C.alert);
        for (let i = 0; i < 25; i++) for (const s of [-1, 1]) rect(x + s * (2 + Math.floor(i * 15 / 24)), hook + 2 + i, 1, 1, PAL.G); // slings
        for (let i = 0; i < w.load; i++) bar(x, y + 5 + (i + (onTop ? 1 : 0)) * 12, false);
      } else {
        rect(x, 0, 1, Math.max(0, y), PAL.G);
        rect(x - 3, y, 7, 3, C.alert); rect(x - 2, y + 3, 5, 1, C.alert);
      }
    }

    function generator(x, y) { // on wheels, right of the man who pushes it
      const kicking = scene && scene.name === 'night' && scene.phase === 'kick';
      const running = scene && scene.name === 'night' && scene.phase === 'relight';
      const t = kicking ? scene.timer % 1.1 : 1, shake = (kicking && t < 0.3) || running ? Math.floor(world.tick / 3) % 2 : 0;
      const gx = x + 11 + shake;
      rect(gx, y - 13, 20, 9, PAL.V); rect(gx, y - 13, 20, 1, C.alert);
      rect(gx + 3, y - 10, 5, 4, PAL.K); rect(gx + 11, y - 10, 6, 1, PAL.K); rect(gx + 11, y - 8, 6, 1, PAL.K);
      rect(gx + 16, y - 17, 2, 4, PAL.G);
      rect(gx + 2, y - 4, 4, 4, PAL.K); rect(gx + 14, y - 4, 4, 4, PAL.K);
      rect(x + 5, y - 9, 6, 1, PAL.G); // handle
      if (kicking || running) for (let k = 0; k < 2; k++) { // puffs of smoke
        const p = running ? (scene.timer + k * 0.5) % 1 : t - k * 0.2;
        if (p > 0 && p < 1) rect(gx + 16 + Math.floor(p * 6), y - 20 - Math.floor(p * 14), 3, 3, PAL.G);
      }
    }

    function saucer() {
      const x = Math.round(scene.x), y = Math.round(scene.y);
      if (scene.phase === 'lift' || scene.phase === 'lower') { // tractor beam, its rings running with the load
        const run = Math.floor(world.tick / 4) % 6, shift = scene.phase === 'lift' ? 5 - run : run;
        for (let by = y + 13 + shift; by < L.FLOOR_Y; by += 6) {
          const half = 7 + Math.floor((by - y) / 14);
          rect(x - half, by, 2 * half + 1, 1, C.check);
        }
      }
      rect(x - 5, y - 11, 11, 1, C.ladder); rect(x - 7, y - 10, 15, 7, C.ladder); // dome with its pilot
      rect(x - 2, y - 9, 5, 4, C.check); rect(x - 1, y - 5, 3, 2, C.check);
      rect(x - 1, y - 8, 1, 2, PAL.K); rect(x + 1, y - 8, 1, 2, PAL.K);
      [[12, 2], [18, 2], [22, 4], [17, 2], [11, 2], [7, 2]].reduce((top, [half, h], i) => {
        rect(x - half, top, 2 * half + 1, h, i < 3 ? PAL.G : PAL.B);
        return top + h;
      }, y - 3);
      for (let i = -2; i <= 2; i++) // running lights
        rect(x + i * 8 - 1, y + 2, 3, 2, Math.floor(world.tick / 8 + i + 2) % 3 ? PAL.V : C.alert);
    }

    function stars(x, y) { // circling over a sore head
      for (let k = 0; k < 3; k++) {
        const p = (Math.floor(world.tick / 6) + k * 4) % 12, dx = p < 6 ? p * 3 - 8 : 28 - p * 3;
        rect(x + dx, y + (p < 6 ? 0 : 2), 2, 2, C.alert);
      }
    }

    function zzz(timer, x, y) { // drifting up
      for (let k = 0; k < 2; k++) {
        const p = (timer * 0.5 + k * 0.5) % 1;
        text5x7('Z', x + Math.round(p * 8), y - Math.round(p * 14), C.small);
      }
    }

    function injured(x, y, flip) { // sits on the ground, one foot in a thick bandage
      const s = flip ? -1 : 1, top = y - 12;
      sprite(raincoats ? COAT_DOWN.slice(0, 6) : TORSO_DOWN, x - 6, top + 6, flip);
      headOf(HEAD, x, top, flip);
      if (raincoats) sprite(HOOD, x - 6, top + 1, flip);
      rect(Math.min(x, x + s * 9), y - 3, 10, 3, PAL.B);
      rect(x + s * 10 - 2, y - 6, 5, 6, PAL.R); rect(x + s * 10 - 2, y - 4, 5, 1, PAL.G);
      stars(x, top - 4);
    }

    function smoke(x, top) {
      for (let k = 0; k < 3; k++) {
        const p = (world.tick + k * 20) % 60;
        rect(x - 3 + k * 2 + Math.floor(p / 20), top - 2 - Math.floor(p / 4), 2, 2, PAL.G);
      }
    }

    function dazed(x, y, flip) { // struck by lightning: sits on the ground, legs stretched out
      const s = flip ? -1 : 1, top = y - 12;
      sprite(TORSO_DOWN, x - 6, top + 6, flip, SOOT);
      headOf(HEAD_BACK, x, top + Math.floor(world.tick / 20) % 2, flip, SOOT);
      rect(Math.min(x, x + s * 9), y - 3, 10, 3, SOOT.B);
      rect(x + s * 10 - 1, y - 6, 3, 6, PAL.N);
      smoke(x, top);
      stars(x, top - 4);
    }

    function stretcher(x, y, s, loaded) { // s: side of the head
      const part = (from, to, dy, h, c) => rect(s > 0 ? x + from : x - to, y + dy, to - from + 1, h, c);
      part(-17, 17, 0, 1, PAL.N); part(-13, 13, -1, 2, PAL.R);
      if (!loaded) return;
      part(-9, -3, -4, 3, PAL.B); part(-2, 5, -5, 4, raincoats ? PAL.Y : PAL.V); part(1, 1, -5, 4, PAL.W);
      part(6, 9, -5, 4, PAL.S); part(8, 8, -5, 1, PAL.K); part(10, 12, -6, 5, PAL.Y);
      part(-13, -10, -8, 7, PAL.R); part(-13, -10, -5, 1, PAL.G); // the bandaged foot
      stars(x + s * 9, y - 12);
    }

    function medic(w, x, y, top, flip) {
      const cx = flip ? x : x - 1, arriving = scene && scene.phase === 'hurt', tick = Math.floor(world.tick / 20) % 2;
      rect(cx - 1, top + 8, 3, 1, PAL.V); rect(cx, top + 7, 1, 3, PAL.V); // red cross
      rect(x - 1, top - 2, 2, 2, Math.floor(world.tick / 8) % 2 ? C.ladder : C.floor); // blue light
      if (w.digit !== 1) return;
      const down = scene && scene.phase === 'load' && scene.timer < 0.9;
      stretcher(x + w.side * 18, down ? y - 2 : top + 11, w.side, w.load > 0);
      if (arriving) text5x7(tick ? 'TÜ' : 'TA', Math.min(306, Math.max(2, x - 6)), top - 12, C.alert);
    }

    function headOf(rows, x, top, flip, dirt = PAL) { // Santa hats in December, nightcaps at night
      const hat = dirt !== PAL ? null : rest ? NIGHTCAP : december ? SANTA : null;
      sprite(rows, x - 6, top, flip, hat || dirt);
      if (!hat) return;
      const s = flip ? 1 : -1; // the tip hangs down at the back
      rect(x + s * 4, top, 2, 2, hat.Y);
      rect(x + s * 5 - (flip ? 0 : 1), top + 2, 2, 2, PAL.R);
    }

    function office() { // the foreman's
      const man = world.workers[0], y = L.FLOOR_Y;
      const open = !man.inside && !man.hidden && man.moving && Math.abs(man.x - L.DOOR) < 9;
      rect(2, y - 24, 46, 24, PAL.G);
      for (let x = 4; x < 48; x += 4) rect(x, y - 24, 1, 24, PAL.B);
      rect(1, y - 26, 48, 2, sky === 'snow' ? PAL.R : PAL.N);
      rect(5, y - 18, 12, 18, PAL.N); rect(6, y - 17, 10, 17, open ? PAL.K : PAL.V);
      if (!open) rect(14, y - 9, 1, 2, PAL.K);
      rect(20, y - 24, 27, 9, C.floor); text5x7('BÜRO', 22, y - 23, PAL.G);
      rect(22, y - 13, 20, 11, PAL.N); rect(23, y - 12, 18, 9, !man.inside ? C.wall : rest ? C.lit : C.ladder);
      if (!man.inside) return;
      const left = Math.floor(world.tick / 300) % 2 === 1;
      headOf(rest ? HEAD_SLEEPY : HEAD, 32, y - 10 + (rest ? Math.floor(world.tick / 60) % 2 : 0), left);
      rect(27, y - 4, 10, 1, PAL.V);
      if (rest) zzz(world.tick / 60, 44, y - 15);
    }

    function tree() {
      rect(158, 217, 4, 5, PAL.N);
      for (let k = 0; k < 3; k++) for (let j = 0; j < 14; j++) { // three tiers
        const half = 2 + k * 3 + Math.floor(j * 2 / 3);
        rect(160 - half, 178 + k * 12 + j, 2 * half, 1, j > 11 ? C.shade : C.check);
      }
      rect(159, 172, 2, 7, C.alert); rect(157, 174, 6, 2, C.alert); // star
      [[156, 188], [163, 191], [152, 201], [160, 199], [167, 202], [148, 213], [156, 211], [164, 214], [171, 212]].forEach(([x, y], i) => {
        rect(x, y, 2, 2, (Math.floor(world.tick / 30) + i) % 3 ? PAL.V : PAL.R);
      });
    }

    function trolley(x, cake) { // right of the man who pushes it
      const gx = x + 11, candles = !scene || scene.phase === 'bring' || scene.phase === 'toast';
      rect(x + 5, 212, 6, 1, PAL.G);
      rect(gx, 214, 20, 1, PAL.G); rect(gx + 2, 215, 1, 4, PAL.G); rect(gx + 17, 215, 1, 4, PAL.G);
      rect(gx + 1, 219, 3, 3, PAL.K); rect(gx + 16, 219, 3, 3, PAL.K);
      if (cake) {
        rect(gx + 1, 207, 18, 7, C.lit); rect(gx + 1, 207, 18, 2, PAL.V); rect(gx + 1, 211, 18, 1, PAL.S);
        for (const dx of [4, 9, 14]) {
          rect(gx + dx, 203, 1, 4, C.ladder);
          if (candles) rect(gx + dx, 200 + Math.floor(world.tick / 8 + dx) % 2, 1, 2, C.alert);
        }
      } else {
        for (const dx of [3, 7, 11, 15]) rect(gx + dx, 204, 2, 4, PAL.N);
        rect(gx + 1, 207, 18, 7, PAL.O); rect(gx + 1, 210, 18, 1, PAL.N);
      }
    }

    function confetti() {
      for (let i = 0; i < 60; i++) rect(i * 131 % 320, (i * i * 29 + i * 61 + world.tick) % 220, 2, 2, DISCO[i % 5]);
    }

    function enjoy(w, x, top, flip) { // a bottle or a piece of cake
      const s = flip ? -1 : 1, beer = scene.name === 'beer', t = (scene.timer + (w.role === 'foreman' ? 0.4 : w.digit * 0.7)) % 2;
      if (!beer && scene.phase === 'toast') return;
      const high = scene.phase === 'toast', mouth = !high && t < 0.8;
      const hx = x + s * (mouth ? 5 : 6), hy = high ? top - 2 : mouth ? top + 5 : top + 9;
      rect(Math.min(x + s * 3, hx), hy + (high ? 2 : 0), 4, 2, PAL.W);
      rect(hx, hy, 2, 2, PAL.S);
      if (beer) { rect(hx, hy - 5, 2, 5, PAL.N); rect(hx, hy - 6, 1, 1, C.lit); }
      else { rect(hx - 1, hy - 3, 4, 3, C.lit); rect(hx - 1, hy - 3, 4, 1, PAL.V); }
    }

    function seated(x, y, flip, head, nod, swing) { // feet dangling from whatever is at height y
      const top = y - 12;
      sprite(raincoats ? COAT_UP.slice(0, 6) : TORSO_UP, x - 6, top + 6, flip);
      headOf(head, x, top + nod, flip);
      if (raincoats) sprite(HOOD, x - 6, top + nod + 1, flip);
      rect(x - 4, y - 1, 8, 2, PAL.B);
      for (const k of [0, 1]) {
        const lx = x - 4 + k * 5, fy = k === swing ? 1 : 0;
        rect(lx, y + 1, 3, 6 - fy, PAL.B); rect(lx, y + 7 - fy, 4, 2, rest ? PAL.V : PAL.N);
      }
    }

    function umbrella(x, top, color) {
      rect(x, top - 12, 1, 12, PAL.G);
      rect(x - 4, top - 17, 9, 1, color); rect(x - 7, top - 16, 15, 2, color); rect(x - 9, top - 14, 19, 2, color);
      for (const dx of [-6, 0, 6]) rect(x + dx, top - 12, 1, 1, color);
    }

    function gagClouds() {
      const p = scene.phase === 'cloud' ? Math.min(1, scene.timer / 2) : scene.phase === 'clear' ? Math.max(0, 1 - scene.timer / 1.5) : 1;
      clouds(Math.round(16 * p) - 16);
    }

    function clouds(y) {
      const drift = Math.floor(world.tick / 4) % 96;
      rect(0, y, L.SCREEN_W, 9, PAL.G);
      for (let i = -1; i < 11; i++) {
        const x = i * 96 + drift;
        mist(x + 12, y + 9, 22, 4); rect(Math.round(x / 3) + 7, y + 13, 14, 1, PAL.B);
      }
    }

    // Drifts by thirds of a pixel, or slow clouds would jerk: x is in thirds, and the ends are drawn in between
    function mist(x, y, w, h) {
      const left = Math.floor(x / 3), part = x - left * 3;
      if (!part) { rect(left, y, w, h, PAL.G); return; }
      rect(left, y, 1, h, part === 1 ? C.ladder : PAL.B);
      rect(left + 1, y, w - 1, h, PAL.G);
      rect(left + w, y, 1, h, part === 1 ? PAL.B : C.ladder);
    }

    function shower() {
      for (let i = 0; i < 90; i++) rect(i * 131 % 320, 13 + (i * i * 29 + i * 61 + world.tick * 3) % 204, 1, 5, C.ladder);
    }

    function lightning(x, bottom) {
      for (let y = 13; y < bottom; y++) { // slanted strokes, each starting back at the left
        const step = (bottom - y) % 20, dx = 6 - Math.floor(step * 2 / 3);
        rect(x + dx, y, 4, 1, C.alert); rect(x + dx + 1, y, 2, 1, C.lit);
        if (step === 0) rect(x - 6, y, 15, 2, C.alert);
      }
    }

    function weatherInSky() { // all behind the digits
      const t = world.tick;
      if (sky === 'clear' && weather.day) { // the sun looks around the corner
        for (let y = 0; y < 18; y++) rect(0, y, Math.floor(Math.sqrt(324 - y * y)), 1, C.alert);
        for (let i = 0; i < 5; i++) for (let k = 0; k < 2 + (Math.floor(t / 40) + i) % 2; k++)
          rect(Math.round(RAYS[i][0] * (22 + k * 3) / 32), Math.round(RAYS[i][1] * (22 + k * 3) / 32), 2, 2, C.shade);
      } else if (sky === 'clear') { // moon and stars
        for (let y = -10; y <= 10; y++) { const w = Math.floor(Math.sqrt(100 - y * y)); rect(16 - w, 14 + y, 2 * w + 1, 1, C.lit); }
        for (let y = -9; y <= 9; y++) { const w = Math.floor(Math.sqrt(81 - y * y)); rect(21 - w, 12 + y, 2 * w + 1, 1, C.wall); }
        for (let i = 0; i < 16; i++) if ((Math.floor(t / 50) + i * 3) % 7) rect(40 + i * 53 % 276, 3 + (i * i * 17 + 7) % 76, 1, 1, C.lit);
      } else if (sky === 'cloudy') {
        for (let i = 0; i < 4; i++) {
          const x = (i * 291 + Math.floor(t / 4)) % 1140 - 120, y = [5, 63, 33, 58][i];
          mist(x + 24, y - 3, 10, 3); mist(x + 9, y, 22, 4); mist(x, y + 4, 30, 5); rect(Math.round(x / 3) + 2, y + 9, 26, 1, PAL.B);
        }
      } else if (sky === 'fog') {
        for (let k = 0; k < 20; k++) mist((k * 291 + Math.floor(t / (2 + k % 3))) % 1380 - 420, 100 + k * 6, 140, 2);
      } else if (sky === 'snow') {
        for (let i = 0; i < 130; i++) {
          const size = i % 3 ? 1 : 2, sway = Math.floor(t / 20 + i) % 8 < 4 ? 0 : 1;
          rect(i * 131 % 320 + sway, 13 + (i * i * 29 + i * 61 + Math.floor(t / 3)) % 207, size, size, PAL.G);
        }
        clouds(0);
        rect(0, L.FLOOR_Y - 2, L.SCREEN_W, 2, PAL.G); // it stays on the ground
        for (let x = 5; x < L.SCREEN_W; x += 47) rect(x, L.FLOOR_Y - 3, 26, 1, PAL.G);
      } else if (raincoats) {
        shower();
        if (sky === 'thunder' && t % 900 < 18) lightning(20 + Math.floor(t / 900) * 97 % 280, L.FLOOR_Y);
        clouds(0);
      }
    }

    function temperature() { // left of the small clock
      const [color, ...rows] = WEATHER_ICONS[sky === 'clear' ? (weather.day ? 'sun' : 'moon') : sky];
      rows.forEach((row, j) => [...row].forEach((p, i) => { if (p === '#') rect(16 + i, 40 + j, 1, 1, color); }));
      text5x7(`${weather.temp}°C`, 29, 41, C.small);
    }

    function snowOn(cx, y, vertical) { // settled on a bar whose top edge is at y
      if (vertical) { rect(cx - 2, y - 1, 5, 2, PAL.G); return; }
      rect(cx - 17, y - 1, 35, 2, PAL.G); rect(cx - 13, y - 2, 24, 1, PAL.G);
    }

    function disco() { // spots of light wandering over the wall
      const turn = Math.floor(world.tick / 10);
      for (let i = 0; i < 16; i++) for (let r = 1; r < 6; r++) {
        const [dx, dy] = RAYS[(i + (r % 2 ? turn : 1600000 - turn)) % 16];
        if ((i + r) % 2) continue;
        rect(160 + Math.round(dx * r * 28 / 32), 138 + Math.round(dy * r * 28 / 32), 4, 4, DISCO[(i + r + Math.floor(turn / 3)) % 5]);
      }
    }

    function worker(w) {
      if (w.hidden || w.inside) return;
      const zapped = w.sooty && strike >= 0 && strike < 0.7;
      const sway = zapped ? Math.floor(world.tick / 3) % 2 : w.sooty && w.phase === 'leave' ? [0, 2, 0, -2][Math.floor(world.tick / 12) % 4] : 0;
      const x = Math.round(w.x) + sway, y = Math.round(w.y - (w.hop || 0)), flip = w.dir < 0;
      if (w.sooty && strike >= 0.7 && strike < 3.8) { dazed(x, y, flip); return; }
      const raised = w.ladder > 0;
      if (w.role === 'rigger') crane(w, x, y);
      if (raised) ladder(x, L.FLOOR_Y, Math.round(w.ladder));

      if (w.role === 'dozer' && scene && (scene.phase === 'nap' || scene.phase === 'caught')) {
        const caught = scene.phase === 'caught' && scene.timer > 0.6;
        seated(x, y, flip, caught ? HEAD : HEAD_SLEEPY, !caught && scene.timer % 2 > 1.6 ? 1 : 0, -1);
        if (caught) text5x7('!', x - 2, y - 22, C.alert); else zzz(scene.timer, x + 8, y - 18);
        return;
      }
      if (w.role === 'porter' && scene && scene.phase === 'hurt') { injured(x, y, flip); return; }
      const ouch = w.role === 'porter' && scene && scene.phase === 'ouch';
      const dancing = scene && scene.phase === 'dance' && (w.role === 'dancer' || w.role === 'foreman');
      const wet = scene && scene.phase === 'rain' && !w.sooty && (w.role === 'walker' || w.role === 'foreman');
      const climbing = w.phase === 'up' || w.phase === 'down';
      const working = w.phase === 'work';
      const frame = Math.floor(w.anim * 7) % 2;
      const kick = w.role === 'kicker' && scene && scene.phase === 'kick' && scene.timer % 1.1 < 0.3;
      const floating = w.role === 'foreman' && w.y < L.FLOOR_Y;
      const legs = kick ? KICK : ouch ? CLIMB[0] : floating ? WALK[Math.floor(world.tick / 6) % 2] : climbing ? CLIMB[frame] : w.moving ? WALK[frame] : STAND;
      // Handing a piece over: both have their hands on it while it slides across
      const pass = world.crews.find(c => c && c.climber && (c.climber.phase === 'fetch' || c.climber.phase === 'handoff') &&
        c.climber.timer > 0 && c.carriers.length && (c.climber === w || c.carriers[0] === w));
      const armsUp = w.holding || pass || climbing || working || w.role === 'banger' || w.role === 'lurer' || w.role === 'rigger' || w.role === 'timekeeper' || ouch || wet || zapped ||
        (dancing && Math.floor(scene.timer * 2) % 2 === 1) || (w.role === 'dozer' && w.y < L.FLOOR_Y) ||
        (treat && scene.name === 'cake' && scene.phase === 'toast');
      const bob = w.moving && !climbing ? frame : 0;
      const top = y - 17 + bob;

      const dirt = zapped && Math.floor(world.tick / 4) % 2 ? MEDIC : w.sooty ? SOOT : w.role === 'medic' ? MEDIC : PAL;
      sprite(legs, x - 6, y - 5, flip, rest && !w.sooty ? SLIPPERS : dirt);
      const coat = raincoats && dirt === PAL;
      sprite(coat ? (armsUp ? COAT_UP : COAT_DOWN) : armsUp ? TORSO_UP : TORSO_DOWN, x - 6, top + 6, flip, dirt);
      headOf(w.dizzy > 0 ? HEAD_BACK : w.role === 'sleeper' ? HEAD_SLEEPY : w.lookUp ? HEAD_UP : HEAD, x, top, flip, dirt);
      if (coat) sprite(HOOD, x - 6, top + 1, flip);
      if (armsUp) {
        const turning = working && world.crews.some(c => c && ((c.climber === w && onItsWay(w.timer, c.jobs[c.job].add) < 1) ||
          (c.rigger === w && onItsWay(w.timer, c.craneJobs[c.craneJob].add) < 1)));
        const reach = turning ? 0 : working ? Math.floor(w.timer * 10) % 2 * 2 : climbing && !w.holding ? frame * 3 : 0;
        const l = 9 - reach, r = 7 + reach;
        const sleeve = dirt !== PAL ? dirt.W : raincoats ? PAL.Y : PAL.W;
        rect(x - 5, top - 1 + (9 - l), 2, l, sleeve); rect(x - 5, top - 2 + (9 - l), 2, 2, PAL.S);
        rect(x + 3, top - 1 + (9 - r), 2, r, sleeve); rect(x + 3, top - 2 + (9 - r), 2, 2, PAL.S);
      }
      if (w.holding && !working && w.role !== 'rigger') {
        const p = pass ? Math.min(1, pass.climber.timer / 0.35) : 0, other = !pass ? w : pass.climber === w ? pass.carriers[0] : pass.climber;
        bar(x + Math.round((other.x - w.x) * p * p * (3 - 2 * p)), top - 7, false);
      }
      if (w.role === 'banger') { // hammer
        rect(x + (flip ? -5 : 4), top - 10, 1, 9, PAL.N);
        rect(x + (flip ? -7 : 2), top - 13, 5, 4, PAL.G);
      }
      if (w.role === 'kicker') generator(x, y);
      if (w.role === 'cleaner') cleaning(w, x, y, top);
      if (w.role === 'fixer') toolbox(w, x, y, top, flip);
      if (w.role === 'foreman' && scene && scene.phase === 'fail' && scene.timer > 0.4) text5x7('!', x - 2, top - 10, C.alert);
      if (w.role === 'medic') medic(w, x, y, top, flip);
      if (w.role === 'guest' && w.digit === 0) trolley(x, w.cake);
      if (treat && scene.phase !== 'bring' && (w.role === 'guest' || w.role === 'foreman')) enjoy(w, x, top, flip);
      if (ouch) { if (scene.timer < 0.7) text5x7('!', x - 2, top - 18, C.alert); else stars(x, top - 12); }
      if (wet) umbrella(x, top, w.role === 'foreman' ? C.ladder : DISCO[w.digit]);
      if (w.role === 'foreman' && strike >= 0 && strike < 1.5) text5x7('!', x - 2, top - 26, C.alert); // what a shock
      if (w.sooty && !zapped) { smoke(x, top); stars(x, top - 4); } // still smoking and dizzy
      if (w.role === 'sleeper') { // a coffee, now and then a sip or a big yawn
        const s = flip ? -1 : 1, t = (world.tick + w.digit * 131) % 480;
        const sip = !w.moving && t < 80, yawn = !w.moving && t >= 240 && t < 330;
        const cx = x + s * (sip ? 5 : 6), cy = sip ? top + 3 : top + 8;
        rect(Math.min(x + s * 3, cx), cy + 2, 4, 2, PAL.W);
        rect(cx - 1, cy, 4, 4, PAL.R); rect(cx - 1, cy, 4, 1, PAL.N);
        rect(cx + Math.floor(world.tick / 20) % 2, cy - 3 - Math.floor(world.tick / 10) % 3, 1, 2, PAL.G); // steam
        if (yawn) {
          rect(x + (flip ? -2 : 1), top + 4, 2, 2, PAL.K);
          rect(x - s * 5, top - 4, 2, 11, PAL.W); rect(x - s * 5, top - 6, 2, 2, PAL.S);
        }
      }
      if (w.role === 'witness' && scene && scene.phase === 'gone') { // shrug
        rect(x - 8, top + 7, 3, 2, PAL.W); rect(x - 9, top + 5, 2, 2, PAL.S);
        rect(x + 6, top + 7, 3, 2, PAL.W); rect(x + 8, top + 5, 2, 2, PAL.S);
        text5x7('?', x - 2, top - 10, C.alert);
      }
      if (w.role === 'foreman' && scene && scene.phase === 'drop' && !floating) // seeing stars
        stars(x, top - 4);
      if (w.role === 'lurer') { // a fish on a rod, dangled in front of the cat
        const s = flip ? -1 : 1, sway = Math.floor(world.tick / 20) % 2;
        for (let i = 0; i < 12; i++) rect(x + s * (4 + i), top - 4 - i, 1, 2, PAL.N);
        rect(x + s * 16, top - 15, 1, 7, PAL.G);
        const fx = x + s * 16 - 3 + sway;
        rect(fx, top - 8, 5, 3, PAL.R); rect(fx + 5, top - 9, 2, 1, PAL.R);
        rect(fx + 5, top - 5, 2, 1, PAL.R); rect(fx + 1, top - 7, 1, 1, PAL.K);
      }
      if (w.hasLadder && !raised) { // folded, carried at the hip
        rect(x - 15, y - 9, 30, 1, C.ladder); rect(x - 15, y - 5, 30, 1, C.ladder);
        for (let i = -13; i < 15; i += 5) rect(x + i, y - 8, 1, 3, C.ladder);
      }
      if (w.role === 'foreman') {
        const checking = w.check > 0, noting = w.plan === 2 && w.timer > 0;
        const cx = flip ? x - 8 : x + 4, cy = checking || noting ? top + 4 : top + 7; // clipboard
        rect(cx, cy, 5, 6, PAL.N); rect(cx + 1, cy + 1, 3, 4, PAL.R);
        if (noting) rect(cx + 1 + Math.floor(world.tick / 8) % 3, cy + 2, 1, 2, PAL.K); // pen
        const whistling = ringing || (onBreak && (scene.phase === 'call' || scene.phase === 'warn')) ||
          (scene && scene.phase === 'caught' && scene.timer > 0);
        if (whistling && !checking && !w.moving) { // whistle, with sound lines on the beat
          const at = (dx, dy, n) => rect(flip ? x - dx - n + 1 : x + dx, top + dy, n, 1, C.alert);
          rect(flip ? x - 6 : x + 3, top + 4, 3, 2, PAL.G);
          if (Math.floor((ringing ? alarm.ticks : world.tick) / 8) % 2) { at(8, 1, 3); at(9, 4, 4); at(8, 7, 3); }
        }
        if (onBreak && scene.phase === 'eat' && scene.timer > 9) { // time to get going: a clock over his head
          const cy2 = top - 15, hand = Math.floor(scene.timer * 4) % 4;
          rect(x - 4, cy2, 9, 11, PAL.R); rect(x - 5, cy2 + 1, 11, 9, PAL.R);
          rect(x, cy2 + 2, 1, 4, PAL.K);
          rect(x + [0, 1, 0, -3][hand], cy2 + [2, 5, 6, 5][hand], hand % 2 ? 3 : 1, hand % 2 ? 1 : 3, PAL.K);
        }
        if (rest && !ringing && !checking && !w.moving && world.crews.some(c => c) && world.tick % 240 < 90)
          text5x7('PST!', flip ? x - 2 : x - 20, top - 11, C.small);
        if (scene && scene.phase === 'shoo' && scene.timer > 0) { // shakes his fist
          const fist = Math.floor(scene.timer * 8) % 2 * 3, at = flip ? x - 8 : x + 6;
          rect(at, top - 1 + fist, 2, 8 - fist, PAL.V); rect(at - 1, top - 4 + fist, 4, 3, PAL.S);
          text5x7('HE!', x - 8, top - 14, C.alert);
        }
        if (checking) { // tick mark over his head
          rect(cx + 1 + Math.floor(w.check * 8) % 3, cy + 2, 1, 2, PAL.K); // pen
          [4, 5, 6, 5, 4, 3, 2, 1, 0].forEach((dy, i) => rect(x - 4 + i, top - 11 + dy, 1, 3, C.check));
        }
      }
    }

    function sign() { // time left on the timer, held up by its worker
      const m = timer.man, x = Math.round(m.x), y = Math.round(m.y - m.hop) - 31;
      const sec = Math.ceil(timer.left / L.TICKS), text = `${Math.floor(sec / 60)}:${String(sec % 60).padStart(2, '0')}`;
      const w = text.length * 6 + 5, x0 = x - (w >> 1);
      rect(x0, y, w, 13, PAL.K);
      rect(x0 + 1, y + 1, w - 2, 11, timeUp && timer.ticks % 30 < 15 ? PAL.R : C.alert);
      text5x7(text, x0 + 3, y + 3, PAL.K);
    }

    function cables() {
      for (const x of [148, 172]) rect(x, 0, 1, Math.max(0, Math.round(scene.beam)), PAL.G);
    }

    function lunch() { // the beam and everybody on it
      const y = Math.round(scene.beam), eating = scene.phase === 'eat', t = scene.timer;
      rect(96, y, 128, 6, PAL.G); // steel girder
      rect(96, y + 2, 128, 2, PAL.B);
      for (let x = 100; x < 222; x += 12) rect(x, y + 2, 1, 2, PAL.G);
      rect(146, y - 3, 5, 3, C.alert); rect(170, y - 3, 5, 3, C.alert); // shackles

      CREW_SEATS.forEach((x, i) => {
        const flip = i % 2 === 1, s = flip ? -1 : 1; // sit in pairs, chatting
        const beat = t + i * 0.7;
        const bite = eating && beat % 2.4 < 0.8; // hand at the mouth
        const chew = eating && !bite && Math.floor(beat * 5) % 2;
        const top = y - 12;
        seated(x, y, flip, HEAD, chew ? 1 : 0, Math.floor(world.tick / 24 + i) % 2);
        const hy = bite ? top + 4 : top + 9, hx = x + s * (bite ? 5 : 6);
        rect(Math.min(x + s * 3, hx), hy + 2, Math.abs(hx - x - s * 3) + 1, 2, PAL.W);
        rect(hx, hy + 2, 2, 2, PAL.S);
        sprite(SNACKS[i].rows, hx - 2 + s * 2, hy - 1, flip);
      });
      if (scene.phase === 'eat' || scene.phase === 'warn') bird(y);
    }

    function bird(y) { // flies in for the crumbs, and off at the whistle
      const t = scene.phase === 'eat' ? scene.timer - 2 : 0;
      const away = scene.phase === 'warn';
      if (t < 0) return;
      const d = away ? scene.timer * 90 : Math.max(0, 1.6 - t) * 70; // distance from its place
      const x = Math.round(219 + d), by = Math.round(y - d * 0.7);
      const flying = d > 0, s = away ? 1 : -1, peck = !flying && Math.floor(t * 3) % 3 === 0 ? 2 : 0;
      rect(x - 2, by - 4, 5, 3, PAL.R); rect(x - s * 3, by - 4, 1, 1, PAL.R);
      rect(x + s * 2 - 1, by - 6 + peck, 3, 3, PAL.R);
      rect(x + s * 2, by - 5 + peck, 1, 1, PAL.K); rect(x + s * 4, by - 4 + peck, 1, 1, PAL.V);
      if (flying) rect(x - 1, by - (Math.floor(world.tick / 5) % 2 ? 7 : 3), 3, 3, PAL.G);
      else { rect(x - 1, by - 1, 1, 1, PAL.V); rect(x + 1, by - 1, 1, 1, PAL.V); }
    }

    function cat() {
      const s = scene, x = Math.round(s.x), y = Math.round(s.y);
      const leaping = s.phase === 'up' || s.phase === 'down' || s.phase === 'off';
      const pose = leaping ? CAT.leap : s.moving ? CAT.walk[Math.floor(s.anim * 7) % 2]
        : s.phase === 'sleep' ? CAT.sleep : CAT.sit;
      sprite(pose, x - 8, y - 8, s.dir < 0, COAT);
      if (s.phase === 'sleep') zzz(s.timer, x + 8, y - 14);
      if (s.phase === 'startled' || s.phase === 'sulk') text5x7('!', x - 2, y - 18, C.alert);
    }

    const onBreak = !!scene && scene.name === 'break';

    // wall and floor
    const raining = scene && scene.name === 'rain', strike = raining && scene.phase === 'rain' ? scene.timer - 4.5 : -1;
    rect(0, 0, L.SCREEN_W, L.SCREEN_H, strike >= 0 && strike < 0.08 ? C.ladder : C.wall);
    for (let y = 0; y < L.FLOOR_Y; y += 4) rect(0, y, L.SCREEN_W, 1, C.wallLine);
    rect(0, L.FLOOR_Y, L.SCREEN_W, L.SCREEN_H - L.FLOOR_Y, C.floor);
    rect(0, L.FLOOR_Y, L.SCREEN_W, 1, C.stripe);
    for (let j = 0; j < 5; j++)
      for (let x = -8; x < L.SCREEN_W; x += 16) rect(x + 5 - j, L.FLOOR_Y + 2 + j, 8, 1, C.stripe);
    rect(0, L.FLOOR_Y + 8, L.SCREEN_W, 1, C.stripe);

    if (onBreak) cables();
    if (weather) weatherInSky();
    if (raining && scene.phase === 'rain' && !raincoats) shower();
    if (raining && !raincoats && sky !== 'snow') gagClouds();
    const discoOn = scene && scene.phase === 'dance';
    if (discoOn) disco();
    if (treat && scene.name === 'cake' && scene.phase !== 'bring') confetti();
    dateLine();
    smallTime();
    alarmStatus();
    if (world.wifi >= 0) wifiStatus(world.wifi);
    if (weather) temperature();

    office();

    // colon: two 11px bevelled dots, level with the middle of the upper and lower segments
    for (const seg of [1, 2]) {
      const y = L.DIGIT_Y + L.SEGMENTS[seg].cy - 5;
      for (let i = 0; i < 11; i++) {
        const inset = Math.max(0, 2 - i, i - 8);
        rect(155 + inset, y + i, 11 - 2 * inset, 1, discoOn ? DISCO[(Math.floor(scene.timer * 4) + seg) % 5] : i > 8 ? C.shade : C.lit);
      }
      if (sky === 'snow') rect(156, y - 1, 9, 2, PAL.G);
    }

    // big digits; the piece being worked on is turned into place and wobbles
    const moving = [], broken = scene && scene.name === 'fix' && scene.phase !== 'jump' ? scene : null;
    for (let d = 0; d < 4; d++) {
      const crew = world.crews[d], climber = crew && crew.climber, rigger = crew && crew.rigger;
      for (let s = 0; s < 7; s++) {
        const by = rigger && crew.craneJobs[crew.craneJob].seg === s ? rigger : climber && crew.jobs[crew.job].seg === s ? climber : null; // who is working on it
        const busy = !!by && by.phase === 'work';
        if (!(world.masks[d] >> s & 1) && !busy) continue;
        const g = L.SEGMENTS[s];
        if (broken && broken.digit === d && broken.spot === s) continue; // drawn in front of the others
        if (busy) {
          const way = onItsWay(by.timer, (by === rigger ? crew.craneJobs[crew.craneJob] : crew.jobs[crew.job]).add);
          if (way < 1) { // drawn in front of all digits
            const x = by.x, y = by === rigger ? by.y + 5 + by.load * 12 : by.y - 24;
            moving.push([Math.round(x + (L.DIGIT_X[d] + g.cx - x) * way), Math.round(y + (L.DIGIT_Y + g.cy - y) * way), g.vertical ? Math.round(9 * way) : 0]);
            continue;
          }
        }
        const hit = world.workers.some(w => w.role === 'banger' && w.digit === d && w.hop > 7) ? -1 : 0;
        const shake = busy ? Math.floor(by.timer * 14) % 2 : 0;
        bar(L.DIGIT_X[d] + g.cx + shake, L.DIGIT_Y + g.cy + hit, g.vertical);
        if (world.surprises) {
          const kind = s ? 0 : world.surprises.marks[d];
          grime(L.DIGIT_X[d] + g.cx + shake, L.DIGIT_Y + g.cy + hit, g.vertical, Math.max(0, world.surprises.dirt[d * 7 + s] - kind), d * 7 + s);
          mark(L.DIGIT_X[d] + g.cx + shake, L.DIGIT_Y + g.cy + hit, kind);
        }
        const open = !g.vertical || ((s === 1 || s === 5) && !(world.masks[d] & 1)); // nothing above it
        if (sky === 'snow' && !busy && open) snowOn(L.DIGIT_X[d] + g.cx, L.DIGIT_Y + g.cy + hit - (g.vertical ? 23 : 5), g.vertical);
      }
    }
    for (const [x, y, k] of moving) turningBar(x, y, k);
    if (broken) brokenBar(broken, L.DIGIT_X[broken.digit] + L.SEGMENTS[broken.spot].cx, L.DIGIT_Y + L.SEGMENTS[broken.spot].cy, L.SEGMENTS[broken.spot].vertical);
    if (december && date.day >= 17 && date.day <= 26) tree();
    if (scene && scene.name === 'drop' && scene.phase !== 'carry') { // the piece that got away
      const p = scene.phase === 'fall' ? Math.min(1, scene.timer * 4) : 1;
      bar(Math.round(scene.x) - scene.side * Math.round(18 * p), 198 + Math.round(18 * p), false);
    }
    const timing = timer && timer.man.x > -30;
    if (timing) worker(timer.man);
    for (const w of world.workers) if (w.role === 'foreman') worker(w);
    for (const w of world.workers) if (w.role !== 'foreman') worker(w);
    if (onBreak) lunch();
    if (strike >= 0 && strike < 0.35) lightning(Math.round(scene.helper.x), L.FLOOR_Y - 34);
    if (scene && scene.name === 'cat') cat();
    if (scene && scene.name === 'pigeon') pigeon();
    if (world.surprises && world.surprises.dust) dust();
    if (scene && scene.name === 'ufo') saucer();
    if (scene && scene.phase === 'pack') gleam();
    if (pixels) { darken(); rect = show; }
    if (timing) sign(); // it can be read in the dark, too
  }

  root.renderClockworker = render;
})(this);
