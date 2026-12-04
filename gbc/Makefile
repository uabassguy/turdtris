# Game Boy Color build (needs GBDK-2020: https://github.com/gbdk-2020/gbdk-2020/releases)
#   make GBDK_HOME=/path/to/gbdk        (default /opt/gbdk)
GBDK_HOME ?= /opt/gbdk
LCC = $(GBDK_HOME)/bin/lcc

all: turdtris.gbc

turdtris.gbc: src/main.c src/data.h
	$(LCC) -Wm-yC -Wm-ynTURDTRIS -o $@ src/main.c

# regenerate tiles, palettes, shapes and songs from the Godot game (../main.gd)
data:
	python3 tools/gen_data.py

test:
	sh test/host_build.sh

clean:
	rm -f turdtris.gbc *.map *.sym *.lst *.ihx *.noi *.adb *.asm *.rel

.PHONY: all data test clean
