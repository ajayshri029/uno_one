#define F_CPU 16000000UL
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
#include <stdint.h>
#include <stdbool.h>
#include "TFT_5.h"
#include "hindi_labels.h"

#define PIN_RST   PB0
#define PIN_DC    PB1
#define PIN_CS    PB2
#define PIN_MOSI  PB3
#define PIN_SCK   PB5

#define CS_LOW()    (PORTB &= ~(1 << PIN_CS))
#define CS_HIGH()   (PORTB |=  (1 << PIN_CS))
#define DC_CMD()    (PORTB &= ~(1 << PIN_DC))
#define DC_DATA()   (PORTB |=  (1 << PIN_DC))

// RGB565 रंग
#define C_BG      0x0841
#define C_CARD    0x10A2
#define C_LINE    0x07FF
#define C_WHITE   0xFFFF
#define C_GREEN   0x07E0
#define C_YELLOW  0xFFE0
#define C_ORANGE  0xFD20
#define C_RED     0xF800
#define C_GRAY    0x4208

// अंकों और चिह्नों के लिए 5x7 फॉन्ट ('0'-'9', ':', '/', '%', 'A', 'P', 'M', 'C', 'Q', 'I')
static const uint8_t NUM_FONT[19][5] PROGMEM = {
    {0x3E,0x51,0x49,0x45,0x3E}, // 0
    {0x00,0x42,0x7F,0x40,0x00}, // 1
    {0x42,0x61,0x51,0x49,0x46}, // 2
    {0x21,0x41,0x45,0x4B,0x31}, // 3
    {0x18,0x14,0x12,0x7F,0x10}, // 4
    {0x27,0x45,0x45,0x45,0x39}, // 5
    {0x3C,0x4A,0x49,0x49,0x30}, // 6
    {0x01,0x71,0x09,0x05,0x03}, // 7
    {0x36,0x49,0x49,0x49,0x36}, // 8
    {0x06,0x49,0x49,0x29,0x1E}, // 9
    {0x00,0x36,0x36,0x00,0x00}, // 10: ':'
    {0x20,0x10,0x08,0x04,0x02}, // 11: '/'
    {0x23,0x13,0x08,0x64,0x62}, // 12: '%'
    {0x7E,0x11,0x11,0x11,0x7E}, // 13: 'A'
    {0x7F,0x09,0x09,0x09,0x06}, // 14: 'P'
    {0x7F,0x02,0x0C,0x02,0x7F}, // 15: 'M'
    {0x3E,0x41,0x41,0x41,0x22}, // 16: 'C'
    {0x3E,0x41,0x51,0x21,0x5E}, // 17: 'Q'
    {0x00,0x41,0x7F,0x41,0x00}  // 18: 'I'
};

static const uint8_t ICON8[2][8] PROGMEM = {
    {0x0C,0x12,0x12,0x12,0x1E,0x3F,0x3F,0x1E}, // थर्मामीटर
    {0x1C,0x3E,0x7F,0x6B,0x3E,0x08,0x18,0x08}  // वायु गुणवत्ता
};

// हिंदी सप्ताह के दिनों की तालिका
static const uint8_t * const H_DOW_BMPS[7] PROGMEM = {
    H_DOW_0_BMP, H_DOW_1_BMP, H_DOW_2_BMP, H_DOW_3_BMP,
    H_DOW_4_BMP, H_DOW_5_BMP, H_DOW_6_BMP
};
static const uint8_t H_DOW_WS[7] PROGMEM = {
    H_DOW_0_W, H_DOW_1_W, H_DOW_2_W, H_DOW_3_W,
    H_DOW_4_W, H_DOW_5_W, H_DOW_6_W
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

static void rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t col) {
    uint32_t n = (uint32_t)w * h;
    CS_LOW(); win(x, y, x + w - 1, y + h - 1); DC_DATA();
    while (n--) { spi_tx(col >> 8); spi_tx(col & 0xFF); }
    CS_HIGH();
}

// Hexane 80x27 लोगो रेंडरर
static void draw_logo(uint16_t x, uint16_t y) {
    uint32_t bytes = (uint32_t)LOGO_W * (uint32_t)LOGO_H * 2UL;
    CS_LOW(); win(x, y, x + LOGO_W - 1, y + LOGO_H - 1); DC_DATA();
    for (uint32_t i = 0; i < bytes; i += 2) {
        uint8_t lo = pgm_read_byte(&LOGO_MAP[i]);
        uint8_t hi = pgm_read_byte(&LOGO_MAP[i + 1]);
        spi_tx(hi); spi_tx(lo);
    }
    CS_HIGH();
}

