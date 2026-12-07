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

// ---------------------------------------------------------------- liveries
// A livery rotates the ship's teal (primary) and lime (accent) hues; whites and greys get a
// gentle tint. Cached per frame (PRISM animates), so a ship costs a handful of conversions.
struct LiveryDef { int16_t ph, ah; float ps, pv, as, av; int16_t greyH; float greyS, greyV; };
static const LiveryDef LIVERIES[8] = {
  {-1, -1, 1, 1, 1, 1, -1, 0, 1},                    // STANDARD (untouched)
  {200, 186, 0.45f, 1.15f, 0.8f, 1.1f, 200, 0.10f, 1.05f},   // ARCTIC
  {145, 92, 1.1f, 1.0f, 1.1f, 1.05f, -1, 0, 1},      // VERDANT
  {222, 192, 1.1f, 1.0f, 1.0f, 1.1f, 215, 0.12f, 1.0f},     // COBALT
  {26, 52, 1.0f, 1.05f, 1.0f, 1.1f, 35, 0.12f, 1.0f},       // SOLAR
  {-2, 96, 0.12f, 0.5f, 1.25f, 1.1f, -2, 0, 0.55f},  // OBSIDIAN (dark hull, lime glow)
  {44, 52, 0.8f, 1.1f, 0.6f, 1.25f, 45, 0.22f, 1.05f},      // SERAPH
  {-3, -3, 1.1f, 1.05f, 1.1f, 1.1f, -1, 0, 1},       // PRISM (hues cycle)
};
static float g_livT = 0;   // seconds, for PRISM

static inline uint16_t hsv565(float h, float s, float v) {
  h = fmodf(h, 360.f); if (h < 0) h += 360.f;
  s = s < 0 ? 0 : (s > 1 ? 1 : s); v = v < 0 ? 0 : (v > 1 ? 1 : v);
  float c = v * s, x = c * (1 - fabsf(fmodf(h / 60.f, 2.f) - 1)), m = v - c, r, g, b;
  if (h < 60) { r = c; g = x; b = 0; } else if (h < 120) { r = x; g = c; b = 0; } else if (h < 180) { r = 0; g = c; b = x; }
  else if (h < 240) { r = 0; g = x; b = c; } else if (h < 300) { r = x; g = 0; b = c; } else { r = c; g = 0; b = x; }
  return rgbf(r + m, g + m, b + m);
}

static inline uint16_t liveryMap(uint16_t c, int lv) {
  if (lv <= 0 || lv >= 8) return c;
  static uint16_t ck[256], cv[256];
  static uint32_t stamp[256];
  uint32_t st = (uint32_t)lv * 7919u + (lv == 7 ? (uint32_t)(g_livT * 8.f) : 0u) + 1u;
  uint8_t hsh = (uint8_t)((c * 2654435761u) >> 24);
  if (stamp[hsh] == st && ck[hsh] == c) return cv[hsh];
  int r5, g6, b5; unpack565(c, r5, g6, b5);
  float r = r5 / 31.f, g = g6 / 63.f, b = b5 / 31.f;
  float mx = fmaxf(r, fmaxf(g, b)), mn = fminf(r, fminf(g, b)), d = mx - mn;
  float s = mx > 0 ? d / mx : 0, v = mx, h = 0;
  if (d > 1e-4f) {
    if (mx == r) h = 60.f * fmodf((g - b) / d, 6.f);
    else if (mx == g) h = 60.f * ((b - r) / d + 2.f);
    else h = 60.f * ((r - g) / d + 4.f);
    if (h < 0) h += 360.f;
  }
  const LiveryDef &L = LIVERIES[lv];
  float ph = L.ph, ah = L.ah;
  if (lv == 7) { ph = fmodf(g_livT * 50.f, 360.f); ah = ph + 150.f; }
  uint16_t out = c;
  if (s < 0.2f) {
    if (L.greyH == -2) out = hsv565(h, s, v * L.greyV);
    else if (L.greyH >= 0) out = hsv565((float)L.greyH, fmaxf(s, L.greyS * v), v * L.greyV);
  } else if (h >= 150 && h < 220) {
    out = L.ph == -2 ? hsv565(h, s * L.ps, v * L.pv) : hsv565(ph, s * L.ps, v * L.pv);
  } else if (h >= 60 && h < 150) {
    out = hsv565(ah, s * L.as, v * L.av);
  }
  ck[hsh] = c; cv[hsh] = out; stamp[hsh] = st;
  return out;
}

// accent colour of a livery (procedural wings, drones, halos)
static inline void liveryAccent(int lv, float &r, float &g, float &b) {
  static const float A[8][3] = {{0.53f, 0.96f, 0.24f}, {0.6f, 0.95f, 1.f}, {0.35f, 1.f, 0.45f}, {0.25f, 0.75f, 1.f},
                                {1.f, 0.75f, 0.2f}, {0.55f, 1.f, 0.2f}, {1.f, 0.88f, 0.45f}, {1, 1, 1}};
  if (lv == 7) {
    float h = fmodf(g_livT * 50.f + 150.f, 360.f);
    uint16_t c = hsv565(h, 0.7f, 1.f); int r5, g6, b5; unpack565(c, r5, g6, b5);
    r = r5 / 31.f; g = g6 / 63.f; b = b5 / 31.f; return;
  }
  int i = (lv >= 0 && lv < 8) ? lv : 0;
  r = A[i][0]; g = A[i][1]; b = A[i][2];
}
static inline uint16_t liveryAccent565(int lv) { float r, g, b; liveryAccent(lv, r, g, b); return rgbf(r, g, b); }

// sprite blit with livery, flash tint and an integer scale (hangar preview)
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
      if (lv) p = liveryMap(p, lv);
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
