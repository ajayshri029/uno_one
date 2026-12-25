#define F_CPU 16000000UL
#include <avr/io.h>
#include <util/delay.h>
#include <stdint.h>

#define PIN_RST  PB0  // D8
#define PIN_DC   PB1  // D9
#define PIN_CS   PB2  // D10
#define PIN_MOSI PB3  // D11
#define PIN_SCK  PB5  // D13

#define CS_LOW()   (PORTB &= ~(1 << PIN_CS))
#define CS_HIGH()  (PORTB |=  (1 << PIN_CS))
#define DC_CMD()   (PORTB &= ~(1 << PIN_DC))
#define DC_DATA()  (PORTB |=  (1 << PIN_DC))

static inline void spi_write8(uint8_t data) {
    SPDR = data;
    while (!(SPSR & (1 << SPIF))); // Wait for 8-bit shift to complete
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

void ili9341_init(void) {
    // Configure RST, DC, CS, MOSI, SCK as outputs
    DDRB |= (1 << PIN_RST) | (1 << PIN_DC) | (1 << PIN_CS) | (1 << PIN_MOSI) | (1 << PIN_SCK);
    PORTB |= (1 << PIN_CS) | (1 << PIN_RST);

    // Enable Hardware SPI Master, Mode 0, fosc/2 (8 MHz)
    SPCR = (1 << SPE) | (1 << MSTR);
    SPSR = (1 << SPI2X);

    // Hardware reset pulse
    PORTB &= ~(1 << PIN_RST);
    _delay_ms(20);
    PORTB |=  (1 << PIN_RST);
    _delay_ms(150);

    CS_LOW();
    write_cmd(0x01); _delay_ms(150); // Software Reset
    write_cmd(0x28);                 // Display OFF
    write_cmd(0x36); write_data8(0x48); // MADCTL (Portrait, BGR)
    write_cmd(0x3A); write_data8(0x55); // 16-bit RGB565 pixel format
    write_cmd(0x11); _delay_ms(120); // Sleep Out
    write_cmd(0x29);                 // Display ON
    CS_HIGH();
}

void ili9341_fill_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color) {
    uint32_t count = (uint32_t)w * (uint32_t)h;
    uint8_t hi = color >> 8;
    uint8_t lo = color & 0xFF;

    CS_LOW();
    write_cmd(0x2A); write_data16(x); write_data16(x + w - 1);
    write_cmd(0x2B); write_data16(y); write_data16(y + h - 1);
    write_cmd(0x2C);

    DC_DATA();
    while (count--) {
        spi_write8(hi);
        spi_write8(lo);
    }
    CS_HIGH();
}

int main(void) {
    ili9341_init();
    ili9341_fill_rect(0, 0, 240, 320, 0x0000);   // Black background
    ili9341_fill_rect(20, 40, 200, 80, 0xF800);  // Red box
    ili9341_fill_rect(20, 140, 200, 80, 0x07E0); // Green box

    while (1) {}
}
