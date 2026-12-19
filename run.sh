#!/bin/bash
# Пересборка и перезапуск HUD одним вызовом: ./run.sh
cd "$(dirname "$0")"
pkill -f ./hud 2>/dev/null
gcc hud.c sysinfo.c weather.c -o hud $(pkg-config --cflags --libs cairo) -lX11 || exit 1
./hud &
