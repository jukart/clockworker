#include "scene.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

uint8_t frame[SCREEN_H][ROW_BYTES];

namespace {
enum Color : uint8_t { Wall, WallLine, Lit, Shade, Pale, Sky, Floor, Green, Yellow, Orange, Skin, Black, Vest, Trousers, Brown, Grey };
}
const uint32_t PALETTE[16] = {
    0x14508f, 0x124a86, 0xfff1bd, 0xe0b954, 0xd9f0e4, 0x7fc4f2, 0x0b2f5c, 0x7df06a,
    0xffc72e, 0xd98d12, 0xf2b98a, 0x1a1a26, 0xf0642c, 0x8a9bd8, 0x4a2b1a, 0xc9d4de,
};

namespace {
// 12px wide, facing right
const char* const HEAD[] = {"...YYYYY....", "..YYYYYYY...", "..OOOOOOOOO.", "...SSSSSS...", "...SSSKSS...", "...SSSSSS..."};
const char* const HEAD_UP[] = {"...YYYY.....", "..YYYYYSO...", "..YYYSSKSO..", "..YSSSSSS...", "...SSSSSS...", "...SSSSS...."};
const char* const HEAD_BACK[] = {"...YYYYY....", "..YYYYYYY...", ".OOOOOOOO...", "...SSSSSS...", "...SSSKSS...", "...SSSSSS..."};
const char* const HEAD_SLEEPY[] = {"...YYYYY....", "..YYYYYYY...", "..OOOOOOOOO.", "...SSSSSS...", "...SSKKSS...", "...SSSSSS..."};
const char* const KICKING[] = {"...BBBBB....", "...BB.BBBB..", "...BB...BBN.", "...BB.....N.", "...NN......."};
const char* const TORSO_DOWN[] = {"..WVVVVVW...", ".WWVWWVVWW..", ".W.VVVVV.W..", ".S.VWWVV.S..", "...VVVVV....", "...KKKKK...."};
const char* const TORSO_UP[] = {"...VVVVV....", "...VWWVV....", "...VVVVV....", "...VWWVV....", "...VVVVV....", "...KKKKK...."};
// Raincoat down to the knees; sitting down only the first 6 rows show. The hood hangs from under the helmet.
const char* const COAT_DOWN[] = {"..OYYYYYO...", ".YYYYOYYYY..", ".YOYYKYYOY..", ".SOYYOYYOS..", "..YYYKYYY...", "..YYYOYYY...", ".YYYYKYYYY..", ".OOOOOOOOO.."};
const char* const COAT_UP[] = {"...YYYYY....", "..YYYOYYY...", "..YYYKYYY...", "..YYYOYYY...", "..YYYKYYY...", "..YYYOYYY...", ".YYYYKYYYY..", ".OOOOOOOOO.."};
const char* const HOOD[] = {".Y..........", ".YY.........", ".YYO........", ".YYO........", ".YYO........"};
const char* const STAND[] = {"...BBBBB....", "...BB.BB....", "...BB.BB....", "...BB.BB....", "...NN.NNN..."};
const char* const WALKING[2][5] = {
    {"...BBBBB....", "..BBB.BBB...", "..BB...BB...", ".NB.....BB..", ".N......NN.."},
    {"...BBBBB....", "....BBB.....", "....BBB.....", "...NBBB.....", "....NNN....."}};
const char* const CLIMBING[2][5] = {
    {"...BBBBB....", "...BB.BB....", "...BB.NN....", "...BB.......", "...NN......."},
    {"...BBBBB....", "...BB.BB....", "...NN.BB....", "......BB....", "......NN...."}};
const char* const BELL[] = {"....#....", "...###...", "..#####..", "..#####..", "..#####..", ".#######.", "#########", "....#...."};

// Wi-Fi: each part lights up from that signal level on; x = the cross when there is no connection
const char* const WIFI[] = {"...33333...", ".33.....33.", "3...222...3", "..22...22..", ".....1.....", "....111....", ".....1....."};
const char* const WIFI_OFF[] = {"x...x", ".x.x.", "..x..", ".x.x.", "x...x"};

// 16px wide, facing right; C = coat, T = stripes
const char* const CAT_WALK[2][8] = {
    {".T..........C.C.", ".C.........CCCC.", ".C.........CKCCW", "..CTCCTCCTCCCWW.", "..CCCCCCCCCCCW..", "..CCCCCCCCCCC...", "..CC.C...C.CC...", "..C...C.C...C..."},
    {"T...........C.C.", "C..........CCCC.", "C..........CKCCW", ".CCTCCTCCTCCCWW.", "..CCCCCCCCCCCW..", "..CCCCCCCCCCC...", "...CC......CC...", "...CC......CC..."}};
const char* const CAT_LEAP[] = {"............C.C.", "...........CCCC.", "T..........CKCCW", ".CCTCCTCCTCCCWW.", "..CCCCCCCCCCCW..", ".CCCCCCCCCCCCCC.", "CC...........CCC", "C..............."};
const char* const CAT_SIT[] = {".......C.C......", ".......CCCC.....", ".......CKCCW....", ".......CCWW.....", ".....CTCCW......", "....CTCCWW......", "....CCCCCW......", "TCCCCCCCCWW....."};
const char* const PIGEON_SIT[] = {".......GGG..", ".......GKGO.", ".......BGG..", "...GGGGBGG..", ".GGGBBBGGG..", "GGGGGGGGG...", "...GGGGG....", "....O..O...."};
const char* const PIGEON_FLY[2][8] = {{"...BB.......", "...GBB......", "....GGB.GGG.", "GG..GGGGGKGO", ".GGGGGGGBGG.", "...GGGGGG...", "............", "............"},
                                      {"............", "............", "........GGG.", "GG.GGGGGGKGO", ".GGGGGGGBGG.", "...GGBGGG...", "....BBG.....", "....BB......"}};
const char* const PAW[] = {"N.N.", "NNN.", ".N.."};
const char* const CAT_SLEEP[] = {"................", "................", "................", "................", "....CTCCTCC.....", "..CTCCTCCTCC.C.C", ".CCCCCCCCCCCCKKC", ".TCTCCCCCCCCCCWW"};
// 5px wide: sandwich, pretzel, beer, apple
const char* const SNACKS[4][4] = {{"NNNNN", "WVWVW", "NNNNN", "....."}, {"OO.OO", "O.O.O", ".OOO.", "....."},
                                  {"WWWW.", "YYYYY", "YYYYY", "YYYY."}, {"..N..", ".VVV.", ".VVV.", "....."}};

// 5x7 font, one byte per row, bit 4 = leftmost. '~' stands for Ä, '{' for Ö, '}' for Ü, '^' for the degree sign.
struct Glyph { char ch; uint8_t rows[7]; };
const Glyph FONT[] = {
    {'0', {14, 17, 19, 21, 25, 17, 14}}, {'1', {4, 12, 4, 4, 4, 4, 14}}, {'2', {14, 17, 1, 2, 4, 8, 31}},
    {'3', {31, 2, 4, 2, 1, 17, 14}}, {'4', {2, 6, 10, 18, 31, 2, 2}}, {'5', {31, 16, 30, 1, 1, 17, 14}},
    {'6', {6, 8, 16, 30, 17, 17, 14}}, {'7', {31, 1, 2, 4, 8, 8, 8}}, {'8', {14, 17, 17, 14, 17, 17, 14}},
    {'9', {14, 17, 17, 15, 1, 2, 12}},
    {'A', {14, 17, 17, 31, 17, 17, 17}}, {'B', {30, 17, 17, 30, 17, 17, 30}}, {'C', {14, 17, 16, 16, 16, 17, 14}},
    {'D', {28, 18, 17, 17, 17, 18, 28}}, {'E', {31, 16, 16, 30, 16, 16, 31}}, {'F', {31, 16, 16, 30, 16, 16, 16}},
    {'G', {14, 17, 16, 23, 17, 17, 15}}, {'H', {17, 17, 17, 31, 17, 17, 17}}, {'I', {14, 4, 4, 4, 4, 4, 14}},
    {'J', {7, 2, 2, 2, 2, 18, 12}}, {'K', {17, 18, 20, 24, 20, 18, 17}}, {'L', {16, 16, 16, 16, 16, 16, 31}},
    {'M', {17, 27, 21, 21, 17, 17, 17}}, {'N', {17, 17, 25, 21, 19, 17, 17}}, {'O', {14, 17, 17, 17, 17, 17, 14}},
    {'P', {30, 17, 17, 30, 16, 16, 16}}, {'R', {30, 17, 17, 30, 20, 18, 17}}, {'S', {15, 16, 16, 14, 1, 1, 30}},
    {'T', {31, 4, 4, 4, 4, 4, 4}}, {'U', {17, 17, 17, 17, 17, 17, 14}}, {'V', {17, 17, 17, 17, 17, 10, 4}},
    {'W', {17, 17, 17, 21, 21, 21, 10}}, {'Y', {17, 17, 17, 10, 4, 4, 4}}, {'Z', {31, 1, 2, 4, 8, 16, 31}}, {'~', {10, 0, 14, 17, 31, 17, 17}},
    {'{', {10, 0, 14, 17, 17, 17, 14}}, {'}', {10, 0, 17, 17, 17, 17, 14}}, {'^', {12, 18, 18, 12, 0, 0, 0}},
    {'Q', {14, 17, 17, 17, 21, 18, 13}}, {'X', {17, 17, 10, 4, 10, 17, 17}},
    {'a', {0, 0, 14, 1, 15, 17, 15}}, {'b', {16, 16, 22, 25, 17, 17, 30}}, {'c', {0, 0, 14, 16, 16, 17, 14}},
    {'d', {1, 1, 13, 19, 17, 17, 15}}, {'e', {0, 0, 14, 17, 31, 16, 14}}, {'f', {6, 9, 8, 28, 8, 8, 8}},
    {'g', {0, 15, 17, 17, 15, 1, 14}}, {'h', {16, 16, 22, 25, 17, 17, 17}}, {'i', {4, 0, 12, 4, 4, 4, 14}},
    {'j', {2, 0, 6, 2, 2, 18, 12}}, {'k', {16, 16, 18, 20, 24, 20, 18}}, {'l', {12, 4, 4, 4, 4, 4, 14}},
    {'m', {0, 0, 26, 21, 21, 17, 17}}, {'n', {0, 0, 22, 25, 17, 17, 17}}, {'o', {0, 0, 14, 17, 17, 17, 14}},
    {'p', {0, 0, 30, 17, 30, 16, 16}}, {'q', {0, 0, 13, 19, 15, 1, 1}}, {'r', {0, 0, 22, 25, 16, 16, 16}},
    {'s', {0, 0, 14, 16, 14, 1, 30}}, {'t', {8, 8, 28, 8, 8, 9, 6}}, {'u', {0, 0, 17, 17, 17, 19, 13}},
    {'v', {0, 0, 17, 17, 17, 10, 4}}, {'w', {0, 0, 17, 17, 21, 21, 10}}, {'x', {0, 0, 17, 10, 4, 10, 17}},
    {'y', {0, 0, 17, 17, 15, 1, 14}}, {'z', {0, 0, 31, 2, 4, 8, 31}},
    {'_', {0, 0, 0, 0, 0, 0, 31}}, {'!', {4, 4, 4, 4, 0, 0, 4}}, {'?', {14, 17, 1, 2, 4, 0, 4}},
    {'(', {2, 4, 8, 8, 8, 4, 2}}, {')', {8, 4, 2, 2, 2, 4, 8}}, {'&', {12, 18, 20, 8, 21, 18, 13}},
    {'#', {10, 10, 31, 10, 31, 10, 10}}, {'@', {14, 17, 1, 13, 21, 21, 14}}, {'\'', {12, 4, 8, 0, 0, 0, 0}},
    {'.', {0, 0, 0, 0, 0, 12, 12}}, {',', {0, 0, 0, 0, 12, 4, 8}}, {':', {0, 12, 12, 0, 12, 12, 0}},
    {'%', {24, 25, 2, 4, 8, 19, 3}}, {'/', {1, 1, 2, 4, 8, 16, 16}}, {'+', {0, 4, 4, 31, 4, 4, 0}}, {'-', {0, 0, 0, 31, 0, 0, 0}},
};
const char* const DAYS[] = {"SONNTAG", "MONTAG", "DIENSTAG", "MITTWOCH", "DONNERSTAG", "FREITAG", "SAMSTAG"};
const char* const MONTHS[] = {"J~NNER", "FEBRUAR", "M~RZ", "APRIL", "MAI", "JUNI", "JULI", "AUGUST",
                              "SEPTEMBER", "OKTOBER", "NOVEMBER", "DEZEMBER"};

void rect(int x, int y, int w, int h, uint8_t color) {
  const int x1 = std::min(x + w, SCREEN_W), y1 = std::min(y + h, SCREEN_H);
  x = std::max(x, 0);
  y = std::max(y, 0);
  if (x >= x1) return;
  for (; y < y1; y++) {
    uint8_t* row = frame[y];
    int i = x;
    if (i & 1) {
      row[i >> 1] = (row[i >> 1] & 0xf0) | color;
      i++;
    }
    if (x1 - i >= 2) {
      memset(row + (i >> 1), color << 4 | color, (x1 - i) >> 1);
      i += (x1 - i) & ~1;
    }
    if (i < x1) row[i >> 1] = (row[i >> 1] & 0x0f) | color << 4;
  }
}

enum class Look : uint8_t { Normal, Sooty, Santa, Nightcap, Slippers, Medic };
bool rest = false;  // set by drawClock
bool raincoats = false;  // set by drawClock
bool december = false;  // set by drawClock

uint8_t spriteColor(char c, Look look) {
  if (look == Look::Medic && (c == 'Y' || c == 'V')) return Pale;
  if (look == Look::Medic && (c == 'O' || c == 'W' || c == 'B')) return Grey;
  if (look == Look::Nightcap && c == 'Y') return Trousers;
  if (look == Look::Nightcap && c == 'O') return Pale;
  if (look == Look::Slippers && c == 'N') return Vest;
  if (look == Look::Santa && c == 'Y') return Vest;
  if (look == Look::Santa && c == 'O') return Pale;
  if (look == Look::Sooty) {  // scorched helmet and clothes
    if (strchr("YVBN", c)) return Black;
    if (c == 'O' || c == 'W') return Brown;
  }
  switch (c) {
    case 'Y': return Yellow;
    case 'O': case 'C': return Orange;
    case 'S': return Skin;
    case 'K': return Black;
    case 'V': return Vest;
    case 'W': return Lit;
    case 'B': return Trousers;
    case 'G': return Grey;
    default: return Brown;
  }
}

void sprite(const char* const* rows, int count, int x, int y, bool flip, Look look = Look::Normal) {
  const int width = strlen(rows[0]);
  for (int j = 0; j < count; j++)
    for (int i = 0; i < width; i++) {
      const char p = rows[j][flip ? width - 1 - i : i];
      if (p != '.') rect(x + i, y + j, 1, 1, spriteColor(p, look));
    }
}

void text(const char* s, int x, int y, uint8_t color, int scale = 1) {
  for (; *s; s++, x += 6 * scale)
    for (const Glyph& g : FONT) {
      if (g.ch != *s) continue;
      for (int j = 0; j < 7; j++)
        for (int i = 0; i < 5; i++)
          if (g.rows[j] >> (4 - i) & 1) rect(x + i * scale, y + j * scale, scale, scale, color);
      break;
    }
}

int textWidth(const char* s, int scale = 1) { return (static_cast<int>(strlen(s)) * 6 - 1) * scale; }

void centred(const char* s, int y, uint8_t color, int scale = 1) {
  text(s, (SCREEN_W - textWidth(s, scale) + 1) / 2, y, color, scale);
}

// Bevelled bar, 11px thick, centred on cx,cy
void bar(int cx, int cy, bool vertical, bool dark = false) {  // dark = its light is broken
  const int len = vertical ? 47 : 43;
  for (int i = 0; i < 11; i++) {
    const int inset = std::abs(i - 5), n = len - 2 * inset, start = -(len >> 1) + inset;
    const uint8_t color = dark ? Floor : i > 8 ? Shade : Lit;
    if (vertical) rect(cx - 5 + i, cy + start, 1, n, color);
    else rect(cx + start, cy - 5 + i, n, 1, color);
  }
}

// The same bar on its way from lying (k = 0) to standing (k = 9), 10 degrees per step
constexpr int TURN[] = {256, 252, 241, 222, 196, 165, 128, 88, 44, 0};  // cosine, times 256
void turningBar(int cx, int cy, int k) {
  if (k == 0 || k == 9) {
    bar(cx, cy, k == 9);
    return;
  }
  const int cosine = TURN[k], sine = TURN[9 - k], half = (21 + k * 2 / 9) * 256 + 128;
  for (int dy = -24; dy <= 24; dy++) {
    int from = 0, last = 0;  // runs of one colour: 0 = nothing, 1 = lit, 2 = shade
    for (int dx = -24; dx <= 25; dx++) {
      const int along = std::abs(dx * cosine - dy * sine), across = dx * sine + dy * cosine;
      const int now = dx == 25 || std::abs(across) > 1408 || along + std::abs(across) > half ? 0 : across >= 896 ? 2 : 1;
      if (now == last) continue;
      if (last) rect(cx + from, cy + dy, dx - from, 1, last == 2 ? Shade : Lit);
      from = dx;
      last = now;
    }
  }
}

// How far a piece is from the worker's hands (0) to its place on the digit (1). It is wobbled in, or loose, at the place.
double onItsWay(double timer, bool add) {
  const double p = std::min(1.0, std::max(0.0, add ? timer / 0.55 : (0.8 - timer) / 0.55));
  return p * p * (3 - 2 * p);
}

void background(uint8_t wall = Wall) {
  rect(0, 0, SCREEN_W, SCREEN_H, wall);
  for (int y = 0; y < FLOOR_Y; y += 4) rect(0, y, SCREEN_W, 1, WallLine);
  rect(0, FLOOR_Y, SCREEN_W, SCREEN_H - FLOOR_Y, Floor);
  rect(0, FLOOR_Y, SCREEN_W, 1, Sky);
  for (int j = 0; j < 5; j++)
    for (int x = -8; x < SCREEN_W; x += 16) rect(x + 5 - j, FLOOR_Y + 2 + j, 8, 1, Sky);
  rect(0, FLOOR_Y + 8, SCREEN_W, 1, Sky);
}

void smallTime(int seconds) {
  int show[6];
  digitsOf(seconds / 60, show);
  show[4] = seconds % 60 / 10;
  show[5] = seconds % 10;
  const int at[6] = {0, 12, 30, 42, 60, 72}, x0 = 120, y = 36;
  const int parts[7][4] = {{1, 0, 7, 2}, {7, 1, 2, 7}, {7, 8, 2, 7}, {1, 14, 7, 2}, {0, 8, 2, 7}, {0, 1, 2, 7}, {1, 7, 7, 2}};
  for (int k = 0; k < 6; k++)
    for (int s = 0; s < 7; s++)
      if (DIGIT_MASK[show[k]] >> s & 1)
        rect(x0 + at[k] + parts[s][0], y + parts[s][1], parts[s][2], parts[s][3], Pale);
  for (int dx : {24, 54}) {
    rect(x0 + dx, 40, 2, 2, Pale);
    rect(x0 + dx, 47, 2, 2, Pale);
  }
}

const char* const REPEATS[] = {"EINMAL", "T~GLICH", "MO-FR", "SA+SO"};

void alarmStatus(const World& world) {
  const Alarm& alarm = *world.alarm;
  if (!alarm.enabled && alarm.state == AlarmState::Idle) return;
  const uint8_t color = alarm.state != AlarmState::Idle ? Yellow : ringsSoon(world) ? Pale : Trousers;  // muted: not in the next 24 hours
  const int minutes = alarm.state == AlarmState::Snoozed ? alarm.until / MINUTE : alarm.minute;
  const int swing = alarm.state == AlarmState::Ringing ? alarm.ticks / 5 % 3 - 1 : 0;
  for (int j = 0; j < 8; j++)
    for (int i = 0; i < 9; i++)
      if (BELL[j][i] == '#') rect(262 + i + swing, 40 + j, 1, 1, color);
  char s[16];
  snprintf(s, sizeof s, "%02d:%02d", minutes / 60, minutes % 60);
  text(s, 275, 41, color);
}

void wifiStatus(int level) {  // between the small clock and the alarm; 0 = no connection, 1-3 = signal
  for (int j = 0; j < 7; j++)
    for (int i = 0; i < 11; i++)
      if (WIFI[j][i] != '.') rect(232 + i, 40 + j, 1, 1, WIFI[j][i] - '0' <= level ? Pale : Floor);
  if (level) return;
  for (int j = 0; j < 5; j++)
    for (int i = 0; i < 5; i++)
      if (WIFI_OFF[j][i] == 'x') rect(239 + i, 43 + j, 1, 1, Vest);
}

void ladder(int x, int height) {
  const int top = FLOOR_Y - height;
  rect(x - 6, top, 1, height, Sky);
  rect(x + 5, top, 1, height, Sky);
  for (int y = FLOOR_Y - 4; y > top; y -= 6) rect(x - 5, y, 10, 1, Sky);
}

int roundOf(double v) { return static_cast<int>(std::floor(v + 0.5)); }

void crane(const Worker& w, int x, int y) {  // cable, and what hangs from it: pieces or just the hook ball
  const bool onTop = w.phase == Phase::Work && y == DIGIT_Y;  // at the top bar the slings hold it
  const int hook = y - 27;
  if (w.load || onTop) {
    rect(x, 0, 1, std::max(0, hook), Grey);
    rect(x - 1, hook, 3, 3, Yellow);
    for (int i = 0; i < 25; i++)  // slings
      for (int s : {-1, 1}) rect(x + s * (2 + i * 15 / 24), hook + 2 + i, 1, 1, Grey);
    for (int i = 0; i < w.load; i++) bar(x, y + 5 + (i + (onTop ? 1 : 0)) * 12, false);
  } else {
    rect(x, 0, 1, std::max(0, y), Grey);
    rect(x - 3, y, 7, 3, Yellow);
    rect(x - 2, y + 3, 5, 1, Yellow);
  }
}

// How much light there is during the night shift: 0-4 = only that many digits, 5 = all
int lightLevel(const Scene& s) {
  if (s.kind != SceneKind::Night) return 5;
  if (s.phase == ScenePhase::Flicker) return "1011010010110"[std::min(12, static_cast<int>(s.timer * 10))] == '1' ? 5 : 0;
  if (s.phase == ScenePhase::Kick) return s.timer > 1.2 && s.timer < 1.4 ? 2 : 0;  // the second kick nearly does it
  if (s.phase == ScenePhase::Relight) return std::min(5, static_cast<int>(s.timer / 0.4));
  return 0;
}

enum Glow : uint8_t { None = 0, Digit = 1, Lamp = 2 };  // what keeps its colour: nothing, a lit digit, everything

void lampLight(const World& world, int py, uint8_t* glow) {  // where the helmet lamps shine in this row
  for (const Worker& w : world.workers) {
    if (w.inside) continue;
    const int x = roundOf(w.x), y = roundOf(w.y), up = py - y + 9, dy = std::abs(py - (y - 13));
    for (int px = std::max(0, x - 60); px <= std::min(SCREEN_W - 1, x + 60); px++) {
      const int dx = (px - x) * w.dir;
      if (dx * dx + up * up <= 130 || (dx >= 0 && dx * dx + dy * dy <= 3600 && dy * 8 <= dx * 3 + 16)) glow[px] = Lamp;
    }
  }
}

void darken(const World& world, int level) {  // turns the finished picture into night
  // What each colour looks like in the dark. The date and the small clock have their own light.
  static const uint8_t DARK[16] = {Black, Black, Floor, Floor, Pale, Floor, Black, Brown,
                                   Brown, Brown, Brown, Black, Brown, Floor, Black, Floor};
  static uint8_t both[256];  // the same for two pixels at once
  if (!both[0x44])
    for (int i = 0; i < 256; i++) both[i] = DARK[i >> 4] << 4 | DARK[i & 15];
  for (int y = 0; y < SCREEN_H; y++) {
    const bool digits = level > 0 && y >= DIGIT_Y && y < DIGIT_Y + 107;
    if (!digits && y < FLOOR_Y - 50) {  // no light at all: quick
      for (uint8_t& two : frame[y]) two = both[two];
      continue;
    }
    uint8_t glow[SCREEN_W] = {};
    if (digits)
      for (int d = 0; d < std::min(level, 4); d++) memset(glow + DIGIT_X[d] - 1, Digit, 57);
    if (y >= FLOOR_Y - 50) lampLight(world, y, glow);  // out of reach further up
    for (int x = 0; x < SCREEN_W; x += 2) {
      uint8_t& two = frame[y][x >> 1];
      if (!(glow[x] | glow[x + 1])) {
        two = both[two];
        continue;
      }
      const uint8_t a = two >> 4, b = two & 15, dark = both[two];
      const auto keeps = [](uint8_t g, uint8_t c) { return g == Lamp || (g == Digit && (c == Lit || c == Shade)); };
      two = (keeps(glow[x], a) ? a << 4 : dark & 0xf0) | (keeps(glow[x + 1], b) ? b : dark & 15);
    }
  }
}

void generator(const World& world, int x, int y) {  // on wheels, right of the man who pushes it
  const Scene& s = world.scene;
  const bool kicking = s.phase == ScenePhase::Kick, running = s.phase == ScenePhase::Relight;
  const double t = kicking ? std::fmod(s.timer, 1.1) : 1;
  const int gx = x + 11 + ((kicking && t < 0.3) || running ? world.tick / 3 % 2 : 0);
  rect(gx, y - 13, 20, 9, Vest);
  rect(gx, y - 13, 20, 1, Yellow);
  rect(gx + 3, y - 10, 5, 4, Black);
  rect(gx + 11, y - 10, 6, 1, Black);
  rect(gx + 11, y - 8, 6, 1, Black);
  rect(gx + 16, y - 17, 2, 4, Grey);
  rect(gx + 2, y - 4, 4, 4, Black);
  rect(gx + 14, y - 4, 4, 4, Black);
  rect(x + 5, y - 9, 6, 1, Grey);  // handle
  if (!kicking && !running) return;
  for (int k = 0; k < 2; k++) {  // puffs of smoke
    const double p = running ? std::fmod(s.timer + k * 0.5, 1) : t - k * 0.2;
    if (p > 0 && p < 1) rect(gx + 16 + static_cast<int>(p * 6), y - 20 - static_cast<int>(p * 14), 3, 3, Grey);
  }
}

void saucer(const World& world) {
  const Scene& s = world.scene;
  const int x = roundOf(s.x), y = roundOf(s.y);
  if (s.phase == ScenePhase::Lift || s.phase == ScenePhase::Unload) {  // tractor beam, its rings running with the load
    const int run = world.tick / 4 % 6, shift = s.phase == ScenePhase::Lift ? 5 - run : run;
    for (int by = y + 13 + shift; by < FLOOR_Y; by += 6) {
      const int half = 7 + (by - y) / 14;
      rect(x - half, by, 2 * half + 1, 1, Green);
    }
  }
  rect(x - 5, y - 11, 11, 1, Sky);  // dome with its pilot
  rect(x - 7, y - 10, 15, 7, Sky);
  rect(x - 2, y - 9, 5, 4, Green);
  rect(x - 1, y - 5, 3, 2, Green);
  rect(x - 1, y - 8, 1, 2, Black);
  rect(x + 1, y - 8, 1, 2, Black);
  const int hull[6][2] = {{12, 2}, {18, 2}, {22, 4}, {17, 2}, {11, 2}, {7, 2}};
  int top = y - 3;
  for (int i = 0; i < 6; i++) {
    rect(x - hull[i][0], top, 2 * hull[i][0] + 1, hull[i][1], i < 3 ? Grey : Trousers);
    top += hull[i][1];
  }
  for (int i = -2; i <= 2; i++)  // running lights
    rect(x + i * 8 - 1, y + 2, 3, 2, (world.tick / 8 + i + 2) % 3 ? Vest : Yellow);
}

const uint8_t DISCO[5] = {Yellow, Green, Vest, Sky, Skin};

void stars(const World& world, int x, int y) {  // circling over a sore head
  for (int k = 0; k < 3; k++) {
    const int p = (world.tick / 6 + k * 4) % 12;
    rect(x + (p < 6 ? p * 3 - 8 : 28 - p * 3), y + (p < 6 ? 0 : 2), 2, 2, Yellow);
  }
}

void zzz(double timer, int x, int y) {  // drifting up
  for (int k = 0; k < 2; k++) {
    const double p = std::fmod(timer * 0.5 + k * 0.5, 1);
    text("Z", x + roundOf(p * 8), y - roundOf(p * 14), Pale);
  }
}

void headOf(const char* const* rows, int x, int top, bool flip, Look own = Look::Normal) {
  const Look look = own != Look::Normal ? own : rest ? Look::Nightcap : december ? Look::Santa : Look::Normal;
  sprite(rows, 6, x - 6, top, flip, look);
  if (look != Look::Santa && look != Look::Nightcap) return;
  const int s = flip ? 1 : -1;  // the tip hangs down at the back
  rect(x + s * 4, top, 2, 2, look == Look::Santa ? Vest : Trousers);
  rect(x + s * 5 - (flip ? 0 : 1), top + 2, 2, 2, Pale);
}

void office(const World& world) {  // the foreman's
  const Worker& man = world.workers.front();
  const int y = FLOOR_Y;
  const bool open = !man.inside && !man.hidden && man.moving && std::fabs(man.x - DOOR) < 9;
  rect(2, y - 24, 46, 24, Grey);
  for (int x = 4; x < 48; x += 4) rect(x, y - 24, 1, 24, Trousers);
  rect(1, y - 26, 48, 2, world.weather.kind == WeatherKind::Snow ? Pale : Brown);
  rect(5, y - 18, 12, 18, Brown);
  rect(6, y - 17, 10, 17, open ? Black : Vest);
  if (!open) rect(14, y - 9, 1, 2, Black);
  rect(20, y - 24, 27, 9, Floor);
  text("B}RO", 22, y - 23, Grey);
  rect(22, y - 13, 20, 11, Brown);
  rect(23, y - 12, 18, 9, !man.inside ? Wall : rest ? Lit : Sky);
  if (!man.inside) return;
  headOf(rest ? HEAD_SLEEPY : HEAD, 32, y - 10 + (rest ? world.tick / 60 % 2 : 0), world.tick / 300 % 2 == 1);
  rect(27, y - 4, 10, 1, Vest);
  if (rest) zzz(world.tick / 60.0, 44, y - 15);
}

void tree(const World& world) {
  rect(158, 217, 4, 5, Brown);
  for (int k = 0; k < 3; k++)
    for (int j = 0; j < 14; j++) {  // three tiers
      const int half = 2 + k * 3 + j * 2 / 3;
      rect(160 - half, 178 + k * 12 + j, 2 * half, 1, j > 11 ? Shade : Green);
    }
  rect(159, 172, 2, 7, Yellow);  // star
  rect(157, 174, 6, 2, Yellow);
  const int balls[9][2] = {{156, 188}, {163, 191}, {152, 201}, {160, 199}, {167, 202}, {148, 213}, {156, 211}, {164, 214}, {171, 212}};
  for (int i = 0; i < 9; i++) rect(balls[i][0], balls[i][1], 2, 2, (world.tick / 30 + i) % 3 ? Vest : Pale);
}

void trolley(const World& world, int x, bool cake) {  // right of the man who pushes it
  const Scene& s = world.scene;
  const int gx = x + 11;
  const bool candles = s.kind == SceneKind::None || s.phase == ScenePhase::Bring || s.phase == ScenePhase::Toast;
  rect(x + 5, 212, 6, 1, Grey);
  rect(gx, 214, 20, 1, Grey);
  rect(gx + 2, 215, 1, 4, Grey);
  rect(gx + 17, 215, 1, 4, Grey);
  rect(gx + 1, 219, 3, 3, Black);
  rect(gx + 16, 219, 3, 3, Black);
  if (cake) {
    rect(gx + 1, 207, 18, 7, Lit);
    rect(gx + 1, 207, 18, 2, Vest);
    rect(gx + 1, 211, 18, 1, Skin);
    for (int dx : {4, 9, 14}) {
      rect(gx + dx, 203, 1, 4, Sky);
      if (candles) rect(gx + dx, 200 + (world.tick / 8 + dx) % 2, 1, 2, Yellow);
    }
  } else {
    for (int dx : {3, 7, 11, 15}) rect(gx + dx, 204, 2, 4, Brown);
    rect(gx + 1, 207, 18, 7, Orange);
    rect(gx + 1, 210, 18, 1, Brown);
  }
}

void confetti(const World& world) {
  for (int i = 0; i < 60; i++) rect(i * 131 % 320, (i * i * 29 + i * 61 + world.tick) % 220, 2, 2, DISCO[i % 5]);
}

void enjoy(const Scene& scene, const Worker& w, int x, int top, bool flip) {  // a bottle or a piece of cake
  const int s = flip ? -1 : 1;
  const bool beer = scene.kind == SceneKind::Beer, high = scene.phase == ScenePhase::Toast;
  if (!beer && high) return;
  const double t = std::fmod(scene.timer + (w.role == Role::Foreman ? 0.4 : w.digit * 0.7), 2);
  const bool mouth = !high && t < 0.8;
  const int hx = x + s * (mouth ? 5 : 6), hy = high ? top - 2 : mouth ? top + 5 : top + 9;
  rect(std::min(x + s * 3, hx), hy + (high ? 2 : 0), 4, 2, Lit);
  rect(hx, hy, 2, 2, Skin);
  if (beer) {
    rect(hx, hy - 5, 2, 5, Brown);
    rect(hx, hy - 6, 1, 1, Lit);
  } else {
    rect(hx - 1, hy - 3, 4, 3, Lit);
    rect(hx - 1, hy - 3, 4, 1, Vest);
  }
}

void seated(int x, int y, bool flip, const char* const* head, int nod, int swing) {  // feet dangling from height y
  const int top = y - 12;
  sprite(raincoats ? COAT_UP : TORSO_UP, 6, x - 6, top + 6, flip);
  headOf(head, x, top + nod, flip);
  if (raincoats) sprite(HOOD, 5, x - 6, top + nod + 1, flip);
  rect(x - 4, y - 1, 8, 2, Trousers);
  for (int k = 0; k < 2; k++) {
    const int lx = x - 4 + k * 5, fy = k == swing;
    rect(lx, y + 1, 3, 6 - fy, Trousers);
    rect(lx, y + 7 - fy, 4, 2, rest ? Vest : Brown);
  }
}

void grime(int cx, int cy, bool vertical, int level, int seed) {  // specks and smears on a piece
  for (int i = 0; i < level * 4; i++) {
    const int along = (i * 17 + seed * 7) % 33 - 16, across = (i * 5 + seed * 3) % 7 - 4, length = i % 3 == 0 ? 4 : 2;
    const uint8_t color = i % 4 == 1 ? Orange : Brown;
    if (vertical) rect(cx + across, cy + along, 2, length, color);
    else rect(cx + along, cy + across, length, 2, color);
  }
}

void mark(int cx, int cy, int kind) {  // on the top of a digit
  if (kind == 1)
    for (int i = 0; i < 4; i++) sprite(PAW, 3, cx - 15 + i * 8, cy - 4 + i % 2 * 4, false);
  if (kind != 3) return;
  rect(cx - 5, cy - 5, 10, 3, Grey);  // with drips
  rect(cx - 3, cy - 6, 6, 1, Pale);
  rect(cx - 4, cy - 2, 2, 5, Grey);
  rect(cx, cy - 2, 2, 8, Grey);
  rect(cx + 3, cy - 2, 1, 3, Grey);
  rect(cx - 2, cy - 4, 3, 1, Brown);
}

void dust(const Surprises& surprises) {  // from the new piece to where it settles
  const auto& s = surprises.dust;
  const Segment& g = SEGMENTS[s.target % 7];
  const int dx = DIGIT_X[s.target / 7] + g.cx - s.x, dy = DIGIT_Y + g.cy - s.y;
  for (int i = 0; i < 24; i++) {
    const double p = std::min(1.0, std::max(0.0, s.timer / 2 - i * 0.012)), wide = 1 + 4 * p * (1 - p);
    const double x = s.x + dx * p + (i * i * 5 % 17 - 8) * wide, y = s.y + dy * p - 60 * p * (1 - p) + (i * 7 % 13 - 6) * wide;
    const uint8_t colors[3] = {Grey, Orange, Brown};
    rect(roundOf(x), roundOf(y), 2 + i % 2, 2 + i % 2, colors[i % 3]);
  }
}

void pigeon(const Scene& s) {
  const int x = roundOf(s.x), y = roundOf(s.y);
  const bool flying = s.phase == ScenePhase::Glide || s.phase == ScenePhase::Flit;
  sprite(flying ? PIGEON_FLY[static_cast<int>(s.timer * 9) % 2] : PIGEON_SIT, 8, x - 6, y - 8, s.dir < 0);
  if (s.phase == ScenePhase::Sit && s.timer > 0.5) text("GURR", x - 11, y - 18, Pale);
}

// Bucket, sponge on a pole, foam. The sponge stands in the bucket, until he puts that down and takes the sponge up the ladder.
void cleaning(const World& world, const Worker& w, int x, int y, int top) {
  const Scene& s = world.scene;
  const int t = world.tick;
  const auto between = [](double a, double b, double p) { return a + (b - a) * p; };
  const auto part = [](double v) { return std::min(1.0, std::max(0.0, v)); };
  const double put = part(w.ladder / 18), taken = part((w.ladder - 18) / 18);  // while the ladder goes up, and back as it comes down
  const int bx = roundOf(between(x + (w.dir < 0 ? -12 : 5), x + 14, put)), by = roundOf(between(y - 9, FLOOR_Y - 8, put));
  const double hx = between(bx + 4, x + w.dir * 4, taken), hy = between(by, top - 1, taken);  // lower end of the pole
  double px = between(bx + 4, x + w.dir * 9, taken), py = between(by - 15, top - 9, taken);
  double wiping = 0;
  if (s.phase == ScenePhase::Scrub && w.phase == Phase::Work) {
    const Segment& g = SEGMENTS[s.spot];
    const int p = t % 40, sway = roundOf(p < 20 ? p * 1.6 - 16 : 48 - p * 1.6);
    wiping = part(std::min(w.timer, 1.1 - w.timer) / 0.2);  // reaches over, and back at the end
    px = between(px, DIGIT_X[s.digit] + g.cx + (g.vertical ? 0 : sway), wiping);
    py = between(py, DIGIT_Y + g.cy + (g.vertical ? sway : 0), wiping);
  }
  for (int i = 0; i <= 12; i++) rect(roundOf(hx + (px - hx) * i / 12), roundOf(hy + (py - hy) * i / 12), 2, 2, Brown);
  const int sx = roundOf(px), sy = roundOf(py);
  if (wiping == 1)
    for (int i = 0; i < 7; i++) rect(sx - 8 + (i * 5 + t / 8) % 16, sy - 5 + (i * 7 + t / 5) % 14, 2, 2, Pale);
  rect(sx - 4, sy - 3, 8, 6, Yellow);
  rect(sx - 4, sy + 2, 8, 1, Orange);
  rect(bx, by + 1, 8, 7, Grey);  // bucket with foam
  rect(bx, by + 3, 8, 1, Trousers);
  rect(bx + 1, by - 1, 3, 2, Pale);
  rect(bx + 4, by, 3, 1, Pale);
}

void toolbox(const World& world, const Worker& w, int x, int y, int top, bool flip) {  // in his hand, or beside the ladder; on top he hammers or screws
  const double put = std::min(1.0, w.ladder / 18);
  const int from = x + (flip ? -9 : 9), to = x + w.side * 18;
  const int bx = roundOf(from + (to - from) * put) - 5, by = roundOf(y - 8 + (FLOOR_Y - y + 1) * put);
  rect(bx, by, 10, 7, Vest);
  rect(bx, by + 2, 10, 1, Black);
  rect(bx + 3, by - 2, 4, 1, Grey);
  rect(bx + 3, by - 1, 1, 1, Grey);
  rect(bx + 6, by - 1, 1, 1, Grey);
  if (world.scene.phase != ScenePhase::Mend) return;
  const int hx = x + (flip ? -5 : 4), up = static_cast<int>(w.timer * 6) % 2 * 3;
  if (world.scene.loose) {
    rect(hx, top - 8 - up, 1, 8, Brown);
    rect(hx - 2, top - 11 - up, 5, 3, Grey);
  } else {
    rect(hx, top - 5, 2, 4, Vest);
    rect(hx, top - 9, 1, 4, Grey);
  }
}

void sparks(const World& world, int x, int y) {
  for (int i = 0; i < 7; i++) {
    const int p = (world.tick + i * 7) % 26;
    rect(x + roundOf((i * 5 % 11 - 5) * p / 12.0), y - 3 + p * p / 20, i % 2 + 1, i % 2 + 1, i % 3 ? Yellow : Pale);
  }
}

void brokenBar(const World& world) {  // lit, dark, or hanging down from one end
  static constexpr int SWING[] = {0, 1, 3, 5, 4, 2, 2, 3, 4, 3};  // steps of 10 degrees, every tenth of a second
  const Scene& s = world.scene;
  const Segment& g = SEGMENTS[s.spot];
  const int cx = DIGIT_X[s.digit] + g.cx, cy = DIGIT_Y + g.cy;
  const double t = s.timer;
  const bool failing = s.phase == ScenePhase::Fail, mending = s.phase == ScenePhase::Mend, testing = s.phase == ScenePhase::Test;
  if (!s.loose) {
    const bool on = failing   ? "11011010011000100100"[std::min(19, static_cast<int>(t * 8))] == '1'
                    : testing ? "0110010111"[std::min(9, static_cast<int>(t * 8))] == '1' : s.phase == ScenePhase::Stow;
    bar(cx, cy, g.vertical, !on);
    if ((failing && t > 0.3) || (mending && static_cast<int>(t * 2) % 2 == 0)) sparks(world, cx, cy);
    return;
  }
  const int tilt = failing   ? SWING[std::min(9, static_cast<int>(t * 10))]
                   : mending ? std::max(0, 3 - static_cast<int>(t / 0.3)) : testing || s.phase == ScenePhase::Stow ? 0 : 3;
  const int hit = mending && !tilt ? static_cast<int>(t * 6) % 2 : 0;
  const int k = g.vertical ? 9 - (tilt * 2 + 1) / 3 : tilt, half = g.vertical ? 23 : 21;  // the upper or the right end holds
  const int px = g.vertical ? cx : cx + 21, py = g.vertical ? cy - 23 : cy;
  turningBar(px - roundOf(half * TURN[k] / 256.0), py + roundOf(half * TURN[9 - k] / 256.0) + hit, k);
}

void gleam(const World& world) {  // the clean digit sparkles
  const int d = world.scene.digit;
  for (int s = 0; s < 7; s++) {
    if (!(world.masks[d] >> s & 1) || (world.tick / 8 + s) % 3) continue;
    const int x = DIGIT_X[d] + SEGMENTS[s].cx + s % 3 * 3 - 3, y = DIGIT_Y + SEGMENTS[s].cy;
    rect(x - 3, y, 7, 1, Pale);
    rect(x, y - 3, 1, 7, Pale);
    rect(x - 1, y - 1, 3, 3, Pale);
  }
}

void umbrella(int x, int top, uint8_t color) {
  rect(x, top - 12, 1, 12, Grey);
  rect(x - 4, top - 17, 9, 1, color);
  rect(x - 7, top - 16, 15, 2, color);
  rect(x - 9, top - 14, 19, 2, color);
  for (int dx : {-6, 0, 6}) rect(x + dx, top - 12, 1, 1, color);
}

// Drifts by thirds of a pixel, or slow clouds would jerk: x is in thirds, and the ends are drawn in between
void mist(int x, int y, int w, int h) {
  const int left = (x + 3000) / 3 - 1000, part = x - left * 3;
  if (!part) {
    rect(left, y, w, h, Grey);
    return;
  }
  rect(left, y, 1, h, part == 1 ? Sky : Trousers);
  rect(left + 1, y, w - 1, h, Grey);
  rect(left + w, y, 1, h, part == 1 ? Trousers : Sky);
}

void clouds(const World& world, int y) {
  const int drift = world.tick / 4 % 96;
  rect(0, y, SCREEN_W, 9, Grey);
  for (int i = -1; i < 11; i++) {
    const int x = i * 96 + drift;
    mist(x + 12, y + 9, 22, 4);
    rect(roundOf(x / 3.0) + 7, y + 13, 14, 1, Trousers);
  }
}

void gagClouds(const World& world) {
  const Scene& s = world.scene;
  const double p = s.phase == ScenePhase::Cloud   ? std::min(1.0, s.timer / 2)
                   : s.phase == ScenePhase::Clear ? std::max(0.0, 1 - s.timer / 1.5)
                                                  : 1;
  clouds(world, roundOf(16 * p) - 16);
}

void shower(const World& world) {
  for (int i = 0; i < 90; i++) rect(i * 131 % 320, 13 + (i * i * 29 + i * 61 + world.tick * 3) % 204, 1, 5, Sky);
}

void lightning(int x, int bottom) {
  for (int y = 13; y < bottom; y++) {  // slanted strokes, each starting back at the left
    const int step = (bottom - y) % 20, dx = 6 - step * 2 / 3;
    rect(x + dx, y, 4, 1, Yellow);
    rect(x + dx + 1, y, 2, 1, Lit);
    if (step == 0) rect(x - 6, y, 15, 2, Yellow);
  }
}

const int RAYS[16][2] = {{32, 0}, {30, 12}, {23, 23}, {12, 30}, {0, 32}, {-12, 30}, {-23, 23}, {-30, 12},
                           {-32, 0}, {-30, -12}, {-23, -23}, {-12, -30}, {0, -32}, {12, -30}, {23, -23}, {30, -12}};

void disco(const World& world) {  // spots of light wandering over the wall
  const int turn = world.tick / 10;
  for (int i = 0; i < 16; i++)
    for (int r = 1; r < 6; r++) {
      if ((i + r) % 2) continue;
      const int* ray = RAYS[(i + (r % 2 ? turn : 1600000 - turn)) % 16];
      rect(160 + roundOf(ray[0] * r * 28 / 32.0), 138 + roundOf(ray[1] * r * 28 / 32.0), 4, 4, DISCO[(i + r + turn / 3) % 5]);
    }
}

void weatherInSky(const World& world) {  // all behind the digits
  const int t = world.tick;
  switch (world.weather.kind) {
    case WeatherKind::Clear:
      if (world.weather.day) {  // the sun looks around the corner
        for (int y = 0; y < 18; y++) rect(0, y, static_cast<int>(std::sqrt(324 - y * y)), 1, Yellow);
        for (int i = 0; i < 5; i++)
          for (int k = 0; k < 2 + (t / 40 + i) % 2; k++)
            rect(roundOf(RAYS[i][0] * (22 + k * 3) / 32.0), roundOf(RAYS[i][1] * (22 + k * 3) / 32.0), 2, 2, Shade);
        break;
      }
      for (int y = -10; y <= 10; y++) {  // moon and stars
        const int w = static_cast<int>(std::sqrt(100 - y * y));
        rect(16 - w, 14 + y, 2 * w + 1, 1, Lit);
      }
      for (int y = -9; y <= 9; y++) {
        const int w = static_cast<int>(std::sqrt(81 - y * y));
        rect(21 - w, 12 + y, 2 * w + 1, 1, Wall);
      }
      for (int i = 0; i < 16; i++)
        if ((t / 50 + i * 3) % 7) rect(40 + i * 53 % 276, 3 + (i * i * 17 + 7) % 76, 1, 1, Lit);
      break;
    case WeatherKind::Cloudy: {
      const int heights[4] = {5, 63, 33, 58};
      for (int i = 0; i < 4; i++) {
        const int x = (i * 291 + t / 4) % 1140 - 120, y = heights[i];
        mist(x + 24, y - 3, 10, 3);
        mist(x + 9, y, 22, 4);
        mist(x, y + 4, 30, 5);
        rect(roundOf(x / 3.0) + 2, y + 9, 26, 1, Trousers);
      }
      break;
    }
    case WeatherKind::Fog:
      for (int k = 0; k < 20; k++) mist((k * 291 + t / (2 + k % 3)) % 1380 - 420, 100 + k * 6, 140, 2);
      break;
    case WeatherKind::Snow:
      for (int i = 0; i < 130; i++) {
        const int size = i % 3 ? 1 : 2, sway = (t / 20 + i) % 8 < 4 ? 0 : 1;
        rect(i * 131 % 320 + sway, 13 + (i * i * 29 + i * 61 + t / 3) % 207, size, size, Grey);
      }
      clouds(world, 0);
      rect(0, FLOOR_Y - 2, SCREEN_W, 2, Grey);  // it stays on the ground
      for (int x = 5; x < SCREEN_W; x += 47) rect(x, FLOOR_Y - 3, 26, 1, Grey);
      break;
    case WeatherKind::Rain:
    case WeatherKind::Thunder:
      shower(world);
      if (world.weather.kind == WeatherKind::Thunder && t % 900 < 18) lightning(20 + t / 900 * 97 % 280, FLOOR_Y);
      clouds(world, 0);
      break;
    case WeatherKind::None:
      break;
  }
}

struct WeatherIcon { uint8_t color; const char* rows[8]; };  // 9x8
const WeatherIcon& weatherIcon(const Weather& w) {
  static const WeatherIcon icons[] = {
      {Lit, {"...###...", "..###....", ".###.....", ".###.....", ".###.....", ".####...#", "..######.", "...####.."}},  // moon
      {Yellow, {"....#....", ".#.....#.", "...###...", "#.#####.#", "..#####..", "...###...", ".#.....#.", "....#...."}},
      {Grey, {".........", "...###...", "..#####..", ".#######.", "#########", "#########", ".#######.", "........."}},
      {Grey, {".........", "#######..", ".........", "..#######", ".........", "#######..", ".........", "..#######"}},
      {Sky, {"...###...", ".#######.", "#########", ".........", ".#..#..#.", ".#..#..#.", "#..#..#..", "#..#..#.."}},
      {Pale, {"....#....", ".#..#..#.", "..#.#.#..", "...###...", "#########", "...###...", "..#.#.#..", ".#..#..#."}},
      {Yellow, {"....###..", "...###...", "..###....", ".#######.", "....###..", "...##....", "..##.....", "..#......"}},
  };
  return icons[w.kind == WeatherKind::Clear && !w.day ? 0 : static_cast<int>(w.kind)];
}

void temperature(const Weather& w) {  // left of the small clock
  const WeatherIcon& icon = weatherIcon(w);
  for (int j = 0; j < 8; j++)
    for (int i = 0; i < 9; i++)
      if (icon.rows[j][i] == '#') rect(16 + i, 40 + j, 1, 1, icon.color);
  char s[16];
  snprintf(s, sizeof s, "%d^C", w.temp);
  text(s, 29, 41, Pale);
}

void snowOn(int cx, int y, bool vertical) {  // settled on a bar whose top edge is at y
  if (vertical) {
    rect(cx - 2, y - 1, 5, 2, Grey);
    return;
  }
  rect(cx - 17, y - 1, 35, 2, Grey);
  rect(cx - 13, y - 2, 24, 1, Grey);
}

void injured(const World& world, int x, int y, bool flip) {  // sits on the ground, one foot in a thick bandage
  const int s = flip ? -1 : 1, top = y - 12;
  sprite(raincoats ? COAT_DOWN : TORSO_DOWN, 6, x - 6, top + 6, flip);
  headOf(HEAD, x, top, flip);
  if (raincoats) sprite(HOOD, 5, x - 6, top + 1, flip);
  rect(std::min(x, x + s * 9), y - 3, 10, 3, Trousers);
  rect(x + s * 10 - 2, y - 6, 5, 6, Pale);
  rect(x + s * 10 - 2, y - 4, 5, 1, Grey);
  stars(world, x, top - 4);
}

void smoke(const World& world, int x, int top) {
  for (int k = 0; k < 3; k++) {
    const int p = (world.tick + k * 20) % 60;
    rect(x - 3 + k * 2 + p / 20, top - 2 - p / 4, 2, 2, Grey);
  }
}

void dazed(const World& world, int x, int y, bool flip) {  // struck by lightning: sits on the ground, legs stretched out
  const int s = flip ? -1 : 1, top = y - 12;
  sprite(TORSO_DOWN, 6, x - 6, top + 6, flip, Look::Sooty);
  headOf(HEAD_BACK, x, top + world.tick / 20 % 2, flip, Look::Sooty);
  rect(std::min(x, x + s * 9), y - 3, 10, 3, Black);
  rect(x + s * 10 - 1, y - 6, 3, 6, Brown);
  smoke(world, x, top);
  stars(world, x, top - 4);
}

void stretcher(const World& world, int x, int y, int s, bool loaded) {  // s: side of the head
  const auto part = [&](int from, int to, int dy, int h, uint8_t c) { rect(s > 0 ? x + from : x - to, y + dy, to - from + 1, h, c); };
  part(-17, 17, 0, 1, Brown);
  part(-13, 13, -1, 2, Pale);
  if (!loaded) return;
  part(-9, -3, -4, 3, Trousers);
  part(-2, 5, -5, 4, raincoats ? Yellow : Vest);
  part(1, 1, -5, 4, Lit);
  part(6, 9, -5, 4, Skin);
  part(8, 8, -5, 1, Black);
  part(10, 12, -6, 5, Yellow);
  part(-13, -10, -8, 7, Pale);  // the bandaged foot
  part(-13, -10, -5, 1, Grey);
  stars(world, x + s * 9, y - 12);
}

void medic(const World& world, const Worker& w, int x, int y, int top, bool flip) {
  const Scene& scene = world.scene;
  const int cx = flip ? x : x - 1;
  rect(cx - 1, top + 8, 3, 1, Vest);  // red cross
  rect(cx, top + 7, 1, 3, Vest);
  rect(x - 1, top - 2, 2, 2, world.tick / 8 % 2 ? Sky : Floor);  // blue light
  if (w.digit != 1) return;
  const bool down = scene.phase == ScenePhase::Load && scene.timer < 0.9;
  stretcher(world, x + w.side * 18, down ? y - 2 : top + 11, w.side, w.load > 0);
  if (scene.phase == ScenePhase::Hurt) text(world.tick / 20 % 2 ? "T}" : "TA", std::min(306, std::max(2, x - 6)), top - 12, Yellow);
}

void worker(const World& world, const Worker& w) {
  if (w.hidden || w.inside) return;
  const bool ringing = world.alarm && world.alarm->state == AlarmState::Ringing;
  const Scene& scene = world.scene;
  const bool onBreak = scene.kind == SceneKind::Break;
  const double strike = scene.phase == ScenePhase::Rain ? scene.timer - 4.5 : -1;
  const bool zapped = w.sooty && strike >= 0 && strike < 0.7;
  static constexpr int STAGGER[] = {0, 2, 0, -2};
  const int sway = zapped ? world.tick / 3 % 2 : w.sooty && w.phase == Phase::Leave ? STAGGER[world.tick / 12 % 4] : 0;
  const int x = roundOf(w.x) + sway, y = roundOf(w.y - w.hop);
  const bool flip = w.dir < 0, raised = w.ladder > 0;
  if (w.sooty && strike >= 0.7 && strike < 3.8) {
    dazed(world, x, y, flip);
    return;
  }
  if (raised) ladder(x, roundOf(w.ladder));
  if (w.role == Role::Rigger) crane(w, x, y);

  if (w.role == Role::Dozer && (scene.phase == ScenePhase::Nap || scene.phase == ScenePhase::Caught)) {
    const bool caught = scene.phase == ScenePhase::Caught && scene.timer > 0.6;
    seated(x, y, flip, caught ? HEAD : HEAD_SLEEPY, !caught && std::fmod(scene.timer, 2) > 1.6, -1);
    if (caught) text("!", x - 2, y - 22, Yellow);
    else zzz(scene.timer, x + 8, y - 18);
    return;
  }
  const bool treat = scene.kind == SceneKind::Beer || scene.kind == SceneKind::Cake;
  if (w.role == Role::Porter && scene.phase == ScenePhase::Hurt) {
    injured(world, x, y, flip);
    return;
  }
  const bool ouch = w.role == Role::Porter && scene.phase == ScenePhase::Ouch;
  const bool dancing = scene.phase == ScenePhase::Dance && (w.role == Role::Dancer || w.role == Role::Foreman);
  const bool wet = scene.phase == ScenePhase::Rain && !w.sooty && (w.role == Role::Walker || w.role == Role::Foreman);
  const bool climbing = w.phase == Phase::Up || w.phase == Phase::Down;
  const bool working = w.phase == Phase::Work;
  const int step = static_cast<int>(w.anim * 7) % 2;
  // Handing a piece over: both have their hands on it while it slides across
  const Crew* pass = nullptr;
  for (const Crew& c : world.crews)
    if (c.active && c.climber && (c.climber->phase == Phase::Fetch || c.climber->phase == Phase::Handoff) && c.climber->timer > 0 &&
        c.firstCarrier < c.carrierCount && (c.climber == &w || c.carriers[c.firstCarrier] == &w)) pass = &c;
  const bool armsUp = w.holding || pass || climbing || working || w.role == Role::Banger || w.role == Role::Lurer ||
                      w.role == Role::Rigger || w.role == Role::Timekeeper || ouch || wet || zapped ||
                      (dancing && static_cast<int>(scene.timer * 2) % 2 == 1) || (w.role == Role::Dozer && w.y < FLOOR_Y) ||
                      (scene.kind == SceneKind::Cake && scene.phase == ScenePhase::Toast);
  const int top = y - 17 + (w.moving && !climbing ? step : 0);

  const bool kick = w.role == Role::Kicker && scene.phase == ScenePhase::Kick && std::fmod(scene.timer, 1.1) < 0.3;
  const bool floating = w.role == Role::Foreman && w.y < FLOOR_Y;
  const Look dirt = zapped && world.tick / 4 % 2 ? Look::Medic : w.sooty ? Look::Sooty : w.role == Role::Medic ? Look::Medic : Look::Normal;
  sprite(kick       ? KICKING
         : ouch     ? CLIMBING[0]
         : floating ? WALKING[world.tick / 6 % 2]
         : climbing ? CLIMBING[step] : w.moving ? WALKING[step] : STAND, 5, x - 6, y - 5, flip, rest && !w.sooty ? Look::Slippers : dirt);
  const bool coat = raincoats && dirt == Look::Normal;
  if (coat) sprite(armsUp ? COAT_UP : COAT_DOWN, 8, x - 6, top + 6, flip);
  else sprite(armsUp ? TORSO_UP : TORSO_DOWN, 6, x - 6, top + 6, flip, dirt);
  headOf(w.dizzy > 0 ? HEAD_BACK : w.role == Role::Sleeper ? HEAD_SLEEPY : w.lookUp ? HEAD_UP : HEAD, x, top, flip, dirt);
  if (coat) sprite(HOOD, 5, x - 6, top + 1, flip);
  if (armsUp) {
    bool turning = false;
    if (working)
      for (const Crew& c : world.crews) {
        if (!c.active) continue;
        if (c.climber == &w) turning = onItsWay(w.timer, c.jobs[c.job].add) < 1;
        if (c.rigger == &w) turning = onItsWay(w.timer, c.craneJobs[c.craneJob].add) < 1;
      }
    const int reach = turning ? 0 : working ? static_cast<int>(w.timer * 10) % 2 * 2 : climbing && !w.holding ? step * 3 : 0;
    const int l = 9 - reach, r = 7 + reach;
    const uint8_t sleeve = dirt != Look::Normal ? spriteColor('W', dirt) : static_cast<uint8_t>(raincoats ? Yellow : Lit);
    rect(x - 5, top - 1 + (9 - l), 2, l, sleeve);
    rect(x - 5, top - 2 + (9 - l), 2, 2, Skin);
    rect(x + 3, top - 1 + (9 - r), 2, r, sleeve);
    rect(x + 3, top - 2 + (9 - r), 2, 2, Skin);
  }
  if (w.holding && !working && w.role != Role::Rigger) {
    const double p = pass ? std::min(1.0, pass->climber->timer / 0.35) : 0;
    const Worker& other = !pass ? w : pass->climber == &w ? *pass->carriers[pass->firstCarrier] : *pass->climber;
    bar(x + roundOf((other.x - w.x) * p * p * (3 - 2 * p)), top - 7, false);
  }
  if (w.role == Role::Banger) {  // hammer
    rect(x + (flip ? -5 : 4), top - 10, 1, 9, Brown);
    rect(x + (flip ? -7 : 2), top - 13, 5, 4, Grey);
  }
  if (w.role == Role::Kicker) generator(world, x, y);
  if (w.role == Role::Cleaner) cleaning(world, w, x, y, top);
  if (w.role == Role::Fixer) toolbox(world, w, x, y, top, flip);
  if (w.role == Role::Foreman && scene.phase == ScenePhase::Fail && scene.timer > 0.4) text("!", x - 2, top - 10, Yellow);
  if (w.role == Role::Medic) medic(world, w, x, y, top, flip);
  if (w.role == Role::Guest && w.digit == 0) trolley(world, x, w.cake);
  if (treat && scene.phase != ScenePhase::Bring && (w.role == Role::Guest || w.role == Role::Foreman))
    enjoy(scene, w, x, top, flip);
  if (ouch) {
    if (scene.timer < 0.7) text("!", x - 2, top - 18, Yellow);
    else stars(world, x, top - 12);
  }
  if (wet) umbrella(x, top, w.role == Role::Foreman ? static_cast<uint8_t>(Sky) : DISCO[w.digit]);
  if (w.role == Role::Foreman && strike >= 0 && strike < 1.5) text("!", x - 2, top - 26, Yellow);  // what a shock
  if (w.sooty && !zapped) {  // still smoking and dizzy
    smoke(world, x, top);
    stars(world, x, top - 4);
  }
  if (w.role == Role::Sleeper) {  // a coffee, now and then a sip or a big yawn
    const int s = flip ? -1 : 1, t = (world.tick + w.digit * 131) % 480;
    const bool sip = !w.moving && t < 80, yawn = !w.moving && t >= 240 && t < 330;
    const int cx = x + s * (sip ? 5 : 6), cy = sip ? top + 3 : top + 8;
    rect(std::min(x + s * 3, cx), cy + 2, 4, 2, Lit);
    rect(cx - 1, cy, 4, 4, Pale);
    rect(cx - 1, cy, 4, 1, Brown);
    rect(cx + world.tick / 20 % 2, cy - 3 - world.tick / 10 % 3, 1, 2, Grey);  // steam
    if (yawn) {
      rect(x + (flip ? -2 : 1), top + 4, 2, 2, Black);
      rect(x - s * 5, top - 4, 2, 11, Lit);
      rect(x - s * 5, top - 6, 2, 2, Skin);
    }
  }
  if (w.role == Role::Witness && scene.phase == ScenePhase::Gone) {  // shrug
    rect(x - 8, top + 7, 3, 2, Lit);
    rect(x - 9, top + 5, 2, 2, Skin);
    rect(x + 6, top + 7, 3, 2, Lit);
    rect(x + 8, top + 5, 2, 2, Skin);
    text("?", x - 2, top - 10, Yellow);
  }
  if (w.role == Role::Foreman && scene.phase == ScenePhase::Drop && !floating)  // seeing stars
    stars(world, x, top - 4);
  if (w.role == Role::Lurer) {  // a fish on a rod, dangled in front of the cat
    const int s = flip ? -1 : 1, sway = world.tick / 20 % 2;
    for (int i = 0; i < 12; i++) rect(x + s * (4 + i), top - 4 - i, 1, 2, Brown);
    rect(x + s * 16, top - 15, 1, 7, Grey);
    const int fx = x + s * 16 - 3 + sway;
    rect(fx, top - 8, 5, 3, Pale);
    rect(fx + 5, top - 9, 2, 1, Pale);
    rect(fx + 5, top - 5, 2, 1, Pale);
    rect(fx + 1, top - 7, 1, 1, Black);
  }
  if (w.hasLadder && !raised) {  // folded, carried at the hip
    rect(x - 15, y - 9, 30, 1, Sky);
    rect(x - 15, y - 5, 30, 1, Sky);
    for (int i = -13; i < 15; i += 5) rect(x + i, y - 8, 1, 3, Sky);
  }
  if (w.role == Role::Foreman) {
    const bool checking = w.check > 0, noting = w.plan == 2 && w.timer > 0;
    const int cx = flip ? x - 8 : x + 4, cy = checking || noting ? top + 4 : top + 7;  // clipboard
    rect(cx, cy, 5, 6, Brown);
    rect(cx + 1, cy + 1, 3, 4, Pale);
    if (noting) rect(cx + 1 + world.tick / 8 % 3, cy + 2, 1, 2, Black);  // pen
    const bool whistling =
        ringing || (onBreak && (scene.phase == ScenePhase::Call || scene.phase == ScenePhase::Warn)) ||
        (scene.phase == ScenePhase::Caught && scene.timer > 0);
    if (whistling && !checking && !w.moving) {  // whistle, with sound lines on the beat
      rect(flip ? x - 6 : x + 3, top + 4, 3, 2, Grey);
      if ((ringing ? world.alarm->ticks : world.tick) / 8 % 2) {
        const int lines[3][3] = {{8, 1, 3}, {9, 4, 4}, {8, 7, 3}};
        for (const auto& n : lines) rect(flip ? x - n[0] - n[2] + 1 : x + n[0], top + n[1], n[2], 1, Yellow);
      }
    }
    if (onBreak && scene.phase == ScenePhase::Eat && scene.timer > 9) {  // time to get going: a clock over his head
      const int y0 = top - 15, hand = static_cast<int>(scene.timer * 4) % 4;
      const int dx[4] = {0, 1, 0, -3}, dy[4] = {2, 5, 6, 5};
      rect(x - 4, y0, 9, 11, Pale);
      rect(x - 5, y0 + 1, 11, 9, Pale);
      rect(x, y0 + 2, 1, 4, Black);
      rect(x + dx[hand], y0 + dy[hand], hand % 2 ? 3 : 1, hand % 2 ? 1 : 3, Black);
    }
    bool working = false;
    for (const Crew& c : world.crews) working |= c.active;
    if (rest && !ringing && !checking && !w.moving && working && world.tick % 240 < 90) text("PST!", flip ? x - 2 : x - 20, top - 11, Pale);
    if (scene.phase == ScenePhase::Shoo && scene.timer > 0) {  // shakes his fist
      const int fist = static_cast<int>(scene.timer * 8) % 2 * 3, at = flip ? x - 8 : x + 6;
      rect(at, top - 1 + fist, 2, 8 - fist, Vest);
      rect(at - 1, top - 4 + fist, 4, 3, Skin);
      text("HE!", x - 8, top - 14, Yellow);
    }
    if (checking) {  // tick mark over his head
      rect(cx + 1 + static_cast<int>(w.check * 8) % 3, cy + 2, 1, 2, Black);
      const int dy[9] = {4, 5, 6, 5, 4, 3, 2, 1, 0};
      for (int i = 0; i < 9; i++) rect(x - 4 + i, top - 11 + dy[i], 1, 3, Green);
    }
  }
}

void bird(const World& world, int y) {  // flies in for the crumbs, and off at the whistle
  const Scene& scene = world.scene;
  const bool away = scene.phase == ScenePhase::Warn;
  const double t = away ? 0 : scene.timer - 2;
  if (t < 0) return;
  const double d = away ? scene.timer * 90 : std::max(0.0, 1.6 - t) * 70;  // distance from its place
  const int x = roundOf(219 + d), by = roundOf(y - d * 0.7);
  const bool flying = d > 0;
  const int s = away ? 1 : -1, peck = !flying && static_cast<int>(t * 3) % 3 == 0 ? 2 : 0;
  rect(x - 2, by - 4, 5, 3, Pale);
  rect(x - s * 3, by - 4, 1, 1, Pale);
  rect(x + s * 2 - 1, by - 6 + peck, 3, 3, Pale);
  rect(x + s * 2, by - 5 + peck, 1, 1, Black);
  rect(x + s * 4, by - 4 + peck, 1, 1, Vest);
  if (flying) {
    rect(x - 1, by - (world.tick / 5 % 2 ? 7 : 3), 3, 3, Grey);
  } else {
    rect(x - 1, by - 1, 1, 1, Vest);
    rect(x + 1, by - 1, 1, 1, Vest);
  }
}

void lunch(const World& world) {  // the beam and everybody on it
  const Scene& scene = world.scene;
  const int y = roundOf(scene.beam);
  const bool eating = scene.phase == ScenePhase::Eat;
  rect(96, y, 128, 6, Grey);  // steel girder
  rect(96, y + 2, 128, 2, Trousers);
  for (int x = 100; x < 222; x += 12) rect(x, y + 2, 1, 2, Grey);
  rect(146, y - 3, 5, 3, Yellow);  // shackles
  rect(170, y - 3, 5, 3, Yellow);

  const int seats[4] = {112, 134, 186, 208};  // either side of the cables
  for (int i = 0; i < 4; i++) {
    const int x = seats[i], top = y - 12;
    const bool flip = i % 2 == 1;  // sit in pairs, chatting
    const int s = flip ? -1 : 1;
    const double beat = scene.timer + i * 0.7;
    const bool bite = eating && std::fmod(beat, 2.4) < 0.8;  // hand at the mouth
    const bool chew = eating && !bite && static_cast<int>(beat * 5) % 2;
    seated(x, y, flip, HEAD, chew, (world.tick / 24 + i) % 2);
    const int hx = x + s * (bite ? 5 : 6), hy = bite ? top + 4 : top + 9;
    rect(std::min(x + s * 3, hx), hy + 2, std::abs(hx - x - s * 3) + 1, 2, Lit);
    rect(hx, hy + 2, 2, 2, Skin);
    sprite(SNACKS[i], 4, hx - 2 + s * 2, hy - 1, flip);
  }
  if (eating || scene.phase == ScenePhase::Warn) bird(world, y);
}

void cat(const Scene& s) {
  const int x = roundOf(s.x), y = roundOf(s.y);
  const bool leaping = s.phase == ScenePhase::Up || s.phase == ScenePhase::Down || s.phase == ScenePhase::Off;
  sprite(leaping                          ? CAT_LEAP
         : s.moving                       ? CAT_WALK[static_cast<int>(s.anim * 7) % 2]
         : s.phase == ScenePhase::Sleep ? CAT_SLEEP
                                          : CAT_SIT,
         8, x - 8, y - 8, s.dir < 0);
  if (s.phase == ScenePhase::Sleep) zzz(s.timer, x + 8, y - 14);
  if (s.phase == ScenePhase::Startled || s.phase == ScenePhase::Sulk) text("!", x - 2, y - 18, Yellow);
}

struct Area { Page page; Button button; int x, y, w, h; const char* label; };
const Area AREAS[] = {
    {Page::Menu, Button::OpenAlarm, 8, 28, 148, 54, "WECKER"},       {Page::Menu, Button::OpenTimer, 164, 28, 148, 54, "TIMER"},
    {Page::Menu, Button::OpenWeather, 8, 86, 148, 54, "WETTER"},     {Page::Menu, Button::OpenBirthdays, 164, 86, 148, 54, "GEBURTSTAGE"},
    {Page::Menu, Button::OpenLight, 8, 144, 148, 54, "HELLIGKEIT"},  {Page::Menu, Button::OpenWifi, 164, 144, 148, 54, "WLAN"},
    {Page::Timer, Button::TimerDown, 20, 42, 64, 64, "-"}, {Page::Timer, Button::TimerUp, 236, 42, 64, 64, "+"},
    {Page::Timer, Button::Timer3, 20, 130, 52, 42, "3"},   {Page::Timer, Button::Timer5, 77, 130, 52, 42, "5"},
    {Page::Timer, Button::Timer10, 134, 130, 52, 42, "10"}, {Page::Timer, Button::Timer15, 191, 130, 52, 42, "15"},
    {Page::Timer, Button::Timer30, 248, 130, 52, 42, "30"},
    {Page::Timer, Button::TimerStart, 20, 194, 137, 38, ""}, {Page::Timer, Button::Done, 163, 194, 137, 38, "FERTIG"},
    {Page::Birthdays, Button::Birthday1, 20, 40, 280, 42, ""}, {Page::Birthdays, Button::Birthday2, 20, 90, 280, 42, ""},
    {Page::Birthdays, Button::Birthday3, 20, 140, 280, 42, ""}, {Page::Birthdays, Button::Done, 95, 194, 130, 38, "FERTIG"},
    {Page::Birthday, Button::BirthName, 8, 36, 304, 42, ""},
    {Page::Birthday, Button::BirthDayDown, 84, 88, 48, 42, "-"},    {Page::Birthday, Button::BirthDayUp, 264, 88, 48, 42, "+"},
    {Page::Birthday, Button::BirthMonthDown, 84, 138, 48, 42, "-"}, {Page::Birthday, Button::BirthMonthUp, 264, 138, 48, 42, "+"},
    {Page::Birthday, Button::BirthDelete, 8, 194, 146, 38, ""},     {Page::Birthday, Button::BirthSave, 166, 194, 146, 38, "FERTIG"},
    {Page::Weather, Button::ChangeTown, 20, 142, 280, 42, "ORT ~NDERN"}, {Page::Weather, Button::Done, 95, 194, 130, 38, "FERTIG"},
    {Page::Keyboard, Button::KeyCancel, 4, 200, 100, 36, "ZUR}CK"}, {Page::Keyboard, Button::KeyErase, 110, 200, 100, 36, "L{SCHEN"},
    {Page::Keyboard, Button::KeyOk, 216, 200, 100, 36, "OK"},
    {Page::Wifi, Button::StartSetup, 20, 142, 280, 42, "NEU EINRICHTEN"}, {Page::Wifi, Button::Done, 95, 194, 130, 38, "FERTIG"},
    {Page::WifiSetup, Button::CancelSetup, 95, 194, 130, 38, "ABBRECHEN"},
    {Page::Menu, Button::Cleanliness, 8, 202, 148, 34, "SAUBERKEIT"},{Page::Menu, Button::Done, 164, 202, 148, 34, "FERTIG"},
    {Page::Alarm, Button::HourUp, 40, 40, 88, 38, "+"},     {Page::Alarm, Button::MinuteUp, 184, 40, 88, 38, "+"},
    {Page::Alarm, Button::HourDown, 40, 146, 88, 38, "-"},  {Page::Alarm, Button::MinuteDown, 184, 146, 88, 38, "-"},
    {Page::Alarm, Button::Toggle, 20, 194, 62, 38, ""},     {Page::Alarm, Button::Days, 92, 194, 110, 38, ""},
    {Page::Alarm, Button::Done, 212, 194, 88, 38, "FERTIG"},
    {Page::Light, Button::DayDown, 126, 38, 56, 42, "-"},   {Page::Light, Button::DayUp, 256, 38, 56, 42, "+"},
    {Page::Light, Button::NightDown, 126, 88, 56, 42, "-"}, {Page::Light, Button::NightUp, 256, 88, 56, 42, "+"},
    {Page::Light, Button::LimitDown, 126, 138, 56, 42, "-"}, {Page::Light, Button::LimitUp, 256, 138, 56, 42, "+"},
    {Page::Light, Button::Done, 170, 194, 130, 38, "FERTIG"},
};

void button(const Area& a, const char* label, bool lit, bool pressed) {
  rect(a.x, a.y, a.w, a.h, pressed ? Sky : lit ? Yellow : Floor);
  const int scale = strlen(label) == 1 ? 4 : 2;
  text(label, a.x + (a.w - textWidth(label, scale)) / 2, a.y + (a.h - 7 * scale) / 2, lit || pressed ? Black : Pale, scale);
}

const char* const WAVES[] = {"..#####..", ".#.....#.", "#..###..#", "..#...#..", "....#....", "...###...", "....#...."};
const char* const SUN[] = {"....#....", ".#.....#.", "...###...", "..#####..", "#.#####.#", "..#####..", "...###...", ".#.....#.", "....#...."};

void icon(const char* const* rows, int count, int cx, int cy, int scale) {
  for (int j = 0; j < count; j++)
    for (int i = 0; i < 9; i++)
      if (rows[j][i] == '#') rect(cx + (2 * i - 9) * scale / 2, cy + (2 * j - count) * scale / 2, scale, scale, Yellow);
}
}  // namespace

