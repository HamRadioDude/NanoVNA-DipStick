#include <stdint.h>
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
int main(void);
#ifdef DT_FV2_REVC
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
#ifdef DT_FV2_REVC
#undef Reset_Handler
__attribute__((naked)) void Reset_Handler(void) {
  __asm volatile ("cpsid i\n movs r0, #0\n msr control, r0\n isb\n ldr r0, =_estack\n msr msp, r0\n b start_c");
}
__attribute__((naked)) void Default_Handler(void) {
  __asm volatile ("mrs r0, msp\n ldr r1, =_estack\n msr msp, r1\n b fault_show");
}
#else
void Default_Handler(void) { for (;;) {} }
#endif
#ifdef DT_FV2_USB
/* Rev.C and Rev.D: one interrupt is used, the USB port's (number 20; usb.c, slagathor34's Rev.D work).
   Everything else still ends on the crash screen (Rev.C) or stops (Rev.D). */
void usb_irq_handler(void);
__attribute__((section(".isr_vector"), used))
const void *const vectors[16 + 60] = {
  &_estack, (void *)Reset_Handler,
  [2 ... 16 + 19] = (void *)Default_Handler,
  [16 + 20] = (void *)usb_irq_handler,
  [16 + 21 ... 75] = (void *)Default_Handler,
};
#else
__attribute__((section(".isr_vector"), used))
const void *const vectors[16 + 60] = {
  &_estack, (void *)Reset_Handler,
  [2 ... 75] = (void *)Default_Handler,
};
#endif
