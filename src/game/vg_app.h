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
  bool prevTouch = false;
  uint32_t nowMs = 0, lastSave = 0;
  uint32_t savedHi = 0;
};

#define NEB_W 21
#define NEB_H 17

class VgRenderer {
 public:
  void begin(const GameSnap &s, float dt);
  void strip(Surface &sf, const GameSnap &s);
 private:
  void buildNebula(const GameSnap &s);
  void drawBackdrop(Surface &sf, const GameSnap &s);
  void drawDeepSpace(Surface &sf, const GameSnap &s);
  void drawStars(Surface &sf, const GameSnap &s);
  void drawHaven(Surface &sf, const GameSnap &s);
  void drawSetPiece(Surface &sf, const GameSnap &s);
  void drawQuest(Surface &sf, const GameSnap &s);
  void drawEnemies(Surface &sf, const GameSnap &s);
  void drawBoss(Surface &sf, const GameSnap &s);
  void drawPickups(Surface &sf, const GameSnap &s);
  void drawShipAt(Surface &sf, const Ship &sh, float x, float y, int lv, int alpha, bool showcase);
  void drawShip(Surface &sf, const GameSnap &s);
  void drawSquadron(Surface &sf, const GameSnap &s);
  void drawWeapons(Surface &sf, const GameSnap &s);
  void drawVfx(Surface &sf, const GameSnap &s);
  void drawToast(Surface &sf, const GameSnap &s);
  void drawPlay(Surface &sf, const GameSnap &s);
  void drawTitle(Surface &sf, const GameSnap &s);
  void drawHangar(Surface &sf, const GameSnap &s);
  void drawOver(Surface &sf, const GameSnap &s);
  uint32_t t = 0;
  int ox = 0, oy = 0;
  float fps = 30;
  // nebula: a low-res colour field, rebuilt when the biome or depth changes (x4 fixed point)
  int16_t neb[NEB_H][NEB_W][3];
  int nebKey = -1;
  float nebAmp = 0;
};
