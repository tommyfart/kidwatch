#pragma once
#include <stddef.h>
#include <stdint.h>

namespace hal {
struct Touch { int x, y; bool down; };
struct Retained { uint32_t magic, seconds, check; };  // survives soft and watchdog resets

void init();
uint32_t millis();
void wait_tick();
void delay_ms(uint32_t ms);
void lcd_window(int x, int y, int w, int h);
void lcd_pixels(const uint8_t* data, size_t bytes);
bool touch_read(Touch& out);
bool button_down();
void backlight(int level);  // 0 off, 1..3
void vibrate(bool on);
int battery_mv();           // -1 if the conversion failed
bool charging();
void storage_read(int page, void* out, size_t bytes);
bool storage_write(int page, const void* data, size_t bytes);
uint32_t device_salt();
bool image_ok();
void watchdog_feed();
Retained& retained();
}
