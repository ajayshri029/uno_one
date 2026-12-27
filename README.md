

https://github.com/user-attachments/assets/f59cd2a4-d91a-4bef-8e98-fb6f24dc4855



https://github.com/user-attachments/assets/ceed6761-9ba3-4d67-aa8b-00b13a57b8e9

# Bare-Metal AVR Projects (`ATmega328P` / Arduino Uno)

Zero-library register-level C drivers and SimulIDE simulations for GPIO, 16x2 HD44780 LCDs, and 240x320 ILI9341 SPI TFT displays.

## TFT Display Demos (SimulIDE)

### 1. Hexane Hindi Telemetry Dashboard (Clock, Date, Temp, AQI, 2% Battery Alert)
![Hindi Dashboard Demo](./media/tft_hindi_dash.mp4) 

https://github.com/user-attachments/assets/448be9fa-4692-4775-bf88-14f6b1d53ef0


 
### 2. Analog + Digital Hybrid Clock (`PROGMEM` 60-Entry Trig Table)
![Analog Digital Clock Demo](./media/tft_analog.mp4)

https://github.com/user-attachments/assets/622e421a-86fd-441e-8be2-158b7902abb4



### 3. 12-Hour Digital Clock & Calendar Rollover (`DD/MM/YYYY` + `AM/PM`)
![Digital Clock Demo](./media/tft_clock.mp4)

## SimulIDE ILI9341 5-Pin Wiring

| ILI9341 Pin | Arduino Uno Pin | ATmega328P Pin |
| :--- | :--- | :--- |
| `CS` | D10 | `PB2` |
| `RST` | D8 | `PB0` |
| `D/C` | D9 | `PB1` |
| `SDI` (MOSI) | D11 | `PB3` |
| `SCK` | D13 | `PB5` |

## Build Commands
```bash
avr-gcc -Os -DF_CPU=16000000UL -mmcu=atmega328p -Wall -Wextra -o firmware.elf main.c
avr-objcopy -O ihex -R .eeprom firmware.elf firmware.hex
```
