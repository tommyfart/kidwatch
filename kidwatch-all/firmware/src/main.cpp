#include "apps.h"
#include "gfx.h"
#include "hal.h"

int main() {
    hal::init();
    if (!hal::image_ok()) {  // corrupted flash: stop here and say so
        gfx::fill(0, 0, 240, 240, gfx::kRed);
        gfx::center(120, 100, "SELF TEST", 3, gfx::kWhite, gfx::kRed);
        gfx::center(120, 140, "FAILED", 3, gfx::kWhite, gfx::kRed);
        hal::backlight(2);
        for (;;) { hal::watchdog_feed(); hal::wait_tick(); }
    }
    apps::init();
    for (;;) {
        apps::step();
        hal::watchdog_feed();
        hal::wait_tick();
    }
}
