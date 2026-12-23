#include <stdint.h>
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
int main(void);
#ifdef DT_DEEPVNA
void EXTI9_5_IRQHandler(void);
#endif
// Rev.C has always started this way. Rev.D now does too: the processor is put in a known state
// first, whatever the bootloader left, and a fault shows a screen instead of a silent stop.
// The V3 build keeps the plain start it has run with on a real unit. (The DeepVNA and the original
// NanoVNA-F start this way too.)
#if defined(DT_FV2_REVC) || !defined(DT_FV3)
#define DT_HARD_START
#endif
#ifdef DT_HARD_START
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
#ifdef DT_HARD_START
#undef Reset_Handler
__attribute__((naked)) void Reset_Handler(void) {
#if defined(DT_FV2_REVC)   /* the DeepVNA clears BASEPRI too: V0.5 test 1 and 2 did and NanoVNA-Saver worked; test 3 did not (#52) */
  __asm volatile ("cpsid i\n movs r0, #0\n msr control, r0\n isb\n ldr r0, =_estack\n msr msp, r0\n b start_c");
#else   /* Rev.D and the DeepVNA: also no interrupt priority mask left over */
  __asm volatile ("cpsid i\n movs r0, #0\n msr control, r0\n msr basepri, r0\n isb\n ldr r0, =_estack\n msr msp, r0\n b start_c");
#endif
}
#if defined(DT_F1) || defined(DT_DEEPVNA)
/* Original NanoVNA-F and DeepVNA 101: an exception nobody asked for (the bootloader can leave one
   pending, found by inksmudge16, issue #52 and pull request #299) is switched off and ignored. Only
   the real faults, exceptions 2 to 10, go to the crash screen. The DeepVNA's spurious_irq is in
   dipstick.c. */
void spurious_irq(uint32_t n);
__attribute__((naked)) void Default_Handler(void) {
  __asm volatile ("mrs r0, ipsr\n cmp r0, #11\n bge spurious_irq\n"
                  "mrs r0, msp\n ldr r1, =_estack\n msr msp, r1\n b fault_show");
}
#ifdef DT_F1
void spurious_irq(uint32_t n) {
  if (n >= 16) {                  /* a peripheral interrupt: switch it off and clear it */
    volatile uint32_t *icer = (volatile uint32_t *)0xE000E180u, *icpr = (volatile uint32_t *)0xE000E280u;
    icer[(n - 16) >> 5] = 1u << ((n - 16) & 31);
    icpr[(n - 16) >> 5] = 1u << ((n - 16) & 31);
  }                               /* 11 to 15: entering the handler already cleared it */
}
#endif
#elif defined(DT_FV2_REVC)
__attribute__((naked)) void Default_Handler(void) {
  __asm volatile ("mrs r0, msp\n ldr r1, =_estack\n msr msp, r1\n b fault_show");
}
#else
/* Rev.D: the faulting address is read from the old stack before the stack is moved, because the
   screen code's own stack use could otherwise overwrite it when the fault came early. */
__attribute__((naked)) void Default_Handler(void) {
  __asm volatile ("mrs r0, msp\n ldr r3, =_estack\n movs r1, #0\n"
                  " ldr r2, =0x20000000\n cmp r0, r2\n bcc 1f\n"
                  " sub r2, r3, #32\n cmp r0, r2\n bhi 1f\n"
                  " ldr r0, [r0, #24]\n movs r1, #1\n"
                  "1: msr msp, r3\n b fault_show_pc");
}
#endif
#else
void Default_Handler(void) { for (;;) {} }
#endif
#ifdef DT_F1                      /* original NanoVNA-F: SysTick reads the knob on hardware 3.2 (hw.c) */
void SysTick_Handler(void);
__attribute__((section(".isr_vector"), used))
const void *const vectors[16 + 60] = {
  &_estack, (void *)Reset_Handler,
  [2 ... 14] = (void *)Default_Handler,
  [15] = (void *)SysTick_Handler,
  [16 ... 75] = (void *)Default_Handler,
};
#else
#ifdef DT_FV2_USB
/* Rev.C, Rev.D and the DeepVNA: the USB port's interrupt (number 20; usb.c, slagathor34's Rev.D work) */
void usb_irq_handler(void);
#endif
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Woverride-init"
__attribute__((section(".isr_vector"), used))
const void *const vectors[16 + 60] = {
  &_estack, (void *)Reset_Handler,
  [2 ... 75] = (void *)Default_Handler,
#ifdef DT_FV2_USB
  [16 + 20] = (void *)usb_irq_handler,
#endif
#ifdef DT_DEEPVNA
  [16 + 23] = (void *)EXTI9_5_IRQHandler,   /* the rotary encoder */
#endif
};
#pragma GCC diagnostic pop
#endif
