// Board: PINE64 PineTime (nRF52832). Values are port P0 pin numbers.
// Source: Pine64 wiki and Zephyr pinetime_devkit0 port table. Not measured on a unit.
#pragma once
#include <stdint.h>

namespace cfg {
constexpr int kLcdSck = 2, kLcdMosi = 3, kSpiMiso = 4, kFlashCs = 5;
constexpr int kLcdDc = 18, kLcdCs = 25, kLcdReset = 26;
constexpr int kBacklight[3] = {14, 22, 23};  // active low
constexpr int kSda = 6, kScl = 7, kTouchReset = 10, kTouchInt = 28;
constexpr int kButtonIn = 13, kButtonEnable = 15;
constexpr int kVibrator = 16;
constexpr bool kVibratorActiveLow = true;  // ASSUMPTION: flip if the motor runs while idle
constexpr int kPowerPresent = 19;          // ASSUMPTION: low when on the charger
constexpr int kBatteryAin = 7;             // P0.31, behind a 1:2 divider
constexpr uint8_t kTouchAddress = 0x15;

constexpr uint32_t kSettingsPage[2] = {0x7E000, 0x7F000};  // flash addresses, 4 KiB pages
constexpr uint32_t kScreenOffMs = 20000;
}
