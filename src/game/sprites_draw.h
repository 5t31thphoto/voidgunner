#pragma once
// VoidGunner draw helpers: atlas blits and the small vector bits the playfield uses
// for diegetic feedback (conduits, tethers, segmented progress rings). Everything clips
// to the current strip.
#include "../engine/render.h"
#include "../gen/sprites.h"

// a256: opacity; flash: 0..256 mix toward `tint` (hit flash, damage tint)
static inline void blitSprite(Surface &sf, int id, float cx, float cy, int a256 = 256,
                              int flash = 0, uint16_t tint = 0xFFFF) {
  if ((unsigned)id >= (unsigned)SPR_COUNT || a256 <= 4) return;
  const SpriteRec &r = SPRITES[id];
  int dx = (int)floorf(cx - r.ox + 0.5f);
  int dy = (int)floorf(cy - r.oy + 0.5f);
  int r0 = sf.y0 - dy, r1 = sf.y0 + sf.h - dy;
  if (r0 < 0) r0 = 0;
  if (r1 > r.h) r1 = r.h;
  if (r0 >= r1 || dx >= SCR_W || dx + r.w <= 0) return;
  int c0 = dx < 0 ? -dx : 0, c1 = (dx + r.w > SCR_W) ? SCR_W - dx : r.w;
  for (int row = r0; row < r1; row++) {
    const uint16_t *src = ATLAS_DATA + (size_t)(r.y + row) * ATLAS_W + r.x;
    uint16_t *dst = sf.px + (dy + row - sf.y0) * SCR_W + dx;
    for (int col = c0; col < c1; col++) {
      uint16_t p = src[col];
      if (!p) continue;
      if (flash > 0) p = blend565(p, tint, flash);
      dst[col] = (a256 >= 250) ? p : blend565(dst[col], p, a256);
    }
  }
}

static inline void plot(Surface &sf, int x, int y, uint16_t c, int a256 = 256) {
  if ((unsigned)x >= SCR_W || y < sf.y0 || y >= sf.y0 + sf.h) return;
  uint16_t &d = sf.px[(y - sf.y0) * SCR_W + x];
  d = a256 >= 250 ? c : blend565(d, c, a256);
}

// dash: 0 = solid, else on/off run length; phase scrolls the dashes (energy flowing)
static inline void line(Surface &sf, float x0, float y0, float x1, float y1, uint16_t c,
                        int a256 = 256, int dash = 0, int phase = 0, int thick = 1) {
  float ymin = y0 < y1 ? y0 : y1, ymax = y0 < y1 ? y1 : y0;
  if (ymax < sf.y0 - 2 || ymin > sf.y0 + sf.h + 2) return;
  float dx = x1 - x0, dy = y1 - y0;
  int n = (int)(fabsf(dx) > fabsf(dy) ? fabsf(dx) : fabsf(dy));
  if (n < 1) n = 1;
  if (n > 600) n = 600;
  for (int i = 0; i <= n; i++) {
    if (dash && (((i + phase) / dash) & 1)) continue;
    int x = (int)(x0 + dx * i / n + 0.5f), y = (int)(y0 + dy * i / n + 0.5f);
    plot(sf, x, y, c, a256);
    if (thick > 1) { plot(sf, x + 1, y, c, a256); plot(sf, x, y + 1, c, a256); }
  }
}

static inline void ringLine(Surface &sf, float cx, float cy, float r, uint16_t c, int a256 = 256) {
  if (cy + r < sf.y0 - 1 || cy - r > sf.y0 + sf.h + 1 || r < 0.5f) return;
  int n = (int)(r * 6.3f) + 6;
  for (int i = 0; i < n; i++) {
    float a = i * 6.2832f / n;
    plot(sf, (int)(cx + cosf(a) * r + 0.5f), (int)(cy + sinf(a) * r + 0.5f), c, a256);
  }
}

