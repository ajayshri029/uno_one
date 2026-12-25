#define F_CPU 16000000UL
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>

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
#define COLOR_DIAL    0x07FF
#define COLOR_HOUR    0xFFFF
#define COLOR_MIN     0x07E0
#define COLOR_SEC     0xF800
#define COLOR_DIGIT   0x07E0
#define COLOR_COLON   0xFFE0
#define COLOR_DATE    0xFFFF
#define COLOR_AMPM    0xFD20
#define COLOR_DOW     0x07FF

#define CX 120
#define CY 94
#define R_DIAL 80

enum {
    G_COL = 10, G_SLH, G_A, G_D, G_E, G_F, G_H, G_I,
    G_M, G_N, G_O, G_P, G_R, G_S, G_T, G_U, G_W
};

static const int8_t SIN60[60] PROGMEM = {
       0,   13,   26,   39,   52,   64,   75,   85,   94,  103,
     110,  116,  121,  124,  126,  127,  126,  124,  121,  116,
     110,  103,   94,   85,   75,   64,   52,   39,   26,   13,
       0,  -13,  -26,  -39,  -52,  -64,  -75,  -85,  -94, -103,
    -110, -116, -121, -124, -126, -127, -126, -124, -121, -116,
    -110, -103,  -94,  -85,  -75,  -64,  -52,  -39,  -26,  -13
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

static inline void spi_tx(uint8_t d) { SPDR = d; while (!(SPSR & (1 << SPIF))); }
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

static void pixel(int16_t x, int16_t y, uint16_t col) {
    if (x < 0 || x >= 240 || y < 0 || y >= 320) return;
    CS_LOW(); win((uint16_t)x, (uint16_t)y, (uint16_t)x, (uint16_t)y); dat16(col); CS_HIGH();
}

static void rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t col) {
    uint32_t n = (uint32_t)w * h;
    CS_LOW(); win(x, y, x + w - 1, y + h - 1); DC_DATA();
    while (n--) { spi_tx(col >> 8); spi_tx(col & 0xFF); }
    CS_HIGH();
}

