#include "sim.h"

#include <cstdio>

#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace {
constexpr int OFFSCREEN = 30;
constexpr double WALK = 55, CLIMB = 50, EXTEND = 170, CRANE = 40;              // px/s
constexpr double CRANE_TOP = -12;  // feet of a crane worker who is out of sight
constexpr double WORK_TIME = 0.8, PASS_TIME = 0.35, EARLY = 4, CHECK_TIME = 1.6;  // s
constexpr double HURRY = 1.8;
constexpr double DT = 1.0 / TICKS;
constexpr int32_t SNOOZE = 5 * MINUTE, RING_MAX = 5 * MINUTE;
constexpr int32_t WAKE = 5 * MINUTE;  // the gentle wake-up starts this long before the alarm
constexpr struct { int digit, x; } SLEEPERS[4] = {{1, 152}, {2, 168}, {0, 12}, {3, 308}};  // in this order
constexpr int HOP = 32, NOTE_TICKS = 8, WHISTLE = -1;
constexpr int32_t HOUR = 60 * MINUTE;
constexpr int BREAK_STAND = 84, BEAM_Y = 207, BEAM_TOP = -20;  // px
constexpr double BREAK_WALK = 4, BREAK_CALL = 1.2, BREAK_LOWER = 4, BREAK_EAT = 12, BREAK_WARN = 1.6, BREAK_RAISE = 2.4;  // s
constexpr int COLON_TOP = DIGIT_Y + 77 - 5;  // the lower dot makes a good seat
constexpr int SHOCK = 28;  // px the foreman keeps away from somebody struck by lightning
constexpr double OUCH = 2, BACK_OFF = 24, LOAD = 1.6, DOZE = 7, DANCE = 10, SHOWER = 9, STRIKE = 4.5, ZAP = 0.7, BRING = 3, TOAST = 4, TREAT = 8;  // s
constexpr double NIGHT_FLICKER = 1.2, NIGHT_SEARCH = 3, NIGHT_KICK = 3.3, NIGHT_RELIGHT = 2.2, NIGHT_ROOM = 14;  // s
constexpr int UFO_FAR = 24, UFO_HOVER = 65, UFO_HATCH = 78, UFO_FALL = FLOOR_Y - 40, UFO_TOW = 45;  // px, px/s
constexpr double UFO_FLY = 2, UFO_OFF = 1.6, UFO_ROOM = 11, UFO_BACK_ROOM = 9, UFO_DIZZY = 45;  // s
constexpr double CAT_ROOM = 14, NAP_MIN = 10, NAP_MAX = 45, LURE_TIME = 3;  // s
constexpr int TUNE[32] = {
    523, 0, 659, 0, 784, 0, 1047, 1047, 0, 784, 0, 1047, 0, 0, 0, 0,
    587, 0, 698, 0, 880, 0, 1175, 1175, 0, -1, -1, -1, -1, 0, 0, 0,
};

double approach(double value, double target, double step) {
  return value < target ? std::min(target, value + step) : std::max(target, value - step);
}

double edgeOf(int side) { return side < 0 ? -OFFSCREEN : SCREEN_W + OFFSCREEN; }

double random01(uint32_t& seed) {
  seed = (seed * 1103 + 12345) % 65536;
  return seed / 65536.0;
}

Worker& addWorker(World& world, Role role, int side, double x) {
  world.workers.emplace_back();
  Worker& w = world.workers.back();
  w.role = role;
  w.side = side;
  w.x = x;
  w.y = FLOOR_Y;
  w.dir = -side;
  w.hasLadder = role == Role::Climber;
  return w;
}

// Who does what, in this order. The ladder crew does the middle bar first, to be out of the way
// when the crane worker comes down.
constexpr uint8_t CRANE_SEGS[3] = {0, 1, 5}, LADDER_SEGS[4] = {6, 2, 3, 4};
constexpr uint8_t UPPER = 1 << 0 | 1 << 1 | 1 << 5;

// Alternate removals and additions so a removed piece is reused right away.
template <int N>
int planJobs(uint8_t from, uint8_t to, const uint8_t (&segs)[N], Job* jobs) {
  int n = 0, r = 0, a = 0;
  while (true) {
    while (r < N && !((from & ~to) >> segs[r] & 1)) r++;
    while (a < N && !((to & ~from) >> segs[a] & 1)) a++;
    if (r == N && a == N) return n;
    if (r < N) jobs[n++] = {segs[r++], false};
    if (a < N) jobs[n++] = {segs[a++], true};
  }
}

// Where the crane worker's feet are for a piece: on the top bar, or inside the digit next to a side piece.
int craneX(int digit, int seg) { return DIGIT_X[digit] + SEGMENTS[seg].ladder; }
int craneY(int seg) { return seg == 0 ? DIGIT_Y : DIGIT_Y + SEGMENTS[seg].cy + 12; }

// Delays = ticks before the crane worker and the ladder crew set off
void startCrew(World& world, int digit, uint8_t goal, bool late, int craneDelay, int ladderDelay) {
  Crew& crew = world.crews[digit];
  crew = Crew();
  crew.active = true;
  crew.late = late;
  crew.digit = digit;
  crew.goal = goal;
  crew.side = digit < 2 ? -1 : 1;
  crew.jobCount = planJobs(world.masks[digit], goal, LADDER_SEGS, crew.jobs);
  crew.craneJobCount = planJobs(world.masks[digit], goal, CRANE_SEGS, crew.craneJobs);
  const double edge = edgeOf(crew.side);
  crew.craneDelay = craneDelay;
  crew.ladderDelay = ladderDelay;
  if (crew.jobCount) crew.climber = &addWorker(world, Role::Climber, crew.side, edge);
  if (crew.craneJobCount) {
    Worker& r = addWorker(world, Role::Rigger, crew.side, craneX(digit, crew.craneJobs[0].seg));
    r.y = CRANE_TOP;
    r.phase = Phase::Lower;
    int have = 0;  // he brings all pieces that he cannot reuse
    for (int i = 0; i < crew.craneJobCount; i++) {
      have += crew.craneJobs[i].add ? -1 : 1;
      r.load = std::max(r.load, -have);
    }
    crew.rigger = &r;
  }

  int net = 0;  // one carrier for every piece that cannot be reused inside this digit
  for (int i = 0; i < crew.jobCount; i++) net += crew.jobs[i].add ? 1 : -1;
  crew.gap = net > 0 ? 46 : 20;
  crew.carrierCount = std::abs(net);
  for (int i = 0; i < crew.carrierCount; i++) {
    Worker& c = addWorker(world, Role::Carrier, crew.side, edge + crew.side * crew.gap * (i + 1));
    c.holding = net > 0;
    c.phase = Phase::Queue;
    crew.carriers[i] = &c;
  }
}

template <class Walker>  // a worker or the cat
bool walkTo(Walker& w, double x, double dt) {
  if (w.x == x) return true;
  w.dir = x < w.x ? -1 : 1;
  w.x = approach(w.x, x, WALK * dt);
  w.moving = true;
  return w.x == x;
}

bool passPiece(Crew& crew, double dt) {  // true once the piece has changed hands
  Worker& w = *crew.climber;
  Worker& c = *crew.carriers[crew.firstCarrier];
  w.dir = crew.side;
  if (!c.ready) return false;
  w.timer += dt;
  if (w.timer < PASS_TIME) return false;
  w.timer = 0;
  w.holding = !w.holding;
  c.holding = !c.holding;
  c.phase = Phase::Leave;
  crew.firstCarrier++;
  return true;
}

void finishCrew(Crew& crew) {
  if (!crew.climber && !crew.rigger) crew.active = false;
}

void nextJob(Crew& crew) {
  crew.job++;
  if (crew.job < crew.jobCount) {
    crew.climber->phase = Phase::Shift;
    return;
  }
  crew.climber->phase = Phase::Leave;
  crew.climber = nullptr;
  finishCrew(crew);
}

// Rides down on the crane hook, does the upper half and is pulled up again.
void raiseDust(World& world, int digit, int seg) {  // it drifts to any other place on the wall
  Surprises* s = world.surprises;
  if (!s || !s->dusty || s->dust.timer >= 0) return;
  s->dusty = false;
  s->dust.timer = 0;
  s->dust.x = DIGIT_X[digit] + SEGMENTS[seg].cx;
  s->dust.y = DIGIT_Y + SEGMENTS[seg].cy;
  s->dust.target = static_cast<int>(random01(s->seed) * 28);
}

