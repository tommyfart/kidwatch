#include <stddef.h>
#include <stdint.h>

extern "C" {
extern uint32_t __stack_top, __data_load, __data_start, __data_end, __bss_start, __bss_end;
int main();
void Reset_Handler();

uintptr_t __stack_chk_guard = 0xA5C3F00Du;
[[noreturn]] static void reset_chip() {
    *reinterpret_cast<volatile uint32_t*>(0xE000ED0C) = 0x05FA0004u;
    for (;;) {}
}
void __stack_chk_fail() { reset_chip(); }
static void Fault_Handler() { reset_chip(); }

void* memcpy(void* d, const void* s, size_t n) {
    auto* a = static_cast<uint8_t*>(d);
    auto* b = static_cast<const uint8_t*>(s);
    while (n--) *a++ = *b++;
    return d;
}
void* memset(void* d, int v, size_t n) {
    auto* a = static_cast<uint8_t*>(d);
    while (n--) *a++ = static_cast<uint8_t>(v);
    return d;
}

__attribute__((no_stack_protector)) void Reset_Handler() {
    uint32_t* src = &__data_load;
    for (uint32_t* p = &__data_start; p < &__data_end;) *p++ = *src++;
    for (uint32_t* p = &__bss_start; p < &__bss_end;) *p++ = 0;
    main();
    reset_chip();
}

// No peripheral interrupts are enabled, so only the system exceptions are listed.
__attribute__((section(".vectors"), used)) const void* const kVectors[16] = {
    &__stack_top,
    reinterpret_cast<const void*>(Reset_Handler),
    reinterpret_cast<const void*>(Fault_Handler),  // NMI
    reinterpret_cast<const void*>(Fault_Handler),  // HardFault
    reinterpret_cast<const void*>(Fault_Handler),  // MemManage
    reinterpret_cast<const void*>(Fault_Handler),  // BusFault
    reinterpret_cast<const void*>(Fault_Handler),  // UsageFault
};
}
