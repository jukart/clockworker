// Clockworker simulation. A port of ../../src/logic.js; keep the two in step.
// Plain C++ without Arduino, so test/parity.sh can compare it with the browser version.
#pragma once
#include <cstddef>
#include <cstdint>
#include <list>

constexpr int SCREEN_W = 320, SCREEN_H = 240, FLOOR_Y = 222;
constexpr int DIGIT_X[4] = {22, 86, 180, 244}, DIGIT_Y = 85;
constexpr int TICKS = 60;  // simulation steps per second
constexpr int32_t MINUTE = 60 * TICKS, DAY = 1440 * MINUTE;

struct Segment { int cx, cy; bool vertical; int ladder; };
extern const Segment SEGMENTS[7];
extern const uint8_t DIGIT_MASK[10];

enum class Role : uint8_t { Foreman, Climber, Carrier, Banger, Lurer, Rigger, Searcher, Kicker, Witness, Sleeper, Porter, Dozer, Dancer, Walker, Guest, Timekeeper, Cleaner, Medic, Tidier, Fixer };
enum class Phase : uint8_t { Shift, Fetch, Extend, Up, Work, Down, Collapse, Handoff, Queue, Leave, Lower, Hoist };
enum class Repeat : uint8_t { Once, Daily, Weekdays, Weekend };
enum class AlarmState : uint8_t { Idle, Ringing, Snoozed };

constexpr int DOOR = 11;  // x of the door of the foreman's office
struct Worker {
  Role role;
  int side;  // -1 = left edge, 1 = right edge
  double x, y;
  int dir;
  Phase phase = Phase::Shift;
  double timer = 0, ladder = 0, anim = 0, hop = 0;
  bool moving = false, holding = false, hasLadder = false, ready = false;
  int digit = 0;  // banger, sleeper
  double target = 160, check = 0;  // foreman
  bool lookUp = false;
  int load = 0;         // rigger: pieces in the slings; medic: 1 = somebody on the stretcher
  bool cake = false;    // guest with the trolley: cake or beer
  bool sooty = false;   // struck by lightning
  bool hidden = false;  // foreman: aboard the UFO; porter: on the stretcher
  bool inside = false;  // foreman: in his office
  int plan = 0;         // foreman with nothing else to do: 0 undecided, 1 on his round, 2 taking notes, 3 back to the office
  double dizzy = 0;     // foreman: seconds left with his helmet on backwards
};

// A worker at the left edge holds up a sign with the time left. He is not part of
// World::workers, so he disturbs neither the crews nor the surprises.
enum class TimerState : uint8_t { Idle, Running, Ringing };
struct Timer {
  int minutes = 5;
  TimerState state = TimerState::Idle;
  int32_t left = 0, ticks = 0;  // time left; ringing for
  Worker man;
  Timer();
};
void startTimer(Timer& timer);
void stopTimer(Timer& timer);
int timerToneAt(int32_t ticks);  // like alarmToneAt and alarmVolumeAt
double timerVolumeAt(int32_t ticks);

struct Job { uint8_t seg; bool add; };

struct Crew {
  bool active = false, late = false;
  int digit = 0, side = 0, gap = 0;
  uint8_t goal = 0;
  Job jobs[7];
  int jobCount = 0, job = 0;
  Worker* climber = nullptr;  // null once done
  Job craneJobs[3];
  int craneJobCount = 0, craneJob = 0;
  Worker* rigger = nullptr;   // comes by crane for the upper half; null if not needed or done
  int craneDelay = 0, ladderDelay = 0;  // ticks before they set off
  Worker* carriers[7];
  int firstCarrier = 0, carrierCount = 0;  // waiting: [firstCarrier, carrierCount)
};

struct Alarm {
  int minute = 420;
  bool enabled = false;
  Repeat repeat = Repeat::Once;
  AlarmState state = AlarmState::Idle;
  int32_t ticks = 0, until = 0;  // ringing for; end of snooze as time of day
};

// Surprises: rare scenes for the quiet part of a minute. They never touch the digits.
enum class SceneKind : uint8_t { None, Break, Cat, Night, Ufo,       // played in this order, over and over
                                 Drop, Doze, Dance, Rain, Pigeon, Fix, // small gags, more often, also in turn
                                 Beer, Cake,                           // on certain days, on the hour
                                 Clean };                              // when a digit is dirty
enum class ScenePhase : uint8_t {
  Walk, Call, Lower, Eat, Warn, Raise,                             // lunch break (starts with Walk)
  Up, Perch, Sleep, Awake, Down, Follow, Startled, Off, Sulk, Run,  // cat (starts with Walk)
  Flicker, Dark, Kick, Relight,                                     // night shift
  Arrive, Lift, Gone, Away, Return, Unload, Drop, Flee,             // UFO
  Carry, Fall, Ouch, Pick, Enter, Ladder, Climb, Nap, Caught, Jump, Gather, Dance, Cloud, Rain, Clear,  // gags
  Bring, Toast, Treat,  // beer or cake
  Come, Set, Scrub, Pack,  // cleaning
  Glide, Sit, Splat, Shoo, Flit,  // pigeon
  Hurt, Load,  // dropped piece, between Ouch and Pick
  Fail, Hurry, Rig, Mount, Mend, Test, Stow,  // repair
};

