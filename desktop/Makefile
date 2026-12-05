CC      ?= gcc
CFLAGS  ?= -O2 -Wall

all: powscrate-desktop

powscrate-desktop: powscrate-desktop.c fb.h font8x8_basic.h
	$(CC) $(CFLAGS) -o $@ powscrate-desktop.c -lm

clean:
	rm -f powscrate-desktop

.PHONY: all clean
