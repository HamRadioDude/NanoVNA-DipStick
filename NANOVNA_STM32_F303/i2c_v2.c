/*
 * Copyright (c) 2019-2020, Dmitry (DiSlord) dislordlive@gmail.com
 * All rights reserved.
 *
 * This is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3, or (at your option)
 * any later version.
 *
 * The software is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with GNU Radio; see the file COPYING.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street,
 * Boston, MA 02110-1301, USA.
 */

#define VNA_I2C                         I2C1
#define I2C_CR2_SADD_7BIT_SHIFT         1
#define I2C_CR2_NBYTES_SHIFT            16

void i2c_set_timings(uint32_t timings) {
  VNA_I2C->CR1&=~I2C_CR1_PE;
  VNA_I2C->TIMINGR = timings;
  VNA_I2C->CR1|= I2C_CR1_PE;
}

void i2c_start(void) {
  rccEnableI2C1(FALSE);
  i2c_set_timings(STM32_I2C_INIT_T);
}

#ifdef DT_DEBUG
// Debug build (issue #325): on one H4 the bus stays busy and the waits below never ended. Here every
// wait has a limit, a bus that sticks is freed (nine clocks and a STOP by hand, the peripheral
// restarted) and the transfer is tried once more. dtwhere prints the counts.
volatile uint16_t dt_i2c_stuck, dt_i2c_nack, dt_i2c_fail;
uint8_t dt_i2c_tries = 3;                // debug 3: one more try than debug 2; dti2c changes it
#define DT_I2C_SPINS 400000u            // far longer than a transfer takes
static void i2c_spin(void) { for (volatile int i = 0; i < 40; i++) ; }
static void i2c_unstick(void) {
  uint32_t t = VNA_I2C->TIMINGR, moder = GPIOB->MODER, otyper = GPIOB->OTYPER;
  const uint32_t scl = 1u << GPIOB_I2C1_SCL, sda = 1u << GPIOB_I2C1_SDA;
  dt_i2c_stuck++;
  VNA_I2C->CR1 &= ~I2C_CR1_PE;
  GPIOB->BSRR = scl | sda;
  GPIOB->OTYPER = otyper | scl | sda;                                   // open drain
  GPIOB->MODER = (moder & ~((3u << (GPIOB_I2C1_SCL * 2)) | (3u << (GPIOB_I2C1_SDA * 2))))
               | (1u << (GPIOB_I2C1_SCL * 2)) | (1u << (GPIOB_I2C1_SDA * 2));   // outputs
  for (int i = 0; i < 9; i++) { GPIOB->BRR = scl; i2c_spin(); GPIOB->BSRR = scl; i2c_spin(); }
  GPIOB->BRR = sda; i2c_spin(); GPIOB->BSRR = sda; i2c_spin();          // a STOP
  GPIOB->OTYPER = otyper; GPIOB->MODER = moder;
  VNA_I2C->TIMINGR = t;
  VNA_I2C->CR1 |= I2C_CR1_PE;
}
static bool i2c_wait(uint32_t mask, bool set) {
  for (uint32_t n = DT_I2C_SPINS; n; n--) if (((VNA_I2C->ISR & mask) != 0) == set) return true;
  return false;
}

bool i2c_transfer(uint8_t addr, const uint8_t *w, size_t wn)
{
  for (int go = 0; go < dt_i2c_tries; go++) {
    const uint8_t *p = w; size_t n = wn; bool ok = true;
    if (!i2c_wait(I2C_ISR_BUSY, false)) i2c_unstick();
    VNA_I2C->CR1|= I2C_CR1_PE;
    VNA_I2C->CR2 = (addr << I2C_CR2_SADD_7BIT_SHIFT) | (wn << I2C_CR2_NBYTES_SHIFT) | I2C_CR2_AUTOEND | I2C_CR2_START;
    do {
      if (!i2c_wait(I2C_ISR_TXE|I2C_ISR_NACKF, true)) { i2c_unstick(); ok = false; break; }
      if (VNA_I2C->ISR & I2C_ISR_NACKF) { dt_i2c_nack++; VNA_I2C->CR1 = 0; ok = false; break; }
      VNA_I2C->TXDR = *p++;
    } while (--n);
    if (ok) return true;
  }
  dt_i2c_fail++;
  return false;
}

