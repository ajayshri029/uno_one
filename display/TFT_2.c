#define F_CPU 16000000UL
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
#include <stdint.h>
#include <stdbool.h>

#define PIN_RST   PB0
#define PIN_DC    PB1
#define PIN_CS    PB2
#define PIN_MOSI  PB3
#define PIN_SCK   PB5

#define CS_LOW()    (PORTB &= ~(1 << PIN_CS))
#define CS_HIGH()   (PORTB |=  (1 << PIN_CS))
#define DC_CMD()    (PORTB &= ~(1 << PIN_DC))
#define DC_DATA()   (PORTB |=  (1 << PIN_DC))

#define COLOR_BG      0x0841
#define COLOR_FRAME   0x07FF
#define COLOR_DIGIT   0x07E0
#define COLOR_COLON   0xFFE0
#define COLOR_DATE    0xFFFF
#define COLOR_AMPM    0xFD20
#define COLOR_DOW     0x07FF

enum {
    G_COL = 10, G_SLH, G_A, G_D, G_E, G_F, G_H, G_I,
    G_M, G_N, G_O, G_P, G_R, G_S, G_T, G_U, G_W
};

static const uint8_t FONT[27][5] PROGMEM = {
    {0x3E,0x51,0x49,0x45,0x3E}, {0x00,0x42,0x7F,0x40,0x00},
    {0x42,0x61,0x51,0x49,0x46}, {0x21,0x41,0x45,0x4B,0x31},
    {0x18,0x14,0x12,0x7F,0x10}, {0x27,0x45,0x45,0x45,0x39},
    {0x3C,0x4A,0x49,0x49,0x30}, {0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36}, {0x06,0x49,0x49,0x29,0x1E},
    {0x00,0x36,0x36,0x00,0x00}, {0x20,0x10,0x08,0x04,0x02},
    {0x7E,0x11,0x11,0x11,0x7E}, {0x7F,0x41,0x41,0x22,0x1C},
    {0x7F,0x49,0x49,0x49,0x41}, {0x7F,0x09,0x09,0x09,0x01},
    {0x7F,0x08,0x08,0x08,0x7F}, {0x00,0x41,0x7F,0x41,0x00},
    {0x7F,0x02,0x0C,0x02,0x7F}, {0x7F,0x04,0x08,0x10,0x7F},
    {0x3E,0x41,0x41,0x41,0x3E}, {0x7F,0x09,0x09,0x09,0x06},
    {0x7F,0x09,0x19,0x29,0x46}, {0x46,0x49,0x49,0x49,0x31},
    {0x01,0x01,0x7F,0x01,0x01}, {0x3F,0x40,0x40,0x40,0x3F},
    {0x3F,0x40,0x38,0x40,0x3F}
};

static const uint8_t DOW[7][3] PROGMEM = {
    {G_S,G_U,G_N}, {G_M,G_O,G_N}, {G_T,G_U,G_E}, {G_W,G_E,G_D},
    {G_T,G_H,G_U}, {G_F,G_R,G_I}, {G_S,G_A,G_T}
};

static inline void spi_tx(uint8_t d) {
    SPDR = d;
    while (!(SPSR & (1 << SPIF)));
}
static void cmd(uint8_t c) { DC_CMD(); spi_tx(c); }
static void dat8(uint8_t d) { DC_DATA(); spi_tx(d); }
static void dat16(uint16_t d) { DC_DATA(); spi_tx(d >> 8); spi_tx(d & 0xFF); }

static void win(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
    cmd(0x2A); dat16(x0); dat16(x1);
    cmd(0x2B); dat16(y0); dat16(y1);
    cmd(0x2C);
}

static void lcd_init(void) {
    DDRB |= (1<<PIN_RST)|(1<<PIN_DC)|(1<<PIN_CS)|(1<<PIN_MOSI)|(1<<PIN_SCK);
    PORTB |= (1<<PIN_CS)|(1<<PIN_RST);
    SPCR = (1<<SPE)|(1<<MSTR);
    SPSR = (1<<SPI2X);
    PORTB &= ~(1<<PIN_RST); _delay_ms(20);
    PORTB |=  (1<<PIN_RST); _delay_ms(150);
    CS_LOW();
    cmd(0x01); _delay_ms(150);
    cmd(0x28);
    cmd(0x36); dat8(0x48);
    cmd(0x3A); dat8(0x55);
    cmd(0x11); _delay_ms(120);
    cmd(0x29);
    CS_HIGH();
}

static void rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t col) {
    uint32_t n = (uint32_t)w * h;
    CS_LOW(); win(x, y, x + w - 1, y + h - 1); DC_DATA();
    while (n--) { spi_tx(col >> 8); spi_tx(col & 0xFF); }
    CS_HIGH();
}