void stepRigger(World& world, Crew& crew, double dt) {
  Worker& w = *crew.rigger;
  if (crew.craneDelay > 0) {
    crew.craneDelay--;
    return;
  }
  const Job job = crew.craneJobs[crew.craneJob];
  if (w.phase == Phase::Lower) {  // down, or across to the next piece
    const int x = craneX(crew.digit, job.seg), y = craneY(job.seg);
    w.x = approach(w.x, x, CRANE * dt);
    w.y = approach(w.y, y, CRANE * dt);
    if (w.x != x || w.y != y) return;
    w.phase = Phase::Work;
    w.timer = 0;
    if (SEGMENTS[job.seg].vertical) w.dir = SEGMENTS[job.seg].cx < 27 ? -1 : 1;
    if (job.add) w.load--;
    return;
  }
  w.timer += dt;
  if (w.timer < WORK_TIME) return;
  world.masks[crew.digit] ^= 1 << job.seg;
  if (job.add) raiseDust(world, crew.digit, job.seg);
  else w.load++;
  w.phase = Phase::Lower;
  if (++crew.craneJob < crew.craneJobCount) return;
  w.phase = Phase::Hoist;
  crew.rigger = nullptr;
  finishCrew(crew);
}

void stepClimber(World& world, Crew& crew, double dt) {
  Worker& w = *crew.climber;
  const Job job = crew.jobs[crew.job];
  const Segment& seg = SEGMENTS[job.seg];
  const double footY = DIGIT_Y + seg.cy + 12;

  switch (w.phase) {
    case Phase::Shift:
      if (walkTo(w, DIGIT_X[crew.digit] + seg.ladder, dt))
        w.phase = job.add && !w.holding ? Phase::Fetch : Phase::Extend;
      break;
    case Phase::Fetch:
      if (passPiece(crew, dt)) w.phase = Phase::Extend;
      break;
    case Phase::Extend: {
      const double full = FLOOR_Y - footY + 14;
      w.ladder = approach(w.ladder, full, EXTEND * dt);
      if (w.ladder == full) w.phase = Phase::Up;
      break;
    }
    case Phase::Up:
      w.moving = true;
      w.y = approach(w.y, footY, CLIMB * dt);
      if (w.y == footY) {
        w.phase = Phase::Work;
        w.timer = 0;
      }
      break;
    case Phase::Work:
      if (seg.vertical) w.dir = seg.cx < 27 ? -1 : 1;
      w.timer += dt;
      if (w.timer < WORK_TIME) break;
      world.masks[crew.digit] ^= 1 << job.seg;
      if (job.add) raiseDust(world, crew.digit, job.seg);
      w.holding = !job.add;
      w.timer = 0;
      w.phase = Phase::Down;
      break;
    case Phase::Down:
      w.moving = true;
      w.y = approach(w.y, FLOOR_Y, CLIMB * dt);
      if (w.y == FLOOR_Y) w.phase = Phase::Collapse;
      break;
    case Phase::Collapse: {
      w.ladder = approach(w.ladder, 0, EXTEND * dt);
      if (w.ladder > 0) break;
      const bool reuse = crew.job + 1 < crew.jobCount && crew.jobs[crew.job + 1].add;
      if (w.holding && !reuse) w.phase = Phase::Handoff;
      else nextJob(crew);
      break;
    }
    case Phase::Handoff:
      if (passPiece(crew, dt)) nextJob(crew);
      break;
    default:
      break;
  }
}

void stepCrew(World& world, Crew& crew) {
  const double dt = crew.late ? DT * HURRY : DT;
  if (crew.rigger) stepRigger(world, crew, dt);
  if (!crew.climber) return;
  if (crew.ladderDelay > 0) {
    crew.ladderDelay--;
    return;
  }
  const int ladderX = DIGIT_X[crew.digit] + SEGMENTS[crew.jobs[crew.job].seg].ladder;
  for (int i = crew.firstCarrier; i < crew.carrierCount; i++) {
    Worker& c = *crew.carriers[i];
    c.ready = walkTo(c, ladderX + crew.side * (26 + crew.gap * (i - crew.firstCarrier)), dt);
    if (c.ready) c.dir = -crew.side;
  }
  stepClimber(world, crew, dt);
}

// Ticks from a crew's start until its last piece is on or off the wall, by dry run.
struct Lead { uint16_t ticks, craneDelay, ladderDelay; };
Lead planLead(int digit, uint8_t from, uint8_t to) {
  if (from == to) return {0, 0, 0};
  static std::unordered_map<uint32_t, Lead> cache;
  const uint32_t key = digit << 14 | from << 7 | to;
  const auto hit = cache.find(key);
  if (hit != cache.end()) return hit->second;
  World scratch;
  scratch.masks[digit] = from;
  startCrew(scratch, digit, to, false, 0, 0);
  int n = 0, craneDone = 0, ladderDone = 0;
  while (scratch.masks[digit] != to) {
    stepCrew(scratch, scratch.crews[digit]);
    n++;
    const int open = scratch.masks[digit] ^ to;
    if (!craneDone && !(open & UPPER)) craneDone = n;
    if (!ladderDone && !(open & ~UPPER)) ladderDone = n;
  }
  // Crane and ladder do not finish together, that would look rehearsed: one of them is done 1.3 to 3.7 s
  // earlier. Who and how much depends on the change, so it stays predictable.
  if ((from ^ to) & UPPER && (from ^ to) & ~UPPER) {
    const int mix = digit * 5 + from * 3 + to, gap = 80 + mix % 5 * 35;
    (mix % 2 ? craneDone : ladderDone) += gap;
    n = std::max(craneDone, ladderDone);
  }
  const Lead lead = {static_cast<uint16_t>(n), static_cast<uint16_t>(n - craneDone), static_cast<uint16_t>(n - ladderDone)};
  cache[key] = lead;
  return lead;
}

bool isRinging(const World& world) { return world.alarm && world.alarm->state == AlarmState::Ringing; }

int32_t untilAlarm(const World& world) { return (world.alarm->minute * MINUTE - world.tick + DAY) % DAY; }

// True during the last minutes before the alarm.
bool waking(const World& world) {
  return world.alarm && world.alarm->state == AlarmState::Idle && ringsSoon(world) && untilAlarm(world) <= WAKE;
}

struct BigJob { int digit = -1, ticks = 0; };

// The digit with the biggest upcoming change, and the ticks it takes.
BigJob biggestJob(const int now[4], const int next[4]) {
  BigJob job;
  for (int d = 0; d < 4; d++) {
    const int lead = planLead(d, DIGIT_MASK[now[d]], DIGIT_MASK[next[d]]).ticks;
    if (lead > job.ticks) job = {d, lead};
  }
  return job;
}

// --- Surprises ---

int32_t gagPause(Surprises& s) { return static_cast<int32_t>((20 + 20 * random01(s.seed)) * MINUTE); }
bool isGag(SceneKind kind) { return kind >= SceneKind::Drop; }  // includes the treats and the cleaning
bool isTreat(SceneKind kind) { return kind == SceneKind::Beer || kind == SceneKind::Cake; }

int32_t pauseTicks(Surprises& s) { return static_cast<int32_t>((1 + 2 * random01(s.seed)) * HOUR); }

// Seconds of peace a scene needs before the foreman has to be back at work.
double sceneRoom(SceneKind kind) {
  if (kind == SceneKind::Clean) return 22;
  if (kind == SceneKind::Pigeon) return 16;
  if (kind == SceneKind::Fix) return 19;
  if (isTreat(kind)) return 17;
  if (isGag(kind)) return kind == SceneKind::Drop ? 12 : kind == SceneKind::Doze ? 19 : 14;
  return kind == SceneKind::Cat     ? CAT_ROOM
         : kind == SceneKind::Night ? NIGHT_ROOM
         : kind == SceneKind::Ufo   ? UFO_ROOM
                                    : BREAK_WALK + BREAK_CALL + BREAK_LOWER + BREAK_EAT + BREAK_WARN + BREAK_RAISE;
}

// Digits with a top for the cat to sleep on.
int catBeds(const World& world, int beds[4]) {
  int n = 0;
  for (int d = 0; d < 4; d++)
    if (world.masks[d] & 1) beds[n++] = d;
  return n;
}

// True if the scene can start on this tick and be over before work begins.
bool canPlay(const World& world, SceneKind kind, int longest, int ticksLeft) {
  if (world.scene.kind != SceneKind::None || isRinging(world) || waking(world)) return false;
  if (world.workers.size() > 1 || world.workers.front().check > 0) return false;
  for (const Crew& c : world.crews)
    if (c.active) return false;
  int beds[4];
  if ((kind == SceneKind::Cat || kind == SceneKind::Pigeon) && !catBeds(world, beds)) return false;
  return ticksLeft >= longest + (EARLY + sceneRoom(kind)) * TICKS;
}

Worker* addHelper(World& world, Role role, int side, double target) {
  Worker& w = addWorker(world, role, side, edgeOf(side));
  w.target = target;
  return &w;
}

// --- Dirt: pieces that stay on the wall for long get dirty; one that is swapped is clean. ---
constexpr int DIRTY[4] = {9, 6, 3, 1};  // a digit gets cleaned from this on, by Surprises::cleanliness
constexpr int MAX_DIRT = 3;             // per piece
constexpr double DUST_TIME = 2.6;       // s
constexpr uint8_t PAWS = 1, SPLAT = 3;  // how dirty the cat and the pigeon leave the top of a digit
constexpr double PIGEON_HIGH = 50;      // px
constexpr double FAIL = 2.5, MEND = 3.5, TEST = 1.2;  // s: a piece breaks, is repaired and tried out
constexpr double WIPE_TIME = 1.1, ADMIRE = 2;  // s

