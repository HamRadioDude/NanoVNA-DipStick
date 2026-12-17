#include <stdint.h>
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
int main(void);
#ifdef DT_DEEPVNA
void EXTI9_5_IRQHandler(void);
#endif
#if defined(DT_FV2_REVC) || defined(DT_DEEPVNA)
#define Reset_Handler start_c   /* the stack is set first, whatever the bootloader left */
__attribute__((used))
#endif
void Reset_Handler(void) {
  uint32_t *s = &_sidata, *d = &_sdata;
  while (d < &_edata) *d++ = *s++;
  for (d = &_sbss; d < &_ebss;) *d++ = 0;
  main();
  for (;;) {}
}
#if defined(DT_FV2_REVC) || defined(DT_DEEPVNA)
#undef Reset_Handler
__attribute__((naked)) void Reset_Handler(void) {
  __asm volatile ("cpsid i\n movs r0, #0\n msr control, r0\n isb\n ldr r0, =_estack\n msr msp, r0\n b start_c");
}
#ifdef DT_DEEPVNA
/* An interrupt nobody asked for (the bootloader can leave its timer tick or others pending) is
   switched off and ignored; only real faults (exceptions 2-10) go to the crash screen. */
void spurious_irq(uint32_t n);
__attribute__((naked)) void Default_Handler(void) {
  __asm volatile ("mrs r0, ipsr\n cmp r0, #11\n bge spurious_irq\n"
                  "mrs r0, msp\n ldr r1, =_estack\n msr msp, r1\n b fault_show");
}
#else
__attribute__((naked)) void Default_Handler(void) {
  __asm volatile ("mrs r0, msp\n ldr r1, =_estack\n msr msp, r1\n b fault_show");
}
#endif
#else
void Default_Handler(void) { for (;;) {} }
#endif
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Woverride-init"
__attribute__((section(".isr_vector"), used))
const void *const vectors[16 + 60] = {
  &_estack, (void *)Reset_Handler,
  [2 ... 75] = (void *)Default_Handler,
#ifdef DT_DEEPVNA
  [16 + 23] = (void *)EXTI9_5_IRQHandler,   /* the rotary encoder */
#endif
};
#pragma GCC diagnostic pop