static void timeLeft(const Timer& timer, char* s, size_t size) {
  const int sec = (timer.left + TICKS - 1) / TICKS;
  snprintf(s, size, "%d:%02d", sec / 60, sec % 60);
}

static void sign(const Timer& timer) {  // time left on the timer, held up by its worker
  const Worker& m = timer.man;
  char s[16];
  timeLeft(timer, s, sizeof s);
  const int w = static_cast<int>(strlen(s)) * 6 + 5, x0 = roundOf(m.x) - w / 2, y = roundOf(m.y - m.hop) - 31;
  rect(x0, y, w, 13, Black);
  rect(x0 + 1, y + 1, w - 2, 11, timer.state == TimerState::Ringing && timer.ticks % 30 < 15 ? Pale : Yellow);
  text(s, x0 + 3, y + 3, Black);
}

void drawClock(const World& world, int seconds, const Date& date) {
  const Scene& scene = world.scene;
  december = date.month == 11;
  rest = resting(world);
  const bool raining = scene.phase == ScenePhase::Rain;
  const double strike = raining ? scene.timer - 4.5 : -1;
  background(strike >= 0 && strike < 0.08 ? Sky : Wall);
  const bool onBreak = world.scene.kind == SceneKind::Break;
  if (onBreak)
    for (int x : {148, 172}) rect(x, 0, 1, std::max(0, roundOf(world.scene.beam)), Grey);  // cables
  const WeatherKind sky = world.weather.kind;
  raincoats = sky == WeatherKind::Rain || sky == WeatherKind::Thunder;
  weatherInSky(world);
  if (raining && !raincoats) shower(world);
  if (scene.kind == SceneKind::Rain && !raincoats && sky != WeatherKind::Snow) gagClouds(world);
  const bool discoOn = scene.phase == ScenePhase::Dance;
  if (discoOn) disco(world);
  if (scene.kind == SceneKind::Cake && scene.phase != ScenePhase::Bring) confetti(world);
  const bool ringing = world.alarm && world.alarm->state == AlarmState::Ringing;
  if (ringing) {
    centred("TIPPEN: SCHLUMMERN  HALTEN: AUS", 18, Yellow);
  } else if (world.timer && world.timer->state == TimerState::Ringing) {
    centred("ZEIT IST UM!  TIPPEN: AUS", 18, Yellow);
  } else if (scene.kind == SceneKind::Beer) {
    centred(scene.phase == ScenePhase::Toast ? "PROST!" : "FEIERABEND!", 18, Yellow);
  } else if (scene.kind == SceneKind::Cake) {
    const char* names = world.surprises ? world.surprises->names : "";
    char s[80];
    snprintf(s, sizeof s, "ALLES GUTE, %s!", names);
    centred(names[0] && strlen(s) <= 53 ? s : "ALLES GUTE ZUM GEBURTSTAG!", 18, Yellow);
  } else {
    char s[64];
    snprintf(s, sizeof s, "%s, %d. %s %d", DAYS[date.weekday], date.day, MONTHS[date.month], date.year);
    centred(s, 18, Pale);
  }
  smallTime(seconds);
  if (world.alarm) alarmStatus(world);
  if (world.wifi >= 0) wifiStatus(world.wifi);
  if (sky != WeatherKind::None) temperature(world.weather);

  office(world);

  for (int seg : {1, 2}) {  // colon
    const int y = DIGIT_Y + SEGMENTS[seg].cy - 5;
    for (int i = 0; i < 11; i++) {
      const int inset = std::max({0, 2 - i, i - 8});
      rect(155 + inset, y + i, 11 - 2 * inset, 1,
           discoOn ? DISCO[(static_cast<int>(scene.timer * 4) + seg) % 5] : static_cast<uint8_t>(i > 8 ? Shade : Lit));
    }
    if (sky == WeatherKind::Snow) rect(156, y - 1, 9, 2, Grey);
  }

  struct { int x, y, k; } onTheMove[8];  // at most one piece per climber and crane worker
  int moves = 0;
  const bool broken = scene.kind == SceneKind::Fix && scene.phase != ScenePhase::Jump;
  for (int d = 0; d < 4; d++) {
    const Crew& crew = world.crews[d];
    int hit = 0;
    for (const Worker& w : world.workers)
      if (w.role == Role::Banger && w.digit == d && w.hop > 7) hit = -1;
    for (int s = 0; s < 7; s++) {
      const Worker* by = nullptr;  // who is working on it
      if (crew.active && crew.rigger && crew.craneJobs[crew.craneJob].seg == s) by = crew.rigger;
      else if (crew.active && crew.climber && crew.jobs[crew.job].seg == s) by = crew.climber;
      const bool moving = by && by->phase == Phase::Work;
      if (!(world.masks[d] >> s & 1) && !moving) continue;
      if (broken && scene.digit == d && scene.spot == s) continue;  // drawn in front of the others
      if (moving) {
        const bool crane = by == crew.rigger;
        const double way = onItsWay(by->timer, (crane ? crew.craneJobs[crew.craneJob] : crew.jobs[crew.job]).add);
        if (way < 1) {  // drawn in front of all digits
          const double x = by->x, y = crane ? by->y + 5 + by->load * 12 : by->y - 24;
          onTheMove[moves++] = {roundOf(x + (DIGIT_X[d] + SEGMENTS[s].cx - x) * way), roundOf(y + (DIGIT_Y + SEGMENTS[s].cy - y) * way),
                                SEGMENTS[s].vertical ? roundOf(9 * way) : 0};
          continue;
        }
      }
      const int shake = moving ? static_cast<int>(by->timer * 14) % 2 : 0;
      bar(DIGIT_X[d] + SEGMENTS[s].cx + shake, DIGIT_Y + SEGMENTS[s].cy + hit, SEGMENTS[s].vertical);
      const bool vertical = SEGMENTS[s].vertical;
      if (world.surprises) {
        const int kind = s ? 0 : world.surprises->marks[d], x = DIGIT_X[d] + SEGMENTS[s].cx + shake, y = DIGIT_Y + SEGMENTS[s].cy + hit;
        grime(x, y, vertical, std::max(0, world.surprises->dirt[d][s] - kind), d * 7 + s);
        mark(x, y, kind);
      }
      const bool open = !vertical || ((s == 1 || s == 5) && !(world.masks[d] & 1));  // nothing above it
      if (sky == WeatherKind::Snow && !moving && open)
        snowOn(DIGIT_X[d] + SEGMENTS[s].cx, DIGIT_Y + SEGMENTS[s].cy + hit - (vertical ? 23 : 5), vertical);
    }
  }
  for (int i = 0; i < moves; i++) turningBar(onTheMove[i].x, onTheMove[i].y, onTheMove[i].k);
  if (broken) brokenBar(world);
  if (december && date.day >= 17 && date.day <= 26) tree(world);
  if (scene.kind == SceneKind::Drop && scene.phase != ScenePhase::Carry) {  // the piece that got away
    const double p = scene.phase == ScenePhase::Fall ? std::min(1.0, scene.timer * 4) : 1;
    bar(roundOf(scene.x) - scene.side * roundOf(18 * p), 198 + roundOf(18 * p), false);
  }
  const bool timing = world.timer && world.timer->man.x > -30;
  if (timing) worker(world, world.timer->man);
  for (const Worker& w : world.workers) if (w.role == Role::Foreman) worker(world, w);
  for (const Worker& w : world.workers) if (w.role != Role::Foreman) worker(world, w);
  if (onBreak) lunch(world);
  if (strike >= 0 && strike < 0.35) lightning(roundOf(scene.helper->x), FLOOR_Y - 34);
  if (world.scene.kind == SceneKind::Cat) cat(world.scene);
  if (world.scene.kind == SceneKind::Pigeon) pigeon(world.scene);
  if (world.surprises && world.surprises->dust.timer >= 0) dust(*world.surprises);
  if (world.scene.kind == SceneKind::Ufo) saucer(world);
  if (world.scene.phase == ScenePhase::Pack) gleam(world);
  const int level = lightLevel(world.scene);
  if (level < 5) darken(world, level);
  if (timing) sign(*world.timer);  // it can be read in the dark, too
}

