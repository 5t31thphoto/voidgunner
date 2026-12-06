#pragma once
// VoidGunner application shell — input mapping, persistence, and the strip renderer
#include <stdint.h>
#include "game.h"
#include "../engine/audio.h"
#include "../engine/haptics.h"
#include "../engine/render.h"

struct RawTouch { int16_t x, y; bool down; };
struct RawInput {
  RawTouch t[2];
  uint8_t n = 0;
  bool btnA = false, btnB = false, btnC = false;
};

struct Settings {
  uint8_t vol = 7;
  uint8_t hap = 8;
  uint8_t flip = 0;
  uint8_t fps = 0;
  uint8_t pad[4] = {0};
};

class VgApp {
 public:
  void init();
  void input(const RawInput &in);
  void step(float dt);
  void snapshot(GameSnap &s);

  Game game;
  Synth synth;
  Haptics hap;
  Settings settings;

 private:
  RawInput prev;
  uint32_t nowMs = 0;
  uint32_t savedHi = 0;
};

class VgRenderer {
 public:
  void begin(const GameSnap &s, float dt);
  void strip(Surface &sf, const GameSnap &s);
 private:
  void drawBackdrop(Surface &sf, const GameSnap &s);
  void drawStars(Surface &sf, const GameSnap &s);
  void drawSetPiece(Surface &sf, const GameSnap &s);
  void drawQuest(Surface &sf, const GameSnap &s);
  void drawEnemies(Surface &sf, const GameSnap &s);
  void drawShip(Surface &sf, const GameSnap &s);
  void drawVfx(Surface &sf, const GameSnap &s);
  void drawPlay(Surface &sf, const GameSnap &s);
  void drawTitle(Surface &sf, const GameSnap &s);
  uint32_t t = 0;     // ms, render clock (animation)
  int ox = 0, oy = 0; // screen shake
};
