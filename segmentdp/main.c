#include <avr/io.h>

void init (void)
{
	DDRH |= (1 << PH4) | (1 << PH5);
    DDRG |= (1 << PG5);

    PORTH &= ~(1 << PH4);
    PORTG &= ~(1 << PG5);

}


void send_data(char data)
{
	for (int i=0; i<8; i++)
	{
		int b= data & 1;
		if(b==1)
        {
            PORTH |= (1 << PH5);
        }
        else
        {
            PORTH &= ~(1 << PH5);
        }
		data = data >> 1;
		PORTH ^= (1 << PH4);
		PORTH ^= (1 << PH4);

	}
}

void send_enable(void)
{
	send_data(0x9F); //conf van welk display aanstaat
}

void display(char data)
{
	send_data(data);
	send_enable();
    PORTG ^= (1 << PG5);
    PORTG ^= (1 << PG5);

}

int main(void)
{
	init();
	display(0x03); //conf welke elementen op het display wat aanstaat branden

	while (1);
}

