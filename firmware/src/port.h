#pragma once
#include "afe.h"
void setup(void);
uint32_t ms(void);
void kick(void);
bool button(void);
bool alert(void);
void led(bool);
int key(void);
void tx(char);
bool can(unsigned id, const uint8_t data[8]);
void restore(History *);
void save(const History *);
void idle(void);
