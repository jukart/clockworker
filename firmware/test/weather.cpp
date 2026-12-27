// c++ -std=c++17 test/weather.cpp src/sim.cpp -o /tmp/weather && /tmp/weather
#undef NDEBUG
#include "../src/weather_text.h"

#include <cassert>
#include <cstdio>

int main() {
  // Real answers of Open-Meteo
  Place p;
  assert(parsePlace(R"({"results":[{"id":2950159,"name":"Berlin","latitude":52.52437,"longitude":13.41053,"elevation":74.0,"country_code":"DE","country":"Deutschland","admin1":"Land Berlin"}],"generationtime_ms":0.67})", p));
  assert(!strcmp(p.latitude, "52.52437") && !strcmp(p.longitude, "13.41053") && !strcmp(p.name, "BERLIN, LAND BERLIN"));
  assert(!parsePlace(R"({"generationtime_ms":0.139337})", p));
  assert(!parsePlace("", p) && !parsePlace("<html>", p));
  assert(!parsePlace(R"({"results":[{"name":"X","latitude":"&a=1","longitude":2}]})", p));

  Weather w;
  assert(parseWeather(R"({"latitude":52.5,"current_units":{"time":"iso8601","temperature_2m":"\u00b0C","weather_code":"wmo code","is_day":""},"current":{"time":"2026-12-27T19:30","interval":900,"temperature_2m":4.7,"weather_code":3,"is_day":0}})", w));
  assert(w.temp == 5 && w.kind == WeatherKind::Cloudy && !w.day);
  assert(parseWeather(R"("current":{"temperature_2m":-3.6,"weather_code":73,"is_day":1})", w) && w.temp == -4 && w.kind == WeatherKind::Snow && w.day);
  assert(!parseWeather(R"("current":{"temperature_2m":null,"weather_code":73,"is_day":1})", w));
  assert(!parseWeather(R"({"error":true,"reason":"x"})", w));

  char s[64];
  toScreenText("Österreich, Zürich, Gießen, São José", s, sizeof s);
  assert(!strcmp(s, "{STERREICH, Z}RICH, GIESSEN, SAO JOSE"));
  toScreenText("München", s, 4);
  assert(!strcmp(s, "M}N"));
  toUrlText("BAD T{LZ", s, sizeof s);
  assert(!strcmp(s, "BAD%20T%C3%96LZ"));
  toUrlText("}}}}", s, 14);  // never cut inside a character
  assert(!strcmp(s, "%C3%9C%C3%9C"));
  puts("weather: ok");
}
