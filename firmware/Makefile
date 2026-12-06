# Build with Microchip XC8 (v2.x / v3.x), e.g.  make
# Flash build/sniffer.hex with MPLAB IPE / PICkit / ICD.
XC8  ?= xc8-cc
MCU  := 18F26K22
SRCS := main.c hw.c mrf24j40.c capture.c lcd.c uart.c frame.c ui.c
HDRS := $(wildcard *.h)

build/sniffer.hex: $(SRCS) $(HDRS)
	mkdir -p build
	$(XC8) -mcpu=$(MCU) -O2 -std=c99 -Wall -o build/sniffer.elf $(SRCS)

clean:
	rm -rf build

.PHONY: clean