// 1-Bit हिंदी बिटमैप रेंडरर
static void draw_hindi(uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                       const uint8_t *bmp, uint16_t fg, uint16_t bg) {
    uint16_t bpr = (w + 7) / 8;
    CS_LOW(); win(x, y, x + w - 1, y + h - 1); DC_DATA();
    for (uint16_t r = 0; r < h; r++) {
        for (uint16_t b = 0; b < bpr; b++) {
            uint8_t data = pgm_read_byte(&bmp[r * bpr + b]);
            for (uint8_t bit = 0; bit < 8; bit++) {
                if ((b * 8 + bit) < w) {
                    uint16_t px = (data & (0x80 >> bit)) ? fg : bg;
                    spi_tx(px >> 8); spi_tx(px & 0xFF);
                }
            }
        }
    }
    CS_HIGH();
}

static void draw_glyph(uint16_t x, uint16_t y, uint8_t idx, uint8_t s, uint16_t fg, uint16_t bg) {
    uint8_t c[5];
    for (uint8_t i = 0; i < 5; i++) c[i] = pgm_read_byte(&NUM_FONT[idx][i]);
    CS_LOW(); win(x, y, x + 5 * s - 1, y + 7 * s - 1); DC_DATA();
    for (uint8_t r = 0; r < 7; r++)
        for (uint8_t sy = 0; sy < s; sy++)
            for (uint8_t col = 0; col < 5; col++) {
                uint16_t px = (c[col] & (1 << r)) ? fg : bg;
                for (uint8_t sx = 0; sx < s; sx++) { spi_tx(px >> 8); spi_tx(px & 0xFF); }
            }
    CS_HIGH();
}

static void draw_icon8(uint16_t x, uint16_t y, uint8_t id, uint8_t s, uint16_t fg, uint16_t bg) {
    CS_LOW(); win(x, y, x + 8 * s - 1, y + 8 * s - 1); DC_DATA();
    for (uint8_t r = 0; r < 8; r++) {
        uint8_t bits = pgm_read_byte(&ICON8[id][r]);
        for (uint8_t sy = 0; sy < s; sy++)
            for (uint8_t c = 0; c < 8; c++) {
                uint16_t px = (bits & (0x80 >> c)) ? fg : bg;
                for (uint8_t sx = 0; sx < s; sx++) { spi_tx(px >> 8); spi_tx(px & 0xFF); }
            }
    }
    CS_HIGH();
}

static void draw_thermometer_hi(int8_t temp_c) {
    rect(10, 144, 220, 40, C_CARD);
    draw_icon8(16, 152, 0, 3, C_RED, C_CARD);
    draw_glyph(48, 154, temp_c / 10, 3, C_WHITE, C_CARD);
    draw_glyph(66, 154, temp_c % 10, 3, C_WHITE, C_CARD);
    rect(85, 154, 4, 4, C_WHITE);
    draw_glyph(92, 154, 16, 3, C_WHITE, C_CARD); // 'C'
    draw_hindi(224 - H_TEMP_W, 152, H_TEMP_W, H_TEMP_H, H_TEMP_BMP, C_LINE, C_CARD);
}

static void draw_aqi_hi(uint16_t aqi) {
    rect(10, 190, 220, 50, C_CARD);
    uint16_t col = (aqi <= 50) ? C_GREEN : (aqi <= 100) ? C_YELLOW : (aqi <= 200) ? C_ORANGE : C_RED;
    draw_icon8(16, 195, 1, 2, col, C_CARD);

    draw_hindi(38, 191, H_AQI_W, H_AQI_H, H_AQI_BMP, C_WHITE, C_CARD);
    uint16_t nx = 42 + H_AQI_W;
    draw_glyph(nx,      196, (aqi / 100) % 10, 2, C_WHITE, C_CARD);
    draw_glyph(nx + 12, 196, (aqi / 10) % 10,  2, C_WHITE, C_CARD);
    draw_glyph(nx + 24, 196, aqi % 10,         2, C_WHITE, C_CARD);

    draw_hindi(224 - H_POOR_W, 191, H_POOR_W, H_POOR_H, H_POOR_BMP, col, C_CARD);

    rect(18, 218, 204, 14, C_GRAY);
    uint16_t fill = (aqi > 300) ? 200 : (uint16_t)(((uint32_t)aqi * 200) / 300);
    if (fill > 0) rect(20, 220, fill, 10, col);
}

