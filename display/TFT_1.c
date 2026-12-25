#define F_CPU 16000000UL
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
#include <stdint.h>
#include <stdbool.h>

// --- SPI & ILI9341 Pin Definitions (SimulIDE 5-pin) ---
#define PIN_RST   PB0  // D8
#define PIN_DC    PB1  // D9
#define PIN_CS    PB2  // D10
#define PIN_MOSI  PB3  // D11
#define PIN_SCK   PB5  // D13

#define CS_LOW()    (PORTB &= ~(1 << PIN_CS))
#define CS_HIGH()   (PORTB |=  (1 << PIN_CS))
#define DC_CMD()    (PORTB &= ~(1 << PIN_DC))
#define DC_DATA()   (PORTB |=  (1 << PIN_DC))

// RGB565 Colors
#define COLOR_BG      0x0841  // Dark slate
#define COLOR_FRAME   0x07FF  // Cyan border
#define COLOR_DIGIT   0x07E0  // Bright green time digits
#define COLOR_COLON   0xFFE0  // Yellow colons
#define COLOR_DATE    0xFFFF  // White date text
#define COLOR_AMPM    0xFD20  // Orange AM/PM indicator

// Glyph indices in FONT_5X7
enum {
    GLYPH_COLON = 10,
    GLYPH_SLASH = 11,
    GLYPH_A     = 12,
    GLYPH_P     = 13,
    GLYPH_M     = 14
};

// --- 5x7 Bitmap Font in Flash ---
static const uint8_t FONT_5X7[15][5] PROGMEM = {
    {0x3E, 0x51, 0x49, 0x45, 0x3E}, // 0
    {0x00, 0x42, 0x7F, 0x40, 0x00}, // 1
    {0x42, 0x61, 0x51, 0x49, 0x46}, // 2
    {0x21, 0x41, 0x45, 0x4B, 0x31}, // 3
    {0x18, 0x14, 0x12, 0x7F, 0x10}, // 4
    {0x27, 0x45, 0x45, 0x45, 0x39}, // 5
    {0x3C, 0x4A, 0x49, 0x49, 0x30}, // 6
    {0x01, 0x71, 0x09, 0x05, 0x03}, // 7
    {0x36, 0x49, 0x49, 0x49, 0x36}, // 8
    {0x06, 0x49, 0x49, 0x29, 0x1E}, // 9
    {0x00, 0x36, 0x36, 0x00, 0x00}, // 10: ':'
    {0x20, 0x10, 0x08, 0x04, 0x02}, // 11: '/'
    {0x7E, 0x11, 0x11, 0x11, 0x7E}, // 12: 'A'
    {0x7F, 0x09, 0x09, 0x09, 0x06}, // 13: 'P'
    {0x7F, 0x02, 0x0C, 0x02, 0x7F}  // 14: 'M'
};

// --- Hardware SPI Primitives ---
static inline void spi_write8(uint8_t data) {
    SPDR = data;
    while (!(SPSR & (1 << SPIF)));
}

static void write_cmd(uint8_t cmd) {
    DC_CMD();
    spi_write8(cmd);
}

static void write_data8(uint8_t data) {
    DC_DATA();
    spi_write8(data);
}

static void write_data16(uint16_t data) {
    DC_DATA();
    spi_write8(data >> 8);
    spi_write8(data & 0xFF);
}

static void set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
    write_cmd(0x2A); write_data16(x0); write_data16(x1);
    write_cmd(0x2B); write_data16(y0); write_data16(y1);
    write_cmd(0x2C);
}

static void ili9341_init(void) {
    DDRB  |= (1 << PIN_RST) | (1 << PIN_DC) | (1 << PIN_CS) | (1 << PIN_MOSI) | (1 << PIN_SCK);
    PORTB |= (1 << PIN_CS) | (1 << PIN_RST);

    SPCR = (1 << SPE) | (1 << MSTR);
    SPSR = (1 << SPI2X); // 8 MHz SPI clock

    PORTB &= ~(1 << PIN_RST);
    _delay_ms(20);
    PORTB |=  (1 << PIN_RST);
    _delay_ms(150);

    CS_LOW();
    write_cmd(0x01); _delay_ms(150);
    write_cmd(0x28);
    write_cmd(0x36); write_data8(0x48); // Portrait 240x320 (SimulIDE native)
    write_cmd(0x3A); write_data8(0x55); // 16-bit RGB565
    write_cmd(0x11); _delay_ms(120);
    write_cmd(0x29);
    CS_HIGH();
}

static void fill_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color) {
    uint32_t count = (uint32_t)w * (uint32_t)h;
    uint8_t hi = color >> 8;
    uint8_t lo = color & 0xFF;

    CS_LOW();
    set_window(x, y, x + w - 1, y + h - 1);
    DC_DATA();
    while (count--) {
        spi_write8(hi);
        spi_write8(lo);
    }
    CS_HIGH();
}

static void draw_glyph(uint16_t x, uint16_t y, uint8_t idx, uint8_t scale, uint16_t fg, uint16_t bg) {
    uint16_t w = 5 * scale;
    uint16_t h = 7 * scale;

    uint8_t cols[5];
    for (uint8_t c = 0; c < 5; c++) {
        cols[c] = pgm_read_byte(&FONT_5X7[idx][c]);
    }

    CS_LOW();
    set_window(x, y, x + w - 1, y + h - 1);
    DC_DATA();

    for (uint8_t row = 0; row < 7; row++) {
        for (uint8_t sy = 0; sy < scale; sy++) {
            for (uint8_t col = 0; col < 5; col++) {
                uint16_t pixel = (cols[col] & (1 << row)) ? fg : bg;
                uint8_t hi = pixel >> 8;
                uint8_t lo = pixel & 0xFF;
                for (uint8_t sx = 0; sx < scale; sx++) {
                    spi_write8(hi);
                    spi_write8(lo);
                }
            }
        }
    }
    CS_HIGH();
}