void drawMessage(const char* const* lines, int count) {
  background();
  centred(lines[0], 40, Yellow, 2);
  for (int i = 1; i < count; i++) centred(lines[i], 64 + i * 20, Pale, 1);
}

void drawTimerPage(const Timer& timer, Button pressed) {
  rect(0, 0, SCREEN_W, SCREEN_H, Wall);
  centred("TIMER", 12, Pale, 2);
  const bool idle = timer.state == TimerState::Idle;
  char s[16];
  if (idle) {
    snprintf(s, sizeof s, "%d", timer.minutes);
    centred(timer.minutes == 1 ? "MINUTE" : "MINUTEN", 108, Pale);
  } else {
    timeLeft(timer, s, sizeof s);
  }
  centred(s, idle ? 53 : 80, Yellow, idle ? 6 : 8);
  for (const Area& a : AREAS) {
    if (a.page != Page::Timer) continue;
    const bool on = a.button == pressed;
    if (a.button >= Button::Timer3 && a.button <= Button::Timer30) {
      if (!idle) continue;
      rect(a.x, a.y, a.w, a.h, on ? Sky : Floor);
      text(a.label, a.x + (a.w - textWidth(a.label, 2)) / 2, a.y + 14, on ? Black : Pale, 2);
    } else if (idle || a.button == Button::TimerStart || a.button == Button::Done) {
      button(a, a.button == Button::TimerStart ? (idle ? "START" : "STOPP") : a.label, false, on);
    }
  }
}

