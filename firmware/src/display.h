// The display of the ESP32-2432S028R. LovyanGFX knows the ILI9341 and the first ST7789 version by their chip
// ID. Newer boards have an ST7789 with another ID (81 81 B3); it is set up here if nothing else was found.
#pragma once
#include <LovyanGFX.hpp>
#include <LGFX_AUTODETECT.hpp>

class Display : public LGFX {
  lgfx::Bus_SPI bus;
  lgfx::Panel_ST7789 newer;
  lgfx::Light_PWM backlight;
  lgfx::Touch_XPT2046 touchChip;

  void setUpNewer() {
    auto b = bus.config();
    b.spi_host = HSPI_HOST;
    b.spi_mode = 0;
    b.freq_write = 40000000;
    b.freq_read = 16000000;
    b.pin_sclk = 14;
    b.pin_mosi = 13;
    b.pin_miso = 12;
    b.pin_dc = 2;
    bus.config(b);
    newer.setBus(&bus);

    auto p = newer.config();
    p.pin_cs = 15;
    p.pin_rst = p.pin_busy = -1;
    p.bus_shared = false;
    newer.config(p);

    auto l = backlight.config();
    l.pin_bl = 21;
    l.freq = 12000;
    l.pwm_channel = 7;
    backlight.config(l);
    newer.setLight(&backlight);

    auto t = touchChip.config();
    t.x_min = 300;
    t.x_max = 3900;
    t.y_min = 3700;
    t.y_max = 200;
    t.pin_int = -1;
    t.bus_shared = false;
    t.spi_host = -1;  // in software
    t.pin_sclk = 25;
    t.pin_mosi = 32;
    t.pin_miso = 39;
    t.pin_cs = 33;
    t.offset_rotation = 2;
    touchChip.config(t);
    newer.setTouch(&touchChip);
    setPanel(&newer);
  }

 public:
  bool begin() {
    if (init()) return true;
    Serial.println("Display: newer ST7789 version");
    setUpNewer();
    return LGFX_Device::init_impl(true, true);
  }
};
