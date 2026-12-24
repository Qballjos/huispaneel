#!/usr/bin/env bash
# Tekent alle schermen op de computer. Vraagt ESPHome en SDL2 (Ubuntu: libsdl2-dev). Uitkomst: .esphome/snapshots/
set -euo pipefail
cd "$(dirname "$0")/.."
esphome compile simulatie.yaml
rm -f .esphome/snapshots/huispaneel-simulatie/*.bmp
SDL_VIDEODRIVER=dummy .esphome/build/huispaneel-simulatie/.pioenvs/huispaneel-simulatie/program
cmp .esphome/snapshots/huispaneel-simulatie/rand_deel.bmp .esphome/snapshots/huispaneel-simulatie/rand_heel.bmp
