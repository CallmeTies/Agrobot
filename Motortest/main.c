/*
 */

#include <avr/io.h>
#include <util/delay.h>

int main(void)
{
    DDRL |= (1 << PL4) | (1 << PL5);
    PORTL ^= (1 << PL5); //rechts 2 44
    _delay_ms(5000);
    PORTL ^= (1 << PL5);
    _delay_ms(1000);
    PORTL ^= (1 << PL4); //links 1 45
    _delay_ms(5000);
    PORTL ^= (1 << PL4);

    return 0;
}
