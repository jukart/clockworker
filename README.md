# Clockworker

**A clock where tiny construction workers rebuild the digits, every single minute.**

![The crew turns 09:59 into 10:00](docs/images/change.gif)

They march in with ladders, ride down on the crane hook, take pieces off and carry new ones in. The last piece always goes on exactly when the new minute starts. Meanwhile the foreman watches, and ticks it off on his clipboard.

Clockworker runs in the browser and on a cheap ESP32 touchscreen board. For the board there is a 3D-printable case: a construction worker, of course.

The clock itself speaks German.

> Fully vibe coded with Claude and Opus 5.6: the simulation, the firmware, the case and this page.

## Life on site

The crew has more to do than change digits. Now and then something happens on site, but it never delays a digit.

| | |
|---|---|
| ![Four workers eat on a steel beam hanging from the crane](docs/images/break.png) | ![A UFO lifts the foreman up in a green beam](docs/images/ufo.png) |
| **Brotzeit.** Lunch on a steel beam. A bird is waiting for the crumbs. | **UFO.** It takes the foreman away. He is back in the next minute, with his helmet on backwards. |

There are many more surprises and gags. Keep watching, or spoil the fun and read [IDEAS.md](IDEAS.md).

## Real weather

The site has the weather of your town. In the rain the crew works in yellow raincoats, and snow settles on the digits. From the 17th to the 26th of December there is a tree.

| | |
|---|---|
| ![Lightning strikes while the crew works in yellow raincoats](docs/images/thunder.png) | ![Snow on the digits, a Christmas tree and workers with Santa hats](docs/images/snow.png) |

## It is a useful clock, too

![At 7:00 the workers hammer on the digits to wake you up](docs/images/alarm.png)

- **Alarm:** once, daily, Monday to Friday or on weekends. The workers hammer on the digits and the foreman blows his whistle. Tap to snooze, hold to switch it off.
- **Gentle wake-up:** in the last five minutes a dimmed screen slowly gets brighter, and sleepy workers shuffle in with coffee.
- **Timer:** 1 to 99 minutes, on a sign held up by a worker.
- **On the board:** time from the internet with automatic summer time, dimming in a dark room, and all settings on the touchscreen.

## Try it in the browser

Open `index.html`. There is nothing to install or build. Buttons below the clock play every surprise, gag and kind of weather, so you do not have to wait for them.

## Build one

You need:

- an **ESP32-2432S028R** board, known as the "Cheap Yellow Display" (2.8 inches, 320 × 240, touch)
- a USB **data** cable and 2.4 GHz Wi-Fi
- for the alarm sound, an 8 ohm speaker with an MX1.25 2-pin plug

With [PlatformIO](https://platformio.org/) installed:

```sh
cd firmware
pio run -t upload
```

The clock then opens a hotspot, where you enter your Wi-Fi with a phone. [firmware/README.md](firmware/README.md) has the details and explains all settings.

### The case

![The case seen from the front and from behind: a construction worker with a white helmet who holds the screen](case/preview.png)

He holds the screen in his hands, and the touch pen is the antenna of his radio. The sound comes out at the back, where his trousers sit a little low. The parts need no supports and no multi-colour printer: [case/README.md](case/README.md).

The case has not been printed yet, and the alarm sound has not been tested on the board. Print `fit_test` first.

## How it works

The simulation runs at 60 steps per second and draws only rectangles in a few colours. It exists twice: in JavaScript for the browser, and in C++ for the board. A test compares the two, so both always show the same picture.

| | |
|---|---|
| `src/logic.js`, `src/render.js` | the simulation and the drawing |
| `firmware/` | the same in C++, plus everything for the board |
| `case/` | the OpenSCAD model and the STL files |
| `docs/screenshots.js` | draws the pictures on this page |

```sh
node --test                # the rules, for example that every digit is done on time
firmware/test/parity.sh    # browser and firmware are identical
node docs/screenshots.js   # draw the pictures again, needs ImageMagick
```

## Thanks

Weather data by [Open-Meteo.com](https://open-meteo.com/). The clock sends them the town and its position, and nothing at all if no town is set.

## License

Free for everyone to use, change and share, but not for commercial purposes: [PolyForm Noncommercial 1.0.0](LICENSE.md). It covers everything in this repository: the code, the case and the pictures. The libraries that the firmware downloads have their own licenses.