void wipe(Surprises& s, int digit, int seg) {
  s.dirt[digit][seg] = 0;
  if (seg == 0) s.marks[digit] = 0;
}

void soil(World& world, int digit, int seg, int amount) {
  uint8_t& dirt = world.surprises->dirt[digit][seg];
  if (world.masks[digit] >> seg & 1) dirt = std::min(MAX_DIRT, dirt + amount);
}

void soilTop(World& world, int digit, uint8_t mark) {  // paw prints or worse
  soil(world, digit, 0, mark);
  world.surprises->marks[digit] = std::max(world.surprises->marks[digit], mark);
}

void stepDirt(World& world, bool rest) {
  Surprises& s = *world.surprises;
  if (s.dust.timer >= 0 && (s.dust.timer += DT) >= DUST_TIME) {
    soil(world, s.dust.target / 7, s.dust.target % 7, 1);
    s.dust.timer = -1;
  }
  if (world.tick % TICKS) return;
  for (int i = 0; i < 28; i++)
    if (!(world.masks[i / 7] >> i % 7 & 1)) wipe(s, i / 7, i % 7);
  if (!rest && world.tick % (2 * MINUTE) == 0) s.dusty = true;
}

int dirtiest(const World& world, int& digit) {  // returns how dirty it is
  int most = 0;
  digit = 1;
  for (int d = 0; d < 4; d++) {
    int sum = 0;
    for (int dirt : world.surprises->dirt[d]) sum += dirt;
    if (sum <= most) continue;
    most = sum;
    digit = d;
  }
  return most;
}

int nextWipe(const World& world, int digit) {  // segment, or -1 if all are clean
  for (int s : {0, 5, 1, 6, 4, 2, 3})          // from top to bottom
    if (world.surprises->dirt[digit][s] && world.masks[digit] >> s & 1) return s;
  return -1;
}

int nextDirty(const World& world, int from, int step) {  // digit, or -1
  for (int d = from; d >= 0 && d < 4; d += step)
    if (nextWipe(world, d) >= 0) return d;
  return -1;
}

double cleanTime(const World& world, int digit, double x) {  // seconds for a digit, coming from x
  const int cy = SEGMENTS[nextWipe(world, digit)].cy;
  int spots = 0;
  for (int dirt : world.surprises->dirt[digit]) spots += dirt > 0;
  return std::fabs(DIGIT_X[digit] + 27 - x) / WALK + 2.0 * (139 - cy) / EXTEND + 2.0 * (125 - cy) / CLIMB + spots * WIPE_TIME + ADMIRE + 1;
}

void startGag(World& world) {
  Scene& s = world.scene;
  s.side = random01(world.surprises->seed) < 0.5 ? -1 : 1;
  if (s.kind == SceneKind::Pigeon) {
    int beds[4];
    const int n = catBeds(world, beds);
    s.digit = beds[static_cast<int>(random01(world.surprises->seed) * n)];
    s.phase = ScenePhase::Glide;
    s.x = edgeOf(s.side);
    s.y = PIGEON_HIGH;
    s.dir = -s.side;
  } else if (s.kind == SceneKind::Clean) {
    const bool enough = dirtiest(world, s.digit) > 0;
    for (int i = 0; i < 28 && !enough; i++) {  // asked for: then there has to be something to do
      const int d = i / 7, k = i % 7;
      if (world.masks[d] >> k & 1 && k % 2 == d % 2) world.surprises->dirt[d][k] = 1 + k % 3;
    }
    world.surprises->cleaning = true;
    s.side = s.digit < 2 ? -1 : 1;
    s.digit = nextDirty(world, s.side < 0 ? 0 : 3, -s.side);  // from there across to the other side
    s.spot = nextWipe(world, s.digit);
    s.phase = ScenePhase::Come;
    s.helper = addHelper(world, Role::Cleaner, s.side, DIGIT_X[s.digit] + 27);
    s.helper->hasLadder = true;
  } else if (isTreat(s.kind)) {
    s.phase = ScenePhase::Bring;
    const int spots[4] = {142, 118, 188, 210};  // the first one pushes the trolley
    for (int i = 0; i < 4; i++) {
      Worker* w = addHelper(world, Role::Guest, spots[i] < 160 ? -1 : 1, spots[i]);
      w->digit = i;
      w->cake = s.kind == SceneKind::Cake;
    }
  } else if (s.kind == SceneKind::Drop) {
    s.phase = ScenePhase::Carry;
    s.helper = addHelper(world, Role::Porter, s.side, s.side < 0 ? 75 : 245);
    s.helper->holding = true;
  } else if (s.kind == SceneKind::Doze) {
    s.phase = ScenePhase::Enter;
    s.helper = addHelper(world, Role::Dozer, s.side, 160);
    s.helper->hasLadder = true;
  } else if (s.kind == SceneKind::Fix) {
    uint32_t& seed = world.surprises->seed;
    s.phase = ScenePhase::Fail;
    s.digit = static_cast<int>(random01(seed) * 4);
    int lit[7], n = 0;
    for (int k = 0; k < 7; k++)
      if (world.masks[s.digit] >> k & 1) lit[n++] = k;
    s.spot = lit[static_cast<int>(random01(seed) * n)];
    s.side = s.digit < 2 ? -1 : 1;
    s.loose = world.surprises->loose;
    world.surprises->loose = !s.loose;
    s.helper = addHelper(world, Role::Fixer, s.side, 0);
    s.helper->target = s.helper->x;  // he is called once it is broken
    s.helper->hasLadder = true;
  } else if (s.kind == SceneKind::Dance) {
    s.phase = ScenePhase::Gather;
    const int spots[6] = {34, 80, 126, 194, 240, 286};
    for (int i = 0; i < 6; i++) addHelper(world, Role::Dancer, spots[i] < 160 ? -1 : 1, spots[i])->digit = i;
  } else {
    s.phase = ScenePhase::Cloud;
    const int spots[3] = {60, 262, 170};  // the last one has bad luck
    for (int i = 0; i < 3; i++) {
      s.helper = addHelper(world, Role::Walker, spots[i] < 160 ? -1 : 1, spots[i]);
      s.helper->digit = i;
    }
  }
}

void startScene(World& world, SceneKind kind) {
  Scene& s = world.scene;
  s = Scene();
  s.kind = kind;
  if (kind == SceneKind::Break) {
    s.beam = BEAM_TOP;
    return;
  }
  if (isGag(kind)) {
    startGag(world);
    return;
  }
  if (kind == SceneKind::Night) {
    s.phase = ScenePhase::Flicker;
    return;
  }
  if (kind == SceneKind::Ufo) {  // comes for the foreman, while a colleague looks on
    const double x = std::max(world.workers.front().x, 48.0);  // not in front of his office
    const int side = x < 160 ? 1 : -1;
    s.phase = ScenePhase::Arrive;
    s.helper = addHelper(world, Role::Witness, side, x + side * 40);
    s.x = s.fromX = 370;
    s.y = s.fromY = UFO_FAR;
    s.toX = x;
    s.toY = UFO_HOVER;
    return;
  }
  uint32_t& seed = world.surprises->seed;
  int beds[4];
  const int n = catBeds(world, beds);
  // Every other time the last digit, if it has a top: the next change will chase the cat away
  const bool doomed = beds[n - 1] == 3 && random01(seed) < 0.5;
  s.digit = doomed ? 3 : beds[static_cast<int>(random01(seed) * n)];
  s.side = s.digit < 2 ? -1 : 1;
  s.nap = doomed ? 60 : NAP_MIN + random01(seed) * (NAP_MAX - NAP_MIN);
  s.x = edgeOf(s.side);
  s.y = FLOOR_Y;
  s.dir = -s.side;
}

void stepSurprises(World& world, int longest, int ticksLeft) {
  if (!world.surprises) return;
  Surprises& s = *world.surprises;
  const bool rest = resting(world);
  if (s.wait > 0 && !rest) s.wait--;
  if (s.gagWait > 0) s.gagWait--;
  if (world.tick % HOUR == 0) {
    const int hour = world.tick / HOUR;
    if (s.birthday && hour >= 8 && hour <= 20) s.treat = SceneKind::Cake;
    else if (world.weekday == 5 && hour >= 16 && hour <= 18) s.treat = SceneKind::Beer;
  }
  stepDirt(world, rest);
  int digit;
  const int sum = dirtiest(world, digit);
  if (!sum) s.cleaning = false;
  const bool dirty = !rest && (s.cleaning || sum >= DIRTY[s.cleanliness]);
  const bool due = s.wait < 0 || (s.wait == 0 && !rest);
  if (!due && s.gagWait > 0 && s.wanted == SceneKind::None && s.treat == SceneKind::None && !dirty) return;
  if (s.lastGag == SceneKind::Dance && world.weather.kind >= WeatherKind::Rain) s.lastGag = SceneKind::Rain;  // no shower gag in real rain
  const SceneKind kind = s.wanted != SceneKind::None ? s.wanted
                         : s.treat != SceneKind::None ? s.treat
                         : due  ? static_cast<SceneKind>(static_cast<int>(s.last) % 4 + 1)
                         : s.gagWait > 0 ? SceneKind::Clean  // comes last: only when nothing else is due
                         : rest ? SceneKind::Doze
                                : static_cast<SceneKind>((static_cast<int>(s.lastGag) - 4) % 6 + 5);
  if (!canPlay(world, kind, longest, ticksLeft)) return;
  startScene(world, kind);
  s.wanted = SceneKind::None;
  if (isTreat(kind)) {
    s.treat = SceneKind::None;
  } else if (kind == SceneKind::Clean) {
    // comes on its own, the others keep their turns
  } else if (isGag(kind)) {
    if (!rest) s.lastGag = kind;
    s.gagWait = gagPause(s);
  } else {
    s.last = kind;
    s.wait = pauseTicks(s);
  }
}

