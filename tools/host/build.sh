#!/bin/sh
# Build the PC harness (runs the real VoidGunner game headless, flown by an autopilot).
# -std=gnu++11 matches the ESP32 Arduino toolchain so C++ that only compiles on newer
# standards is caught here first.
cd "$(dirname "$0")/../.." || exit 1
g++ -std=gnu++11 -O2 -DPINHOST -DVOIDGUNNER_HOST -g -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -Wshadow \
  -I tools/host/stubs \
  -o tools/host/vghost \
  tools/host/host.cpp \
  src/game/game.cpp \
  src/game/world.cpp \
  src/game/quest.cpp \
  src/game/weapons.cpp \
  src/game/meta.cpp \
  src/game/skins.cpp \
  src/gen/skin_sprites.cpp \
  src/game/vg_app.cpp \
  src/gen/sprites_data.cpp \
  src/engine/audio.cpp \
  src/engine/camera.cpp \
  src/engine/haptics.cpp \
  src/engine/render.cpp \
  -lm
