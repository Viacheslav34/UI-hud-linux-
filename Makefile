CC      = gcc
CFLAGS  = -Wall -O2
LIBS    = $(shell pkg-config --cflags --libs cairo) -lX11

all: hud

hud: hud.c sysinfo.c weather.c
	$(CC) $(CFLAGS) hud.c sysinfo.c weather.c -o hud $(LIBS)

run: hud
	./hud &

clean:
	rm -f hud

.PHONY: all run clean
