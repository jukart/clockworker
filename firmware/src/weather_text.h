// Text handling for the weather: plain C++ without Arduino, tested by test/weather.cpp.
#pragma once
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "sim.h"

// Turns UTF-8 into the characters of the screen font: capitals, ~ { } for the umlauts, accents dropped.
inline void toScreenText(const char* in, char* out, size_t size) {
  size_t n = 0;
  const auto put = [&](char c) { if (n + 1 < size) out[n++] = c; };
  while (*in) {
    const unsigned char c = *in++;
    if (c >= 'a' && c <= 'z') put(c - 32);
    else if (c < 0x80) put(strchr("~{}^", c) || c < ' ' ? ' ' : c);
    else if (c == 0xc3 && *in) {  // Latin letters
      const unsigned char d = *in++, low = d | 0x20;
      if (d == 0x9f) { put('S'); put('S'); }
      else if (low == 0xa4) put('~');
      else if (low == 0xb6) put('{');
      else if (low == 0xbc) put('}');
      else if (low <= 0xa6) put('A');
      else if (low == 0xa7) put('C');
      else if (low <= 0xab) put('E');
      else if (low <= 0xaf) put('I');
      else if (low == 0xb1) put('N');
      else if (low >= 0xb2 && low <= 0xb8) put('O');
      else if (low >= 0xb9 && low <= 0xbb) put('U');
      else put('Y');
    } else {
      while ((*in & 0xc0) == 0x80) in++;  // no such character in the font
    }
  }
  out[n] = 0;
}

// Encodes what was typed for a web address.
inline void toUrlText(const char* in, char* out, size_t size) {
  size_t n = 0;
  for (; *in; in++) {
    char part[8];
    if (*in == '~') strcpy(part, "%C3%84");
    else if (*in == '{') strcpy(part, "%C3%96");
    else if (*in == '}') strcpy(part, "%C3%9C");
    else if ((*in >= 'A' && *in <= 'Z') || (*in >= '0' && *in <= '9') || *in == '-' || *in == '.') snprintf(part, sizeof part, "%c", *in);
    else snprintf(part, sizeof part, "%%%02X", static_cast<unsigned char>(*in));
    if (n + strlen(part) >= size) break;
    strcpy(out + n, part);
    n += strlen(part);
  }
  out[n] = 0;
}

// Value of "name": after the given start; the answers are small and flat enough for this.
inline bool jsonText(const char* json, const char* name, char* out, size_t size) {
  char key[40];
  snprintf(key, sizeof key, "\"%s\":", name);
  const char* p = json ? strstr(json, key) : nullptr;
  if (!p) return false;
  p += strlen(key);
  const bool quoted = *p == '"';
  if (quoted) p++;
  size_t n = 0;
  for (; *p && n + 1 < size && (quoted ? *p != '"' : !strchr(",}]", *p)); p++) {
    if (*p == '\\' && p[1]) p++;
    out[n++] = *p;
  }
  out[n] = 0;
  return n > 0;
}

inline bool jsonNumber(const char* json, const char* name, double& value) {
  char s[24], *end;
  if (!jsonText(json, name, s, sizeof s)) return false;
  value = strtod(s, &end);
  return end != s && !*end && std::isfinite(value);
}

struct Place { char latitude[16], longitude[16], name[48]; };

inline bool parsePlace(const char* json, Place& place) {
  const char* found = strstr(json, "\"results\":[{");
  double number;
  if (!found || !jsonNumber(found, "latitude", number) || std::abs(number) > 90) return false;
  if (!jsonNumber(found, "longitude", number) || std::abs(number) > 180) return false;
  jsonText(found, "latitude", place.latitude, sizeof place.latitude);
  jsonText(found, "longitude", place.longitude, sizeof place.longitude);
  char name[64] = "", region[64] = "", both[140];
  jsonText(found, "name", name, sizeof name);
  jsonText(found, "admin1", region, sizeof region);
  snprintf(both, sizeof both, region[0] ? "%s, %s" : "%s", name, region);
  toScreenText(both, place.name, sizeof place.name);
  return true;
}

inline bool parseWeather(const char* json, Weather& weather) {
  const char* current = strstr(json, "\"current\":{");  // not the units before it
  double temp, code, day;
  if (!current || !jsonNumber(current, "temperature_2m", temp) || !jsonNumber(current, "weather_code", code) ||
      !jsonNumber(current, "is_day", day) || std::abs(temp) > 99)
    return false;
  weather.temp = static_cast<int>(std::floor(temp + 0.5));
  weather.kind = weatherKind(static_cast<int>(code));
  weather.day = day != 0;
  return true;
}
