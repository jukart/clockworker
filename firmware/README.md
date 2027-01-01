# Clockworker firmware

For the ESP32-2432S028R ("Cheap Yellow Display"). The ILI9341 and ST7789 versions are detected automatically.

## Flash

1. Install PlatformIO once: `uv tool install platformio`
2. Connect the board with a USB **data** cable.
3. In this folder: `pio run -t upload`, then `pio device monitor` to see messages.

If no port shows up, install the CH340 USB driver. If the upload does not start, hold BOOT while it connects.

## Memory report

`pio device monitor` shows how much memory is left, in bytes: every 30 seconds, and at once when the situation
changes (start, before Wi-Fi, Wi-Fi setup, online, loading weather, offline) or the lowest value drops.

- `lowest so far` is the most important number: the least that was ever free since the start.
- `largest block` is the biggest piece in one go. Loading the weather needs large pieces for the encryption.
- `stack left` is the reserve of each task, also the least so far. Close to 0 means it is about to crash (in the first lines a 0 only means that the task has not started yet).
- `OUT OF MEMORY` means that a request failed. It must not appear.
- `Wi-Fi: connection lost, reason N` tells why the network went away. The clock tries again every minute until it is back.

Measured on the board in December 2026, in a run of 22 hours without a restart:

| | Free |
|---|---|
| Clock running, online | about 110 KB |
| Wi-Fi setup open | about 94 KB |
| Online again after the setup | about 104 KB |
| Least since the start | 46 KB, after the Wi-Fi setup 40 KB |
| Largest block | 65.5 KB |

The first time the Wi-Fi setup is opened, about 5.5 KB stay in use until the next restart. This is not a leak: opening it a second time takes no more.

After larger changes to the firmware, check these again: let the clock get the weather, open WLAN > NEU EINRICHTEN, and leave it running overnight.

## First start

The clock opens a hotspot and shows its password. Join it with a phone, open 192.168.4.1 and enter
the home Wi-Fi (2.4 GHz only). To change networks later, use WLAN > NEU EINRICHTEN on the screen;
the old network stays stored until the new one works. Holding the BOOT button for 3 seconds forgets the network.

## Use

- Tap the screen: menu with alarm (WECKER: once, daily, Monday to Friday or weekends), timer (TIMER), brightness (HELLIGKEIT), weather (WETTER), birthdays (GEBURTSTAGE) and Wi-Fi (WLAN). Holding + or - counts faster.
- The Wi-Fi symbol next to the small clock shows the signal in three steps (strong from -67 dBm, medium from -78 dBm). A red cross means no connection; the clock keeps running and tries again every minute.
- While ringing: tap = snooze 5 minutes, hold = off. Holding also cancels a snooze.
- A snoozed or ringing alarm survives a power cut, and one that came due during it is made up for. The clock first needs the time from the internet again; if the alarm is overdue by then, it rings at once, up to half an hour late.
- When the timer is up: a tap anywhere stops it.
- During the 5 minutes before the alarm, a dimmed screen slowly gets brighter.
- Every one to three hours there is a small surprise: a lunch break on a steel beam, a cat, a power cut or a UFO. Small gags come every 20 to 40 minutes. From 22:00 to 6:00 is night rest: nightcaps and slippers, no big surprises, and napping is the only gag.
- Fridays at 16, 17 and 18 o'clock there is beer; in December there are Santa hats, and a tree from the 17th to the 26th. On birthdays there is a cake every hour from 8 to 20 o'clock.
- Pieces that hang for long get dirty from dust, a pigeon and the cat; now and then a cleaner comes and wipes all four digits clean. Tap SAUBERKEIT in the menu for how early: GERING, NORMAL, HOCH or BLITZBLANK.
- For all of these the digits still finish on time. A short press on BOOT plays the next surprise (not the gags) in the next quiet moment, usually within a minute.
- Alarm sound needs an 8 ohm speaker on the SPEAK connector.
- The screen dims in a dark room. Until the light sensor has noticed darkness once, it dims from 22:00 to 6:00.

Brightness page:

- TAG and NACHT set the normal and the dimmed brightness. NACHT is previewed for two seconds.
- DUNKEL AB is the sensor limit. Note SENSOR with the light on and off, and choose a value in between.

Weather page:

- ORT ÄNDERN opens a keyboard for the town or postcode. The page then shows which place was found; if it is the wrong one, try the postcode. An empty town switches the weather off.
- The data comes from Open-Meteo.com over an encrypted connection, every 15 minutes. The service receives the town and its position.

Birthdays page:

- Up to three entries. Tap one to set the name, day and month, then FERTIG to store it. The name can be left empty.
- Without a tap for 30 seconds the clock comes back, and an entry that was not finished is dropped.
- Birthdays on 29 February are celebrated on 1 March in other years.

Time zone, fallback hours and screen rotation are at the top of `src/main.cpp`.

## Code

- `src/sim.*` port of `../src/logic.js`; `src/scene.*` port of `../src/render.js`
- `src/main.cpp` everything specific to the board
- `src/display.h` finds the display version, including the newer ST7789 with the ID 81 81 B3
- `src/memory.h` the memory report
- `src/weather.*` fetches the weather in the background; `src/weather_text.h` reads the answers
- `test/weather.cpp` checks reading the answers and the umlauts
- `test/dimmer.cpp` checks the dimming rules
- `test/parity.sh` checks that the firmware moves and draws exactly like the browser version