void setPhase(Scene& s, ScenePhase phase) {
  s.phase = phase;
  s.timer = 0;
}

Worker* findRole(World& world, Role role, int digit = 0) {
  for (Worker& w : world.workers)
    if (w.role == role && w.digit == digit) return &w;
  return nullptr;
}

void endGag(World& world) {
  if (world.scene.kind == SceneKind::Drop && world.scene.phase != ScenePhase::Carry) {  // nobody leaves the piece lying around
    Worker* tidier = findRole(world, Role::Tidier);
    (tidier ? tidier : world.scene.helper)->holding = true;
  }
  for (Worker& w : world.workers) {
    if (w.role >= Role::Porter) {
      w.phase = Phase::Leave;
      w.ladder = 0;
    }
    if (w.role != Role::Banger) w.hop = 0;
  }
  world.scene = Scene();
}

double jumpHeight(double beats, double height) {
  const double p = std::fmod(beats, 1);
  return height * 4 * p * (1 - p);
}

// A pigeon lands on a digit, leaves something behind and is chased away by the foreman.
int pigeonStand(const Scene& s) { return DIGIT_X[s.digit] + 27 - s.side * 24; }

void stepPigeon(World& world, bool busy, double dt) {
  Scene& s = world.scene;
  const int perch = DIGIT_Y + SEGMENTS[0].cy - 5, centre = DIGIT_X[s.digit] + 27;
  const auto flit = [&] {
    s.fromX = s.x;
    s.fromY = s.y;
    s.dir = -s.side;
    setPhase(s, ScenePhase::Flit);
  };
  s.timer += dt;
  if (busy && s.phase != ScenePhase::Flit) flit();
  switch (s.phase) {
    case ScenePhase::Glide: {
      const double p = std::min(1.0, s.timer / 1.8), from = edgeOf(s.side);
      s.x = from + (centre - from) * p;
      s.y = PIGEON_HIGH + (perch - PIGEON_HIGH) * p * p;
      if (p == 1) setPhase(s, ScenePhase::Sit);
      break;
    }
    case ScenePhase::Sit:
      s.dir = static_cast<int>(s.timer / 0.8) % 2 ? s.side : -s.side;
      if (s.timer < 2.4) break;
      soilTop(world, s.digit, SPLAT);
      setPhase(s, ScenePhase::Splat);
      break;
    case ScenePhase::Splat:
      if (s.timer >= 1) setPhase(s, ScenePhase::Shoo);
      break;
    case ScenePhase::Shoo:
      if (world.workers.front().x != pigeonStand(s)) s.timer = 0;
      else if (s.timer >= 1.4) flit();
      break;
    default: {
      const double p = std::min(1.0, s.timer / 1.4), to = edgeOf(-s.side);
      s.x = s.fromX + (to - s.fromX) * p;
      s.y = s.fromY - 50 * p;
      if (p == 1) s = Scene();
      break;
    }
  }
}

// Where the foreman watches a repair: across the ladder from the toolbox
double fixStand(const Scene& s) { return DIGIT_X[s.digit] + SEGMENTS[s.spot].ladder - s.side * 26; }

