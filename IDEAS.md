# Clockworker: features and ideas

- [What it can do](#what-it-can-do)
- [Open ideas](#open-ideas)

Whatever gets built goes into the browser version (`src/`) and the firmware (`firmware/src/`) together, so the two stay the same. When an idea is done, move it up to the features.

# What it can do

Built and tested in the browser and in simulation. The firmware runs on the real board, with only the alarm sound still to be tested, and the case has not been printed.

## Clock

- Big seven-segment digits with a colon, rebuilt by tiny workers whenever the minute changes. The last piece goes on exactly when the new minute starts.
- Small clock with seconds, and the date in German with full day and month names (`JÄNNER`, the Austrian way).
- If the time is changed, the crew repairs the digits at once, at a faster pace.

## The crew

- **Ladder workers** do the middle and the lower half. They remove and fit the pieces, and reuse a removed piece in the same digit where they can.
- **Carriers** bring missing pieces and take away spare ones.
- **Crane worker** rides in on the hook and does the upper half: the top bar and the two upper side pieces. He swings from one to the next and reuses a piece where he can.
- Pieces are carried lying down. A side piece is turned upright on its way to its place, and back again when it is taken off.
- Crane and ladder crew never finish in the same moment: one of them is done 1 to 4 seconds earlier, and the last piece goes on exactly on time.
- **Foreman** goes to the biggest job, watches, and ticks it off when it is done. In between he has an office to go to.

## Alarm

- Rings once, daily, Monday to Friday, or on weekends, with a tune that gets louder. Workers hammer on the digits and the foreman blows his whistle.
- **Gentle wake-up:** during the last 5 minutes a dimmed screen slowly gets brighter, and four sleepy workers shuffle in with coffee. When it rings they grab their hammers.
- The bell next to the small clock is muted blue when the alarm will not ring within the next 24 hours.
- Tap to snooze for 5 minutes, hold to switch it off. It gives up after 5 minutes.
- A snoozed or ringing alarm survives a power cut or a page reload. If its time has passed meanwhile it rings at once, but not more than half an hour late. The same goes for an alarm that came due while the clock was off.

## Timer

- 1 to 99 minutes. A worker walks in on the left and holds up a sign with the time left; it glows even during the night shift.
- When the time is up he jumps, the sign blinks and it beeps until you tap. It gives up after 3 minutes.
- A power cut ends a running timer.

## Surprises

Usually one to three hours apart, taking turns in this order. They are silent, never delay a digit, and end when the alarm rings.

- **Brotzeit:** four workers have lunch on a steel beam hanging from the crane, and a bird comes for the crumbs.
- **Cat:** it falls asleep on a digit, until a worker lures it down with a fish or the crew takes its bed apart.
- **Night shift:** a power cut. Helmet lamps search the dark until someone kicks the generator into life.
- **UFO:** it takes the foreman away and drops him back in the next minute, with his helmet on backwards.

## Small gags

Every 20 to 40 minutes, also in turn, with the same rules as the surprises.

- **Dropped piece:** a worker drops a segment on his foot and hops around. Two medics (`TATÜ`) carry him off on a stretcher, and another worker takes the segment away.
- **Nap:** one climbs onto the colon and dozes off, until the foreman wakes him with his whistle.
- **Dance:** the colon becomes a disco light and everyone dances for ten seconds, foreman included.
- **Rain shower:** umbrellas pop up, and one worker gets struck by lightning: he twitches, sits on the ground seeing stars, and then staggers off, still smoking. The foreman stops and stares at him in shock.
- **Repair:** a piece of a digit breaks, in turn in one of two ways: it flickers, throws sparks and goes dark, or it comes loose and hangs down. A worker with a red toolbox climbs up and screws or hammers until it is fine again, and the foreman ticks it off.

## Weather on site

- Real weather for a town of your choice, refreshed every 15 minutes, with an icon and the temperature next to the small clock.
- Sun, or moon and stars; passing clouds; fog; rain with long yellow raincoats and hoods; thunderstorms with lightning; snow that settles on the digits and the ground.
- While it rains or snows, the rain shower gag is skipped. Without a connection the weather disappears after two hours instead of showing old data.
- The data comes from Open-Meteo.com (free for non-commercial use, no account). The service receives the town and its position. Without a town nothing is sent.

## Night rest

- From 22:00 to 6:00 the crew wears nightcaps and slippers, and the foreman whispers `PST!` while they work.
- The big surprises wait until morning, and the only gag is the nap. The BOOT button still plays a surprise at any time.

## The foreman's office

- A site hut (BÜRO) in the corner. With nothing to do the foreman sits at the window; at night he dozes there.
- Now and then he makes a round, looks at one of the digits and takes notes, but not at night or in the rain.
- For every change, the alarm, the pigeon, the UFO or a power cut he comes out in time.

## Cleaning

- Pieces that stay on the wall for long get dirty, mostly those of the hours; a swapped piece is clean again.
- All dirt has a cause: dust that rises when a piece is put on and drifts to another one, a pigeon that leaves a blob (the foreman shakes his fist: HE!), and the paw prints of the cat.
- When a digit is dirty enough, a cleaner comes with ladder, bucket and sponge and wipes every dirty piece, until the digit sparkles. He goes on until all four digits are clean, in the next minute if time runs out. At night nothing gets dirty and nobody cleans.
- The cleanliness can be set, that is how much dirt is allowed before somebody cleans: low (about 9 cleanings a day), normal (17), high (45) or spotless (every single spot at once, about 280).
- Gags and surprises always come before the cleaning.

## Special days

- **Friday:** a crate of beer at 16, 17 and 18 o'clock, with `FEIERABEND!` in place of the date.
- **December:** everybody wears a Santa hat by day, and from the 17th to the 26th a small decorated tree stands below the colon.
- **Birthday:** a cake with candles and confetti every hour from 8 to 20 o'clock. Up to three birthdays with names, for `ALLES GUTE, ANNA!`; people who share a day are congratulated together.

## Only in the browser version

- Buttons to skip to the next change, set the time, change the clock speed, try the alarm and the wake-up, play each surprise, gag and special day, and try each kind of weather.
- **Real size (Originalgröße):** shows the picture as large as on the board, 57.6 × 43.2 mm. A bank card held against the screen adjusts it, for each screen separately.

## Only on the board (ESP32-2432S028R)

- **Settings on the touchscreen:** alarm (WECKER), timer (TIMER), brightness (HELLIGKEIT), weather (WETTER), birthdays (GEBURTSTAGE), Wi-Fi (WLAN) and cleanliness (SAUBERKEIT), with a keyboard for the town and the names.
- **Automatic dimming** with the light sensor. Day and night brightness and the darkness limit are adjustable.
- **Time from the internet**, including summer time.
- **Wi-Fi symbol** next to the small clock: one to three parts for the signal, a red cross without a connection.
- **Wi-Fi setup by phone.** When changing networks, the old one is kept if the new one does not connect.
- **BOOT button:** a short press plays the next surprise, holding it for 3 seconds forgets the Wi-Fi network.

## Case

- 3D-printable construction worker in `case/`, with openings for the light sensor and the BOOT button, room for a 20 mm speaker, and a radio on his side with the touch pen as its antenna.

# Open ideas

Nothing below is built yet.

## Clock functions

Nothing at the moment.

## Hardware

- **Alarm sound on the real board:** to be tested once the speaker is connected. Everything else in the first test works: picture, colours, touch, Wi-Fi, weather, light sensor, the night shift and the memory (see `firmware/README.md`).
- **Case:** print `fit_test.stl` and `radio.stl` first, measure the board before printing the front, then print the rest and check the fit.
- **Click stop on the base:** so that the case snaps in when it is slid on.
- **Battery operation:** only talked about so far. The case has no space for a battery.
- **Bigger screen:** for example the Sunton ESP32-8048S050. That would be a larger rebuild.

## Decided against

- **New Year fireworks:** built, then removed again.
