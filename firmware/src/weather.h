// Fetches the weather in its own task, so the clock never waits for the internet.
#pragma once
#include "scene.h"

constexpr int TOWN_LENGTH = 24;

void startWeather();                // reads the stored town
void setTown(const char* town);     // as typed; empty = off
const char* storedTown();           // for the main loop only
WeatherInfo weatherInfo();
bool weatherLoading();              // a request is under way
void pauseWeather(bool paused);     // while the Wi-Fi is being set up
