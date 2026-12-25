#define F_CPU 16000000UL
#include <avr/io.h>
#include <util/delay.h>
#include <stdint.h>

// Motor A Pins
#define ENA_PIN  PD6  // Digital 6 (OC0A)
#define IN1_PIN  PD7  // Digital 7
#define IN2_PIN  PB0  // Digital 8

// Motor B Pins
#define ENB_PIN  PD5  // Digital 5 (OC0B)
#define IN3_PIN  PB1  // Digital 9
#define IN4_PIN  PB2  // Digital 10

typedef enum {
    MOTOR_COAST = 0,
    MOTOR_FORWARD,
    MOTOR_REVERSE,
    MOTOR_BRAKE
} motor_state_t;

void l298n_init(void) {
    // Configure control & PWM pins as outputs
    DDRD |= (1 << ENA_PIN) | (1 << ENB_PIN) | (1 << IN1_PIN);
    DDRB |= (1 << IN2_PIN) | (1 << IN3_PIN) | (1 << IN4_PIN);

    // Timer0: Non-inverting Fast PWM on OC0A (PD6) & OC0B (PD5), prescaler = 64 (~976 Hz)
    TCCR0A = (1 << COM0A1) | (1 << COM0B1) | (1 << WGM01) | (1 << WGM00);
    TCCR0B = (1 << CS01) | (1 << CS00);

    OCR0A = 0;
    OCR0B = 0;
}

void motorA_set(motor_state_t state, uint8_t speed) {
    switch (state) {
        case MOTOR_FORWARD:
            PORTD |=  (1 << IN1_PIN);
            PORTB &= ~(1 << IN2_PIN);
            break;
        case MOTOR_REVERSE:
            PORTD &= ~(1 << IN1_PIN);
            PORTB |=  (1 << IN2_PIN);
            break;
        case MOTOR_BRAKE:
            PORTD |=  (1 << IN1_PIN);
            PORTB |=  (1 << IN2_PIN);
            speed = 255;
            break;
        case MOTOR_COAST:
        default:
            PORTD &= ~(1 << IN1_PIN);
            PORTB &= ~(1 << IN2_PIN);
            speed = 0;
            break;
    }
    OCR0A = speed;
}

void motorB_set(motor_state_t state, uint8_t speed) {
    switch (state) {
        case MOTOR_FORWARD:
            PORTB |=  (1 << IN3_PIN);
            PORTB &= ~(1 << IN4_PIN);
            break;
        case MOTOR_REVERSE:
            PORTB &= ~(1 << IN3_PIN);
            PORTB |=  (1 << IN4_PIN);
            break;
        case MOTOR_BRAKE:
            PORTB |=  (1 << IN3_PIN) | (1 << IN4_PIN);
            speed = 255;
            break;
        case MOTOR_COAST:
        default:
            PORTB &= ~((1 << IN3_PIN) | (1 << IN4_PIN));
            speed = 0;
            break;
    }
    OCR0B = speed;
}

int main(void) {
    l298n_init();

    while (1) {
        // 1. Both motors ramp forward (0 -> 255)
        for (uint16_t s = 0; s <= 255; s += 5) {
            motorA_set(MOTOR_FORWARD, (uint8_t)s);
            motorB_set(MOTOR_FORWARD, (uint8_t)s);
            _delay_ms(25);
        }
        _delay_ms(1000);

        // 2. Differential turn (Motor A forward, Motor B reverse at 70%)
        motorA_set(MOTOR_FORWARD, 180);
        motorB_set(MOTOR_REVERSE, 180);
        _delay_ms(1200);

        // 3. Hard active brake
        motorA_set(MOTOR_BRAKE, 255);
        motorB_set(MOTOR_BRAKE, 255);
        _delay_ms(500);

        // 4. Both motors reverse at 50% speed
        motorA_set(MOTOR_REVERSE, 128);
        motorB_set(MOTOR_REVERSE, 128);
        _delay_ms(1500);

        // 5. Coast stop
        motorA_set(MOTOR_COAST, 0);
        motorB_set(MOTOR_COAST, 0);
        _delay_ms(1000);
    }
}
