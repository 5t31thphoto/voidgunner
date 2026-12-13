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
// /voidgunner/settings.sav. Append-only, like Profile.
struct SettingsFile {
  Settings st;
  uint32_t hiScore = 0;
  // ---- append new fields below this line ----
};
// every save file: this header, then the struct's bytes. Loading copies min(saved, current) bytes
// over the defaults, so old saves load into new builds and new fields start at their defaults.
struct SaveHdr { uint32_t magic, size, sum; uint16_t version, hdr; };
#define VG_SAVE_MAGIC 0x31534756u   // "VGS1"
#define VG_SAVE_VERSION 1

class VgApp {
 public:
  void init();
  void input(const RawInput &in);
  void step(float dt);
  void snapshot(GameSnap &s);
  // saves are packed on the sim core and written by the render core between frames
  bool storagePending() const { return jobState == 1; }
  void serviceStorage();

  Game game;
  Synth synth;
  Haptics hap;
  Settings settings;

 private:
  RawInput prev;
  bool prevTouch = false;
  uint32_t nowMs = 0, lastSave = 0;
  uint32_t savedHi = 0;
  bool setDirty = false;
  volatile uint8_t jobState = 0;           // 0 idle, 1 queued (render core owns the buffers)
  bool jobProf = false, jobSet = false, jobSd = false;
  uint8_t jobProfBuf[sizeof(SaveHdr) + sizeof(Profile)];
  uint8_t jobSetBuf[sizeof(SaveHdr) + sizeof(SettingsFile)];
  void queueSave(bool prof, bool set);
  bool loadRecord(const char *file, const char *key, void *dst, size_t size);
};

#define NEB_W 21
#define NEB_H 17

class VgRenderer {
 public:
  void begin(const GameSnap &s, float dt);
  void frameTime(float ms);   // render ms of the last frame (device): adapts `lod`
  uint8_t lod = 0;            // 0 full detail .. 2 lean
  void strip(Surface &sf, const GameSnap &s);
 private:
  void buildNebula(const GameSnap &s);
  void drawBackdrop(Surface &sf, const GameSnap &s);
  void drawDeepSpace(Surface &sf, const GameSnap &s);
  void drawSubspace(Surface &sf, const GameSnap &s);   // the psychedelic backdrop of sub-space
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
  // adaptive detail: the device reports each frame's render time; when frames run long the
  // purely decorative layers thin out first (motes, sparks, trails), gameplay reads never do
  float loadMs = 0;
  int lodHold = 0;
  // nebula: a low-res colour field, rebuilt when the biome or depth changes (x4 fixed point)
  int16_t neb[NEB_H][NEB_W][3];
  int nebKey = -1;
  float nebAmp = 0;
};
