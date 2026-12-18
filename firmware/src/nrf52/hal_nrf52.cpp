// Register addresses follow the nRF52832 product specification.
#include "../config.h"
#include "../hal.h"
#include "../logic.h"

extern "C" uint32_t __image_end;

namespace {
volatile uint32_t& reg(uintptr_t a) { return *reinterpret_cast<volatile uint32_t*>(a); }
uint32_t addr(const void* p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }

constexpr uintptr_t CLOCK = 0x40000000, SPIM0 = 0x40003000, TWIM1 = 0x40004000, GPIOTE = 0x40006000,
                    SAADC = 0x40007000, WDT = 0x40010000, RTC1 = 0x40011000, NVMC = 0x4001E000,
                    UICR = 0x10001000, P0 = 0x50000000;

void high(int p) { reg(P0 + 0x508) = 1u << p; }
void low(int p) { reg(P0 + 0x50C) = 1u << p; }
void set(int p, bool v) { v ? high(p) : low(p); }
bool read(int p) { return reg(P0 + 0x510) & (1u << p); }
void pin_cnf(int p, uint32_t v) { reg(P0 + 0x700 + 4 * p) = v; }
void output(int p, bool v) { set(p, v); pin_cnf(p, 3); }  // input buffer disconnected
void input(int p, uint32_t pull) { pin_cnf(p, pull << 2); }

bool wait(uintptr_t event, uint32_t spins = 2000000) {
    while (!reg(event))
        if (--spins == 0) return false;
    return true;
}

__attribute__((section(".noinit"))) hal::Retained retained_ram;

void spi_send(const uint8_t* data, size_t n) {
    // EasyDMA reads RAM only, and nRF52832 transfers are limited to 255 bytes.
    static uint8_t buf[254];
    while (n) {
        const size_t c = n < sizeof buf ? n : sizeof buf;
        for (size_t i = 0; i < c; ++i) buf[i] = data[i];
        reg(SPIM0 + 0x118) = 0;
        reg(SPIM0 + 0x544) = addr(buf);
        reg(SPIM0 + 0x548) = c;
        reg(SPIM0 + 0x538) = 0;
        reg(SPIM0 + 0x010) = 1;
        wait(SPIM0 + 0x118);
        data += c;
        n -= c;
    }
}
void lcd_command(uint8_t c, const uint8_t* args = nullptr, size_t n = 0) {
    low(cfg::kLcdCs);
    low(cfg::kLcdDc);
    spi_send(&c, 1);
    high(cfg::kLcdDc);
    if (n) spi_send(args, n);
    high(cfg::kLcdCs);
}

void nvmc_ready() { while (!(reg(NVMC + 0x400) & 1)) {} }

void use_nfc_pins_as_gpio() {  // TP_RESET is on P0.10, an NFC pin by default
    if (!(reg(UICR + 0x20C) & 1)) return;
    reg(NVMC + 0x504) = 1; nvmc_ready();
    reg(UICR + 0x20C) = 0xFFFFFFFEu; nvmc_ready();
    reg(NVMC + 0x504) = 0; nvmc_ready();
    reg(0xE000ED0C) = 0x05FA0004u;  // takes effect after reset
    for (;;) {}
}
}

