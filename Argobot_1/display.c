#include "display.h"
#include <avr/io.h>

static uint8_t digits[4];
static uint8_t current_digit = 0;

/* abcdefg mapping */
static const uint8_t segmap[10] = {
    0b00111111, 0b00000110, 0b01011011, 0b01001111,
    0b01100110, 0b01101101, 0b01111101, 0b00000111,
    0b01111111, 0b01101111
};

void display_init(void) {
    DDRC = 0xFF;   // segmenten
    DDRG |= 0x0F;  // digit enable
}

void display_set(uint8_t x, uint8_t y) {
    digits[0] = segmap[x];
    digits[1] = 0;
    digits[2] = 0;
    digits[3] = segmap[y];
}

void display_refresh(void) {
    PORTG &= ~0x0F;
    PORTC = digits[current_digit];
    PORTG |= (1 << current_digit);
    current_digit = (current_digit + 1) % 4;
}
