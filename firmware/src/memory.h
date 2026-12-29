// Reports on the serial monitor how much memory is left. Nothing here changes what the clock does.
#pragma once
#include <Arduino.h>
#include <esp_heap_caps.h>

namespace memory {
// Plain internal RAM only; ESP.getFreeHeap() also counts memory that cannot hold ordinary data.
constexpr uint32_t KIND = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
constexpr uint32_t EVERY_MS = 30000, DROP = 1024;

inline volatile uint32_t failed = 0, failedSize = 0;  // requests for memory that could not be met

inline void onFailure(size_t size, uint32_t, const char*) {  // may come from any task: only take a note
  failedSize = size;
  failed = failed + 1;
}

inline void watch() { heap_caps_register_failed_alloc_callback(onFailure); }

inline unsigned stackLeft(const char* name) {  // the least that was ever left, in bytes
  const TaskHandle_t task = xTaskGetHandle(name);
  return task ? uxTaskGetStackHighWaterMark(task) : 0;
}

// Call often. Prints every 30 seconds, and at once if the situation changes, the lowest value drops or a request fails.
inline void report(const char* situation) {
  static const char* last = nullptr;
  static uint32_t printedAt = 0, printedLowest = UINT32_MAX, printedFailed = 0;
  const uint32_t lowest = heap_caps_get_minimum_free_size(KIND), failures = failed;
  if (situation == last && millis() - printedAt < EVERY_MS && lowest + DROP > printedLowest && failures == printedFailed) return;
  last = situation;
  printedAt = millis();
  printedLowest = lowest;
  Serial.printf("[%lu s] memory, %s: free %u, lowest so far %u, largest block %u; stack left: main %u, sound %u, weather %u\n",
                static_cast<unsigned long>(printedAt / 1000), situation, static_cast<unsigned>(heap_caps_get_free_size(KIND)),
                static_cast<unsigned>(lowest), static_cast<unsigned>(heap_caps_get_largest_free_block(KIND)),
                stackLeft("loopTask"), stackLeft("sound"), stackLeft("weather"));
  if (failures != printedFailed)
    Serial.printf("  OUT OF MEMORY: %lu requests failed so far, the last one for %lu bytes\n",
                  static_cast<unsigned long>(failures), static_cast<unsigned long>(failedSize));
  printedFailed = failures;
}
}  // namespace memory