void drawMenuPage(const Alarm& alarm, const Timer& timer, const Light& light, const WifiInfo& network, const WeatherInfo& weather,
                  const Birthday* birthdays, int cleanliness, Button pressed) {
  rect(0, 0, SCREEN_W, SCREEN_H, Wall);
  centred("EINSTELLUNGEN", 7, Pale, 2);
  for (const Area& a : AREAS) {
    if (a.page != Page::Menu) continue;
    const bool on = a.button == pressed;
    if (a.button == Button::Done) {
      button(a, a.label, false, on);
      continue;
    }
    // Tile: name, icon and current setting
    rect(a.x, a.y, a.w, a.h, on ? Sky : Floor);
    if (a.button == Button::Cleanliness) {  // no page of its own, a tap changes it
      static const char* const LEVELS[] = {"GERING", "NORMAL", "HOCH", "BLITZBLANK"};
      const char* level = LEVELS[cleanliness];
      text(a.label, a.x + 9, a.y + 4, on ? Black : Pale, 2);
      text(level, a.x + a.w - 9 - textWidth(level), a.y + 23, on ? Black : Yellow);
      continue;
    }
    char s[40];
    const int cx = a.x + 18, cy = a.y + 38;
    if (a.button == Button::OpenAlarm) {
      icon(BELL, 8, cx, cy, 2);
      if (alarm.enabled) snprintf(s, sizeof s, "%02d:%02d %s", alarm.minute / 60, alarm.minute % 60, REPEATS[static_cast<int>(alarm.repeat)]);
      else snprintf(s, sizeof s, "AUS");
    } else if (a.button == Button::OpenTimer) {
      static const char* const GLASS[] = {"#########", ".#.....#.", ".#######.", "..#####..", "...###...", "..#.#.#..", ".#.###.#.", "#########"};
      icon(GLASS, 8, cx, cy, 2);
      if (timer.state == TimerState::Idle) snprintf(s, sizeof s, "AUS");
      else timeLeft(timer, s, sizeof s);
    } else if (a.button == Button::OpenLight) {
      icon(SUN, 9, cx, cy, 2);
      snprintf(s, sizeof s, "%d%% / %d%%", light.day, light.night);
    } else if (a.button == Button::OpenWeather) {
      Weather cloudy;
      cloudy.kind = WeatherKind::Cloudy;
      icon(weatherIcon(cloudy).rows, 8, cx, cy, 2);
      if (weather.now.kind != WeatherKind::None) snprintf(s, sizeof s, "%d^C", weather.now.temp);
      else snprintf(s, sizeof s, "%s", weather.state == WeatherState::Off ? "AUS" : "KEINE DATEN");
    } else if (a.button == Button::OpenBirthdays) {
      static const char* const CAKE[] = {"....#....", ".........", "....#....", "....#....", ".#######.", ".#.#.#.#.", ".#######.", "#########"};
      icon(CAKE, 8, cx, cy, 2);
      int count = 0;
      for (int i = 0; i < BIRTHDAYS; i++) count += birthdays[i].day > 0;
      if (count) snprintf(s, sizeof s, "%d %s", count, count == 1 ? "EINTRAG" : "EINTR~GE");
      else snprintf(s, sizeof s, "KEINE");
    } else {
      icon(WAVES, 7, cx, cy, 2);
      if (!network.connected) snprintf(s, sizeof s, "GETRENNT");
      else if (strlen(network.name) > 17) snprintf(s, sizeof s, "%.15s..", network.name);
      else snprintf(s, sizeof s, "%s", network.name);
    }
    text(a.label, a.x + 9, a.y + 8, on ? Black : Pale, 2);
    text(s, a.x + a.w - 9 - textWidth(s), a.y + 35, on ? Black : Yellow);
  }
}

