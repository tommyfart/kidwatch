#include "apps.h"
#include "config.h"
#include "gfx.h"
#include "hal.h"
#include "logic.h"

using namespace gfx;
using logic::Gesture;

namespace {
enum class App { Face, Menu, Stopwatch, Timer, Alarm, Calc, Light, Snake, Memory, React, Cook, Recipes, Settings, Pin, Ring };

App app = App::Face;
bool redraw = true, awake = true, analog = false, time_set = false, button_was = false;
uint32_t now = 0, last_input = 0, last_second_ms = 0, seconds = 0, shown = 0;
logic::Settings cfgs;
int settings_page = 0;
logic::GestureTracker gesture;
logic::Rng rng;
logic::Calc calc;
logic::Snake snake;
logic::Memory memory;
logic::Cook cook;
int recipe_page = 0;

bool sw_running = false;
uint32_t sw_start = 0, sw_total = 0;
bool timer_running = false;
uint32_t timer_left = 60000, timer_end = 0;
uint32_t ring_until = 0, alarm_fired_minute = 0xFFFFFFFF;
const char* ring_label = "";
uint32_t snake_next = 0, memory_settle_at = 0, react_at = 0, react_best = 0, lock_until = 0;
int react_state = 0;
uint32_t touch_started = 0;
int old_h = 0, old_m = 0, old_s = 0;
uint32_t pin_entry = 0;
int pin_digits = 0;
bool pin_setting = false;

void save() {
    ++cfgs.sequence;
    logic::seal(cfgs);
    const int target = settings_page ^ 1;  // keep the previous copy until the new one is written
    if (hal::storage_write(target, &cfgs, sizeof cfgs)) settings_page = target;
}

void load() {
    logic::Settings s[2];
    bool ok[2];
    for (int i = 0; i < 2; ++i) { hal::storage_read(i, &s[i], sizeof s[i]); ok[i] = logic::valid(s[i]); }
    if (!ok[0] && !ok[1]) { cfgs = logic::defaults(); return; }
    settings_page = (ok[1] && (!ok[0] || s[1].sequence > s[0].sequence)) ? 1 : 0;
    cfgs = s[settings_page];
}

void retain() {
    hal::Retained& r = hal::retained();
    r.magic = time_set ? logic::kMagic : 0;
    r.seconds = seconds;
    r.check = ~seconds;
}

void go(App next) { app = next; redraw = true; }

void two(char* out, unsigned v) { out[0] = '0' + v / 10 % 10; out[1] = '0' + v % 10; }
void clock_text(char* out, unsigned a, unsigned b) { two(out, a); out[2] = ':'; two(out + 3, b); out[5] = 0; }

struct Rect {
    int x, y, w, h;
    bool hit(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};
void button(const Rect& r, const char* label, uint16_t color, int scale = 2) {
    fill(r.x + 2, r.y + 2, r.w - 4, r.h - 4, color);
    center(r.x + r.w / 2, r.y + r.h / 2 - 4 * scale, label, scale, kWhite, color);
}
const Rect kLeft{0, 176, 120, 60}, kRight{120, 176, 120, 60};

constexpr int kMenuCount = 11;
const char* const kNames[kMenuCount] = {"STOPW", "TIMER", "ALARM", "CALC", "LIGHT", "SNAKE",
                                        "MATCH", "REACT", "COOK", "PAGES", "SETUP"};
const App kApps[kMenuCount] = {App::Stopwatch, App::Timer, App::Alarm, App::Calc, App::Light, App::Snake,
                               App::Memory, App::React, App::Cook, App::Recipes, App::Settings};
const uint16_t kColors[kMenuCount] = {kBlue, kPurple, kRed, 0x0408, 0x8400, 0x0480,
                                      kMagenta, 0xC300, kOrange, kCyan, kGray};
Rect tile(int i) { return {i % 4 * 60, i / 4 * 60, 60, 60}; }

struct Recipe { const char* title; const char* lines[4]; };
const Recipe kRecipes[3] = {
    {"TOAST", {"1. PUT BREAD IN", "2. PRESS LEVER", "3. WAIT", "4. BUTTER IT"}},
    {"SANDWICH", {"1. TWO SLICES", "2. ADD FILLING", "3. CLOSE IT", "4. CUT ACROSS"}},
    {"FRUIT CUP", {"1. WASH FRUIT", "2. CUT PIECES", "3. MIX IN BOWL", "4. CHILL + SERVE"}},
};

// sin(6 degrees * i) * 1000 for i = 0..15
const int16_t kSin[16] = {0,105,208,309,407,500,588,669,743,809,866,914,951,978,995,1000};
int isin(int i) {
    i %= 60;
    if (i <= 15) return kSin[i];
    if (i <= 30) return kSin[30 - i];
    return -isin(i - 30);
}
void hand(int pos, int len, int thick, uint16_t color) {
    line(120, 120, 120 + isin(pos) * len / 1000, 120 - isin(pos + 15) * len / 1000, thick, color);
}

void draw_face() {
    const unsigned h = seconds / 3600 % 24, m = seconds / 60 % 60, s = seconds % 60;
    if (analog) {
        hand(old_h, 55, 8, kBlack);  // erase only the old hands to avoid flicker
        hand(old_m, 85, 5, kBlack);
        hand(old_s, 95, 2, kBlack);
        old_h = (h % 12) * 5 + m / 12; old_m = m; old_s = s;
        for (int i = 0; i < 60; i += 5)
            line(120 + isin(i) * 104 / 1000, 120 - isin(i + 15) * 104 / 1000,
                 120 + isin(i) * 116 / 1000, 120 - isin(i + 15) * 116 / 1000, 4, kYellow);
        hand(old_h, 55, 8, kWhite);
        hand(old_m, 85, 5, kCyan);
        hand(old_s, 95, 2, kRed);
        return;
    }
    char t[6];
    clock_text(t, h, m);
    center(120, 80, t, 7, kWhite, kBlack);
    char sec[3] = {0, 0, 0};
    two(sec, s);
    center(120, 150, sec, 4, kCyan, kBlack);
    const int mv = hal::battery_mv();
    char bat[8] = "BAT --";
    if (mv > 0) {
        int pct = (mv - 3400) * 100 / 750;
        pct = pct < 0 ? 0 : pct > 99 ? 99 : pct;
        two(bat + 4, pct);
        bat[6] = '%';
        bat[7] = 0;
    }
    text(8, 8, bat, 2, hal::charging() ? kGreen : kWhite, kBlack);
    if (!time_set) center(120, 200, "SET TIME", 3, kOrange, kBlack);
    else if (cfgs.alarm_on) center(120, 204, "ALARM ON", 2, kOrange, kBlack);
}

void draw_stopwatch() {
    const uint32_t ms = sw_total + (sw_running ? now - sw_start : 0);
    char t[9];
    clock_text(t, ms / 60000, ms / 1000 % 60);
    t[5] = '.'; t[6] = '0' + ms / 100 % 10; t[7] = 0;
    center(120, 70, t, 5, kWhite, kBlack);
}

void draw_timer() {
    const uint32_t left = timer_running ? (static_cast<int32_t>(timer_end - now) > 0 ? timer_end - now : 0) : timer_left;
    char t[6];
    clock_text(t, (left + 999) / 1000 / 60, (left + 999) / 1000 % 60);
    center(120, 36, t, 7, kWhite, kBlack);
}

void draw_alarm() {
    char t[6];
    clock_text(t, cfgs.alarm_hour, cfgs.alarm_minute);
    center(120, 36, t, 7, cfgs.alarm_on ? kWhite : kGray, kBlack);
    button({0, 110, 120, 60}, "HOUR+", kBlue);
    button({120, 110, 120, 60}, "MIN+", kBlue);
    button({0, 176, 240, 60}, cfgs.alarm_on ? "ON" : "OFF", cfgs.alarm_on ? 0x0480 : kGray);
}

const char* const kKeys = "789/456*123-0.=+";
void draw_calc_value() {
    char out[24] = "ERROR";
    if (!calc.error) logic::format_fixed(calc.shown(), out);
    int n = 0;
    while (out[n]) ++n;
    fill(0, 0, 180, 48, kBlack);
    text(174 - n * 12 > 0 ? 174 - n * 12 : 0, 16, out, 2, kWhite, kBlack);
}
void draw_calc() {
    button({180, 0, 60, 48}, "C", kRed);
    for (int i = 0; i < 16; ++i) {
        const char l[2] = {kKeys[i], 0};
        button({i % 4 * 60, 48 + i / 4 * 48, 60, 48}, l, i % 4 == 3 || i == 14 ? kOrange : kGray);
    }
    draw_calc_value();
}

Rect cell(int c) { return {12 + c % 12 * 18, 24 + c / 12 * 18, 17, 17}; }
void paint(int c, uint16_t color) { const Rect r = cell(c); fill(r.x, r.y, r.w, r.h, color); }
void draw_snake() {
    fill(10, 22, 220, 2, kGray); fill(10, 240 - 1, 220, 1, kGray);
    fill(10, 22, 2, 218, kGray); fill(228, 22, 2, 218, kGray);
    for (int i = 0; i < snake.length; ++i) paint(snake.at(i), kGreen);
    if (snake.food >= 0) paint(snake.food, kRed);
}

void draw_memory() {
    const uint16_t colors[8] = {kRed, 0x0480, kBlue, 0x8400, kMagenta, 0x0408, 0xC300, kPurple};
    for (int i = 0; i < 16; ++i) {
        const Rect r{i % 4 * 60, i / 4 * 60, 60, 60};
        const bool up = memory.matched[i] || i == memory.first || i == memory.second;
        const char l[2] = {static_cast<char>('A' + memory.card[i]), 0};
        button(r, up ? l : "?", up ? colors[memory.card[i]] : kGray, 4);
    }
    if (memory.pairs == 8) button({30, 90, 180, 60}, "YOU WIN!", kBlack, 3);
}

void draw_cook() {
    text(8, 4, "TAP THE PAN BEFORE IT BURNS", 2, kWhite, kBlack);
    for (int i = 0; i < logic::Cook::kPots; ++i) {
        const Rect r{i % 2 * 120 + 5, 40 + i / 2 * 100, 110, 90};
        if (!cook.ready_since[i]) { fill(r.x, r.y, r.w, r.h, kBlack); continue; }
        const bool late = now - cook.ready_since[i] > logic::Cook::kWindowMs * 2 / 3;
        button(r, late ? "HOT!" : "COOK", late ? kRed : kOrange, 2);
    }
    char s[10] = "SCORE 000";
    s[6] = static_cast<char>('0' + cook.score / 100 % 10);
    s[7] = static_cast<char>('0' + cook.score / 10 % 10);
    s[8] = static_cast<char>('0' + cook.score % 10);
    text(8, 220, s, 2, kWhite, kBlack);
    if (cook.over) center(120, 120, "OUT OF PANS", 3, kRed, kBlack);
}

void draw_recipes() {
    const Recipe& r = kRecipes[recipe_page];
    center(120, 16, r.title, 3, kYellow, kBlack);
    for (int i = 0; i < 4; ++i) text(16, 56 + i * 30, r.lines[i], 2, kWhite, kBlack);
    char pg[6] = "1 / 3";
    pg[0] = static_cast<char>('1' + recipe_page);
    text(104, 208, pg, 2, kGray, kBlack);
    button({0, 176, 60, 64}, "<", kGray);
    button({180, 176, 60, 64}, ">", kGray);
}

void draw_react() {
    if (react_state == 1) { fill(0, 0, 240, 240, kRed); center(120, 104, "WAIT...", 4, kWhite, kRed); }
    else if (react_state == 2) { fill(0, 0, 240, 240, kGreen); center(120, 100, "TAP!", 6, kBlack, kGreen); }
    else {
        fill(0, 0, 240, 240, kBlack);
        center(120, 60, "TAP TO START", 3, kWhite, kBlack);
        if (react_state == 3) center(120, 120, "TOO SOON", 3, kOrange, kBlack);
        if (react_best) {
            char t[] = "BEST 0000 MS";
            uint32_t v = react_best > 9999 ? 9999 : react_best;
            two(t + 5, v / 100); two(t + 7, v);
            center(120, 180, t, 2, kCyan, kBlack);
        }
    }
}

void draw_settings() {
    char t[6];
    clock_text(t, seconds / 3600 % 24, seconds / 60 % 60);
    center(120, 16, t, 5, kWhite, kBlack);
    button({0, 64, 120, 54}, "HOUR+", kBlue);
    button({120, 64, 120, 54}, "MIN+", kBlue);
    char b[] = "LIGHT 0";
    b[6] = '0' + cfgs.brightness;
    button({0, 122, 240, 54}, b, kGray);
    button({0, 180, 240, 56}, cfgs.has_pin ? "CHANGE PIN" : "SET PIN", kPurple);
}

Rect pin_key(int d) {
    if (d == 0) return {80, 200, 80, 40};
    return {(d - 1) % 3 * 80, 80 + (d - 1) / 3 * 40, 80, 40};
}
void draw_pin() {
    fill(0, 0, 240, 80, kBlack);
    const bool locked = !pin_setting && static_cast<int32_t>(lock_until - now) > 0;
    center(120, 14, locked ? "LOCKED - WAIT" : pin_setting ? "NEW PIN" : "PARENT PIN", 2, kWhite, kBlack);
    char stars[5] = "----";
    for (int i = 0; i < pin_digits; ++i) stars[i] = '*';
    center(120, 44, stars, 3, kYellow, kBlack);
    for (int d = 0; d < 10; ++d) {
        const char l[2] = {static_cast<char>('0' + d), 0};
        button(pin_key(d), l, kGray);
    }
}

void full_draw() {
    fill(0, 0, 240, 240, app == App::Light ? kWhite : kBlack);
    switch (app) {
    case App::Face: draw_face(); break;
    case App::Menu:
        for (int i = 0; i < kMenuCount; ++i) button(tile(i), kNames[i], kColors[i]);
        break;
    case App::Stopwatch:
        draw_stopwatch();
        button(kLeft, sw_running ? "STOP" : "START", sw_running ? kRed : 0x0480);
        button(kRight, "RESET", kGray);
        break;
    case App::Timer:
        draw_timer();
        button({0, 110, 120, 60}, "+1 MIN", kBlue);
        button({120, 110, 120, 60}, "+10 SEC", kBlue);
        button(kLeft, timer_running ? "PAUSE" : "START", timer_running ? kRed : 0x0480);
        button(kRight, "RESET", kGray);
        break;
    case App::Alarm: draw_alarm(); break;
    case App::Calc: draw_calc(); break;
    case App::Light: break;
    case App::Snake:
        text(12, 4, "SWIPE TO STEER", 2, kWhite, kBlack);
        draw_snake();
        break;
    case App::Memory: draw_memory(); break;
    case App::React: draw_react(); break;
    case App::Cook: draw_cook(); break;
    case App::Recipes: draw_recipes(); break;
    case App::Settings: draw_settings(); break;
    case App::Pin: draw_pin(); break;
    case App::Ring:
        center(120, 70, ring_label, 4, kYellow, kBlack);
        button({30, 140, 180, 70}, "STOP", kRed, 3);
        break;
    }
}

void open(App a) {
    if (a == App::Settings && cfgs.has_pin) { pin_entry = 0; pin_digits = 0; pin_setting = false; go(App::Pin); return; }
    if (a == App::Calc) calc = logic::Calc{};
    if (a == App::Snake) { snake.reset(rng); snake_next = now + 1500; }
    if (a == App::Memory) { memory.reset(rng); memory_settle_at = 0; }
    if (a == App::React) react_state = 0;
    if (a == App::Cook) { cook.reset(); cook.next_spawn = now; }
    if (a == App::Recipes) recipe_page = 0;
    go(a);
}

void pin_digit(int d) {
    if (!pin_setting && static_cast<int32_t>(lock_until - now) > 0) return;
    pin_entry = pin_entry * 10 + d;
    if (++pin_digits < 4) { draw_pin(); return; }
    const uint32_t h = logic::pin_hash(pin_entry, hal::device_salt());
    pin_entry = 0;
    pin_digits = 0;
    if (pin_setting) {
        cfgs.pin_hash = h; cfgs.has_pin = 1; cfgs.fails = 0;
        save();
        go(App::Settings);
    } else if (h == cfgs.pin_hash) {
        if (cfgs.fails) { cfgs.fails = 0; save(); }
        go(App::Settings);
    } else {
        if (cfgs.fails < 255) ++cfgs.fails;
        save();
        if (cfgs.fails >= 5) lock_until = now + 60000;
        draw_pin();
    }
}

void tap(int x, int y) {
    switch (app) {
    case App::Face: analog = !analog; redraw = true; break;
    case App::Menu:
        for (int i = 0; i < kMenuCount; ++i)
            if (tile(i).hit(x, y)) open(kApps[i]);
        break;
    case App::Stopwatch:
        if (kLeft.hit(x, y)) {
            if (sw_running) sw_total += now - sw_start; else sw_start = now;
            sw_running = !sw_running; redraw = true;
        } else if (kRight.hit(x, y)) { sw_running = false; sw_total = 0; redraw = true; }
        break;
    case App::Timer:
        if (!timer_running && y >= 110 && y < 170) {
            timer_left += x < 120 ? 60000 : 10000;
            if (timer_left > 5999000) timer_left = 5999000;
        } else if (kLeft.hit(x, y)) {
            if (timer_running) timer_left = static_cast<int32_t>(timer_end - now) > 0 ? timer_end - now : 0;
            else if (timer_left) timer_end = now + timer_left;
            timer_running = !timer_running && timer_left;
        } else if (kRight.hit(x, y)) { timer_running = false; timer_left = 0; }
        else break;
        redraw = true;
        break;
    case App::Alarm:
        if (y >= 176) cfgs.alarm_on = !cfgs.alarm_on;
        else if (y >= 110 && x < 120) cfgs.alarm_hour = (cfgs.alarm_hour + 1) % 24;
        else if (y >= 110) cfgs.alarm_minute = (cfgs.alarm_minute + 1) % 60;
        else break;
        save();
        redraw = true;
        break;
    case App::Calc:
        if (y < 48) { if (x >= 180) calc.key('C'); }
        else calc.key(kKeys[(y - 48) / 48 * 4 + x / 60]);
        draw_calc_value();
        break;
    case App::Snake:
        if (snake.dead) open(App::Snake);
        break;
    case App::Memory:
        if (memory.pairs == 8) { open(App::Memory); break; }
        if (memory.flip(y / 60 * 4 + x / 60)) {
            if (memory.second >= 0) memory_settle_at = now + 800;
            redraw = true;
        }
        break;
    case App::React:
        if (react_state == 0 || react_state == 3) { react_state = 1; react_at = now + 1000 + rng.next(3000); }
        else if (react_state == 1 || static_cast<int32_t>(touch_started - react_at) < 0) react_state = 3;
        else {
            const uint32_t t = touch_started - react_at;  // finger down, not finger up
            if (!react_best || t < react_best) react_best = t;
            react_state = 0;
        }
        redraw = true;
        break;
    case App::Cook:
        if (cook.over) { open(App::Cook); break; }
        for (int i = 0; i < logic::Cook::kPots; ++i) {
            const Rect r{i % 2 * 120 + 5, 40 + i / 2 * 100, 110, 90};
            if (r.hit(x, y)) cook.tap(i);
        }
        redraw = true;
        break;
    case App::Recipes:
        if (x < 60 && y >= 176) recipe_page = (recipe_page + 2) % 3;
        else if (x >= 180 && y >= 176) recipe_page = (recipe_page + 1) % 3;
        else break;
        redraw = true;
        break;
    case App::Settings:
        if (y >= 180) { pin_entry = 0; pin_digits = 0; pin_setting = true; go(App::Pin); }
        else if (y >= 122) {
            cfgs.brightness = cfgs.brightness % 3 + 1;
            hal::backlight(cfgs.brightness);
            save();
            redraw = true;
        } else if (y >= 64) {
            const uint32_t day = seconds % 86400;
            uint32_t h = day / 3600, m = day / 60 % 60;
            if (x < 120) h = (h + 1) % 24; else m = (m + 1) % 60;
            seconds = h * 3600 + m * 60;
            time_set = true;
            alarm_fired_minute = 0xFFFFFFFF;
            retain();
            redraw = true;
        }
        break;
    case App::Pin:
        for (int d = 0; d < 10; ++d)
            if (pin_key(d).hit(x, y)) { pin_digit(d); break; }
        break;
    case App::Ring:
        if (Rect{30, 140, 180, 70}.hit(x, y)) { ring_until = now; }
        break;
    case App::Light: break;
    }
}

void ring(const char* label) {
    ring_label = label;
    ring_until = now + 30000;
    last_input = now;
    if (!awake) awake = true;
    go(App::Ring);
}

void tick_time() {
    while (now - last_second_ms >= 1000) {
        last_second_ms += 1000;
        ++seconds;
        retain();
    }
    const uint32_t minute = seconds / 60;
    if (time_set && cfgs.alarm_on && minute != alarm_fired_minute &&
        minute % 1440 == cfgs.alarm_hour * 60u + cfgs.alarm_minute) {
        alarm_fired_minute = minute;
        ring("WAKE UP!");
    }
    if (timer_running && static_cast<int32_t>(now - timer_end) >= 0) {
        timer_running = false;
        timer_left = 0;
        ring("TIME UP!");
    }
}

void animate() {
    if (app == App::Snake && !snake.dead && static_cast<int32_t>(now - snake_next) >= 0) {
        snake_next = now + 350;
        last_input = now;
        const int old_food = snake.food;
        const int gone = snake.step(rng);
        if (snake.dead) { button({30, 90, 180, 60}, "TAP: AGAIN", kRed); return; }
        if (gone >= 0) paint(gone, kBlack);
        paint(snake.at(0), kGreen);
        if (snake.food != old_food && snake.food >= 0) paint(snake.food, kRed);
    }
    if (app == App::Memory && memory.second >= 0 && static_cast<int32_t>(now - memory_settle_at) >= 0) {
        memory.settle();
        redraw = true;
    }
    if (app == App::Cook) { cook.update(now, rng); draw_cook(); }
    if (app == App::React && react_state == 1 && static_cast<int32_t>(now - react_at) >= 0) {
        react_state = 2;
        react_at = now;
        draw_react();
        react_at = hal::millis();  // start counting once the green screen is visible
    }
    const uint32_t stamp = app == App::Stopwatch || app == App::Timer ? now / 100 : seconds;
    if (stamp == shown) return;
    shown = stamp;
    if (app == App::Face) draw_face();
    else if (app == App::Stopwatch) draw_stopwatch();
    else if (app == App::Timer) draw_timer();
    else if (app == App::Pin && !pin_setting && cfgs.fails >= 5) draw_pin();
}
}

namespace apps {
void init() {
    now = last_input = last_second_ms = hal::millis();
    load();
    if (cfgs.fails >= 5) lock_until = now + 60000;  // a reboot does not skip the lockout
    const hal::Retained& r = hal::retained();
    if (r.magic == logic::kMagic && r.check == ~r.seconds) { seconds = r.seconds; time_set = true; }
    hal::backlight(cfgs.brightness);
    redraw = true;
}

void step() {
    now = hal::millis();
    hal::Touch t{};
    const bool report = hal::touch_read(t) && t.x >= 0 && t.x < 240 && t.y >= 0 && t.y < 240;
    const bool was_touching = gesture.active;
    const Gesture g = gesture.feed(report, t.down, t.x, t.y, now);
    if (!was_touching && gesture.active) touch_started = now;
    const bool pressed = hal::button_down();
    const bool click = pressed && !button_was;
    button_was = pressed;

    if (report || click) {
        last_input = now;
        rng.s ^= now * 2654435761u;
    }
    if (!awake && (click || g != Gesture::None)) {  // the waking input does nothing else
        awake = true;
        redraw = true;
        hal::backlight(cfgs.brightness);
    } else if (click) {
        if (app == App::Ring) ring_until = now;
        else go(app == App::Face ? App::Menu : app == App::Menu ? App::Face : App::Menu);
    } else if (awake && g != Gesture::None) {
        if (app == App::Snake && g != Gesture::Tap)
            snake.turn(g == Gesture::Up ? 0 : g == Gesture::Right ? 1 : g == Gesture::Down ? 2 : 3);
        else if (app == App::Face && g == Gesture::Up) go(App::Menu);
        else if (g == Gesture::Tap) tap(gesture.x, gesture.y);
    }

    tick_time();
    if (app == App::Ring) {
        if (static_cast<int32_t>(now - ring_until) >= 0) { hal::vibrate(false); go(App::Face); }
        else { last_input = now; hal::vibrate(now / 300 % 2 == 0); hal::backlight(cfgs.brightness); }
    }
    if (awake && now - last_input > cfg::kScreenOffMs && app != App::Light) {
        awake = false;
        hal::backlight(0);
        go(App::Face);
    }
    if (!awake) return;
    if (app == App::Light) hal::backlight(3);
    else hal::backlight(cfgs.brightness);
    if (redraw) { redraw = false; full_draw(); }
    animate();
}
}
