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

#define C_BG      0x0841
#define C_CARD    0x10A2
#define C_LINE    0x07FF
#define C_WHITE   0xFFFF
#define C_GREEN   0x07E0
#define C_YELLOW  0xFFE0
#define C_ORANGE  0xFD20
#define C_RED     0xF800
#define C_GRAY    0x4208

static const uint8_t FONT[59][5] PROGMEM = {
    {0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x5F,0x00,0x00},{0x00,0x07,0x00,0x07,0x00},
    {0x14,0x7F,0x14,0x7F,0x14},{0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,0x08,0x64,0x62},
    {0x36,0x49,0x55,0x22,0x50},{0x00,0x05,0x03,0x00,0x00},{0x00,0x1C,0x22,0x41,0x00},
    {0x00,0x41,0x22,0x1C,0x00},{0x14,0x08,0x3E,0x08,0x14},{0x08,0x08,0x3E,0x08,0x08},
    {0x00,0x50,0x30,0x00,0x00},{0x08,0x08,0x08,0x08,0x08},{0x00,0x60,0x60,0x00,0x00},
    {0x20,0x10,0x08,0x04,0x02},{0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},
    {0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},{0x18,0x14,0x12,0x7F,0x10},
    {0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},{0x00,0x36,0x36,0x00,0x00},
    {0x00,0x56,0x36,0x00,0x00},{0x08,0x14,0x22,0x41,0x00},{0x14,0x14,0x14,0x14,0x14},
    {0x00,0x41,0x22,0x14,0x08},{0x02,0x01,0x51,0x09,0x06},{0x32,0x49,0x79,0x41,0x3E},
    {0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},
    {0x3E,0x41,0x49,0x49,0x7A},{0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},
    {0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},
    {0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},
    {0x46,0x49,0x49,0x49,0x31},{0x01,0x01,0x7F,0x01,0x01},{0x3F,0x40,0x40,0x40,0x3F},
    {0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},{0x63,0x14,0x08,0x14,0x63},
    {0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43}
};

static const uint8_t ICON8[2][8] PROGMEM = {
    {0x0C,0x12,0x12,0x12,0x1E,0x3F,0x3F,0x1E},
    {0x1C,0x3E,0x7F,0x6B,0x3E,0x08,0x18,0x08}
};

static const char DOW_STR[7][4] PROGMEM = {"SUN","MON","TUE","WED","THU","FRI","SAT"};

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