static void line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t col) {
    int16_t dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int16_t dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int16_t err = dx + dy;
    while (1) {
        pixel(x0, y0, col);
        if (x0 == x1 && y0 == y1) break;
        int16_t e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void thick_hand(int16_t x1, int16_t y1, uint16_t col) {
    line(CX, CY, x1, y1, col);
    line(CX + 1, CY, x1 + 1, y1, col);
    line(CX, CY + 1, x1, y1 + 1, col);
}

static void circle(int16_t cx, int16_t cy, int16_t r, uint16_t col) {
    int16_t x = r, y = 0, err = 1 - r;
    while (x >= y) {
        pixel(cx + x, cy + y, col); pixel(cx - x, cy + y, col);
        pixel(cx + x, cy - y, col); pixel(cx - x, cy - y, col);
        pixel(cx + y, cy + x, col); pixel(cx - y, cy + x, col);
        pixel(cx + y, cy - x, col); pixel(cx - y, cy - x, col);
        y++;
        if (err < 0) err += 2 * y + 1;
        else { x--; err += 2 * (y - x) + 1; }
    }
}

static void hand_end(uint8_t step, int16_t len, int16_t *ox, int16_t *oy) {
    step %= 60;
    int8_t s = (int8_t)pgm_read_byte(&SIN60[step]);
    int8_t c = (int8_t)pgm_read_byte(&SIN60[(step + 45) % 60]);
    *ox = CX + (int16_t)(((int32_t)len * s) / 127);
    *oy = CY + (int16_t)(((int32_t)len * c) / 127);
}

static void draw_dial(void) {
    circle(CX, CY, R_DIAL, COLOR_DIAL);
    circle(CX, CY, R_DIAL - 1, COLOR_DIAL);
    for (uint8_t i = 0; i < 60; i += 5) {
        int16_t x0, y0, x1, y1;
        int16_t inner = (i % 15 == 0) ? (R_DIAL - 11) : (R_DIAL - 7);
        hand_end(i, inner, &x0, &y0);
        hand_end(i, R_DIAL - 2, &x1, &y1);
        line(x0, y0, x1, y1, (i % 15 == 0) ? COLOR_COLON : COLOR_DIAL);
    }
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
    draw_dial();
    rect(10, 184, 220, 3, COLOR_DIAL);

    uint8_t h24 = 23, min = 59, sec = 50, day = 25, mon = 12;
    uint16_t yr = 2026;
    uint8_t pt[6] = {99,99,99,99,99,99}, pd[8] = {99,99,99,99,99,99,99,99};
    uint8_t ppm = 99, pdow = 99;
    int16_t phx = CX, phy = CY, pmx = CX, pmy = CY, psx = CX, psy = CY;
    bool first_draw = true;

    glyph(82,  198, G_SLH, 2, COLOR_DATE, COLOR_BG);
    glyph(118, 198, G_SLH, 2, COLOR_DATE, COLOR_BG);
    glyph(65,  228, G_COL, 4, COLOR_COLON, COLOR_BG);
    glyph(140, 228, G_COL, 4, COLOR_COLON, COLOR_BG);
    glyph(76,  272, G_M,   3, COLOR_AMPM, COLOR_BG);

    TCCR1A = 0;
    TCCR1B = (1 << WGM12) | (1 << CS12) | (1 << CS10);
    OCR1A  = 15624;
    TIMSK1 = (1 << OCIE1A);
    sei();

    while (1) {
        uint8_t h_step = (uint8_t)(((h24 % 12) * 5) + (min / 12));
        int16_t hx, hy, mx, my, sx, sy;
        hand_end(h_step, 42, &hx, &hy);
        hand_end(min,    60, &mx, &my);
        hand_end(sec,    66, &sx, &sy);

        if (!first_draw) {
            if (sx != psx || sy != psy) line(CX, CY, psx, psy, COLOR_BG);
            if (mx != pmx || my != pmy) thick_hand(pmx, pmy, COLOR_BG);
            if (hx != phx || hy != phy) thick_hand(phx, phy, COLOR_BG);
        }
        first_draw = false;

        thick_hand(hx, hy, COLOR_HOUR);
        thick_hand(mx, my, COLOR_MIN);
        line(CX, CY, sx, sy, COLOR_SEC);
        rect(CX - 3, CY - 3, 7, 7, COLOR_COLON);
        phx = hx; phy = hy; pmx = mx; pmy = my; psx = sx; psy = sy;

        uint8_t dd[8] = {day/10, day%10, mon/10, mon%10, (yr/1000)%10, (yr/100)%10, (yr/10)%10, yr%10};
        const uint8_t ds[8] = {0, 1, 3, 4, 6, 7, 8, 9};
        for (uint8_t i = 0; i < 8; i++)
            if (dd[i] != pd[i]) { glyph(58 + ds[i]*12, 198, dd[i], 2, COLOR_DATE, COLOR_BG); pd[i] = dd[i]; }

        uint8_t pm = (h24 >= 12) ? 1 : 0;
        uint8_t h12 = h24 % 12; if (!h12) h12 = 12;
        uint8_t td[6] = {h12/10, h12%10, min/10, min%10, sec/10, sec%10};
        const uint8_t ts[6] = {0, 1, 3, 4, 6, 7};
        for (uint8_t i = 0; i < 6; i++)
            if (td[i] != pt[i]) { glyph(15 + ts[i]*25, 228, td[i], 4, COLOR_DIGIT, COLOR_BG); pt[i] = td[i]; }

        if (pm != ppm) { glyph(58, 272, pm ? G_P : G_A, 3, COLOR_AMPM, COLOR_BG); ppm = pm; }

        uint8_t dow = dow_calc(day, mon, yr);
        if (dow != pdow) {
            for (uint8_t i = 0; i < 3; i++)
                glyph(132 + i*18, 272, pgm_read_byte(&DOW[dow][i]), 3, COLOR_DOW, COLOR_BG);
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