void stepGag(World& world, bool busy, int spare, double dt) {  // spare: ticks until the foreman is needed
  Scene& s = world.scene;
  Worker& w = s.helper ? *s.helper : world.workers.front();
  Worker& foreman = world.workers.front();
  const auto jumpOff = [&] {
    w.phase = Phase::Shift;
    w.ladder = 0;
    s.fromX = w.x;
    s.fromY = w.y;
    setPhase(s, ScenePhase::Jump);
  };
  s.timer += dt;
  if (busy && s.phase != ScenePhase::Jump) {
    if ((s.kind != SceneKind::Doze && s.kind != SceneKind::Clean && s.kind != SceneKind::Fix) || w.y == FLOOR_Y) {
      endGag(world);
      return;
    }
    jumpOff();
  }
  switch (s.phase) {
    // A worker drops the piece he carries on his foot. Two medics take him away, another one clears up.
    case ScenePhase::Carry:
      if (w.x != w.target) break;
      w.holding = false;
      s.x = w.x;
      setPhase(s, ScenePhase::Fall);
      break;
    case ScenePhase::Fall:
      if (s.timer >= 0.25) setPhase(s, ScenePhase::Ouch);
      break;
    case ScenePhase::Ouch:
      w.hop = jumpHeight(s.timer * 3, 5);
      w.x = w.target = s.x + s.side * BACK_OFF * std::min(1.0, s.timer / OUCH);  // on one leg, away from the piece
      if (s.timer < OUCH) break;
      w.hop = 0;
      for (int k = 0; k < 2; k++) {  // the first one walks behind, and in front on the way back
        Worker* medic = addHelper(world, Role::Medic, s.side, w.x + s.side * (18 - 36 * k));
        if (!k) medic->x += s.side * 36;
        medic->digit = k;
      }
      setPhase(s, ScenePhase::Hurt);
      break;
    case ScenePhase::Hurt: {  // sits on the ground until the stretcher is there
      Worker* medic = findRole(world, Role::Medic, 1);
      if (medic->x != medic->target) break;
      medic->load = 1;
      w.hidden = true;  // drawn with the stretcher from now on
      addHelper(world, Role::Tidier, -s.side, s.x - s.side * 18);
      setPhase(s, ScenePhase::Load);
      break;
    }
    case ScenePhase::Load:
      if (s.timer < LOAD) break;
      for (Worker& m : world.workers)
        if (m.role == Role::Medic || &m == &w) m.phase = Phase::Leave;
      setPhase(s, ScenePhase::Pick);
      break;
    case ScenePhase::Pick: {
      Worker* tidier = findRole(world, Role::Tidier);
      if (tidier->x != tidier->target) s.timer = 0;
      if (s.timer < 0.6) break;
      tidier->side = s.side;  // after the others
      endGag(world);
      break;
    }

    // One climbs onto the colon for a nap, until the foreman finds him.
    case ScenePhase::Enter:
      if (w.x == w.target) setPhase(s, ScenePhase::Ladder);
      break;
    case ScenePhase::Ladder: {
      const double full = FLOOR_Y - COLON_TOP + 14;
      w.ladder = approach(w.ladder, full, EXTEND * dt);
      if (w.ladder != full) break;
      w.phase = Phase::Up;
      setPhase(s, ScenePhase::Climb);
      break;
    }
    case ScenePhase::Climb:
      w.y = approach(w.y, COLON_TOP, CLIMB * dt);
      if (w.y != COLON_TOP) break;
      w.phase = Phase::Shift;
      setPhase(s, ScenePhase::Nap);
      break;
    case ScenePhase::Nap:
      w.ladder = approach(w.ladder, 0, EXTEND * dt);
      if (s.timer >= DOZE) setPhase(s, ScenePhase::Caught);
      break;
    case ScenePhase::Caught:
      if (foreman.x != 160 - s.side * 22) s.timer = 0;
      else if (s.timer >= 1.2) jumpOff();
      break;
    case ScenePhase::Jump: {
      const double p = std::min(1.0, s.timer / 0.5);
      w.x = s.fromX + s.side * 16 * p;
      w.y = s.fromY + (FLOOR_Y - s.fromY) * p - 40 * p * (1 - p);
      if (p < 1) break;
      w.y = FLOOR_Y;
      endGag(world);
      break;
    }

    // A piece flickers and goes dark, or comes loose. Somebody with a toolbox repairs it while the foreman watches.
    case ScenePhase::Fail:
      if (s.timer < FAIL) break;
      w.target = DIGIT_X[s.digit] + SEGMENTS[s.spot].ladder;
      setPhase(s, ScenePhase::Hurry);
      break;
    case ScenePhase::Hurry:
      if (w.x == w.target) setPhase(s, ScenePhase::Rig);
      break;
    case ScenePhase::Rig: {
      const double full = FLOOR_Y - DIGIT_Y - SEGMENTS[s.spot].cy + 2;
      w.ladder = approach(w.ladder, full, EXTEND * dt);
      if (w.ladder != full) break;
      w.phase = Phase::Up;
      setPhase(s, ScenePhase::Mount);
      break;
    }
    case ScenePhase::Mount: {
      const double y = DIGIT_Y + SEGMENTS[s.spot].cy + 12;
      w.y = approach(w.y, y, CLIMB * dt);
      if (w.y != y) break;
      w.phase = Phase::Work;
      w.timer = 0;
      if (SEGMENTS[s.spot].vertical) w.dir = SEGMENTS[s.spot].cx < 27 ? -1 : 1;
      setPhase(s, ScenePhase::Mend);
      break;
    }
    case ScenePhase::Mend:
      w.timer += dt;
      if (s.timer < MEND) break;
      w.phase = Phase::Shift;
      setPhase(s, ScenePhase::Test);
      break;
    case ScenePhase::Test:
      if (s.timer < TEST) break;
      w.phase = Phase::Down;
      setPhase(s, ScenePhase::Stow);
      break;
    case ScenePhase::Stow:
      w.y = approach(w.y, FLOOR_Y, CLIMB * dt);
      if (w.y != FLOOR_Y) break;
      w.phase = Phase::Shift;
      w.ladder = approach(w.ladder, 0, EXTEND * dt);
      if (w.ladder != 0) break;
      if (foreman.x == fixStand(s)) foreman.check = CHECK_TIME;  // ticks it off
      endGag(world);
      break;

    // The colon turns into a disco light.
    case ScenePhase::Gather:
      if (s.timer >= 2) setPhase(s, ScenePhase::Dance);
      break;
    case ScenePhase::Dance:
      for (Worker& d : world.workers) {
        if (d.role != Role::Dancer && d.role != Role::Foreman) continue;
        d.dir = (static_cast<int>(s.timer * 2) + (d.role == Role::Dancer ? d.digit : 0)) % 2 ? 1 : -1;
        d.hop = jumpHeight(s.timer * 2, 4);
      }
      if (s.timer >= DANCE) endGag(world);
      break;

    // The cleaner puts up his ladder and wipes all dirty pieces of a digit, from top to bottom.
    case ScenePhase::Come:
      if (w.x == w.target) setPhase(s, ScenePhase::Set);
      break;
    case ScenePhase::Set: {
      const double full = FLOOR_Y - DIGIT_Y - SEGMENTS[s.spot].cy + 2;
      w.ladder = approach(w.ladder, full, EXTEND * dt);
      if (w.ladder != full) break;
      w.phase = Phase::Up;
      setPhase(s, ScenePhase::Scrub);
      break;
    }
    case ScenePhase::Scrub: {
      const double y = DIGIT_Y + SEGMENTS[s.spot].cy + 12;
      if (w.y != y) {
        w.y = approach(w.y, y, CLIMB * dt);
        w.timer = 0;
        break;
      }
      w.phase = Phase::Work;
      w.dir = SEGMENTS[s.spot].cx < 27 ? -1 : 1;
      w.timer += dt;
      if (w.timer < WIPE_TIME) break;
      wipe(*world.surprises, s.digit, s.spot);
      w.timer = 0;
      w.phase = Phase::Down;
      s.spot = nextWipe(world, s.digit);
      if (s.spot < 0) setPhase(s, ScenePhase::Pack);
      break;
    }
    case ScenePhase::Pack: {
      w.y = approach(w.y, FLOOR_Y, CLIMB * dt);
      if (w.y != FLOOR_Y) break;
      w.phase = Phase::Shift;
      w.ladder = approach(w.ladder, 0, EXTEND * dt);
      if (w.ladder != 0) break;
      const int next = nextDirty(world, s.digit - s.side, -s.side);
      if (next >= 0 && spare >= cleanTime(world, next, w.x) * TICKS) {
        s.digit = next;
        s.spot = nextWipe(world, next);
        w.target = DIGIT_X[next] + 27;
        setPhase(s, ScenePhase::Come);
      } else if (s.timer >= ADMIRE) {  // a look at the sparkling digit
        world.surprises->cleaning = next >= 0;  // the rest in the next minute
        w.side = s.digit < 2 ? -1 : 1;
        endGag(world);
      }
      break;
    }

    // Beer for the weekend, or a birthday cake.
    case ScenePhase::Bring:
      if (s.timer >= BRING) setPhase(s, ScenePhase::Toast);
      break;
    case ScenePhase::Toast:
      if (s.kind == SceneKind::Cake)
        for (Worker& g : world.workers)
          if (g.role == Role::Guest || g.role == Role::Foreman)
            g.hop = jumpHeight(s.timer * 1.5 + (g.role == Role::Guest ? g.digit * 0.25 : 0.4), 4);
      if (s.timer < TOAST) break;
      for (Worker& g : world.workers) g.hop = 0;
      setPhase(s, ScenePhase::Treat);
      break;
    case ScenePhase::Treat:
      if (s.timer >= TREAT) endGag(world);
      break;

    // Umbrellas up; lightning strikes one of them.
    case ScenePhase::Cloud:
      if (s.timer >= 2) setPhase(s, ScenePhase::Rain);
      break;
    case ScenePhase::Rain:
      if (s.timer >= STRIKE) {  // it throws him into the air, then he sits there dazed
        const double p = std::min(1.0, (s.timer - STRIKE) / ZAP);
        w.sooty = true;
        w.hop = 28 * p * (1 - p);
      }
      if (s.timer >= SHOWER) setPhase(s, ScenePhase::Clear);
      break;
    case ScenePhase::Clear:
      if (s.timer >= 1.5) endGag(world);
      break;
    default:
      break;
  }
}

// Everybody sits down on a steel beam for a snack.
void stepBreak(World& world, bool busy, double dt) {
  Scene& s = world.scene;
  const Worker& foreman = world.workers.front();
  if (busy && s.phase != ScenePhase::Raise) setPhase(s, ScenePhase::Raise);
  s.timer += dt;
  switch (s.phase) {
    case ScenePhase::Walk:
      if (foreman.x == BREAK_STAND && !foreman.moving) setPhase(s, ScenePhase::Call);
      break;
    case ScenePhase::Call:
      if (s.timer >= BREAK_CALL) setPhase(s, ScenePhase::Lower);
      break;
    case ScenePhase::Lower:
      s.beam = approach(s.beam, BEAM_Y, (BEAM_Y - BEAM_TOP) / BREAK_LOWER * dt);
      if (s.beam == BEAM_Y) setPhase(s, ScenePhase::Eat);
      break;
    case ScenePhase::Eat:
      if (s.timer >= BREAK_EAT) setPhase(s, ScenePhase::Warn);
      break;
    case ScenePhase::Warn:
      if (s.timer >= BREAK_WARN) setPhase(s, ScenePhase::Raise);
      break;
    case ScenePhase::Raise:
      s.beam = approach(s.beam, BEAM_TOP, (BEAM_Y - BEAM_TOP) / BREAK_RAISE * dt);
      if (s.beam == BEAM_TOP) s = Scene();
      break;
    default:
      break;
  }
}

// Height of the next lit bar above y that a cat can jump to on this digit; y itself at the top.
double nextPerch(const World& world, int digit, double y) {
  for (int seg : {3, 6, 0}) {
    const int top = DIGIT_Y + SEGMENTS[seg].cy - 5;
    if (world.masks[digit] >> seg & 1 && top < y) return top;
  }
  return y;
}

void catLeap(Scene& s, double x, double y, ScenePhase phase) {
  s.fromX = s.x;
  s.fromY = s.y;
  s.toX = x;
  s.toY = y;
  s.leap = 0;
  s.dir = x < s.x ? -1 : 1;
  setPhase(s, phase);
}