static void glyph(uint16_t x, uint16_t y, uint8_t idx, uint8_t s, uint16_t fg, uint16_t bg) {
    uint8_t c[5];
    for (uint8_t i = 0; i < 5; i++) c[i] = pgm_read_byte(&FONT[idx][i]);
    CS_LOW(); win(x, y, x + 5 * s - 1, y + 7 * s - 1); DC_DATA();
    for (uint8_t r = 0; r < 7; r++)
        for (uint8_t sy = 0; sy < s; sy++)
            for (uint8_t col = 0; col < 5; col++) {
                uint16_t px = (c[col] & (1 << r)) ? fg : bg;
                for (uint8_t sx = 0; sx < s; sx++) { spi_tx(px >> 8); spi_tx(px & 0xFF); }
            }
    CS_HIGH();
}

static uint8_t dow_calc(uint8_t d, uint8_t m, uint16_t y) {
    static const uint8_t t[12] = {0,3,2,5,0,3,5,1,4,6,2,4};
    if (m < 3) y--;
    return (uint8_t)((y + y/4 - y/100 + y/400 + t[m-1] + d) % 7);
}

static uint8_t month_days(uint8_t m, uint16_t y) {
    static const uint8_t dim[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
    if (m == 2 && (((y % 4 == 0) && (y % 100 != 0)) || (y % 400 == 0))) return 29;
    return dim[m - 1];
}

static volatile bool tick = false;
ISR(TIMER1_COMPA_vect) { tick = true; }

int main(void) {
    lcd_init();
    rect(0, 0, 240, 320, COLOR_BG);
    rect(10, 75, 220, 4, COLOR_FRAME);
    rect(10, 212, 220, 4, COLOR_FRAME);

    uint8_t h24 = 23, min = 59, sec = 50, day = 25, mon = 12;
    uint16_t yr = 2026;
    uint8_t pt[6] = {99,99,99,99,99,99}, pd[8] = {99,99,99,99,99,99,99,99};
    uint8_t ppm = 99, pdow = 99;

    glyph(66,  92, G_SLH, 3, COLOR_DATE, COLOR_BG);
    glyph(120, 92, G_SLH, 3, COLOR_DATE, COLOR_BG);
    glyph(72,  135, G_COL, 4, COLOR_COLON, COLOR_BG);
    glyph(147, 135, G_COL, 4, COLOR_COLON, COLOR_BG);
    glyph(76,  178, G_M,   3, COLOR_AMPM, COLOR_BG);

    TCCR1A = 0;
    TCCR1B = (1 << WGM12) | (1 << CS12) | (1 << CS10);
    OCR1A  = 15624;
    TIMSK1 = (1 << OCIE1A);
    sei();

    while (1) {
        uint8_t pm = (h24 >= 12) ? 1 : 0;
        uint8_t h12 = h24 % 12; if (!h12) h12 = 12;

        uint8_t dd[8] = {day/10, day%10, mon/10, mon%10, (yr/1000)%10, (yr/100)%10, (yr/10)%10, yr%10};
        const uint8_t ds[8] = {0, 1, 3, 4, 6, 7, 8, 9};
        for (uint8_t i = 0; i < 8; i++)
            if (dd[i] != pd[i]) { glyph(30 + ds[i]*18, 92, dd[i], 3, COLOR_DATE, COLOR_BG); pd[i] = dd[i]; }

        uint8_t td[6] = {h12/10, h12%10, min/10, min%10, sec/10, sec%10};
        const uint8_t ts[6] = {0, 1, 3, 4, 6, 7};
        for (uint8_t i = 0; i < 6; i++)
            if (td[i] != pt[i]) { glyph(22 + ts[i]*25, 135, td[i], 4, COLOR_DIGIT, COLOR_BG); pt[i] = td[i]; }

        if (pm != ppm) { glyph(58, 178, pm ? G_P : G_A, 3, COLOR_AMPM, COLOR_BG); ppm = pm; }

        uint8_t dow = dow_calc(day, mon, yr);
        if (dow != pdow) {
            for (uint8_t i = 0; i < 3; i++)
                glyph(132 + i*18, 178, pgm_read_byte(&DOW[dow][i]), 3, COLOR_DOW, COLOR_BG);
            pdow = dow;
        }

        while (!tick);
        tick = false;

        if (++sec >= 60) {
            sec = 0;
            if (++min >= 60) {
                min = 0;
                if (++h24 >= 24) {
                    h24 = 0;
                    if (++day > month_days(mon, yr)) {
                        day = 1;
                        if (++mon > 12) { mon = 1; yr++; }
                    }
                }
            }
        }
    }
}