void drawWeatherPage(const WeatherInfo& weather, Button pressed) {
  rect(0, 0, SCREEN_W, SCREEN_H, Wall);
  centred("WETTER", 14, Pale, 2);
  const char* const states[] = {"KEIN ORT EINGESTELLT", "WIRD GESUCHT...", "ORT NICHT GEFUNDEN", "KEINE VERBINDUNG ZUM WETTERDIENST", ""};
  if (weather.place[0]) centred(weather.place, 48, Yellow, strlen(weather.place) > 25 ? 1 : 2);
  if (weather.now.kind != WeatherKind::None) {
    const char* const names[] = {"", "KLAR", "BEW{LKT", "NEBEL", "REGEN", "SCHNEE", "GEWITTER"};
    char s[32];
    snprintf(s, sizeof s, "%d^C  %s", weather.now.temp, names[static_cast<int>(weather.now.kind)]);
    centred(s, 80, Pale, 2);
  }
  centred(states[static_cast<int>(weather.state)], 106, Sky);
  centred("DATEN: OPEN-METEO.COM", 124, Trousers);
  for (const Area& a : AREAS)
    if (a.page == Page::Weather) button(a, a.label, false, a.button == pressed);
}

namespace {
const char* const KEYS[4] = {"1234567890-", "QWERTZUIOP}", "ASDFGHJKL{~", "YXCVBNM.   "};  // the last three are one wide space key
constexpr int KEY_W = 29, KEY_H = 32, KEYS_Y = 66;
}

