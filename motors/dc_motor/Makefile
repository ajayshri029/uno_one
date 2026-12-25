all:
	avr-gcc -Os -DF_CPU=16000000UL -mmcu=atmega328p -Wall -Wextra -o dc_1.elf dc_1.c
	avr-objcopy -O ihex -R .eeprom dc_1.elf dc_1.hex

clean:
	rm -f dc_1.elf dc_1.hex