static void draw_battery_2pct_hi(bool alert_on) {
    rect(10, 246, 220, 68, C_CARD);
    uint16_t bx = 18, by = 254;
    rect(bx, by, 44, 2, C_RED); rect(bx, by + 18, 44, 2, C_RED);
    rect(bx, by, 2, 20, C_RED); rect(bx + 42, by, 2, 20, C_RED);
    rect(bx + 44, by + 5, 4, 10, C_RED);
    rect(bx + 4, by + 4, 3, 12, C_RED);

    draw_hindi(74, 251, H_BAT_W, H_BAT_H, H_BAT_BMP, C_RED, C_CARD);
    uint16_t px = 78 + H_BAT_W;
    draw_glyph(px,      254, 2,  3, C_RED, C_CARD); // '2'
    draw_glyph(px + 18, 254, 12, 3, C_RED, C_CARD); // '%'

    uint16_t fg = alert_on ? C_WHITE : C_RED;
    uint16_t bg = alert_on ? C_RED   : C_CARD;
    rect(16, 280, 208, 28, bg);
    uint16_t cx = 120 - (H_CHG_W / 2);
    draw_hindi(cx, 282, H_CHG_W, H_CHG_H, H_CHG_BMP, fg, bg);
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
    rect(0, 0, 240, 320, C_BG);

    // ऊपर सफ़ेद हेडर + Hexane 80x27 लोगो
    rect(0, 0, 240, 38, C_WHITE);
    rect(0, 38, 240, 2, C_LINE);
    draw_logo(80, 5);

    rect(10, 136, 220, 2, C_LINE);

    uint8_t h24 = 23, min = 59, sec = 50, day = 25, mon = 12;
    uint16_t yr = 2026;
    uint8_t pt[6] = {99,99,99,99,99,99}, pd[8] = {99,99,99,99,99,99,99,99};
    uint8_t ppm = 99, pdow = 99;

    draw_glyph(82,  46, 11, 2, C_WHITE, C_BG);  // '/'
    draw_glyph(118, 46, 11, 2, C_WHITE, C_BG);  // '/'
    draw_glyph(65,  68, 10, 4, C_YELLOW, C_BG); // ':'
    draw_glyph(140, 68, 10, 4, C_YELLOW, C_BG); // ':'
    draw_glyph(76, 108, 15, 3, C_ORANGE, C_BG); // 'M'

    draw_thermometer_hi(28);
    draw_aqi_hi(142);

    TCCR1A = 0;
    TCCR1B = (1 << WGM12) | (1 << CS12) | (1 << CS10);
    OCR1A  = 15624;
    TIMSK1 = (1 << OCIE1A);
    sei();

    while (1) {
        uint8_t dd[8] = {day/10, day%10, mon/10, mon%10, (yr/1000)%10, (yr/100)%10, (yr/10)%10, yr%10};
        const uint8_t ds[8] = {0, 1, 3, 4, 6, 7, 8, 9};
        for (uint8_t i = 0; i < 8; i++)
            if (dd[i] != pd[i]) { draw_glyph(58 + ds[i]*12, 46, dd[i], 2, C_WHITE, C_BG); pd[i] = dd[i]; }

        uint8_t pm = (h24 >= 12) ? 1 : 0;
        uint8_t h12 = h24 % 12; if (!h12) h12 = 12;
        uint8_t td[6] = {h12/10, h12%10, min/10, min%10, sec/10, sec%10};
        const uint8_t ts[6] = {0, 1, 3, 4, 6, 7};
        for (uint8_t i = 0; i < 6; i++)
            if (td[i] != pt[i]) { draw_glyph(15 + ts[i]*25, 68, td[i], 4, C_GREEN, C_BG); pt[i] = td[i]; }

        if (pm != ppm) { draw_glyph(58, 108, pm ? 14 : 13, 3, C_ORANGE, C_BG); ppm = pm; }

        uint8_t dow = dow_calc(day, mon, yr);
        if (dow != pdow) {
            rect(130, 106, 80, 26, C_BG);
            const uint8_t *bmp = (const uint8_t *)pgm_read_ptr(&H_DOW_BMPS[dow]);
            uint8_t w = pgm_read_byte(&H_DOW_WS[dow]);
            draw_hindi(132, 107, w, 24, bmp, C_LINE, C_BG);
            pdow = dow;
        }

        draw_battery_2pct_hi((sec & 1) == 0);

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