char keyAt(int x, int y) {
  if (y < KEYS_Y || y >= KEYS_Y + 4 * KEY_H || x < 0 || x >= 11 * KEY_W) return 0;
  return KEYS[(y - KEYS_Y) / KEY_H][x / KEY_W];
}

void drawBirthdaysPage(const Birthday* birthdays, Button pressed) {
  rect(0, 0, SCREEN_W, SCREEN_H, Wall);
  centred("GEBURTSTAGE", 14, Pale, 2);
  for (const Area& a : AREAS) {
    if (a.page != Page::Birthdays) continue;
    const bool on = a.button == pressed;
    if (a.button == Button::Done) {
      button(a, a.label, false, on);
      continue;
    }
    const Birthday& b = birthdays[static_cast<int>(a.button) - static_cast<int>(Button::Birthday1)];
    rect(a.x, a.y, a.w, a.h, on ? Sky : Floor);
    if (!b.day) {
      text("+ EINTRAGEN", a.x + 12, a.y + 14, on ? Black : Trousers, 2);
      continue;
    }
    char s[24];
    snprintf(s, sizeof s, "%d. %s", b.day, MONTHS[b.month - 1]);
    text(b.name[0] ? b.name : "OHNE NAMEN", a.x + 12, a.y + 14, on ? Black : Pale, 2);
    text(s, a.x + a.w - 12 - textWidth(s), a.y + 18, on ? Black : Yellow);
  }
}

