#pragma once
#include "bms.h"
// Port returns false on timeout, NACK or short read. 7-bit address 0x08.
bool rd(uint8_t reg, uint8_t *data, unsigned n);
bool wr(uint8_t reg, const uint8_t *data, unsigned n);
void delay_ms(unsigned ms);
bool configure(void);
bool audit(void);
uint32_t acquire(Sample *);
bool inhibit(void);
bool bleed(uint16_t);
bool outputs(bool run, uint16_t balance);
extern unsigned failed_reg;
