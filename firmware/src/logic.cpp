#include "logic.h"

namespace logic {
uint32_t crc32(const void* data, size_t n) {
    const uint8_t* p = static_cast<const uint8_t*>(data);
    uint32_t c = 0xFFFFFFFFu;
    while (n--) {
        c ^= *p++;
        for (int i = 0; i < 8; ++i) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

uint32_t pin_hash(uint32_t pin, uint32_t salt) {
    uint32_t h = 2166136261u ^ salt;
    for (int i = 0; i < 1000; ++i) h = (h ^ (pin + i)) * 16777619u;
    return h;
}

Settings defaults() {
    Settings s{};
    s.magic = kMagic;
    s.brightness = 2;
    s.alarm_hour = 7;
    seal(s);
    return s;
}
void seal(Settings& s) { s.crc = crc32(&s, offsetof(Settings, crc)); }
bool valid(const Settings& s) {
    return s.magic == kMagic && s.crc == crc32(&s, offsetof(Settings, crc)) &&
           s.brightness >= 1 && s.brightness <= 3 && s.alarm_hour < 24 && s.alarm_minute < 60;
}

Gesture GestureTracker::feed(bool report, bool down, int px, int py, uint32_t now) {
    if (report && down) {
        if (!active) { active = true; x0 = px; y0 = py; }
        x = px; y = py; last = now;
        return Gesture::None;
    }
    if (!active) return Gesture::None;
    if (!report && now - last < 150) return Gesture::None;  // release report may be missed
    active = false;
    const int dx = x - x0, dy = y - y0;
    const int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    if (ax < 25 && ay < 25) return Gesture::Tap;
    if (ax > ay) return dx > 0 ? Gesture::Right : Gesture::Left;
    return dy > 0 ? Gesture::Down : Gesture::Up;
}

void Calc::key(char k) {
    if (k == 'C') { *this = Calc{}; return; }
    if (error) return;
    if (k >= '0' && k <= '9') {
        if (!typed) { cur = 0; decimals = -1; typed = true; }
        const int d = k - '0';
        if (decimals < 0) {
            const int64_t v = cur * 10 + d * 100;
            if (v <= kMax) cur = v;
        } else if (decimals < 2) {
            const int64_t v = cur + d * (decimals == 0 ? 10 : 1);
            if (v <= kMax) { cur = v; ++decimals; }
        }
        return;
    }
    if (k == '.') {
        if (!typed) { cur = 0; typed = true; decimals = 0; }
        else if (decimals < 0) decimals = 0;
        return;
    }
    if (op && typed) {
        int64_t r = 0;
        if (op == '+') r = acc + cur;
        else if (op == '-') r = acc - cur;
        else if (op == '*') r = acc * cur / 100;
        else if (cur == 0) error = true;
        else r = acc * 100 / cur;
        if (r > kMax || r < -kMax) error = true;
        if (error) return;
        acc = r;
    } else if (typed || !op) {
        acc = cur;
    }
    typed = false;
    decimals = -1;
    if (k == '=') { cur = acc; op = 0; }
    else op = k;
}

void format_fixed(int64_t v, char* out) {
    char tmp[24];
    int n = 0;
    const bool neg = v < 0;
    uint64_t u = static_cast<uint64_t>(neg ? -v : v);
    const unsigned frac = static_cast<unsigned>(u % 100);
    u /= 100;
    do { tmp[n++] = static_cast<char>('0' + u % 10); u /= 10; } while (u);
    if (neg) *out++ = '-';
    while (n) *out++ = tmp[--n];
    if (frac) {
        *out++ = '.';
        *out++ = static_cast<char>('0' + frac / 10);
        if (frac % 10) *out++ = static_cast<char>('0' + frac % 10);
    }
    *out = 0;
}

uint32_t Rng::next(uint32_t n) {
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    if (!s) s = 1;
    return s % n;
}

void Snake::reset(Rng& r) {
    head = 2; length = 3; dir = pending = 1; dead = false;
    for (int i = 0; i < 3; ++i) body[i] = static_cast<uint8_t>(6 * kSide + 2 + i);
    place_food(r);
}
void Snake::turn(int d) {
    if ((d ^ 2) != dir) pending = d;
}
bool Snake::occupies(int cell) const {
    for (int i = 0; i < length; ++i)
        if (at(i) == cell) return true;
    return false;
}
void Snake::place_food(Rng& r) {
    if (length >= kCells) { food = -1; return; }
    int skip = static_cast<int>(r.next(kCells - length));
    for (int c = 0; c < kCells; ++c)
        if (!occupies(c) && skip-- == 0) { food = c; return; }
}
int Snake::step(Rng& r) {
    if (dead) return -1;
    dir = pending;
    int x = at(0) % kSide, y = at(0) / kSide;
    x += dir == 1 ? 1 : dir == 3 ? -1 : 0;
    y += dir == 2 ? 1 : dir == 0 ? -1 : 0;
    const int next = y * kSide + x;
    const bool eat = next == food;
    const int tail = at(length - 1);
    if (x < 0 || y < 0 || x >= kSide || y >= kSide || (occupies(next) && (eat || next != tail))) {
        dead = true;
        return -1;
    }
    head = (head + 1) % kCells;
    body[head] = static_cast<uint8_t>(next);
    if (eat) { ++length; place_food(r); return -1; }
    return tail == next ? -1 : tail;
}

void Memory::reset(Rng& r) {
    for (int i = 0; i < 16; ++i) { card[i] = static_cast<uint8_t>(i / 2); matched[i] = false; }
    for (int i = 15; i > 0; --i) {
        const int j = static_cast<int>(r.next(i + 1));
        const uint8_t t = card[i]; card[i] = card[j]; card[j] = t;
    }
    first = second = -1;
    pairs = moves = 0;
}
bool Memory::flip(int i) {
    if (i < 0 || i > 15 || matched[i] || i == first || second >= 0) return false;
    if (first < 0) first = i;
    else { second = i; ++moves; }
    return true;
}
void Memory::settle() {
    if (second < 0) return;
    if (card[first] == card[second]) { matched[first] = matched[second] = true; ++pairs; }
    first = second = -1;
}

void Cook::reset() {
    for (uint32_t& t : ready_since) t = 0;
    next_spawn = score = 0;
    lives = 3;
    over = false;
}
void Cook::update(uint32_t now, Rng& r) {
    if (over) return;
    for (uint32_t& t : ready_since)
        if (t && now - t > kWindowMs) {
            t = 0;
            if (--lives <= 0) { over = true; return; }
        }
    if (now < next_spawn) return;
    int free_count = 0;
    for (uint32_t t : ready_since)
        if (!t) ++free_count;
    if (free_count) {
        int skip = static_cast<int>(r.next(static_cast<uint32_t>(free_count)));
        for (uint32_t& t : ready_since)
            if (!t && skip-- == 0) { t = now; break; }
    }
    next_spawn = now + kMinGapMs + r.next(kMaxGapMs - kMinGapMs);
}
bool Cook::tap(int i) {
    if (over || i < 0 || i >= kPots || !ready_since[i]) return false;
    ready_since[i] = 0;
    ++score;
    return true;
}
}
