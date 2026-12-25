all:
	avr-gcc -Os -DF_CPU=16000000UL -mmcu=atmega328p -Wall -Wextra -o TFT_hindi_dash.elf TFT_hindi_dash.c
	avr-objcopy -O ihex -R .eeprom TFT_hindi_dash.elf TFT_hindi_dash.hex

clean:
	rm -f TFT_hindi_dash.elf TFT_hindi_dash.hex