// segmented progress ring, filled clockwise from 12 o'clock
static inline void progressRing(Surface &sf, float cx, float cy, float r, int segs, float frac,
                                uint16_t on, uint16_t off, int a256 = 256) {
  if (cy + r < sf.y0 - 2 || cy - r > sf.y0 + sf.h + 2) return;
  int lit = (int)(frac * segs + 0.001f);
  int per = (int)(r * 6.3f / segs) + 3;
  for (int s = 0; s < segs; s++) {
    uint16_t c = s < lit ? on : off;
    int aa = s < lit ? a256 : a256 / 2;
    for (int k = 1; k < per - 1; k++) {      // gap of one step at each end
      float a = -1.5708f + (s + k / (float)per) * 6.2832f / segs;
      int x = (int)(cx + cosf(a) * r + 0.5f), y = (int)(cy + sinf(a) * r + 0.5f);
      plot(sf, x, y, c, aa);
      plot(sf, (int)(cx + cosf(a) * (r + 1) + 0.5f), (int)(cy + sinf(a) * (r + 1) + 0.5f), c, aa);
    }
  }
}

// ---------------------------------------------------------------- liveries (skins.h)
// The hull, escort and drone are stored as 4-bit indexed sprites; a livery is a 16-entry
// palette plus a procedural pattern, baked into small RGB565 buffers when the livery changes
// (animated liveries re-bake ~12x a second). Everything else (plumes, wings, halos, drones'
// tethers) picks up the livery's glow colour.
#include "skins.h"
static float g_livT = 0;   // seconds, for animated liveries
static float g_accR = 0.53f, g_accG = 0.96f, g_accB = 0.24f;
static uint16_t g_acc565 = 0x87E4;
static int g_skinId = -1;

static inline uint16_t hsv565(float h, float s, float v) {
  h = fmodf(h, 360.f); if (h < 0) h += 360.f;
  s = s < 0 ? 0 : (s > 1 ? 1 : s); v = v < 0 ? 0 : (v > 1 ? 1 : v);
  float c = v * s, x = c * (1 - fabsf(fmodf(h / 60.f, 2.f) - 1)), m = v - c, r, g, b;
  if (h < 60) { r = c; g = x; b = 0; } else if (h < 120) { r = x; g = c; b = 0; } else if (h < 180) { r = 0; g = c; b = x; }
  else if (h < 240) { r = 0; g = x; b = c; } else if (h < 300) { r = x; g = 0; b = c; } else { r = c; g = 0; b = x; }
  return rgbf(r + m, g + m, b + m);
}

#define VG_SKIN_POOL 3600   // every SKN sprite's pixels, back to back (~7 KB)
struct SkinCache {
  uint16_t pool[VG_SKIN_POOL];
  uint16_t off[SKN_COUNT];
  int id[SKN_COUNT];
  float bakedT[SKN_COUNT];
  SkinCache() {
    int o = 0;
    for (int i = 0; i < SKN_COUNT; i++) { off[i] = (uint16_t)o; o += SKIN_SPRITES[i].w * SKIN_SPRITES[i].h; id[i] = -1; bakedT[i] = -1; }
  }
};
static SkinCache g_skins;

// once per frame: pick the livery, refresh the accent colour
static inline void skinFrame(int id, float tSec) {
  if (id < 0 || id >= skinCount()) id = 0;
  g_skinId = id;
  g_livT = tSec;
  skinGlowRGB(skinGet(id), tSec, g_accR, g_accG, g_accB);
  g_acc565 = rgbf(g_accR, g_accG, g_accB);
}
static inline const uint16_t *skinPixels(int skn) {
  const SkinDef &d = skinGet(g_skinId);
  float tq = d.anim ? floorf(g_livT * 12.f) / 12.f : 0.f;
  if (g_skins.id[skn] != g_skinId || g_skins.bakedT[skn] != tq) {
    skinBake((uint8_t)skn, d, tq, g_skins.pool + g_skins.off[skn]);
    g_skins.id[skn] = g_skinId; g_skins.bakedT[skn] = tq;
  }
  return g_skins.pool + g_skins.off[skn];
}

// accent colour of the current livery (procedural wings, drones, halos)
static inline void liveryAccent(int, float &r, float &g, float &b) { r = g_accR; g = g_accG; b = g_accB; }
static inline uint16_t liveryAccent565(int) { return g_acc565; }

