all:
	avr-gcc -Os -DF_CPU=16000000UL -mmcu=atmega328p -Wall -Wextra -o blink_button.elf blink_button.c
	avr-objcopy -O ihex -R .eeprom blink_button.elf blink_button.hex

clean:
	rm -f blink_button.elf blink_button.hex