void drawBirthdayPage(const Birthday& birthday, bool isNew, Button pressed) {
  rect(0, 0, SCREEN_W, SCREEN_H, Wall);
  centred("GEBURTSTAG", 12, Pale, 2);
  for (const Area& a : AREAS) {
    if (a.page != Page::Birthday) continue;
    const char* label = a.button == Button::BirthName     ? (birthday.name[0] ? birthday.name : "NAME EINGEBEN")
                        : a.button == Button::BirthDelete ? (isNew ? "ABBRECHEN" : "L{SCHEN")
                                                          : a.label;
    if (a.button == Button::BirthName) {  // also for a name with a single letter
      rect(a.x, a.y, a.w, a.h, a.button == pressed ? Sky : Floor);
      centred(label, a.y + 14, a.button == pressed ? Black : birthday.name[0] ? Yellow : Pale, 2);
    } else {
      button(a, label, false, a.button == pressed);
    }
  }
  char s[8];
  snprintf(s, sizeof s, "%d", birthday.day);
  const auto row = [](const char* label, const char* value, int y) {
    text(label, 8, y, Pale, 2);
    text(value, 198 - textWidth(value, 2) / 2, y, Yellow, 2);
  };
  row("TAG", s, 102);
  row("MONAT", MONTHS[birthday.month - 1], 152);
}