bool i2c_receive(uint8_t addr, const uint8_t *w, size_t wn, uint8_t *r, size_t rn)
{
  if (!i2c_wait(I2C_ISR_BUSY, false)) i2c_unstick();
  VNA_I2C->CR1|= I2C_CR1_PE;
  if (wn) {
    VNA_I2C->CR2 = (addr << I2C_CR2_SADD_7BIT_SHIFT) | (wn << I2C_CR2_NBYTES_SHIFT);
    if (rn == 0) VNA_I2C->CR2|= I2C_CR2_AUTOEND;
    VNA_I2C->CR2|= I2C_CR2_START;
    do {
      if (!i2c_wait(I2C_ISR_TXE|I2C_ISR_NACKF, true)) goto stuck;
      if (VNA_I2C->ISR & I2C_ISR_NACKF) { dt_i2c_nack++; VNA_I2C->CR1 = 0; return false; }
      VNA_I2C->TXDR = *w++;
    } while (--wn);
  }
  if (rn) {
    if (!i2c_wait(I2C_ISR_TC, true)) goto stuck;
    VNA_I2C->CR2 = (addr << I2C_CR2_SADD_7BIT_SHIFT) | (rn << I2C_CR2_NBYTES_SHIFT) | I2C_CR2_RD_WRN | I2C_CR2_START | I2C_CR2_AUTOEND;
    do {
      if (!i2c_wait(I2C_ISR_RXNE|I2C_ISR_NACKF, true)) goto stuck;
      if (VNA_I2C->ISR & I2C_ISR_NACKF) { dt_i2c_nack++; VNA_I2C->CR1 = 0; return false; }
      *r++ = VNA_I2C->RXDR;
    } while (--rn);
  }
  return true;
stuck:
  i2c_unstick(); dt_i2c_fail++;
  return false;
}
#else
// I2C TX only (compact version)
bool i2c_transfer(uint8_t addr, const uint8_t *w, size_t wn)
{
  //if (wn == 0) return false;
  while(VNA_I2C->ISR & I2C_ISR_BUSY); // wait last transaction
  VNA_I2C->CR1|= I2C_CR1_PE;
  VNA_I2C->CR2 = (addr << I2C_CR2_SADD_7BIT_SHIFT) | (wn << I2C_CR2_NBYTES_SHIFT) | I2C_CR2_AUTOEND | I2C_CR2_START;
  do {
    while ((VNA_I2C->ISR & (I2C_ISR_TXE|I2C_ISR_NACKF)) == 0);
    if (VNA_I2C->ISR & I2C_ISR_NACKF) {VNA_I2C->CR1 = 0; return false;}  // NO ASK error
    VNA_I2C->TXDR = *w++;
  } while (--wn);
  return true;
}

// I2C TX and RX variant
bool i2c_receive(uint8_t addr, const uint8_t *w, size_t wn, uint8_t *r, size_t rn)
{
  while(VNA_I2C->ISR & I2C_ISR_BUSY); // wait last transaction
  VNA_I2C->CR1|= I2C_CR1_PE;
  if (wn) {
    VNA_I2C->CR2 = (addr << I2C_CR2_SADD_7BIT_SHIFT) | (wn << I2C_CR2_NBYTES_SHIFT);
    if (rn == 0) VNA_I2C->CR2|= I2C_CR2_AUTOEND;
    VNA_I2C->CR2|= I2C_CR2_START;
    do {
      while ((VNA_I2C->ISR & (I2C_ISR_TXE|I2C_ISR_NACKF)) == 0);
      if (VNA_I2C->ISR & I2C_ISR_NACKF) {VNA_I2C->CR1 = 0; return false;}  // NO ASK error
      VNA_I2C->TXDR = *w++;
    } while (--wn);
  }

  if (rn) {
    while ((VNA_I2C->ISR & I2C_ISR_TC) == 0); // wait transfer completion if need
    VNA_I2C->CR2 = (addr << I2C_CR2_SADD_7BIT_SHIFT) | (rn << I2C_CR2_NBYTES_SHIFT) | I2C_CR2_RD_WRN | I2C_CR2_START | I2C_CR2_AUTOEND;   // start transfer
    //VNA_I2C->CR2|= I2C_CR2_AUTOEND; // important to do it afterwards to do a proper repeated start!
    do {
      while((VNA_I2C->ISR & (I2C_ISR_RXNE|I2C_ISR_NACKF)) == 0);
      if (VNA_I2C->ISR & I2C_ISR_NACKF) {VNA_I2C->CR1 = 0; return false;}  // NO ASK error
      *r++ = VNA_I2C->RXDR;
    } while (--rn);
  }
  return true;
}

#endif