// A cat naps on a digit until it is lured down with a fish, or until its bed is taken apart.
void stepCat(World& world, double dt) {
  Scene& s = world.scene;
  const int centre = DIGIT_X[s.digit] + 27;
  const double edge = edgeOf(s.side);
  s.moving = false;
  s.timer += dt;

  const Crew& crew = world.crews[s.digit];
  const bool calm = s.phase == ScenePhase::Walk || s.phase == ScenePhase::Perch || s.phase == ScenePhase::Sleep ||
                    s.phase == ScenePhase::Awake;
  const bool noise = isRinging(world) || (crew.active &&
      ((crew.rigger ? crew.rigger->y > CRANE_TOP : !crew.climber) || (crew.climber && (crew.job > 0 || crew.climber->phase != Phase::Shift))));
  if (calm && (noise || !(world.masks[s.digit] & 1))) {
    if (s.helper) s.helper->phase = Phase::Leave;
    s.helper = nullptr;
    setPhase(s, s.y == FLOOR_Y ? ScenePhase::Run : ScenePhase::Startled);
  }

  switch (s.phase) {
    case ScenePhase::Walk:
      if (walkTo(s, centre + s.side * 34, dt * 0.6))
        catLeap(s, centre + s.side * 10, nextPerch(world, s.digit, s.y), ScenePhase::Up);
      break;
    case ScenePhase::Up:
    case ScenePhase::Down:
    case ScenePhase::Off: {
      const bool up = s.phase == ScenePhase::Up;
      s.leap = std::min(1.0, s.leap + dt / (up ? 0.55 : 0.7));
      const double p = s.leap;
      s.x = s.fromX + (s.toX - s.fromX) * p;
      s.y = s.fromY + (s.toY - s.fromY) * p - (up ? 56 : 72) * p * (1 - p);
      if (p < 1) break;
      s.x = s.toX;
      s.y = s.toY;
      if (up && nextPerch(world, s.digit, s.y) == s.y) soilTop(world, s.digit, PAWS);  // it has been through the mud
      setPhase(s, up ? ScenePhase::Perch : s.phase == ScenePhase::Down ? ScenePhase::Follow : ScenePhase::Sulk);
      break;
    }
    case ScenePhase::Perch: {
      if (s.timer < 0.4) break;
      const double up = nextPerch(world, s.digit, s.y);
      if (up < s.y) catLeap(s, s.x < centre ? centre + 10 : centre - 10, up, ScenePhase::Up);
      else if (s.x != centre) walkTo(s, centre, dt * 0.4);
      else if (s.timer > 2) setPhase(s, ScenePhase::Sleep);
      break;
    }
    case ScenePhase::Sleep:
      if (s.timer < s.nap) break;
      s.helper = addHelper(world, Role::Lurer, s.side, centre + s.side * 40);
      setPhase(s, ScenePhase::Awake);
      break;
    case ScenePhase::Awake:  // the fish has to be in place for a while before the cat gives in
      s.dir = s.side;
      if (s.helper->x != s.helper->target) {
        s.timer = 0;
      } else if (s.timer >= LURE_TIME) {
        s.helper->phase = Phase::Leave;
        s.helper = nullptr;
        catLeap(s, centre + s.side * 24, FLOOR_Y, ScenePhase::Down);
      }
      break;
    case ScenePhase::Startled:
      if (s.timer >= 0.4) catLeap(s, centre + s.side * 46, FLOOR_Y, ScenePhase::Off);
      break;
    case ScenePhase::Sulk:  // one offended look back
      s.dir = -s.side;
      if (s.timer >= 0.8) setPhase(s, ScenePhase::Run);
      break;
    case ScenePhase::Follow:
    case ScenePhase::Run:
      if (walkTo(s, edge, s.phase == ScenePhase::Run ? dt * 1.7 : dt)) {
        s = Scene();
        return;
      }
      break;
    default:
      break;
  }
  s.anim = s.moving ? s.anim + dt : 0;
}

// Power cut: helmet lamps search the dark until somebody kicks the generator.
void stepNight(World& world, bool busy, double dt) {
  Scene& s = world.scene;
  s.timer += dt;
  if (busy || (s.phase == ScenePhase::Relight && s.timer >= NIGHT_RELIGHT)) {  // lights on, everybody out
    for (Worker& w : world.workers)
      if (w.role == Role::Searcher || w.role == Role::Kicker) w.phase = Phase::Leave;
    s = Scene();
    return;
  }
  if (s.phase == ScenePhase::Flicker && s.timer >= NIGHT_FLICKER) {
    addHelper(world, Role::Searcher, -1, 70);
    addHelper(world, Role::Searcher, 1, 240);
    setPhase(s, ScenePhase::Dark);
  } else if (s.phase == ScenePhase::Dark) {
    if (!s.helper && s.timer >= NIGHT_SEARCH) s.helper = addHelper(world, Role::Kicker, -1, 138);
    else if (s.helper && s.helper->x == s.helper->target) setPhase(s, ScenePhase::Kick);
  } else if (s.phase == ScenePhase::Kick && s.timer >= NIGHT_KICK) {
    setPhase(s, ScenePhase::Relight);
  }
}

void stepSearcher(World& world, Worker& w, double dt) {  // look around, then somewhere else
  if (w.timer > 0) {
    w.timer -= dt;
    return;
  }
  if (!walkTo(w, w.target, dt * 0.8)) return;
  w.timer = 0.4 + random01(world.seed) * 0.6;
  w.dir = -w.dir;
  w.target = std::floor(30 + random01(world.seed) * 260 + 0.5);
}

void flyTo(Scene& s, double x, double y, ScenePhase phase) {
  s.fromX = s.x;
  s.fromY = s.y;
  s.toX = x;
  s.toY = y;
  setPhase(s, phase);
}

bool fly(Scene& s, double seconds) {  // true on arrival
  const double p = std::min(1.0, s.timer / seconds);
  s.x = s.fromX + (s.toX - s.fromX) * p;
  s.y = s.fromY + (s.toY - s.fromY) * p;
  return p == 1;
}

// True while the UFO has the foreman, or he is busy staring at it.
bool heldByUfo(const World& world, const Worker& foreman) {
  const Scene& s = world.scene;
  return s.kind == SceneKind::Ufo && (s.phase != ScenePhase::Flee || foreman.y < FLOOR_Y);
}

// A UFO takes the foreman away and brings him back in the next minute.
void stepUfo(World& world, bool busy, const BigJob& job, int ticksLeft, double dt) {
  Scene& s = world.scene;
  Worker& foreman = world.workers.front();
  const auto dismiss = [&s] {
    if (s.helper) s.helper->phase = Phase::Leave;
    s.helper = nullptr;
  };
  s.timer += dt;
  if (s.phase != ScenePhase::Flee && (isRinging(world) || (busy && s.phase != ScenePhase::Away))) {  // needed at once
    dismiss();
    if (foreman.hidden) {  // walks in from the side
      foreman.hidden = false;
      foreman.x = edgeOf(foreman.x < 160 ? -1 : 1);
      foreman.y = FLOOR_Y;
    }
    flyTo(s, -50, UFO_FAR, ScenePhase::Flee);
  }
  switch (s.phase) {
    case ScenePhase::Arrive:
      s.helper->lookUp = true;
      if (fly(s, UFO_FLY)) setPhase(s, ScenePhase::Lift);
      break;
    case ScenePhase::Lift:
      s.helper->lookUp = true;
      if (s.timer < 0.6) break;
      foreman.y = approach(foreman.y, UFO_HATCH, UFO_TOW * dt);
      if (foreman.y > UFO_HATCH) break;
      foreman.hidden = true;
      flyTo(s, -50, UFO_FAR, ScenePhase::Gone);
      break;
    case ScenePhase::Gone:  // the witness shrugs
      s.helper->lookUp = false;
      if (!fly(s, UFO_OFF)) break;
      dismiss();
      s.minute = world.tick / MINUTE;
      setPhase(s, ScenePhase::Away);
      break;
    case ScenePhase::Away: {  // the crew manages without him
      bool working = false;
      for (const Crew& c : world.crews) working |= c.active;
      if (world.tick / MINUTE == s.minute || working) break;
      if (ticksLeft < job.ticks + (EARLY + UFO_BACK_ROOM) * TICKS) break;
      s.x = 370;
      flyTo(s, foreman.x, UFO_HOVER, ScenePhase::Return);
      break;
    }
    case ScenePhase::Return:
      if (!fly(s, UFO_FLY)) break;
      foreman.hidden = false;
      foreman.dizzy = UFO_DIZZY;
      setPhase(s, ScenePhase::Unload);
      break;
    case ScenePhase::Unload:
      foreman.y = approach(foreman.y, UFO_FALL, UFO_TOW * dt);
      if (foreman.y == UFO_FALL) flyTo(s, -50, UFO_FAR, ScenePhase::Drop);
      break;
    case ScenePhase::Drop:
    case ScenePhase::Flee:
      foreman.y = approach(foreman.y, FLOOR_Y, 220 * dt);
      if (fly(s, UFO_OFF) && foreman.y == FLOOR_Y) s = Scene();
      break;
    default:
      break;
  }
}

// The digit the foreman supervises: the biggest upcoming change, or a repair. -1 if none.
int foremanSite(const World& world, const BigJob& job, int ticksLeft) {
  if (ticksLeft <= job.ticks + EARLY * TICKS) return job.digit;
  for (int d = 0; d < 4; d++)
    if (world.crews[d].active && world.crews[d].late) return d;
  return -1;
}