// --- Calendar Helper ---
static uint8_t days_in_month(uint8_t month, uint16_t year) {
    static const uint8_t dim[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2) {
        bool leap = ((year % 4 == 0) && (year % 100 != 0)) || (year % 400 == 0);
        return leap ? 29 : 28;
    }
    return dim[month - 1];
}

// --- Timer1 1 Hz Interrupt ---
static volatile bool tick_1hz = false;

ISR(TIMER1_COMPA_vect) {
    tick_1hz = true;
}

static void timer1_init_1hz(void) {
    TCCR1A = 0;
    TCCR1B = (1 << WGM12) | (1 << CS12) | (1 << CS10); // CTC mode, prescaler 1024
    OCR1A  = 15624;                                    // 1 Hz at 16 MHz
    TIMSK1 = (1 << OCIE1A);
    sei();
}

int main(void) {
    ili9341_init();

    // Background and horizontal divider bars
    fill_rect(0, 0, 240, 320, COLOR_BG);
    fill_rect(10, 75, 220, 4, COLOR_FRAME);
    fill_rect(10, 212, 220, 4, COLOR_FRAME);

    // Initial date & 24-hour internal time (25/12/2026 11:59:50 PM -> rolls over in 10s!)
    uint8_t  hours24 = 23, minutes = 59, seconds = 50;
    uint8_t  day = 25, month = 12;
    uint16_t year = 2026;

    // Cache previous values to redraw only changed characters
    uint8_t prev_time[6] = {255, 255, 255, 255, 255, 255};
    uint8_t prev_date[8] = {255, 255, 255, 255, 255, 255, 255, 255};
    uint8_t prev_pm      = 255;

    // Layout constants
    const uint8_t  date_scale = 3;
    const uint16_t date_x = 30, date_y = 92, date_step = (5 * date_scale) + 3; // 18 px

    const uint8_t  time_scale = 4;
    const uint16_t time_x = 22, time_y = 135, time_step = (5 * time_scale) + 5; // 25 px

    const uint8_t  ampm_scale = 3;
    const uint16_t ampm_x = 104, ampm_y = 178, ampm_step = (5 * ampm_scale) + 3; // 18 px

    // Draw static date slashes ('/' at slots 2 and 5)
    draw_glyph(date_x + 2 * date_step, date_y, GLYPH_SLASH, date_scale, COLOR_DATE, COLOR_BG);
    draw_glyph(date_x + 5 * date_step, date_y, GLYPH_SLASH, date_scale, COLOR_DATE, COLOR_BG);

    // Draw static time colons (':' at slots 2 and 5)
    draw_glyph(time_x + 2 * time_step, time_y, GLYPH_COLON, time_scale, COLOR_COLON, COLOR_BG);
    draw_glyph(time_x + 5 * time_step, time_y, GLYPH_COLON, time_scale, COLOR_COLON, COLOR_BG);

    // Draw static 'M' of AM/PM
    draw_glyph(ampm_x + ampm_step, ampm_y, GLYPH_M, ampm_scale, COLOR_AMPM, COLOR_BG);

    timer1_init_1hz();

    while (1) {
        // 1. Convert 24h to 12h + AM/PM
        uint8_t is_pm   = (hours24 >= 12) ? 1 : 0;
        uint8_t hours12 = hours24 % 12;
        if (hours12 == 0) hours12 = 12;

        // 2. Update Date (DD/MM/YYYY) if changed
        uint8_t date_digits[8] = {
            day / 10, day % 10,
            month / 10, month % 10,
            (year / 1000) % 10, (year / 100) % 10, (year / 10) % 10, year % 10
        };
        const uint8_t date_slots[8] = {0, 1, 3, 4, 6, 7, 8, 9};

        for (uint8_t i = 0; i < 8; i++) {
            if (date_digits[i] != prev_date[i]) {
                draw_glyph(date_x + date_slots[i] * date_step, date_y,
                           date_digits[i], date_scale, COLOR_DATE, COLOR_BG);
                prev_date[i] = date_digits[i];
            }
        }

        // 3. Update Time (HH:MM:SS) if changed
        uint8_t time_digits[6] = {
            hours12 / 10, hours12 % 10,
            minutes / 10, minutes % 10,
            seconds / 10, seconds % 10
        };
        const uint8_t time_slots[6] = {0, 1, 3, 4, 6, 7};

        for (uint8_t i = 0; i < 6; i++) {
            if (time_digits[i] != prev_time[i]) {
                draw_glyph(time_x + time_slots[i] * time_step, time_y,
                           time_digits[i], time_scale, COLOR_DIGIT, COLOR_BG);
                prev_time[i] = time_digits[i];
            }
        }

        // 4. Update 'A' / 'P' if AM/PM changed
        if (is_pm != prev_pm) {
            draw_glyph(ampm_x, ampm_y, is_pm ? GLYPH_P : GLYPH_A,
                       ampm_scale, COLOR_AMPM, COLOR_BG);
            prev_pm = is_pm;
        }

        // Wait for next 1 Hz hardware timer tick
        while (!tick_1hz);
        tick_1hz = false;

        // Advance clock and calendar
        if (++seconds >= 60) {
            seconds = 0;
            if (++minutes >= 60) {
                minutes = 0;
                if (++hours24 >= 24) {
                    hours24 = 0;
                    if (++day > days_in_month(month, year)) {
                        day = 1;
                        if (++month > 12) {
                            month = 1;
                            year++;
                        }
                    }
                }
            }
        }
    }
}
