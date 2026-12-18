# Kid watch firmware for PineTime (nRF52832)

## Build
Needs GNU Make, Python 3 and the Arm GNU Toolchain (`arm-none-eabi-g++` on PATH).

    make            # produces build/kidwatch.bin

## Flash (PineTime dev kit, SWD, ST-Link and OpenOCD)

    make flash

The image goes to address 0x0 and **replaces the factory bootloader and firmware**.
It is not an over-the-air (MCUboot/InfiniTime DFU) image. A sealed PineTime cannot be flashed this way.
A factory-locked unit must be unlocked first, which erases it (`nrf52_recover` in OpenOCD).

## Use
- Side button: watch face <-> app menu; inside an app it returns to the menu.
- Watch face: tap switches digital/analog, swipe up opens the menu.
- Snake: swipe to steer.
- SETUP: set time, brightness and a 4-digit parent PIN. After 5 wrong PINs each further try waits 60 s.
- Forgotten PIN: a parent with a programmer can erase the settings:

      openocd -f interface/stlink.cfg -f target/nrf52.cfg -c "init; reset halt; flash erase_address 0x7E000 0x2000; reset; exit"

## Security checks
- CRC32 of the whole image at boot (detects corruption, not deliberate tampering).
- Watchdog, stack protector, reset on any fault.
- Parent PIN stored as a salted hash; settings carry a CRC and are kept in two alternating pages.
- Optional debug port lock after testing: `nrfjprog -f nrf52 --rbp ALL` (needs a J-Link).
  Undo with `nrfjprog -f nrf52 --recover`, which erases the chip.

## Not included
Bluetooth, wireless or signed updates, step counter, heart rate. No camera or speaker on this board.
Time is lost if the battery runs flat. Chip errata workarounds from Nordic's startup code are not applied.