void drawKeyboardPage(const char* title, const char* typed, char pressedKey, Button pressed) {
  rect(0, 0, SCREEN_W, SCREEN_H, Wall);
  centred(title, 8, Pale);
  rect(4, 22, 312, 36, Floor);
  text(typed, 12, 33, Yellow, 2);
  rect(12 + static_cast<int>(strlen(typed)) * 12, 31, 2, 18, Pale);  // cursor
  for (int row = 0; row < 4; row++)
    for (int i = 0; i < 11; i++) {
      const char key = KEYS[row][i], label[2] = {key, 0};
      const bool space = key == ' ', on = key == pressedKey;
      if (space && i > 8) break;
      const int x = i * KEY_W, y = KEYS_Y + row * KEY_H, w = space ? 3 * KEY_W : KEY_W;
      rect(x + 1, y + 1, w - 2, KEY_H - 2, on ? Sky : Floor);
      if (space) text("LEER", x + (w - 47) / 2, y + 9, on ? Black : Pale, 2);
      else text(label, x + (w - 10) / 2, y + 9, on ? Black : Pale, 2);
    }
  for (const Area& a : AREAS)
    if (a.page == Page::Keyboard) button(a, a.label, false, a.button == pressed);
}

void drawWifiPage(const WifiInfo& network, Button pressed) {
  rect(0, 0, SCREEN_W, SCREEN_H, Wall);
  centred("WLAN", 14, Pale, 2);
  const char* name = network.name[0] ? network.name : "KEIN NETZ";
  centred(name, 56, Yellow, strlen(name) > 25 ? 1 : 2);
  centred(network.connected ? "VERBUNDEN" : "NICHT VERBUNDEN", 88, network.connected ? Green : Vest);
  if (network.connected) {
    char s[24];
    snprintf(s, sizeof s, "SIGNAL: %d%%", network.signal);
    centred(s, 108, Pale);
  }
  for (const Area& a : AREAS)
    if (a.page == Page::Wifi) button(a, a.label, false, a.button == pressed);
}

void drawWifiSetupPage(const char* password, bool canCancel, Button pressed) {
  rect(0, 0, SCREEN_W, SCREEN_H, Wall);
  centred("WLAN EINRICHTEN", 14, Pale, 2);
  centred("1. HANDY MIT DIESEM WLAN VERBINDEN:", 46, Pale);
  centred("CLOCKWORKER", 64, Yellow, 2);
  char s[32];
  snprintf(s, sizeof s, "PASSWORT %s", password);
  centred(s, 90, Yellow, 2);
  centred("2. IM BROWSER 192.168.4.1 AUFRUFEN", 124, Pale);
  centred("3. HEIMNETZ UND PASSWORT EINGEBEN", 144, Pale);
  if (!canCancel) return;
  centred("DAS ALTE NETZ BLEIBT BIS DAHIN GESPEICHERT", 170, Sky);
  for (const Area& a : AREAS)
    if (a.page == Page::WifiSetup) button(a, a.label, false, a.button == pressed);
}

void drawAlarmPage(const Alarm& alarm, Button pressed) {
  rect(0, 0, SCREEN_W, SCREEN_H, Wall);
  centred("WECKER", 14, Pale, 2);
  char s[16];
  snprintf(s, sizeof s, "%02d:%02d", alarm.minute / 60, alarm.minute % 60);
  text(s, 40, 84, alarm.enabled ? Yellow : Pale, 8);
  for (const Area& a : AREAS) {
    if (a.page != Page::Alarm) continue;
    const bool toggle = a.button == Button::Toggle;
    const char* label = toggle                    ? (alarm.enabled ? "AN" : "AUS")
                        : a.button == Button::Days ? REPEATS[static_cast<int>(alarm.repeat)]
                                                   : a.label;
    button(a, label, toggle && alarm.enabled, a.button == pressed);
  }
}

void drawLightPage(const Light& light, int sensor, Button pressed) {
  rect(0, 0, SCREEN_W, SCREEN_H, Wall);
  centred("HELLIGKEIT", 12, Pale, 2);
  for (const Area& a : AREAS)
    if (a.page == Page::Light) button(a, a.label, false, a.button == pressed);

  char s[24];
  const auto row = [&](const char* label, int y) {
    text(label, 10, y, Pale, 2);
    text(s, 219 - textWidth(s, 2) / 2, y, Yellow, 2);
  };
  snprintf(s, sizeof s, "%d%%", light.day);
  row("TAG", 52);
  snprintf(s, sizeof s, "%d%%", light.night);
  row("NACHT", 102);
  snprintf(s, sizeof s, "%d", light.darkAbove);
  row("DUNKEL AB", 152);

  snprintf(s, sizeof s, "SENSOR: %d", sensor);
  text(s, 10, 200, Pale);
  const bool dark = sensor > light.darkAbove;
  text("RAUM IST", 10, 216, Pale);
  text(dark ? "DUNKEL" : "HELL", 64, 216, dark ? Sky : Yellow);
}

Button buttonAt(Page page, int x, int y) {
  for (const Area& a : AREAS)
    if (a.page == page && x >= a.x && x < a.x + a.w && y >= a.y && y < a.y + a.h) return a.button;
  return Button::None;
}
