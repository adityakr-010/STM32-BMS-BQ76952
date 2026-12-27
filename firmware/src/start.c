#include <stdint.h>
extern uint32_t _stack, _sdata, _edata, _sidata, _sbss, _ebss;
extern void systick(void), app(void), alert_irq(void);
static void halt(void) {
    for (;;) {
    }
}
void _start(void) {
    uint32_t *p = &_sdata, *q = &_sidata;
    while (p < &_edata)
        *p++ = *q++;
    for (p = &_sbss; p < &_ebss;)
        *p++ = 0;
    app();
    halt();
}
__attribute__((section(".vectors"), used)) void (*const vectors[112])(void) = {
    (void (*)(void)) & _stack, _start, [2 ... 14] = halt, [15] = systick, [16 ... 55] = halt, [56]=alert_irq, [57 ... 111]=halt};