struct Birthday {
  char name[13] = "";  // in the characters of the screen font, may be empty
  uint8_t day = 0;     // 0 = unused
  uint8_t month = 1;
};
constexpr int BIRTHDAYS = 3;
int daysIn(int month);  // 1-12; 29 for February
// Who has a birthday? month is 0-11 here. false = nobody; names stays empty if they have none.
bool birthdayNames(const Birthday* list, int year, int month, int day, char* names, size_t size);

struct Surprises {
  uint32_t seed = 0;
  int32_t wait = 0;                    // ticks until the next one; -1 = now, even at night
  int32_t gagWait = 0;
  SceneKind last = SceneKind::None, lastGag = SceneKind::None;
  SceneKind treat = SceneKind::None;   // beer or cake that is due
  bool birthday = false;               // whoever knows the date sets both
  char names[48] = "";
  SceneKind wanted = SceneKind::None;  // to play next, instead of waiting
  int cleanliness = 2;                 // 0 low, 1 normal, 2 high, 3 spotless: the higher, the less dirt until somebody cleans
  uint8_t dirt[4][7] = {};             // 0-3 for every piece
  uint8_t marks[4] = {};               // on the top of a digit: 0, PAWS or SPLAT; part of its dirt
  bool loose = false;                  // what breaks next: false = the light of a piece, true = it comes loose
  bool cleaning = false;               // the cleaner has begun and not got through all digits yet
  bool dusty = false;                  // the next piece put on raises dust
  struct { double timer = -1; int x = 0, y = 0, target = 0; } dust;  // drifting; timer < 0 = none
};

struct Scene {
  SceneKind kind = SceneKind::None;  // None = nothing is being played
  ScenePhase phase = ScenePhase::Walk;
  double timer = 0;
  double beam = 0;  // lunch break: height of the beam
  int minute = 0;  // UFO: when it left with the foreman
  // the cat; the UFO uses the positions too
  int spot = 0;  // cleaning, repair: the segment
  bool loose = false;  // repair: it has come loose, otherwise its light is broken
  int digit = 0, side = 0, dir = 1;
  double nap = 0, x = 0, y = 0, leap = 0, fromX = 0, fromY = 0, toX = 0, toY = 0, anim = 0;
  bool moving = false;
  Worker* helper = nullptr;  // the extra worker who matters: with the fish, the generator, or as a witness
};

enum class WeatherKind : uint8_t { None, Clear, Cloudy, Fog, Rain, Snow, Thunder };
WeatherKind weatherKind(int code);  // from the WMO weather code

struct Weather {
  WeatherKind kind = WeatherKind::None;  // None = unknown
  int temp = 0;                          // whole degrees Celsius
  bool day = true;
};

struct World {
  int32_t tick = 0;
  int weekday = 1;  // 0-6 from Sunday; set it for a repeating alarm
  uint8_t masks[4] = {};
  Crew crews[4];
  std::list<Worker> workers;  // a list, because crews point into it
  uint32_t seed = 7;
  Alarm* alarm = nullptr;
  Surprises* surprises = nullptr;
  Timer* timer = nullptr;
  Weather weather;
  int wifi = -1;  // for the symbol: -1 = not shown, 0 = no connection, 1-3 = signal
  Scene scene;
  World() = default;
  World(const World&) = delete;
  World& operator=(const World&) = delete;
};

void digitsOf(int minutes, int out[4]);
void resetWorld(World& world, double seconds);  // to a time of day; detaches alarm, timer and surprises
void startSurprises(Surprises& surprises, uint32_t seed);
void stepWorld(World& world);
bool resting(const World& world);  // night rest: nightcaps and slippers, no big surprises, only naps
bool ringsSoon(const World& world);  // the alarm is on and will ring within the next 24 hours
double wakeLevel(const World& world);  // 0..1 during the last minutes before the alarm, 1 from then on
void snoozeAlarm(World& world);
void dismissAlarm(World& world);
// After a power cut: carry on with a snoozed or ringing alarm that was to ring in `seconds`,
// less than 0 if that moment has passed. More than half an hour late it is pointless.
bool resumeAlarm(World& world, double seconds);
// Rings now if the alarm came due while the clock was off. `handled` = seconds since it last rang
// or was set, so that nothing rings twice or for a time before it was set. Needs world.weekday.
bool ringMissedAlarm(World& world, double handled);
// The other way round: seconds until it rings (again); 0 while it rings, -1 if nothing is pending.
double alarmPending(const World& world);
int alarmToneAt(int32_t ticks);       // Hz, 0 = silence
double alarmVolumeAt(int32_t ticks);  // 0..1