void stepForeman(World& world, Worker& w, int site, const int next[4], double dt) {
  const bool inside = w.inside;
  const int plan = w.plan;
  w.lookUp = w.inside = false;  // whatever comes up, he storms out
  w.plan = 0;
  if (w.dizzy > 0) w.dizzy -= dt;
  if (heldByUfo(world, w)) {
    if (world.scene.phase == ScenePhase::Arrive) w.lookUp = walkTo(w, world.scene.toX, dt);
    w.timer = 1;
    w.target = w.x;
    return;
  }
  if (w.check > 0) {  // ticking off the job: stand still
    w.check -= dt;
    w.timer = 1;
    return;
  }
  if (isRinging(world)) {  // blow the whistle, centre stage
    if (walkTo(w, 160, dt)) w.dir = world.alarm->ticks / TICKS % 2 ? 1 : -1;
    w.timer = 1;
    return;
  }
  if (site >= 0) {
    const Crew& crew = world.crews[site];
    const uint8_t goal = DIGIT_MASK[next[site]];
    if (!crew.active && world.masks[site] == goal) return;
    int seg = 0;
    if (crew.active) {
      if (crew.job < crew.jobCount) seg = crew.jobs[crew.job].seg;
    } else {
      Job plan[7];
      if (planJobs(world.masks[site], goal, LADDER_SEGS, plan)) seg = plan[0].seg;
    }
    const int side = site < 2 ? -1 : 1;
    if (walkTo(w, DIGIT_X[site] + SEGMENTS[seg].ladder - side * 26, dt)) {
      w.dir = side;
      w.lookUp = crew.active && ((crew.climber && crew.climber->y < FLOOR_Y - 12) || (crew.rigger && crew.rigger->y > CRANE_TOP));
    }
    w.timer = 1;
    w.target = w.x;
    return;
  }
  const Scene& scene = world.scene;
  if (scene.kind == SceneKind::Rain && scene.helper->sooty) {  // stops in his tracks and stares at him, not too close
    const Worker& man = *scene.helper;
    const int side = w.x < man.x ? -1 : 1;
    const double p = std::min(1.0, (scene.timer - STRIKE) / 0.3);
    if (std::fabs(w.x - man.x) < SHOCK) walkTo(w, man.x + side * SHOCK, dt);
    w.dir = -side;
    w.hop = scene.phase == ScenePhase::Rain ? 24 * p * (1 - p) : 0;
    w.timer = 1;
    w.target = w.x;
    return;
  }
  if (scene.phase == ScenePhase::Caught || scene.phase == ScenePhase::Jump) {  // wake him up
    if (walkTo(w, 160 - scene.side * 22, dt)) {
      w.dir = scene.side;
      w.lookUp = true;
    }
    w.timer = 1;
    w.target = w.x;
    return;
  }
  if (scene.phase == ScenePhase::Splat || scene.phase == ScenePhase::Shoo) {  // shoo!
    if (walkTo(w, pigeonStand(scene), dt * 1.3)) {
      w.dir = scene.side;
      w.lookUp = true;
    }
    w.timer = 1;
    w.target = w.x;
    return;
  }
  if (scene.kind == SceneKind::Fix) {  // what has happened here?
    if (walkTo(w, fixStand(scene), dt * 1.3)) {
      w.dir = scene.side;
      w.lookUp = true;
    }
    w.timer = 1;
    w.target = w.x;
    return;
  }
  if (isTreat(scene.kind)) {
    if (walkTo(w, 94, dt * 1.6)) w.dir = 1;
    w.timer = 1;
    w.target = w.x;
    return;
  }
  if (scene.kind == SceneKind::Dance) {
    walkTo(w, 160, dt * 1.6);
    w.timer = 1;
    w.target = w.x;
    return;
  }
  if (world.scene.kind == SceneKind::Break) {  // stand by the beam
    if (walkTo(w, BREAK_STAND, dt)) w.dir = 1;
    w.timer = 1;
    w.target = w.x;
    return;
  }
  if (scene.kind == SceneKind::Night) {  // where has the light gone?
    w.lookUp = walkTo(w, 100, dt);
    w.timer = 1;
    return;
  }
  // Nothing to do: sometimes a round to inspect a digit, then into the office
  if (inside) {
    w.inside = true;
    return;
  }
  w.plan = plan;
  if (w.timer > 0) {
    w.timer -= dt;
    w.lookUp = plan == 2;
    return;
  }
  if (plan == 0 && !resting(world) && world.weather.kind < WeatherKind::Rain && random01(world.seed) < 0.4) {
    w.plan = 1;
    w.target = DIGIT_X[static_cast<int>(random01(world.seed) * 4)] + 27;
  } else if (plan == 0 || plan == 2) {
    w.plan = 3;
    w.target = DOOR;
  }
  if (!walkTo(w, w.target, dt * (w.plan == 1 ? 0.6 : 0.8))) return;
  if (w.plan == 1) {
    w.plan = 2;
    w.timer = 3;
    return;
  }
  w.plan = 0;
  w.inside = true;
}

void stepBanger(const World& world, Worker& w, double dt) {
  if (!walkTo(w, DIGIT_X[w.digit] + 27, dt * 1.6)) return;
  const double p = ((world.alarm->ticks + (w.digit % 2) * HOP / 2) % HOP) / double(HOP);
  w.hop = 8 * 4 * p * (1 - p);
}

Worker* findSleeper(World& world, int digit) {
  for (Worker& w : world.workers)
    if (w.role == Role::Sleeper && w.digit == digit && w.phase != Phase::Leave) return &w;
  return nullptr;
}

// One sleepy worker a minute comes in with a cup of coffee.
void stepWake(World& world) {
  if (!waking(world)) {
    for (Worker& w : world.workers)
      if (w.role == Role::Sleeper) w.phase = Phase::Leave;
    return;
  }
  for (int i = 0; i < 4; i++) {
    const auto& s = SLEEPERS[i];
    if (untilAlarm(world) > WAKE - (i * 60 + 5) * TICKS || findSleeper(world, s.digit)) continue;
    addHelper(world, Role::Sleeper, s.digit < 2 ? -1 : 1, s.x)->digit = s.digit;
  }
}

bool ringsOn(const Alarm& alarm, int weekday) {
  const bool weekend = weekday == 0 || weekday == 6;
  return alarm.repeat == Repeat::Weekdays ? !weekend : alarm.repeat == Repeat::Weekend ? weekend : true;
}

void startRinging(World& world) {
  world.alarm->state = AlarmState::Ringing;
  if (world.alarm->repeat == Repeat::Once) world.alarm->enabled = false;
  world.alarm->ticks = 0;
  for (int d = 0; d < 4; d++) {
    const int side = d < 2 ? -1 : 1;
    if (Worker* sleeper = findSleeper(world, d)) {  // wide awake now
      sleeper->role = Role::Banger;
      sleeper->hop = 0;
      continue;
    }
    addWorker(world, Role::Banger, side, edgeOf(side)).digit = d;
  }
}

void stopRinging(World& world, AlarmState state) {
  world.alarm->state = state;
  for (Worker& w : world.workers) {
    if (w.role != Role::Banger) continue;
    w.phase = Phase::Leave;
    w.hop = 0;
  }
}

void stepAlarm(World& world) {
  if (!world.alarm) return;
  Alarm& a = *world.alarm;
  if (a.state == AlarmState::Ringing && ++a.ticks >= RING_MAX) dismissAlarm(world);
  const bool due = a.enabled && world.tick == a.minute * MINUTE && ringsOn(a, world.weekday);
  const bool again = a.state == AlarmState::Snoozed && world.tick == a.until;
  if (a.state != AlarmState::Ringing && (due || again)) startRinging(world);
}
}  // namespace

const uint8_t DIGIT_MASK[10] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};
const Segment SEGMENTS[7] = {
    {27, 5, false, 27},   // a
    {49, 29, true, 36},   // b
    {49, 77, true, 36},   // c
    {27, 101, false, 27}, // d
    {5, 77, true, 18},    // e
    {5, 29, true, 18},    // f
    {27, 53, false, 27},  // g
};

void digitsOf(int minutes, int out[4]) {
  const int h = minutes / 60, m = minutes % 60;
  out[0] = h / 10;
  out[1] = h % 10;
  out[2] = m / 10;
  out[3] = m % 10;
}

int daysIn(int month) { return month == 2 ? 29 : month == 4 || month == 6 || month == 9 || month == 11 ? 30 : 31; }

bool birthdayNames(const Birthday* list, int year, int month, int day, char* names, size_t size) {
  const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
  const char* found[BIRTHDAYS];
  int count = 0;
  bool any = false;
  for (int i = 0; i < BIRTHDAYS; i++) {
    const Birthday& b = list[i];
    // The 29th of February moves to the 1st of March if need be
    if (!(b.day == day && b.month == month + 1) && !(b.day == 29 && b.month == 2 && !leap && day == 1 && month == 2)) continue;
    any = true;
    if (b.name[0]) found[count++] = b.name;
  }
  names[0] = 0;
  size_t used = 0;
  for (int i = 0; i < count && used < size; i++)
    used += snprintf(names + used, size - used, "%s%s", i == 0 ? "" : i == count - 1 ? " UND " : ", ", found[i]);
  return any;
}

constexpr int REST_FROM = 22, REST_TO = 6;  // hours
bool resting(const World& world) { return world.tick >= REST_FROM * HOUR || world.tick < REST_TO * HOUR; }

WeatherKind weatherKind(int code) {
  if (code <= 1) return WeatherKind::Clear;
  if (code <= 3) return WeatherKind::Cloudy;
  if (code >= 95) return WeatherKind::Thunder;
  if (code == 45 || code == 48) return WeatherKind::Fog;
  return (code >= 71 && code <= 77) || code == 85 || code == 86 ? WeatherKind::Snow : WeatherKind::Rain;
}

