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