static void draw_char(uint16_t x, uint16_t y, char ch, uint8_t s, uint16_t fg, uint16_t bg) {
    if (ch < ' ' || ch > 'Z') ch = ' ';
    uint8_t idx = (uint8_t)(ch - ' ');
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

static void draw_str(uint16_t x, uint16_t y, const char *str, uint8_t s, uint16_t fg, uint16_t bg) {
    while (*str) { draw_char(x, y, *str++, s, fg, bg); x += (5 * s) + s; }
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

static void draw_thermometer(int8_t temp_c) {
    rect(10, 134, 220, 42, C_CARD);
    draw_icon8(18, 143, 0, 3, C_RED, C_CARD);
    char buf[6] = {(char)('0' + temp_c / 10), (char)('0' + temp_c % 10), ' ', 'C', '\0'};
    draw_str(54, 145, buf, 3, C_WHITE, C_CARD);
    rect(93, 145, 4, 4, C_WHITE);
    draw_str(142, 148, "TEMP", 2, C_LINE, C_CARD);
}

static void draw_aqi(uint16_t aqi) {
    rect(10, 182, 220, 52, C_CARD);
    uint16_t col = (aqi <= 50) ? C_GREEN : (aqi <= 100) ? C_YELLOW : (aqi <= 200) ? C_ORANGE : C_RED;
    draw_icon8(18, 188, 1, 2, col, C_CARD);
    char buf[8] = {'A','Q','I',' ',(char)('0'+(aqi/100)%10),(char)('0'+(aqi/10)%10),(char)('0'+aqi%10),'\0'};
    draw_str(42, 189, buf, 2, C_WHITE, C_CARD);
    const char *lbl = (aqi <= 50) ? "GOOD" : (aqi <= 100) ? "MOD" : (aqi <= 200) ? "POOR" : "BAD";
    draw_str(168, 189, lbl, 2, col, C_CARD);
    rect(18, 212, 204, 14, C_GRAY);
    uint16_t fill = (aqi > 300) ? 200 : (uint16_t)(((uint32_t)aqi * 200) / 300);
    if (fill > 0) rect(20, 214, fill, 10, col);
}

static void draw_battery_2pct(bool alert_on) {
    rect(10, 240, 220, 68, C_CARD);
    uint16_t bx = 18, by = 250;
    rect(bx, by, 44, 2, C_RED);
    rect(bx, by + 18, 44, 2, C_RED);
    rect(bx, by, 2, 20, C_RED);
    rect(bx + 42, by, 2, 20, C_RED);
    rect(bx + 44, by + 5, 4, 10, C_RED);
    rect(bx + 4, by + 4, 3, 12, C_RED);
    draw_str(74, 250, "BAT: 2%", 3, C_RED, C_CARD);
    uint16_t fg = alert_on ? C_WHITE : C_RED;
    uint16_t bg = alert_on ? C_RED   : C_CARD;
    rect(18, 278, 204, 22, bg);
    draw_str(44, 282, "CHARGE FAST!", 2, fg, bg);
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
    rect(10, 124, 220, 3, C_LINE);

    uint8_t h24 = 23, min = 59, sec = 50, day = 25, mon = 12;
    uint16_t yr = 2026;
    uint8_t pt[6] = {99,99,99,99,99,99}, pd[8] = {99,99,99,99,99,99,99,99};
    uint8_t ppm = 99, pdow = 99;

    draw_char(66, 16, '/', 3, C_WHITE, C_BG);
    draw_char(120, 16, '/', 3, C_WHITE, C_BG);
    draw_char(65, 50, ':', 4, C_YELLOW, C_BG);
    draw_char(140, 50, ':', 4, C_YELLOW, C_BG);

    draw_thermometer(28);
    draw_aqi(142);

    TCCR1A = 0;
    TCCR1B = (1 << WGM12) | (1 << CS12) | (1 << CS10);
    OCR1A  = 15624;
    TIMSK1 = (1 << OCIE1A);
    sei();

    while (1) {
        uint8_t dd[8] = {day/10, day%10, mon/10, mon%10, (yr/1000)%10, (yr/100)%10, (yr/10)%10, yr%10};
        const uint8_t ds[8] = {0, 1, 3, 4, 6, 7, 8, 9};
        for (uint8_t i = 0; i < 8; i++)
            if (dd[i] != pd[i]) { draw_char(30 + ds[i]*18, 16, '0' + dd[i], 3, C_WHITE, C_BG); pd[i] = dd[i]; }

        uint8_t pm = (h24 >= 12) ? 1 : 0;
        uint8_t h12 = h24 % 12; if (!h12) h12 = 12;
        uint8_t td[6] = {h12/10, h12%10, min/10, min%10, sec/10, sec%10};
        const uint8_t ts[6] = {0, 1, 3, 4, 6, 7};
        for (uint8_t i = 0; i < 6; i++)
            if (td[i] != pt[i]) { draw_char(15 + ts[i]*25, 50, '0' + td[i], 4, C_GREEN, C_BG); pt[i] = td[i]; }

        if (pm != ppm) { draw_str(58, 92, pm ? "PM" : "AM", 3, C_ORANGE, C_BG); ppm = pm; }
        uint8_t dow = dow_calc(day, mon, yr);
        if (dow != pdow) {
            char wbuf[4] = {0};
            for (uint8_t i = 0; i < 3; i++) wbuf[i] = pgm_read_byte(&DOW_STR[dow][i]);
            draw_str(132, 92, wbuf, 3, C_LINE, C_BG);
            pdow = dow;
        }

        draw_battery_2pct((sec & 1) == 0);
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
