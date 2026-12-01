# Probe Hop - Game Boy build with GBDK-2020 (https://github.com/gbdk-2020/gbdk-2020).
# GBDK is expected in $(GBDK_HOME) (default: ./gbdk). MBC1 + RAM + battery so the best score persists.
GBDK_HOME ?= gbdk
LCC = $(GBDK_HOME)/bin/lcc
ROM = build/probe-hop.gb

all: $(ROM)

$(ROM): src/main.c
	mkdir -p build
	$(LCC) -Wl-j -Wm-yt0x03 -Wm-ya1 -Wm-yn"PROBE HOP" -o $(ROM) src/main.c

clean:
	rm -rf build

.PHONY: all clean
