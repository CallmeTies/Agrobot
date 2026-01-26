#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdint.h>

void display_init(void);
void display_set(uint8_t x, uint8_t y);
void display_refresh(void);

#endif
