// Draws into a 16-colour frame buffer. A port of ../../src/render.js, plus the
// alarm editor and message screens. Plain C++ without Arduino.
#pragma once
#include <cstdint>

#include "sim.h"

struct Date { int year, month, day, weekday; };  // month 0-11, weekday 0-6 from Sunday

constexpr int ROW_BYTES = SCREEN_W / 2;              // two pixels per byte, left one in the high bits
extern uint8_t frame[SCREEN_H][ROW_BYTES];
extern const uint32_t PALETTE[16];                   // 0xRRGGBB

void drawClock(const World& world, int seconds, const Date& date);
void drawMessage(const char* const* lines, int count);  // capitals only; first line is the title

// Screen brightness, adjustable on the clock
struct Light {
  int day = 90, night = 35;  // percent, 10-100
  int darkAbove = 400;       // light sensor limit: higher readings mean a dark room
};

enum class Page : uint8_t { Clock, Menu, Alarm, Light, Wifi, WifiSetup, Weather, Keyboard, Birthdays, Birthday, Timer };
enum class Button : uint8_t {
  None, Done, OpenAlarm, OpenLight, OpenWifi,
  HourUp, HourDown, MinuteUp, MinuteDown, Toggle, Days,
  DayDown, DayUp, NightDown, NightUp, LimitDown, LimitUp,
  StartSetup, CancelSetup,
  OpenWeather, ChangeTown, KeyCancel, KeyErase, KeyOk,
  OpenTimer, TimerDown, TimerUp, Timer3, Timer5, Timer10, Timer15, Timer30, TimerStart,
  Cleanliness,
  OpenBirthdays, Birthday1, Birthday2, Birthday3,
  BirthName, BirthDayDown, BirthDayUp, BirthMonthDown, BirthMonthUp, BirthDelete, BirthSave,
};
struct WifiInfo {
  char name[33];  // as broadcast by the router, may be empty
  bool connected;
  int signal;     // percent
};
enum class WeatherState : uint8_t { Off, Searching, NotFound, Offline, Ok };
struct WeatherInfo {
  WeatherState state = WeatherState::Off;
  char place[48] = "";
  Weather now;
};
void drawTimerPage(const Timer& timer, Button pressed);
void drawMenuPage(const Alarm& alarm, const Timer& timer, const Light& light, const WifiInfo& network, const WeatherInfo& weather,
                  const Birthday* birthdays, int cleanliness, Button pressed);
void drawBirthdaysPage(const Birthday* birthdays, Button pressed);
void drawBirthdayPage(const Birthday& birthday, bool isNew, Button pressed);
void drawWeatherPage(const WeatherInfo& weather, Button pressed);
// Texts use the characters of the font: ~ { } for the capital umlauts A O U, ^ for the degree sign
void drawKeyboardPage(const char* title, const char* typed, char pressedKey, Button pressed);
char keyAt(int x, int y);  // 0 = no key there
void drawWifiPage(const WifiInfo& network, Button pressed);
void drawWifiSetupPage(const char* password, bool canCancel, Button pressed);
void drawAlarmPage(const Alarm& alarm, Button pressed);
void drawLightPage(const Light& light, int sensor, Button pressed);
Button buttonAt(Page page, int x, int y);
