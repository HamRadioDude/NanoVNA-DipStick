#include <stdint.h>
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
int main(void);
void fault_show(const uint32_t *frame);
__attribute__((weak, noreturn)) void fault_show(const uint32_t *frame) { (void)frame; for (;;) {} }

__attribute__((used, noreturn))
void start_c(void) {
  uint32_t *s = &_sidata, *d = &_sdata;
  while (d < &_edata) *d++ = *s++;
  for (d = &_sbss; d < &_ebss;) *d++ = 0;
  main();
  for (;;) {}
}

__attribute__((naked)) void Reset_Handler(void) {
  __asm volatile (
    "cpsid i\n"
    "movs r0, #0\n"
    "msr control, r0\n"
    "isb\n"
    "ldr r0, =_estack\n"
    "msr msp, r0\n"
#if defined(__VFP_FP__) && !defined(__SOFTFP__)
    "ldr r0, =0xE000ED88\n"
    "ldr r1, [r0]\n"
    "orr r1, r1, #(0xF << 20)\n"
    "str r1, [r0]\n"
    "dsb\n"
    "isb\n"
#endif
    "b start_c"
  );
}

__attribute__((naked)) void Default_Handler(void) {
  __asm volatile ("mrs r0, msp\n ldr r1, =_estack\n msr msp, r1\n b fault_show");
}

__attribute__((section(".isr_vector"), used))
const void *const vectors[16 + 60] = {
  &_estack, (void *)Reset_Handler,
  [2 ... 75] = (void *)Default_Handler,
};
