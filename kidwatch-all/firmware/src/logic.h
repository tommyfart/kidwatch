#pragma once
#include <stddef.h>
#include <stdint.h>

namespace logic {
uint32_t crc32(const void* data, size_t n);
uint32_t pin_hash(uint32_t pin, uint32_t salt);

struct Settings {
    uint32_t magic, sequence, pin_hash;
    uint8_t has_pin, fails, brightness, alarm_on, alarm_hour, alarm_minute, pad[2];
    uint32_t crc;
};
constexpr uint32_t kMagic = 0x4B575431;  // "KWT1"
Settings defaults();
void seal(Settings& s);
bool valid(const Settings& s);

enum class Gesture { None, Tap, Up, Down, Left, Right };
struct GestureTracker {
    bool active = false;
    int x0 = 0, y0 = 0, x = 0, y = 0;
    uint32_t last = 0;
    Gesture feed(bool report, bool down, int px, int py, uint32_t now);
};

// Fixed point with two decimals.
struct Calc {
    static constexpr int64_t kMax = 999999999;
    int64_t acc = 0, cur = 0;
    char op = 0;
    int decimals = -1;
    bool typed = false, error = false;
    void key(char k);
    int64_t shown() const { return typed || !op ? cur : acc; }
};
void format_fixed(int64_t v, char* out);

struct Rng {
    uint32_t s = 0x1234567;
    uint32_t next(uint32_t n);
};

struct Snake {
    static constexpr int kSide = 12, kCells = kSide * kSide;
    uint8_t body[kCells];
    int head = 0, length = 0, dir = 1, pending = 1, food = 0;  // dir: 0 up, 1 right, 2 down, 3 left
    bool dead = false;
    void reset(Rng& r);
    void turn(int d);
    int step(Rng& r);  // returns the vacated cell, or -1
    bool occupies(int cell) const;
    int at(int back) const { return body[(head - back + kCells) % kCells]; }
    void place_food(Rng& r);
};

struct Memory {
    uint8_t card[16];
    bool matched[16];
    int first = -1, second = -1, pairs = 0, moves = 0;
    void reset(Rng& r);
    bool flip(int i);
    void settle();  // resolves two face-up cards
};

struct Cook {
    static constexpr int kPots = 4;
    static constexpr uint32_t kWindowMs = 1800, kMinGapMs = 500, kMaxGapMs = 1200;
    uint32_t ready_since[kPots] = {};  // 0 means the pot is empty, otherwise when it started cooking
    uint32_t next_spawn = 0;           // caller sets this to "now" right after reset()
    int score = 0, lives = 3;
    bool over = false;
    void reset();
    void update(uint32_t now, Rng& r);  // burns any pot whose window passed, maybe starts a new one
    bool tap(int i);                    // true if pot i was served in time
};
}