namespace hal {
void init() {
    use_nfc_pins_as_gpio();

    reg(CLOCK + 0x518) = 1;  // 32.768 kHz crystal
    reg(CLOCK + 0x104) = 0;
    reg(CLOCK + 0x008) = 1;
    wait(CLOCK + 0x104);

    reg(RTC1 + 0x508) = 327;          // about 10 ms per tick
    reg(RTC1 + 0x304) = 1;            // TICK raises a pending interrupt
    reg(0xE000ED10) |= 1u << 4;       // SEVONPEND wakes WFE without an ISR
    reg(RTC1 + 0x000) = 1;

    reg(WDT + 0x50C) = 1;             // keep running during sleep
    reg(WDT + 0x504) = 8 * 32768 - 1;
    reg(WDT + 0x508) = 1;
    reg(WDT + 0x000) = 1;

    for (int p : cfg::kBacklight) output(p, true);
    output(cfg::kVibrator, cfg::kVibratorActiveLow);
    output(cfg::kFlashCs, true);
    output(cfg::kLcdCs, true);
    output(cfg::kLcdDc, true);
    output(cfg::kLcdReset, true);
    output(cfg::kLcdSck, true);
    output(cfg::kLcdMosi, false);
    input(cfg::kSpiMiso, 1);
    output(cfg::kButtonEnable, true);
    input(cfg::kButtonIn, 1);
    input(cfg::kPowerPresent, 0);

    reg(SPIM0 + 0x508) = cfg::kLcdSck;
    reg(SPIM0 + 0x50C) = cfg::kLcdMosi;
    reg(SPIM0 + 0x510) = cfg::kSpiMiso;
    reg(SPIM0 + 0x524) = 0x80000000u;  // 8 MHz
    reg(SPIM0 + 0x554) = 6;            // mode 3, MSB first
    reg(SPIM0 + 0x500) = 7;

    low(cfg::kLcdReset); delay_ms(20); high(cfg::kLcdReset); delay_ms(130);
    lcd_command(0x01); delay_ms(150);
    lcd_command(0x11); delay_ms(130);
    const uint8_t colmod = 0x55, madctl = 0x00;
    lcd_command(0x3A, &colmod, 1);
    lcd_command(0x36, &madctl, 1);
    lcd_command(0x21);
    lcd_command(0x13);
    lcd_command(0x29);

    pin_cnf(cfg::kScl, (6u << 8) | (3u << 2));  // open drain with pull-up
    pin_cnf(cfg::kSda, (6u << 8) | (3u << 2));
    reg(TWIM1 + 0x508) = cfg::kScl;
    reg(TWIM1 + 0x50C) = cfg::kSda;
    reg(TWIM1 + 0x524) = 0x01980000u;  // 100 kHz
    reg(TWIM1 + 0x588) = cfg::kTouchAddress;
    reg(TWIM1 + 0x500) = 6;

    output(cfg::kTouchReset, false); delay_ms(10); high(cfg::kTouchReset); delay_ms(60);
    input(cfg::kTouchInt, 3);
    reg(GPIOTE + 0x510) = 1u | (static_cast<uint32_t>(cfg::kTouchInt) << 8) | (2u << 16);
}

uint32_t millis() {
    static uint32_t last = 0;
    static uint64_t total = 0;
    const uint32_t now = reg(RTC1 + 0x504);
    total += (now - last) & 0xFFFFFF;
    last = now;
    return static_cast<uint32_t>(total * 328000u / 32768u);
}
void wait_tick() {
    __asm volatile("wfe");
    do {  // the NVIC bit must end up clear, or the next tick cannot wake us
        reg(RTC1 + 0x100) = 0;
        [[maybe_unused]] const uint32_t flushed = reg(RTC1 + 0x100);  // wait for the write to land
        reg(0xE000E280) = 1u << 17;
    } while (reg(RTC1 + 0x100));
}
void delay_ms(uint32_t ms) {
    const uint32_t start = millis();
    while (millis() - start < ms + 10) watchdog_feed();
}
void watchdog_feed() { reg(WDT + 0x600) = 0x6E524635u; }

void lcd_window(int x, int y, int w, int h) {
    const int x1 = x + w - 1, y1 = y + h - 1;
    const uint8_t cx[4] = {0, static_cast<uint8_t>(x), 0, static_cast<uint8_t>(x1)};
    const uint8_t cy[4] = {0, static_cast<uint8_t>(y), 0, static_cast<uint8_t>(y1)};
    lcd_command(0x2A, cx, 4);
    lcd_command(0x2B, cy, 4);
    lcd_command(0x2C);
}
void lcd_pixels(const uint8_t* data, size_t bytes) {
    low(cfg::kLcdCs);
    high(cfg::kLcdDc);
    spi_send(data, bytes);
    high(cfg::kLcdCs);
}

bool touch_read(Touch& out) {
    if (!reg(GPIOTE + 0x100)) return false;
    reg(GPIOTE + 0x100) = 0;
    static uint8_t start, rx[7];
    start = 0;
    reg(TWIM1 + 0x104) = 0;
    reg(TWIM1 + 0x124) = 0;
    reg(TWIM1 + 0x4C4) = 0xF;
    reg(TWIM1 + 0x544) = addr(&start);
    reg(TWIM1 + 0x548) = 1;
    reg(TWIM1 + 0x534) = addr(rx);
    reg(TWIM1 + 0x538) = sizeof rx;
    reg(TWIM1 + 0x200) = (1u << 7) | (1u << 12);  // TX then repeated-start RX then STOP
    reg(TWIM1 + 0x008) = 1;
    uint32_t spins = 200000;
    while (!reg(TWIM1 + 0x104) && !reg(TWIM1 + 0x124) && --spins) {}
    if (!reg(TWIM1 + 0x104) || reg(TWIM1 + 0x124)) {
        reg(TWIM1 + 0x014) = 1;
        wait(TWIM1 + 0x104, 200000);
        return false;
    }
    const int event = rx[3] >> 6;
    out.x = ((rx[3] & 0x0F) << 8) | rx[4];
    out.y = ((rx[5] & 0x0F) << 8) | rx[6];
    out.down = event != 1 && rx[2] != 0;
    return true;
}

bool button_down() { return read(cfg::kButtonIn); }
void backlight(int level) {
    for (int i = 0; i < 3; ++i) set(cfg::kBacklight[i], !(i < level));
}
void vibrate(bool on) { set(cfg::kVibrator, on != cfg::kVibratorActiveLow); }
bool charging() { return !read(cfg::kPowerPresent); }

int battery_mv() {
    static volatile int16_t sample;
    reg(SAADC + 0x500) = 1;
    reg(SAADC + 0x5F0) = 2;                            // 12 bit
    reg(SAADC + 0x510) = cfg::kBatteryAin + 1;
    reg(SAADC + 0x514) = 0;
    reg(SAADC + 0x518) = (1u << 8) | (3u << 16);       // gain 1/5, 0.6 V ref: 3.0 V full scale
    reg(SAADC + 0x62C) = addr(const_cast<int16_t*>(&sample));
    reg(SAADC + 0x630) = 1;
    reg(SAADC + 0x100) = 0; reg(SAADC + 0x104) = 0; reg(SAADC + 0x114) = 0;
    reg(SAADC + 0x000) = 1;
    bool ok = wait(SAADC + 0x100, 100000);
    reg(SAADC + 0x004) = 1;
    ok = ok && wait(SAADC + 0x104, 100000);
    reg(SAADC + 0x008) = 1;
    wait(SAADC + 0x114, 100000);
    reg(SAADC + 0x500) = 0;
    return ok && sample > 0 ? sample * 6000 / 4096 : -1;
}

void storage_read(int page, void* out, size_t bytes) {
    const volatile uint8_t* src = reinterpret_cast<const volatile uint8_t*>(cfg::kSettingsPage[page]);
    uint8_t* dst = static_cast<uint8_t*>(out);
    for (size_t i = 0; i < bytes; ++i) dst[i] = src[i];
}
bool storage_write(int page, const void* data, size_t bytes) {
    if (page < 0 || page > 1 || bytes % 4 || bytes > 4096) return false;
    const uint32_t base = cfg::kSettingsPage[page];
    const uint32_t* words = static_cast<const uint32_t*>(data);
    watchdog_feed();
    reg(NVMC + 0x504) = 2; nvmc_ready();
    reg(NVMC + 0x508) = base; nvmc_ready();
    reg(NVMC + 0x504) = 1; nvmc_ready();
    for (size_t i = 0; i < bytes / 4; ++i) { reg(base + 4 * i) = words[i]; nvmc_ready(); }
    reg(NVMC + 0x504) = 0; nvmc_ready();
    for (size_t i = 0; i < bytes / 4; ++i)
        if (reg(base + 4 * i) != words[i]) return false;
    return true;
}

uint32_t device_salt() { return reg(0x10000060) ^ reg(0x10000064); }
bool image_ok() {
    const uint32_t size = addr(&__image_end);  // image starts at address 0
    // Address 0 is valid flash here, so read it through a pointer the compiler cannot see as null.
    volatile uintptr_t start = 0;
    return logic::crc32(reinterpret_cast<const void*>(start), size) == __image_end;
}
Retained& retained() { return retained_ram; }
}
