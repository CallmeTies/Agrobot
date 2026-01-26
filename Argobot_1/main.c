#include <avr/io.h>
#include <avr/interrupt.h>
#include <stdint.h>
#include "display.h"

/* ================= CONFIG ================= */

#define BTN_X_MAX      100
#define BTN_Y_MAX      300
#define BTN_ENTER_MAX  600

#define X_EN   PA1
#define Y_EN   PA3
#define Z_EN   PA5

#define X_LIMIT PB0
#define Y_LIMIT PB1
#define Z_LIMIT PB2

#define MAGNET PB7
#define ESTOP_PIN PD0   // INT0

/* ===== TIJDTABELLEN (ms vanaf HOME) ===== */
#define X_TIME_1  0
#define X_TIME_2  420
#define X_TIME_3  860
#define X_TIME_4  1290
#define X_TIME_5  1710

#define Y_TIME_1  0
#define Y_TIME_2  390
#define Y_TIME_3  780
#define Y_TIME_4  1180
#define Y_TIME_5  1600

#define Z_UP_TIME_MS     700
#define PICKUP_TIME_MS   300
#define DEBOUNCE_MS      200

/* ================= STATE MACHINE ================= */

typedef enum {
    STATE_IDLE,
    STATE_HOMING_X,
    STATE_HOMING_Y,
    STATE_HOMING_Z,
    STATE_MOVE_X,
    STATE_MOVE_Y,
    STATE_MOVE_Z_DOWN,
    STATE_PICKUP,
    STATE_MOVE_Z_UP
} state_t;

/* ================= GLOBALS ================= */

volatile uint32_t timer1_count = 0;    // tijdsbase
volatile uint8_t estop_triggered = 0;

state_t state = STATE_IDLE;

/* position job */
uint8_t job_x = 0, job_y = 0;

/* UI display */
uint8_t disp_x = 1, disp_y = 1;

/* timer voor huidige beweging */
uint32_t move_start_time = 0;
uint32_t move_duration = 0;

/* debounce */
uint32_t last_btn_time = 0;

/* ======= TIMER1 ISR: 1ms interval ======= */
ISR(TIMER1_COMPA_vect) {
    timer1_count++;
}

/* ======= NOODSTOP ISR: hoogste prioriteit ======= */
ISR(INT0_vect) {
    // Alles direct uit, override
    PORTA &= ~((1<<X_EN)|(1<<Y_EN)|(1<<Z_EN));
    estop_triggered = 1;
}

/* ======= ADC lezen ======= */
uint16_t adc_read(void) {
    ADCSRA |= (1<<ADSC);
    while (ADCSRA & (1<<ADSC));
    return ADC;
}

/* ======= HULPFUNCTIES ======= */
void motors_off(void) {
    PORTA &= ~((1<<X_EN)|(1<<Y_EN)|(1<<Z_EN));
}

uint8_t move_done(void) {
    return (timer1_count - move_start_time) >= move_duration;
}

/* ================= MAIN ================= */