void resetWorld(World& world, double seconds) {
  world.timer = nullptr;
  const int minutes = static_cast<int>(seconds / 60);
  int digits[4];
  digitsOf(minutes, digits);
  world.workers.clear();
  for (int d = 0; d < 4; d++) {
    world.crews[d] = Crew();
    world.masks[d] = DIGIT_MASK[digits[d]];
  }
  world.tick = minutes * MINUTE;
  world.seed = 7;
  world.alarm = nullptr;
  world.surprises = nullptr;
  world.scene = Scene();
  addWorker(world, Role::Foreman, -1, 160);
  const int32_t end = static_cast<int32_t>(seconds * TICKS);
  while (world.tick < end) stepWorld(world);
}

void startSurprises(Surprises& s, uint32_t seed) {
  s = Surprises();
  s.seed = seed % 65536;
  s.wait = pauseTicks(s);
  s.last = static_cast<SceneKind>(static_cast<int>(random01(s.seed) * 4) + 1);
  s.gagWait = gagPause(s);
  s.lastGag = static_cast<SceneKind>(static_cast<int>(random01(s.seed) * 6) + 5);
}

Timer::Timer() : man() {
  man.role = Role::Timekeeper;
  man.side = -1;
  man.x = edgeOf(-1);
  man.y = FLOOR_Y;
  man.dir = 1;
}

void startTimer(Timer& t) {
  t.state = TimerState::Running;
  t.left = t.minutes * MINUTE;
  t.ticks = 0;
}
void stopTimer(Timer& t) { t.state = TimerState::Idle; }

static void stepTimer(World& world) {
  if (!world.timer) return;
  Timer& t = *world.timer;
  if (t.state == TimerState::Running && --t.left <= 0) {
    t.left = t.ticks = 0;
    t.state = TimerState::Ringing;
  } else if (t.state == TimerState::Ringing && ++t.ticks >= 3 * MINUTE) {  // it gives up
    stopTimer(t);
  }
  Worker& m = t.man;
  const double beat = t.ticks % 30 / 30.0;
  m.moving = false;
  if (walkTo(m, t.state == TimerState::Idle ? edgeOf(-1) : 64, DT)) m.dir = 1;
  m.anim = m.moving ? m.anim + DT : 0;
  m.hop = t.state == TimerState::Ringing ? 4 * 4 * beat * (1 - beat) : 0;
}

int timerToneAt(int32_t ticks) {
  const int t = ticks % 60;
  return t < 30 && t % 10 < 5 ? 1760 : 0;
}
double timerVolumeAt(int32_t ticks) { return std::min(1.0, 0.4 + ticks / (15.0 * TICKS)); }

void stepWorld(World& world) {
  const int minutes = world.tick / MINUTE;
  const int ticksLeft = MINUTE - world.tick % MINUTE;
  int now[4], next[4];
  digitsOf(minutes, now);
  digitsOf((minutes + 1) % 1440, next);
  bool building = false;  // a crew may break up as it fits the last piece
  for (const Crew& c : world.crews) building = building || (c.active && !c.late);
  for (Worker& w : world.workers) w.moving = false;
  stepAlarm(world);
  stepTimer(world);
  stepWake(world);

  for (int d = 0; d < 4; d++) {
    if (!world.crews[d].active) {
      const uint8_t have = world.masks[d], current = DIGIT_MASK[now[d]], coming = DIGIT_MASK[next[d]];
      if (have != current) {
        startCrew(world, d, current, true, 0, 0);  // the clock was changed: repair at once
      } else if (have != coming) {
        const Lead lead = planLead(d, have, coming);
        const bool late = ticksLeft < lead.ticks;
        if (ticksLeft <= lead.ticks) startCrew(world, d, coming, late, late ? 0 : lead.craneDelay, late ? 0 : lead.ladderDelay);
      }
    }
    if (world.crews[d].active) stepCrew(world, world.crews[d]);
  }

  const BigJob job = biggestJob(now, next);
  const int site = foremanSite(world, job, ticksLeft);
  const bool busy = site >= 0 || isRinging(world);
  stepSurprises(world, job.ticks, ticksLeft);
  for (Worker& w : world.workers) {
    if (w.phase == Phase::Hoist) w.y = approach(w.y, CRANE_TOP, CRANE * DT);
    else if (w.phase == Phase::Leave) walkTo(w, edgeOf(w.side), w.sooty ? DT * 0.5 : DT);  // struck by lightning: staggers
    else if (w.role == Role::Banger) stepBanger(world, w, DT);
    else if (w.role == Role::Porter || w.role == Role::Medic || w.role == Role::Tidier || w.role == Role::Dancer || w.role == Role::Walker || w.role == Role::Guest) {
      const bool porter = w.role == Role::Porter;
      if (walkTo(w, w.target, porter ? DT : w.role == Role::Medic ? DT * 1.5 : DT * 1.6) && !porter) w.dir = -w.side;
    } else if (w.role == Role::Dozer || w.role == Role::Cleaner || w.role == Role::Fixer) {
      if (w.phase == Phase::Up || w.phase == Phase::Down) w.moving = true;
      else if (w.y == FLOOR_Y) walkTo(w, w.target, DT);
    } else if (w.role == Role::Sleeper) {
      if (walkTo(w, w.target, DT * 0.5)) w.dir = w.target < 160 ? 1 : -1;
    }
    else if (w.role == Role::Searcher) stepSearcher(world, w, DT);
    else if (w.role == Role::Lurer || w.role == Role::Kicker || w.role == Role::Witness) {
      if (walkTo(w, w.target, w.role == Role::Witness ? DT * 1.4 : DT)) w.dir = -w.side;
    }
    if (w.role == Role::Foreman) {
      stepForeman(world, w, site, next, DT);
      if (ticksLeft == 1 && !heldByUfo(world, w) && building) {  // the last piece has just gone on, right on time
        w.check = CHECK_TIME;
        w.lookUp = true;
      }
    }
    w.anim = w.moving ? w.anim + DT : 0;
  }
  switch (world.scene.kind) {
    case SceneKind::Break: stepBreak(world, busy, DT); break;
    case SceneKind::Cat: stepCat(world, DT); break;
    case SceneKind::Night: stepNight(world, busy, DT); break;
    case SceneKind::Ufo: stepUfo(world, busy, job, ticksLeft, DT); break;
    case SceneKind::Pigeon: stepPigeon(world, busy, DT); break;
    case SceneKind::None: break;
    default: stepGag(world, busy, ticksLeft - job.ticks - static_cast<int>(EARLY * TICKS), DT); break;
  }
  world.workers.remove_if([](const Worker& w) {
    return (w.phase == Phase::Leave && (w.x <= -OFFSCREEN || w.x >= SCREEN_W + OFFSCREEN)) ||
           (w.phase == Phase::Hoist && w.y == CRANE_TOP);
  });
  world.tick = (world.tick + 1) % DAY;
  if (world.tick == 0) world.weekday = (world.weekday + 1) % 7;
}

bool ringsSoon(const World& world) {
  const Alarm& a = *world.alarm;
  const bool tomorrow = world.tick > a.minute * MINUTE;
  return a.enabled && ringsOn(a, (world.weekday + tomorrow) % 7);
}

double wakeLevel(const World& world) {
  if (world.alarm && world.alarm->state != AlarmState::Idle) return 1;
  return waking(world) ? 1 - untilAlarm(world) / static_cast<double>(WAKE) : 0;
}

void snoozeAlarm(World& world) {
  if (world.alarm->state != AlarmState::Ringing) return;
  world.alarm->until = (world.tick + SNOOZE) % DAY;
  stopRinging(world, AlarmState::Snoozed);
}

void dismissAlarm(World& world) { stopRinging(world, AlarmState::Idle); }

constexpr int TOO_LATE = 30 * 60;  // s
bool resumeAlarm(World& world, double seconds) {
  if (world.alarm->state != AlarmState::Idle || seconds * TICKS > SNOOZE + TICKS || seconds < -TOO_LATE) return false;
  world.alarm->until = (world.tick + std::max(0, static_cast<int>(std::floor(seconds * TICKS)))) % DAY;
  world.alarm->state = AlarmState::Snoozed;  // if it is due, it rings on the next tick
  return true;
}

bool ringMissedAlarm(World& world, double handled) {
  const Alarm& a = *world.alarm;
  const int32_t due = a.minute * MINUTE, late = (world.tick - due + DAY) % DAY;
  const int weekday = world.tick < due ? (world.weekday + 6) % 7 : world.weekday;  // it may have been yesterday
  if (!a.enabled || a.state != AlarmState::Idle || late == 0 || late > TOO_LATE * TICKS || late >= handled * TICKS || !ringsOn(a, weekday)) return false;
  return resumeAlarm(world, 0);
}

double alarmPending(const World& world) {
  const Alarm& a = *world.alarm;
  if (a.state == AlarmState::Idle) return -1;
  return a.state == AlarmState::Ringing ? 0 : (a.until - world.tick + DAY) % DAY / static_cast<double>(TICKS);
}

int alarmToneAt(int32_t ticks) {
  const int note = TUNE[ticks / NOTE_TICKS % 32];
  return note == WHISTLE ? (ticks % 4 < 2 ? 2350 : 2100) : note;
}

double alarmVolumeAt(int32_t ticks) { return std::min(1.0, 0.2 + ticks / (25.0 * TICKS)); }
