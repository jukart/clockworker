// Draws the pictures of the README with the real simulation: node docs/screenshots.js
// Needs ImageMagick (magick) for writing PNG and GIF.
const fs = require('fs'), os = require('os'), path = require('path'), vm = require('vm');
const { execFileSync } = require('child_process');
const L = require('../src/logic.js');
const context = vm.createContext({ Clockworker: L });
vm.runInContext(fs.readFileSync(path.join(__dirname, '../src/render.js'), 'utf8'), context);

const W = 320, H = 240, OUT = path.join(__dirname, 'images');
const JUNE = { year: 2026, month: 5, day: 3, weekday: 3 }, DECEMBER = { year: 2026, month: 11, day: 20, weekday: 0 };

function picture(world, date) { // as a PPM file
  const pixels = Buffer.alloc(W * H * 3);
  context.renderClockworker((x, y, w, h, color) => {
    const v = parseInt(color.slice(1), 16);
    for (let j = Math.max(0, y); j < Math.min(H, y + h); j++)
      for (let i = Math.max(0, x); i < Math.min(W, x + w); i++) pixels.writeUIntBE(v, (j * W + i) * 3, 3);
  }, world, Math.floor(world.tick / 60), date);
  return Buffer.concat([Buffer.from(`P6 ${W} ${H} 255\n`), pixels]);
}

function createWorld(time, { kind = 'clear', temp = 21, scene, alarm } = {}) {
  const [h, m, s] = time.split(':').map(Number);
  const world = L.createWorld(h * 3600 + m * 60 + s);
  world.weather = { kind, temp, day: h >= 6 && h < 20 };
  world.surprises = L.createSurprises(3);
  if (scene) world.surprises.wanted = scene;
  if (alarm) world.alarm = L.createAlarm(alarm, true);
  return world;
}

function still(name, time, seconds, options = {}) {
  const world = createWorld(time, options);
  for (let k = 0; k < seconds * 60; k++) L.step(world);
  execFileSync('magick', ['ppm:-', '-scale', '200%', path.join(OUT, `${name}.png`)], { input: picture(world, options.date || JUNE) });
}

function movie(name, time, seconds, options = {}) { // 12 pictures per second
  const world = createWorld(time, options), dir = fs.mkdtempSync(path.join(os.tmpdir(), 'clockworker-'));
  const files = [];
  for (let k = 0; k < seconds * 60; k++) {
    L.step(world);
    if (k % 5) continue;
    files.push(path.join(dir, `${String(k).padStart(5, '0')}.ppm`));
    fs.writeFileSync(files.at(-1), picture(world, options.date || JUNE));
  }
  execFileSync('magick', ['-delay', '8', '-loop', '0', ...files, '-scale', '200%', '+dither', '-layers', 'optimize', path.join(OUT, `${name}.gif`)]);
  fs.rmSync(dir, { recursive: true });
}

fs.mkdirSync(OUT, { recursive: true });
movie('change', '9:59:46', 19);
still('break', '10:08:01', 11, { scene: 'break', kind: 'cloudy', temp: 19 });
still('ufo', '16:38:01', 3.3, { scene: 'ufo' });
still('snow', '19:58:30', 27.5, { kind: 'snow', temp: -3, date: DECEMBER });
still('thunder', '8:09:30', 30.05, { kind: 'thunder', temp: 12 });
still('alarm', '6:59:45', 20, { kind: 'fog', temp: 9, alarm: 420 });