int main(void) {

    /* ===== X/Y tijdtabellen ===== */
    const uint16_t x_time[6] = {0, X_TIME_1, X_TIME_2, X_TIME_3, X_TIME_4, X_TIME_5};
    const uint16_t y_time[6] = {0, Y_TIME_1, Y_TIME_2, Y_TIME_3, Y_TIME_4, Y_TIME_5};

    /* ===== IO INIT ===== */
    DDRA = 0xFF; // motor enable
    DDRB &= ~((1<<X_LIMIT)|(1<<Y_LIMIT)|(1<<Z_LIMIT));
    PORTB |= (1<<X_LIMIT)|(1<<Y_LIMIT)|(1<<Z_LIMIT); // pullup
    DDRB |= (1<<MAGNET);

    /* ADC */
    ADMUX = (1<<REFS0);
    ADCSRA = (1<<ADEN)|(1<<ADPS2)|(1<<ADPS1);

    /* Display */
    display_init();

    /* ===== TIMER1 init: 1ms ===== */
    TCCR1B |= (1<<WGM12);
    OCR1A = 249;
    TCCR1B |= (1<<CS11)|(1<<CS10); // prescaler 64
    TIMSK1 |= (1<<OCIE1A);

    /* ===== Noodstop interrupt ===== */
    DDRD &= ~(1<<ESTOP_PIN);
    PORTD |= (1<<ESTOP_PIN);
    EICRA |= (1<<ISC01);  // falling edge
    EIMSK |= (1<<INT0);   // enable INT0

    sei();

    while (1) {

        /* ===== NOODSTOP AFHANDELING ===== */
        if (estop_triggered) {
            motors_off();
            state = STATE_IDLE;      // forceer idle
            // wacht tot pin losgelaten
            if (PIND & (1<<ESTOP_PIN)) {
                estop_triggered = 0;
            }
        }

        /* ===== UI: Knoppen + display ===== */
        uint16_t adc = adc_read();
        if ((timer1_count - last_btn_time) > DEBOUNCE_MS && !estop_triggered) {
            if (adc < BTN_X_MAX) {
                disp_x = (disp_x % 5) + 1;
                last_btn_time = timer1_count;
            } else if (adc < BTN_Y_MAX) {
                disp_y = (disp_y % 5) + 1;
                last_btn_time = timer1_count;
            } else if (adc < BTN_ENTER_MAX) {
                job_x = disp_x;
                job_y = disp_y;
                state = STATE_HOMING_X;
                last_btn_time = timer1_count;
            }
        }

        display_set(disp_x, disp_y);

        /* ===== STATE MACHINE (NIET-BLOKKEREND) ===== */
        switch(state) {

            case STATE_IDLE:
                motors_off();
                break;

            case STATE_HOMING_X:
                PORTA |= (1<<X_EN);
                if (!(PINB & (1<<X_LIMIT))) {
                    PORTA &= ~(1<<X_EN);
                    state = STATE_HOMING_Y;
                }
                break;

            case STATE_HOMING_Y:
                PORTA |= (1<<Y_EN);
                if (!(PINB & (1<<Y_LIMIT))) {
                    PORTA &= ~(1<<Y_EN);
                    state = STATE_HOMING_Z;
                }
                break;

            case STATE_HOMING_Z:
                PORTA |= (1<<Z_EN);
                if (!(PINB & (1<<Z_LIMIT))) {
                    PORTA &= ~(1<<Z_EN);
                    state = STATE_MOVE_X;
                    move_start_time = timer1_count;
                    move_duration = x_time[job_x];
                    PORTA |= (1<<X_EN);
                }
                break;

            case STATE_MOVE_X:
                if (move_done()) {
                    PORTA &= ~(1<<X_EN);
                    state = STATE_MOVE_Y;
                    move_start_time = timer1_count;
                    move_duration = y_time[job_y];
                    PORTA |= (1<<Y_EN);
                }
                break;

            case STATE_MOVE_Y:
                if (move_done()) {
                    PORTA &= ~(1<<Y_EN);
                    state = STATE_MOVE_Z_DOWN;
                }
                break;

            case STATE_MOVE_Z_DOWN:
                PORTA |= (1<<Z_EN);
                if (!(PINB & (1<<Z_LIMIT))) {
                    PORTA &= ~(1<<Z_EN);
                    PORTB |= (1<<MAGNET); // magneet AAN
                    state = STATE_PICKUP;
                    move_start_time = timer1_count;
                    move_duration = PICKUP_TIME_MS;
                }
                break;

            case STATE_PICKUP:
                if (move_done()) {
                    state = STATE_MOVE_Z_UP;
                    move_start_time = timer1_count;
                    move_duration = Z_UP_TIME_MS;
                    PORTA |= (1<<Z_EN);
                }
                break;

            case STATE_MOVE_Z_UP:
                if (move_done()) {
                    PORTA &= ~(1<<Z_EN);
                    state = STATE_IDLE;
                }
                break;
        }
    }
}
