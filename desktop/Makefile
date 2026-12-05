CC      ?= gcc
CFLAGS  ?= -O2 -Wall

all: powscrate-desktop

powscrate-desktop: powscrate-desktop.c fb.h editor.h cursor.h monitor.h font-data.h vendor/stb_truetype.h
	$(CC) $(CFLAGS) -o $@ powscrate-desktop.c -lm

font-data.h: fonts/AtkinsonHyperlegible-Regular.ttf ../tools/embed-font.py
	python3 ../tools/embed-font.py $< $@

clean:
	rm -f powscrate-desktop font-data.h

.PHONY: all clean