// recolour a bright effect sprite (plume, bubble) into the livery glow, keeping its brightness
static inline uint16_t glowTint(uint16_t p) {
  int r5, g6, b5; unpack565(p, r5, g6, b5);
  float v = fmaxf(r5 / 31.f, fmaxf(g6 / 63.f, b5 / 31.f));
  float w = v > 0.8f ? (v - 0.8f) * 3.5f : 0.f;   // the hottest core stays white
  return rgbf(g_accR * v + (1 - g_accR) * w, g_accG * v + (1 - g_accG) * w, g_accB * v + (1 - g_accB) * w);
}

// sprite blit with optional glow tint (lv != 0), flash tint and an integer scale (hangar preview)
static inline void blitSpriteEx(Surface &sf, int id, float cx, float cy, int a256, int flash, uint16_t tint, int lv, int scale) {
  if ((unsigned)id >= (unsigned)SPR_COUNT || a256 <= 4) return;
  const SpriteRec &r = SPRITES[id];
  int W = r.w * scale, H = r.h * scale;
  int dx = (int)floorf(cx - W * 0.5f + 0.5f), dy = (int)floorf(cy - H * 0.5f + 0.5f);
  int r0 = sf.y0 - dy, r1 = sf.y0 + sf.h - dy;
  if (r0 < 0) r0 = 0;
  if (r1 > H) r1 = H;
  if (r0 >= r1 || dx >= SCR_W || dx + W <= 0) return;
  int c0 = dx < 0 ? -dx : 0, c1 = (dx + W > SCR_W) ? SCR_W - dx : W;
  for (int row = r0; row < r1; row++) {
    const uint16_t *src = ATLAS_DATA + (size_t)(r.y + row / scale) * ATLAS_W + r.x;
    uint16_t *dst = sf.px + (dy + row - sf.y0) * SCR_W + dx;
    for (int col = c0; col < c1; col++) {
      uint16_t p = src[col / scale];
      if (!p) continue;
      if (lv) p = glowTint(p);
      if (flash > 0) p = blend565(p, tint, flash);
      dst[col] = (a256 >= 250) ? p : blend565(dst[col], p, a256);
    }
  }
}

// a livery-painted sprite (SKN_*): hull, escort, drone
static inline void blitSkin(Surface &sf, int skn, float cx, float cy, int a256, int flash, uint16_t tint, int scale) {
  if ((unsigned)skn >= (unsigned)SKN_COUNT || a256 <= 4) return;
  const SkinSprite &r = SKIN_SPRITES[skn];
  int W = r.w * scale, H = r.h * scale;
  int dx = (int)floorf(cx - W * 0.5f + 0.5f), dy = (int)floorf(cy - H * 0.5f + 0.5f);
  int r0 = sf.y0 - dy, r1 = sf.y0 + sf.h - dy;
  if (r0 < 0) r0 = 0;
  if (r1 > H) r1 = H;
  if (r0 >= r1 || dx >= SCR_W || dx + W <= 0) return;
  const uint16_t *px = skinPixels(skn);
  int c0 = dx < 0 ? -dx : 0, c1 = (dx + W > SCR_W) ? SCR_W - dx : W;
  for (int row = r0; row < r1; row++) {
    const uint16_t *src = px + (row / scale) * r.w;
    uint16_t *dst = sf.px + (dy + row - sf.y0) * SCR_W + dx;
    for (int col = c0; col < c1; col++) {
      uint16_t p = src[col / scale];
      if (!p) continue;
      if (flash > 0) p = blend565(p, tint, flash);
      dst[col] = (a256 >= 250) ? p : blend565(dst[col], p, a256);
    }
  }
}

// jagged lightning between two points (re-rolled every frame so it crackles)
static inline void lightning(Surface &sf, float x0, float y0, float x1, float y1, uint16_t c, int a256, uint32_t seed) {
  float px = x0, py = y0;
  float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy) + 1e-3f;
  float nx = -dy / len, ny = dx / len;
  int segs = 3 + (int)(len / 14.f); if (segs > 9) segs = 9;
  for (int i = 1; i <= segs; i++) {
    seed = seed * 1664525u + 1013904223u;
    float t = (float)i / segs;
    float off = (i == segs) ? 0.f : ((int)(seed >> 24) - 128) / 128.f * fminf(9.f, len * 0.12f);
    float qx = x0 + dx * t + nx * off, qy = y0 + dy * t + ny * off;
    line(sf, px, py, qx, qy, c, a256);
    px = qx; py = qy;
  }
}
