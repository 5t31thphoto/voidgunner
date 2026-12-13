// VoidGunner app shell + renderer.
// Zero-HUD in flight: apart from the score and the odd toast, everything is drawn on the ship and
// in the world. The ship escalates past its three hull sprites with procedural wings, outriggers,
// halo and prismatic trims; space itself deepens the further out from Haven you get.
#include "vg_app.h"
#include "sprites_draw.h"
#include "skins.h"
#include "../engine/plat.h"
#include <string.h>
#include <stdio.h>

static const uint16_t C_ICE = 0xF7FF;
static const uint16_t C_DIM = 0x9535;
static const uint16_t C_LIME = 0x87E4;
static const uint16_t C_TEAL = 0x0410 | 0x0010;
static const uint16_t C_CYAN = 0x07FF;
static const uint16_t C_PLUM = 0xA817;
static const uint16_t C_RED = 0xF800;
static const uint16_t C_AMBER = 0xFD20;
static const uint16_t C_DARK = 0x18C3;
static const uint16_t C_MAGENTA = 0xF81F;
static const uint16_t C_GOLD = 0xFEA0;
static const uint16_t C_GREY = 0x7BEF;

static VgApp *gApp = nullptr;

// ================================================================ app
void VgApp::init() {
  gApp = this;
  synth.init(SYNTH_RATE);
  synth.chipNotes = true;
  // ---- load: SD card first, flash fallback (also picks up a no-card profile once a card appears)
  SettingsFile sf;
  if (loadRecord("settings.sav", "vg_set", &sf, sizeof(sf)) && sf.st.vol <= 10 && sf.st.hap <= 10) settings = sf.st;
  savedHi = sf.hiScore;
  Profile p;
  if (loadRecord("profile.sav", "vg_prof", &p, sizeof(p))) game.prof = p;
  // mod liveries: /voidgunner/skins/*.txt
  int nMods = plat::forEachSkinFile([](const char *text, int len, void *) {
    SkinDef d;
    if (skinParse(text, len, d)) skinAddMod(d);
  }, nullptr, VG_MAX_MOD_SKINS);
  if (nMods) game.log("mod liveries: %d", nMods);
  plat::setVolume((uint8_t)(settings.vol * 25));
  hap.strength = settings.hap / 10.0f;
  synth.master = 0.85f;
  game.init();
  game.hiScore = savedHi;
  game.runSeed ^= plat::ms() * 2654435761u;
  game.soundCb = [](uint8_t id, float amp, uint8_t param) { if (gApp) gApp->synth.post(id, amp, param); };
  game.rumbleCb = [](float s) { if (gApp) gApp->hap.impact(s); };
}

void VgApp::input(const RawInput &in) {
  VgInput gin;
  gin.btnA = in.btnA; gin.btnB = in.btnB; gin.btnC = in.btnC;
  gin.btnAEdge = in.btnA && !prev.btnA;
  gin.btnBEdge = in.btnB && !prev.btnB;
  gin.btnCEdge = in.btnC && !prev.btnC;
  if (in.n > 0 && in.t[0].down) {
    gin.hasTouch = true;
    gin.touchX = (float)in.t[0].x;
    gin.touchY = (float)in.t[0].y;
  }
  gin.touchEdge = gin.hasTouch && !prevTouch;
  prevTouch = gin.hasTouch;
  prev = in;
  game.input(gin);
}

void VgApp::step(float dt) {
  nowMs += (uint32_t)(dt * 1000.f);
  game.step(dt);
  if (game.hiScore > savedHi) { savedHi = game.hiScore; setDirty = true; }
  // Dirty-flag saving, light on writes:
  //  * SD card: at game over and leaving the hangar, plus every 5 minutes mid-run if anything changed
  //    (a power cut loses at most those 5 minutes)
  //  * no card: flash only, and only at game over / leaving the hangar
  bool urgent = game.saveUrgent, sd = plat::storageReady();
  bool timed = sd && nowMs - lastSave >= 300000u;
  bool wantProf = game.profileDirty && (urgent || timed);
  bool wantSet = setDirty && (urgent || timed);
  if (!game.profileDirty && !setDirty) game.saveUrgent = false;
  if ((wantProf || wantSet) && jobState == 0) {
    queueSave(wantProf, wantSet);
    if (wantProf) game.profileDirty = false;
    if (wantSet) setDirty = false;
    game.saveUrgent = false;
    lastSave = nowMs;
  }
}

// ---------------------------------------------------------------- save files
static uint32_t sum32(const uint8_t *p, size_t n) { uint32_t h = 2166136261u; for (size_t i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; } return h; }
static void packRecord(uint8_t *out, const void *data, uint32_t size) {
  SaveHdr h;
  h.magic = VG_SAVE_MAGIC; h.size = size; h.sum = sum32((const uint8_t *)data, size);
  h.version = VG_SAVE_VERSION; h.hdr = sizeof(SaveHdr);
  memcpy(out, &h, sizeof(h));
  memcpy(out + sizeof(h), data, size);
}
// validates a record and copies min(saved, current) bytes over `dst` (which holds the defaults)
static bool unpackRecord(const uint8_t *buf, int n, void *dst, size_t cur) {
  if (n < (int)sizeof(SaveHdr)) return false;
  SaveHdr h; memcpy(&h, buf, sizeof(h));
  if (h.magic != VG_SAVE_MAGIC || h.hdr < sizeof(SaveHdr) || (int)(h.hdr + h.size) > n) return false;
  if (sum32(buf + h.hdr, h.size) != h.sum) return false;
  memcpy(dst, buf + h.hdr, h.size < cur ? h.size : cur);
  return true;
}
bool VgApp::loadRecord(const char *file, const char *key, void *dst, size_t size) {
  static uint8_t buf[2048];
  if (plat::storageReady()) {
    int n = plat::fileRead(file, buf, sizeof(buf));
    if (n > 0 && unpackRecord(buf, n, dst, size)) return true;
  }
  int n = plat::loadBlob(key, buf, sizeof(buf));
  return n > 0 && unpackRecord(buf, n, dst, size);
}
void VgApp::queueSave(bool prof, bool set) {
  if (prof) packRecord(jobProfBuf, &game.prof, sizeof(Profile));
  if (set) { SettingsFile f; f.st = settings; f.hiScore = savedHi; packRecord(jobSetBuf, &f, sizeof(f)); }
  jobProf = prof; jobSet = set; jobSd = plat::storageReady();
  __sync_synchronize();
  jobState = 1;
}
void VgApp::serviceStorage() {
  if (jobState != 1) return;
  __sync_synchronize();
  if (jobSd) {
    if (jobProf) plat::fileWrite("profile.sav", jobProfBuf, sizeof(jobProfBuf));
    if (jobSet) plat::fileWrite("settings.sav", jobSetBuf, sizeof(jobSetBuf));
  } else {
    if (jobProf) plat::saveBlob("vg_prof", jobProfBuf, sizeof(jobProfBuf));
    if (jobSet) plat::saveBlob("vg_set", jobSetBuf, sizeof(jobSetBuf));
  }
  __sync_synchronize();
  jobState = 0;
}

void VgApp::snapshot(GameSnap &s) { game.snapshot(s); }

// ================================================================ renderer
static uint32_t hash32(uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
static float hashf(uint32_t x) { return (hash32(x) & 0xFFFF) / 65535.f; }

void VgRenderer::frameTime(float ms) {
  loadMs += (ms - loadMs) * 0.1f;
  if (lodHold > 0) { lodHold--; return; }
  // ~31 ms is what the SPI bus needs per frame anyway (153 KB at 40 MHz); render past that and
  // the frame rate drops, so the tear line crawls and lingers
  if (loadMs > 34.f && lod < 2) { lod++; lodHold = 45; }
  else if (loadMs < 24.f && lod > 0) { lod--; lodHold = 120; }
}

void VgRenderer::begin(const GameSnap &s, float dt) {
  t += (uint32_t)(dt * 1000.f);
  skinFrame(s.prof.livery, t * 0.001f);
  if (dt > 0) fps += (1.f / dt - fps) * 0.1f;
  if (s.shake > 0.01f) {
    float m = s.shake * 3.f;
    ox = (int)(sinf(t * 0.091f) * m); oy = (int)(cosf(t * 0.077f) * m);
  } else { ox = oy = 0; }
  int key = s.scene == VG_PLAY || s.scene == VG_PAUSE || s.scene == VG_OVER ? s.biome * 16 + s.depth : 99;
  if (key != nebKey) { nebKey = key; buildNebula(s); }
}

static uint16_t biomeTop(uint8_t b) { return b == BI_PLUM ? pack565(4, 0, 5) : b == BI_HIVE ? pack565(1, 5, 1) : pack565(0, 4, 5); }
static uint16_t biomeBot(uint8_t b) { return b == BI_PLUM ? pack565(2, 1, 3) : b == BI_HIVE ? pack565(1, 2, 1) : pack565(1, 2, 3); }
static uint16_t biomeCol(uint8_t b) { return b == BI_PLUM ? C_PLUM : b == BI_HIVE ? C_LIME : C_CYAN; }

// a soft colour field: value noise on a coarse lattice, coloured by biome, stronger with depth
void VgRenderer::buildNebula(const GameSnap &s) {
  bool title = s.scene != VG_PLAY && s.scene != VG_PAUSE && s.scene != VG_OVER;
  uint8_t depth = title ? (uint8_t)4 : s.depth, biome = title ? (uint8_t)BI_DRIFT : s.biome;
  static const float AMP[6] = {0.25f, 0.45f, 0.65f, 0.85f, 1.0f, 1.15f};
  nebAmp = AMP[depth];
  float c1[3], c2[3];
  if (biome == BI_PLUM) { c1[0] = 7; c1[1] = 1; c1[2] = 8; c2[0] = 2; c2[1] = 3; c2[2] = 9; }
  else if (biome == BI_HIVE) { c1[0] = 2; c1[1] = 9; c1[2] = 3; c2[0] = 1; c2[1] = 6; c2[2] = 6; }
  else { c1[0] = 0; c1[1] = 7; c1[2] = 9; c2[0] = 3; c2[1] = 3; c2[2] = 10; }
  uint32_t seed = (uint32_t)(biome * 977 + depth * 131 + 7);
  for (int y = 0; y < NEB_H; y++)
    for (int x = 0; x < NEB_W; x++) {
      // three octaves of hashed lattice noise (wrapping in y so the field scrolls forever)
      float v = 0, w = 0, a = 1.f;
      for (int o = 0; o < 3; o++) {
        int cell = 4 >> o; if (cell < 1) cell = 1;
        int gx = x / cell, gy = (y % NEB_H) / cell;
        float fx = (x % cell) / (float)cell, fy = (y % cell) / (float)cell;
        int gh = (NEB_H + cell - 1) / cell;
        float h00 = hashf(seed + o * 7919 + gx * 31 + (gy % gh) * 1013), h10 = hashf(seed + o * 7919 + (gx + 1) * 31 + (gy % gh) * 1013);
        float h01 = hashf(seed + o * 7919 + gx * 31 + ((gy + 1) % gh) * 1013), h11 = hashf(seed + o * 7919 + (gx + 1) * 31 + ((gy + 1) % gh) * 1013);
        float top = h00 + (h10 - h00) * fx, bot = h01 + (h11 - h01) * fx;
        v += (top + (bot - top) * fy) * a; w += a; a *= 0.5f;
      }
      v /= w;
      float k = clampf((v - 0.42f) * 2.2f, 0, 1);
      k = k * k * nebAmp;
      float mix = hashf(seed + x * 17 + y * 131) * 0.3f + v * 0.7f;
      for (int c = 0; c < 3; c++) neb[y][x][c] = (int16_t)((c1[c] * (1 - mix) + c2[c] * mix) * k * 4.f);
    }
}

void VgRenderer::drawBackdrop(Surface &sf, const GameSnap &s) {
  int r0, g0, b0, r1, g1, b1;
  unpack565(biomeTop(s.biome), r0, g0, b0); unpack565(biomeBot(s.biome), r1, g1, b1);
  static const uint8_t BAY[4] = {0, 2, 3, 1};
  // nebula scrolls slowly (far away): 16px lattice cells, wrapping
  int scrollY = (int)(s.scroll.dist * 0.08f) % (NEB_H * 16);
  bool prism = s.depth >= 5;
  float hueT = prism ? t * 0.0004f : 0;
  float pr = 1, pg = 1, pb = 1;
  if (prism) { pr = 0.8f + 0.4f * sinf(hueT); pg = 0.8f + 0.4f * sinf(hueT + 2.1f); pb = 0.8f + 0.4f * sinf(hueT + 4.2f); }
  bool storm = s.depth >= 4 && (t % 5200) < 90;   // distant void lightning lights the clouds
  int boost = storm ? 2 : 1;
  for (int y = sf.y0; y < sf.y0 + sf.h; y++) {
    float k = y / 239.f;
    int fr = (int)((r0 + (r1 - r0) * k) * 4), fg = (int)((g0 + (g1 - g0) * k) * 4), fb = (int)((b0 + (b1 - b0) * k) * 4);
    // vertical lerp of the nebula lattice for this row
    int wy = (y - scrollY + NEB_H * 16 * 8) % (NEB_H * 16);
    int gy = wy >> 4, gy2 = (gy + 1) % NEB_H, fy = wy & 15;
    int rowc[NEB_W][3];
    for (int x = 0; x < NEB_W; x++)
      for (int c = 0; c < 3; c++) rowc[x][c] = (neb[gy][x][c] * (16 - fy) + neb[gy2][x][c] * fy) * boost;
    if (prism) for (int x = 0; x < NEB_W; x++) { rowc[x][0] = (int)(rowc[x][0] * pr); rowc[x][1] = (int)(rowc[x][1] * pg); rowc[x][2] = (int)(rowc[x][2] * pb); }
    uint16_t *row = sf.px + (y - sf.y0) * SCR_W;
    // the hottest loop in the game: colour once per 4 pixels (the gradient moves well under one
    // 565 step across that), ordered dither per pixel, fixed-point steps instead of divides
    const int th0 = BAY[(y & 1) << 1], th1 = BAY[1 | ((y & 1) << 1)];
    for (int cx = 0; cx < 20; cx++) {
      int ar = rowc[cx][0] << 4, ag = rowc[cx][1] << 4, ab = rowc[cx][2] << 4;   // x256
      int dr = (rowc[cx + 1][0] << 4) - ar, dg = (rowc[cx + 1][1] << 4) - ag, db = (rowc[cx + 1][2] << 4) - ab;
      dr >>= 2; dg >>= 2; db >>= 2;   // per 4 pixels
      uint16_t *px = row + cx * 16;
      for (int i = 0; i < 4; i++) {
        int R = fr + (ar >> 8), G = fg + (ag >> 7), B = fb + (ab >> 8);
        int R0 = (R + th0) >> 2, G0 = (G + th0) >> 2, B0 = (B + th0) >> 2;
        int R1 = (R + th1) >> 2, G1 = (G + th1) >> 2, B1 = (B + th1) >> 2;
        uint16_t p0 = pack565(R0 > 31 ? 31 : R0, G0 > 63 ? 63 : G0, B0 > 31 ? 31 : B0);
        uint16_t p1 = pack565(R1 > 31 ? 31 : R1, G1 > 63 ? 63 : G1, B1 > 31 ? 31 : B1);
        px[0] = p0; px[1] = p1; px[2] = p0; px[3] = p1;
        px += 4; ar += dr; ag += dg; ab += db;
      }
    }
  }
  if (s.bombFlash > 0) gfx::fillA(sf, 0, sf.y0, SCR_W, sf.h, 0xFFFF, (int)(s.bombFlash * 110));
}

// ---------------------------------------------------------------- sub-space backdrop
// Top-down like the rest of the game: a plane of cloud under the ship that swirls harder each
// layer (domain warping; no mirror folds, no seams), carved into
// banded wavefronts by ripple rings spreading from drifting sources, with faint aurora curtains
// drifting over it and a little glint where crests catch the light. Game palette only (teal,
// cyan, lime, gold, white); colours unlock with depth. Deliberately low intensity.
// Cheap on purpose: the field is evaluated on a coarse 8 px grid (41 x 31 samples) about ten
// times a second, and each pixel is an incremental bilinear blend of it with ordered dither.
static const uint8_t SB_BAY[4] = {0, 2, 3, 1};
static const float SB_PAL[5][3] = {{0.0f, 0.55f, 0.55f}, {0.25f, 0.85f, 0.95f}, {0.55f, 0.95f, 0.24f}, {1.0f, 0.78f, 0.25f}, {1.f, 1.f, 1.f}};
static uint8_t s_nz[64 * 64];
static int8_t s_cos[256];
#define SB_GS 3               // field grid: 8 px
#define SB_GW (SCR_W / 8 + 1)
#define SB_GH (SCR_H / 8 + 1)
static int16_t s_field[SB_GH][SB_GW][3];   // colour x124 / x252 / x124 (pre-dither 565 units x4)
static uint32_t s_fieldT = 0xFFFFFFFFu;
static int s_fieldKey = -1;

static void sbInit() {
  static bool done = false;
  if (done) return;
  done = true;
  uint32_t h = 0x1234567u;
  for (int i = 0; i < 64 * 64; i++) { h ^= h << 13; h ^= h >> 17; h ^= h << 5; s_nz[i] = (uint8_t)(h >> 24); }
  for (int i = 0; i < 256; i++) s_cos[i] = (int8_t)(127.f * cosf(i * 6.2831853f / 256.f));
}
// smooth value noise 0..255 (coords in 1/256 cell units, period 64 cells)
static inline int sbNoise(int x8, int y8) {
  int xi = (x8 >> 8) & 63, yi = (y8 >> 8) & 63, fx = x8 & 255, fy = y8 & 255;
  fx = (fx * fx * (768 - 2 * fx)) >> 16; fy = (fy * fy * (768 - 2 * fy)) >> 16;
  int a = s_nz[yi * 64 + xi], b = s_nz[yi * 64 + ((xi + 1) & 63)];
  int c = s_nz[((yi + 1) & 63) * 64 + xi], d = s_nz[((yi + 1) & 63) * 64 + ((xi + 1) & 63)];
  int top = a + (((b - a) * fx) >> 8), bot = c + (((d - c) * fx) >> 8);
  return top + (((bot - top) * fy) >> 8);
}
static inline void sbAdd(float &r, float &g, float &b, int pal, float k) { r += SB_PAL[pal][0] * k; g += SB_PAL[pal][1] * k; b += SB_PAL[pal][2] * k; }

void VgRenderer::drawSubspace(Surface &sf, const GameSnap &s) {
  sbInit();
  int L = s.layer;
  // ---- the coarse field, refreshed ~10x a second (it drifts at a few px/s: steps are invisible)
  if (t - s_fieldT >= 100u || s_fieldKey != L) {
    s_fieldT = t; s_fieldKey = L;
    float T = t * 0.001f, D = s.scroll.dist;
    int nPal = L >= 5 ? 5 : (L >= 3 ? 4 : (L >= 2 ? 3 : 2));
    int nRib = 1 + (L < 4 ? L : 4), nMir = 1, nSrc = 1 + (L < 3 ? L : 3);   // (no mirrored curtains: no visible symmetry)
    float srcX[6], srcY[6];
    for (int k = 0; k < nSrc; k++) { srcX[k] = 160 + sinf(T * 0.21f + k * 2.1f) * 120.f; srcY[k] = 120 + cosf(T * 0.17f + k * 1.3f) * 90.f; }
    int tN = (int)(T * 30), ph = (int)(T * 2.2f * 40.7f);   // ripple phase in table steps
    int warpA = 10 + 9 * (L < 7 ? L : 7);   // swirl, in pixels: harder each layer
    for (int j = 0; j < SB_GH; j++) {
      int y = j << SB_GS;
      float yy = y - D * 0.08f;
      float ribC[12], ribW[12]; int ribP[12], nr = 0;
      for (int k = 0; k < nRib; k++) {
        float cx = 160 + sinf(yy * 0.011f + k * 1.9f + T * 0.3f) * (60 + k * 18) + sinf(yy * 0.027f - T * 0.5f + k) * 20;
        float w = 12 + 7 * sinf(yy * 0.02f + k);
        for (int m = 0; m < nMir; m++) { ribC[nr] = m ? 320 - cx : cx; ribW[nr] = w; ribP[nr] = k % nPal; nr++; }
      }
      float kb = y / 239.f;
      for (int i = 0; i < SB_GW; i++) {
        int x = i << SB_GS;
        float r = 0.01f, g = 0.035f + 0.03f * kb, b = 0.05f + 0.025f * kb;   // near-black base
        // A: cloud, domain-warped (no mirrors, no seams): the coordinates are pushed around by a
        // second noise field, harder and with a second warp octave as the layers deepen
        int px = x, py = y - (int)(D * 0.07f);
        int wx = sbNoise(px * 3 + tN, py * 3) - 128, wy = sbNoise(px * 3 + 17000, py * 3 - tN) - 128;
        px += wx * warpA >> 7; py += wy * warpA >> 7;
        int n = sbNoise(px * 6 + tN, py * 6 + tN) + sbNoise(px * 14 - tN, py * 14 - tN) / 2;
        float v = clampf((n - 140) / 230.f, 0, 1);
        // D: ripple rings (^8 crests), fading with distance from their source
        float rr = 0;
        for (int k = 0; k < nSrc; k++) {
          float dx = x - srcX[k], dy = y - srcY[k], d = sqrtf(dx * dx + dy * dy);
          float w = 0.5f + s_cos[((int)(d * 4.48f) - ph - k * 40) & 255] * (0.5f / 127.f);
          w *= w; w *= w; w *= w;
          float fade = 1.2f - d / 260.f;
          if (fade > 0) rr = fmaxf(rr, w * (fade > 1.f ? 1.f : fade));
        }
        // E: curtains
        float rib = 0; int rp = 0;
        for (int k = 0; k < nr; k++) {
          float dd = fabsf(x - ribC[k]) / (ribW[k] * 2.f);
          if (dd < 1.f) { float m = (1 - dd) * (1 - dd); if (m > rib) { rib = m; rp = ribP[k]; } }
        }
        // the blend: ripples carve the clouds, curtains drift over softly, crests glint
        float carve = 0.25f + 0.75f * rr;
        int pc = (int)(v * (nPal - 1) + 0.5f) % 4;
        sbAdd(r, g, b, pc, v * carve * 0.42f);
        if (rib > 0) { sbAdd(r, g, b, rp, rib * 0.16f); if (rib > 0.8f) sbAdd(r, g, b, 1, (rib - 0.8f) * 0.25f); }
        if (rr > 0.8f) sbAdd(r, g, b, 4, (rr - 0.8f) * (0.25f + 0.6f * v));   // highlight on the wavefronts
        s_field[j][i][0] = (int16_t)fminf(r * 124.f, 124.f);
        s_field[j][i][1] = (int16_t)fminf(g * 252.f, 252.f);
        s_field[j][i][2] = (int16_t)fminf(b * 124.f, 124.f);
      }
    }
  }
  // ---- per pixel: bilinear blend of the field, ordered dither, 2 px at a time
  for (int y = sf.y0; y < sf.y0 + sf.h; y++) {
    uint16_t *row = sf.px + (y - sf.y0) * SCR_W;
    int th0 = SB_BAY[(y & 1) << 1], th1 = SB_BAY[1 | ((y & 1) << 1)];
    const int GN = 1 << SB_GS, GM = GN - 1, GSH = 2 * SB_GS;
    int j = y >> SB_GS, fy = y & GM;
    if (j >= SB_GH - 1) { j = SB_GH - 2; fy = GN; }
    const int16_t (*A)[3] = s_field[j], (*B)[3] = s_field[j + 1];
    int col[SB_GW][3];   // this row's column values (x GN), then stepped across each cell
    for (int i = 0; i < SB_GW; i++)
      for (int k = 0; k < 3; k++) col[i][k] = A[i][k] * (GN - fy) + B[i][k] * fy;
    for (int i = 0; i < SB_GW - 1; i++) {
      int c0 = col[i][0] << SB_GS, c1 = col[i][1] << SB_GS, c2 = col[i][2] << SB_GS;   // x GN^2
      int d0 = (col[i + 1][0] - col[i][0]) * 2, d1 = (col[i + 1][1] - col[i][1]) * 2, d2 = (col[i + 1][2] - col[i][2]) * 2;
      uint16_t *px = row + (i << SB_GS);
      for (int p = 0; p < GN; p += 2) {
        int R = c0 >> GSH, G = c1 >> GSH, Bv = c2 >> GSH;
        int R0 = (R + th0) >> 2, G0 = (G + th0) >> 2, B0 = (Bv + th0) >> 2;
        int R1 = (R + th1) >> 2, G1 = (G + th1) >> 2, B1 = (Bv + th1) >> 2;
        px[p] = pack565(R0 > 31 ? 31 : R0, G0 > 63 ? 63 : G0, B0 > 31 ? 31 : B0);
        px[p + 1] = pack565(R1 > 31 ? 31 : R1, G1 > 63 ? 63 : G1, B1 > 31 ? 31 : B1);
        c0 += d0; c1 += d1; c2 += d2;
      }
    }
  }
  if (s.bombFlash > 0) gfx::fillA(sf, 0, sf.y0, SCR_W, sf.h, 0xFFFF, (int)(s.bombFlash * 110));
}

// depth layers: planets (depth 3+), aurora ribbons (4+), void motes (5+)
void VgRenderer::drawDeepSpace(Surface &sf, const GameSnap &s) {
  if (s.depth >= 2) {
    // one slow planet per sector, drifting down far behind everything
    uint32_t h = hash32(s.sector * 2654435761u + s.biome);
    float rad = 26.f + (h & 31);
    float px = 30.f + ((h >> 8) % 260);
    float py = -rad + fmodf(s.scroll.dist * 0.03f + ((h >> 16) % 120), 240.f + rad * 2);
    if (py + rad >= sf.y0 && py - rad < sf.y0 + sf.h) {
      uint16_t base = s.biome == BI_PLUM ? pack565(10, 6, 14) : s.biome == BI_HIVE ? pack565(6, 20, 8) : pack565(4, 14, 18);
      int ya = (int)fmaxf(py - rad, (float)sf.y0), yb = (int)fminf(py + rad, (float)(sf.y0 + sf.h - 1));
      for (int y = ya; y <= yb; y++) {
        float dy = y - py, half = sqrtf(fmaxf(0.f, rad * rad - dy * dy));
        int xa = (int)fmaxf(0.f, px - half), xb = (int)fminf(319.f, px + half);
        uint16_t *row = sf.px + (y - sf.y0) * SCR_W;
        for (int x = xa; x <= xb; x++) {
          float dx = x - px;
          float lit = clampf(0.35f - (dx + dy) / (rad * 2.2f), 0.f, 1.f);   // lit from the upper left
          int a = (int)(60 + 140 * lit);
          row[x] = blend565(row[x], base, a);
        }
      }
      if (h & 1) {   // ringed
        for (int i = 0; i < 90; i++) {
          float a = i * 0.0698f;
          float rx = px + cosf(a) * rad * 1.7f, ry = py + sinf(a) * rad * 0.35f;
          if (sinf(a) < 0 && (rx - px) * (rx - px) + (ry - py) * (ry - py) < rad * rad) continue;
          plot(sf, (int)rx, (int)ry, C_DIM, 120);
        }
      }
    }
  }
  if (s.depth >= 3) {   // aurora ribbons
    uint16_t c = s.biome == BI_PLUM ? pack565(12, 10, 20) : pack565(4, 40, 18);
    for (int band = 0; band < 2; band++) {
      float base = 60.f + band * 90.f + sinf(t * 0.0003f + band) * 20.f;
      if (base + 30 < sf.y0 || base - 30 > sf.y0 + sf.h) continue;
      for (int x = 0; x < SCR_W; x += 2) {
        float y = base + sinf(x * 0.025f + t * 0.0012f + band * 2.f) * 14.f;
        if (lod < 2) for (int k = 0; k < 8; k++) plot(sf, x, (int)y + k, c, 40 - k * 4);
      }
    }
  }
  if (s.depth >= 4 && lod < 2) {   // void motes drifting up
    for (int i = 0; i < 28; i++) {
      uint32_t h = hash32(i * 977u + 13);
      float x = (h % 320), spd = 8.f + (h >> 20) % 20;
      float y = 250.f - fmodf(t * 0.001f * spd + (h >> 9) % 250, 260.f);
      plot(sf, (int)x, (int)y, (i & 1) ? C_GOLD : C_CYAN, 110 + (int)(60 * sinf(t * 0.004f + i)));
    }
  }
}

void VgRenderer::drawStars(Surface &sf, const GameSnap &s) {
  float sp = s.scene == VG_PLAY ? s.scroll.speed : 40.f;
  uint16_t tint = biomeCol(s.biome);
  bool twinkle = s.depth >= 2;
  for (int i = 0; i < VG_MAX_STARS; i++) {
    const Star &st = s.stars[i];
    int x = (int)st.x + ox, y = (int)st.y + oy;
    float len = st.z * sp * 0.035f;
    int br = 6 + (int)(st.z * 24);
    if (twinkle && (i % 3) == 0) br = (int)(br * (0.6f + 0.4f * sinf(t * 0.006f + i * 1.7f)));
    uint16_t c = pack565(br / 2 + 2, br + 4, br);
    if (s.depth >= 3 && (i % 7) == 0) c = (i & 8) ? C_GOLD : tint;
    if (s.layer && (i % 3) == 0) c = (i & 4) ? C_CYAN : C_LIME;
    if (len > 2.5f) {
      line(sf, (float)x, (float)y - len, (float)x, (float)y, (i % 5 == 0) ? tint : c, 200);
    } else {
      if (y < sf.y0 - 1 || y > sf.y0 + sf.h) continue;
      plot(sf, x, y, c);
      if (st.z > 0.8f) plot(sf, x + 1, y, c, 160);
    }
  }
}

// every run launches out of Haven's bay; the dock falls away as the scroll picks up
void VgRenderer::drawHaven(Surface &sf, const GameSnap &s) {
  if (s.sector != 0 || s.scroll.dist > 320) return;
  float dy = 150.f + s.scroll.dist * 0.9f + oy;
  if (dy - 60 > sf.y0 + sf.h) return;
  gfx::fillA(sf, 40, (int)dy + 34, 240, 10, pack565(4, 10, 6), 220);
  gfx::fillA(sf, 40, (int)dy + 44, 240, 40, pack565(2, 5, 4), 230);
  for (int x = 48; x < 276; x += 12) {
    bool on = ((t / 120) + x / 12) % 6 == 0;
    plot(sf, x, (int)dy + 36, on ? C_LIME : C_TEAL, 255);
    plot(sf, x + 1, (int)dy + 36, on ? C_LIME : C_TEAL, 160);
  }
  blitSpriteEx(sf, SPR_GATE_L, 92 + ox, dy, 256, 0, 0, 0, 2);
  blitSpriteEx(sf, SPR_GATE_R, 228 + ox, dy, 256, 0, 0, 0, 2);
  line(sf, 104 + ox, dy - 24, 216 + ox, dy - 24, C_LIME, 120, 3, (int)(t / 40));
  if (dy + 52 >= sf.y0 && dy + 40 < sf.y0 + sf.h) gfx::text(sf, F_SMALL, 160, (int)dy + 52, "HAVEN STATION", C_TEAL, 1, 200);
}

// ---------------------------------------------------------------- set-pieces
void VgRenderer::drawSetPiece(Surface &sf, const GameSnap &s) {
  const SetPiece &p = s.sp;
  if (!p.active) return;
  float x = p.x + ox, y = p.y + oy;
  if (p.kind == SP_FREIGHTER) {
    int spr = SPR_FREIGHTER;
    if (s.quest.kind == Q_DEFEND) {
      float f = p.hp / p.hpMax;
      spr = p.state == 2 ? SPR_FREIGHTER_W : p.state == 3 ? SPR_WRECK : (f > 0.4f ? SPR_FREIGHTER_D : SPR_FREIGHTER_F);
    }
    blitSprite(sf, spr, x, y);
    if (p.state == 2) {  // engines relit as it leaves
      gfx::glow(sf, x - 46, y + 2, 10, 6, 0.1f, 0.8f, 0.3f);
    }
  } else if (p.kind == SP_WRECK) {
    blitSprite(sf, p.repair >= 1 ? SPR_FREIGHTER_W : SPR_WRECK, x, y);
    // weld seams light up green between finished weld points
    const Quest &q = s.quest;
    for (int i = 0; i + 1 < q.n; i++) {
      if (q.nodes[i].type != QN_WELD || q.nodes[i + 1].type != QN_WELD) continue;
      if (q.nodes[i].state == QS_DONE && q.nodes[i + 1].state == QS_DONE)
        line(sf, q.nodes[i].x + ox, q.nodes[i].y + oy, q.nodes[i + 1].x + ox, q.nodes[i + 1].y + oy, C_LIME, 220, 0, 0, 2);
    }
    if (p.drone) {
      float dx = p.dx + ox, dy = p.dy + oy + sinf(t * 0.006f) * 1.5f;
      int fl = (p.dhp < 5 && (t / 90) % 2) ? 160 : 0;
      blitSprite(sf, SPR_DRONE_SALV, dx, dy, 256, fl, C_RED);
    }
  }
}

// ---------------------------------------------------------------- quest graph
static int relayIndexByOrder(const Quest &q, int ord) {
  for (int i = 0; i < q.n; i++) if (q.nodes[i].type == QN_RELAY && q.nodes[i].order == ord) return i;
  return -1;
}

void VgRenderer::drawQuest(Surface &sf, const GameSnap &s) {
  const Quest &q = s.quest;
  if (!q.active) return;
  int phase = (int)(t / 40);
  bool resetFlash = q.flash > 0 && q.result == OUT_NONE;
  switch (q.kind) {
    case Q_RELAY: {
      // conduits in firing order; lit segments carry flowing green, the rest wait in teal
      for (int o = 0; o < q.need; o++) {
        int a = relayIndexByOrder(q, o);
        int b = (o + 1 < q.need) ? relayIndexByOrder(q, o + 1) : -1;
        if (b < 0) for (int i = 0; i < q.n; i++) if (q.nodes[i].type == QN_CACHE) b = i;
        if (a < 0 || b < 0) continue;
        bool lit = q.nodes[a].state == QS_DONE && (q.nodes[b].state == QS_DONE || q.nodes[b].type == QN_CACHE);
        uint16_t c = resetFlash ? C_RED : (lit ? C_LIME : C_TEAL);
        line(sf, q.nodes[a].x + ox, q.nodes[a].y + oy, q.nodes[b].x + ox, q.nodes[b].y + oy, c, lit ? 230 : 120, 3, lit ? -phase : 0);
      }
      for (int i = 0; i < q.n; i++) {
        const QNode &n = q.nodes[i];
        float x = n.x + ox, y = n.y + oy;
        if (n.type == QN_CACHE) {
          bool open = n.state == QS_DONE;
          if (open) gfx::glow(sf, x, y, 18, 18, 0.2f, 0.9f, 0.5f);
          blitSprite(sf, SPR_NODE_CORE, x, y, open ? 256 : 200);
          progressRing(sf, x, y, 13, q.need, q.progress, C_LIME, C_DARK);
          continue;
        }
        if (n.type != QN_RELAY) continue;
        if (n.state == QS_DONE) { gfx::glow(sf, x, y, 13, 13, 0.1f, 0.7f, 0.2f); blitSprite(sf, SPR_RELAY_ON, x, y); }
        else if (n.state == QS_CUED) {
          float pulse = 0.5f + 0.5f * sinf(t * 0.012f);
          gfx::glow(sf, x, y, 12, 12, 0.0f, 0.4f * pulse, 0.5f * pulse);
          blitSprite(sf, SPR_RELAY_CUE, x, y);
          // the sequence window, burning down around the cued relay
          if (q.seq > 0) progressRing(sf, x, y, 12, 8, 1.f - q.timer / q.window, C_AMBER, C_DARK);
        } else blitSprite(sf, SPR_RELAY_OFF, x, y, 256, resetFlash ? 140 : 0, C_RED);
      }
      break;
    }
    case Q_GATES:
      for (int i = 0; i < q.n; i++) {
        const QNode &n = q.nodes[i];
        float x = n.x + ox, y = n.y + oy;
        int a = n.state == QS_FAILED ? 90 : 256;
        if (n.aux) line(sf, x - n.r, y, x + n.r, y, C_LIME, 140, 2, -phase);
        if (n.state == QS_DONE) gfx::glow(sf, x, y, n.r + 6, 8, 0.1f, 0.6f, 0.2f);
        blitSprite(sf, SPR_GATE_L, x - n.r - 4, y, a);
        blitSprite(sf, SPR_GATE_R, x + n.r + 4, y, a);
      }
      break;
    case Q_DEFEND: {
      const QNode &b = q.nodes[0];
      float x = b.x + ox, y = b.y + oy;
      bool done = q.result == OUT_SUCCESS;
      if (s.sp.state == 1 && !done && (t / 300) % 2) gfx::glow(sf, x, y - 2, 16, 12, 0.7f, 0.05f, 0.05f);
      blitSprite(sf, done ? SPR_SIREN_G : SPR_SIREN_R, x, y);
      if (s.sp.state >= 1) progressRing(sf, x, y, 14, 8, q.progress, done ? C_LIME : C_AMBER, C_DARK);
      break;
    }
    case Q_SALVAGE:
      for (int i = 0; i < q.n; i++) {
        const QNode &n = q.nodes[i];
        float x = n.x + ox, y = n.y + oy;
        if (n.state == QS_DONE) { plot(sf, (int)x, (int)y, C_LIME); gfx::glow(sf, x, y, 6, 6, 0.1f, 0.8f, 0.2f); }
        else if (n.state == QS_CUED) progressRing(sf, x, y, 7, 6, (s.sp.repair * q.need) - i, C_AMBER, C_DARK);
        else ringLine(sf, x, y, 4, C_DIM, 140);
      }
      break;
    case Q_JUMPSTART: {
      const QNode &v = q.nodes[0];
      float vx = v.x + ox, vy = v.y + oy;
      bool lit = v.state == QS_CUED;
      for (int i = 1; i < q.n; i++) {
        const QNode &n = q.nodes[i];
        if (n.type != QN_RECEPT) continue;
        bool on = n.state == QS_DONE;
        line(sf, n.x + ox, n.y + oy, vx, vy, on ? C_LIME : C_TEAL, on ? 230 : 110, 3, on ? -phase : 0, on ? 2 : 1);
      }
      if (v.state != QS_FAILED) {
        if (lit) gfx::glow(sf, vx, vy, 26, 26, 0.0f, 0.5f + 0.2f * sinf(t * 0.01f), 0.5f);
        blitSprite(sf, SPR_VORTEX_T, vx, vy, lit ? 256 : 70);
      }
      blitSprite(sf, SPR_GATE_L, vx - 24, vy, v.state == QS_FAILED ? 100 : 256);
      blitSprite(sf, SPR_GATE_R, vx + 24, vy, v.state == QS_FAILED ? 100 : 256);
      for (int i = 1; i < q.n; i++) {
        const QNode &n = q.nodes[i];
        float x = n.x + ox, y = n.y + oy;
        if (n.type == QN_RECEPT) blitSprite(sf, n.state == QS_DONE ? SPR_RECEPT_ON : SPR_RECEPT_OFF, x, y);
      }
      for (int i = 1; i < q.n; i++) {
        const QNode &n = q.nodes[i];
        if (n.type != QN_CELL || n.state == QS_DONE) continue;
        gfx::glow(sf, n.x + ox, n.y + oy, 9, 9, 0.1f, 0.5f + 0.3f * sinf(t * 0.01f + i), 0.2f);
        blitSprite(sf, SPR_CORE_CELL, n.x + ox, n.y + oy);
      }
      break;
    }
    case Q_TOW: {
      const QNode &r = q.nodes[0];
      blitSprite(sf, r.state == QS_DONE ? SPR_RECEPT_ON : SPR_RECEPT_OFF, r.x + ox, r.y + oy);
      if (q.n > 1) {
        const QNode &p = q.nodes[1];
        if (p.state != QS_FAILED && p.state != QS_DONE) {
          line(sf, p.x + ox, p.y + oy, r.x + ox, r.y + oy, C_TEAL, 70, 2, -phase);   // the delivery lane
          int spr = p.hp >= 4 ? SPR_CARGO_POD : (p.hp >= 2 ? SPR_CARGO_HOT : SPR_CARGO_BURN);
          if (p.t > 0.05f) gfx::glow(sf, p.x + ox, p.y + oy, 10 + p.t * 6, 10 + p.t * 6, 0.9f * p.t, 0.25f * p.t, 0.0f);   // heat
          blitSprite(sf, spr, p.x + ox, p.y + oy, 256, p.t > 0.6f && (t / 80) % 2 ? 120 : 0, C_AMBER);
        }
      }
      break;
    }
    case Q_PORTAL: {
      // the game's own art: an arc-ringed star. Dormant it hangs dim, its arcs sputtering;
      // with the anchor in, it blazes and breathes. The anchor is a lime star in a teal ring.
      const QNode &v = q.nodes[0];
      float vx = v.x + ox, vy = v.y + oy;
      bool open = v.state == QS_CUED;
      if (!open) {
        bool spark = ((t / 90) % 11) == 0;              // now and then the arcs catch
        gfx::glow(sf, vx, vy, 30, 30, 0.0f, 0.12f + (spark ? 0.1f : 0.f), 0.13f + (spark ? 0.1f : 0.f));
        blitSprite(sf, SPR_PORTAL, vx, vy, spark ? 200 : 105);
        if (q.n > 1 && q.nodes[1].state != QS_DONE) {
          const QNode &c = q.nodes[1];
          float cx = c.x + ox, cy = c.y + oy;
          line(sf, cx, cy, vx, vy, C_TEAL, 70, 3, -phase);   // where it goes
          gfx::glow(sf, cx, cy, 14, 14, 0.15f, 0.4f + 0.15f * sinf(t * 0.01f), 0.1f);
          blitSprite(sf, SPR_PORTAL_ANCHOR, cx, cy, 256, (t / 160) % 2 ? 70 : 0, 0xFFFF);
        }
      } else {
        float pulse = 0.5f + 0.5f * sinf(t * 0.008f);
        gfx::glow(sf, vx, vy, 46, 46, 0.08f, 0.32f + 0.12f * pulse, 0.34f + 0.12f * pulse);
        bool big = ((t / 140) & 1) != 0;                 // it breathes between two sizes
        blitSprite(sf, big ? SPR_PORTAL_L : SPR_PORTAL, vx, vy, 256, ((t / 70) % 5) == 0 ? 55 : 0, 0xFFFF);
        for (int k = 0; k < 6; k++) {                    // motes drawn in toward the centre
          float a = k * 1.047f + t * 0.003f, rr = 34.f - fmodf(t * 0.02f + k * 5.f, 30.f);
          plot(sf, (int)(vx + cosf(a) * rr), (int)(vy + sinf(a) * rr), k & 1 ? C_LIME : 0xFFFF, 220);
        }
        if (q.progress > 0) progressRing(sf, vx, vy, 32, 24, q.progress, 0xFFFF, C_GREY, 230);   // holding inside: crossing over
        if (q.resolveT > 11.f && (t / 120) % 2) ringLine(sf, vx, vy, 31, C_GREY, 160);           // about to seal
      }
      break;
    }
    case Q_FORK:
      for (int i = 0; i < q.n; i++) {
        const QNode &n = q.nodes[i];
        float x = n.x + ox, y = n.y + oy;
        uint8_t b = n.aux;
        float pr = b == BI_PLUM ? 0.6f : 0.0f, pg = b == BI_PLUM ? 0.0f : 0.6f, pb = b == BI_HIVE ? 0.05f : 0.6f;
        gfx::glow(sf, x, y, 30, 30, pr, pg, pb);
        blitSprite(sf, b == BI_PLUM ? SPR_VORTEX_P : SPR_VORTEX_T, x, y, 256, b == BI_HIVE ? 90 : 0, C_LIME);
      }
      break;
    default: break;
  }
  // tractor tether
  if (s.ship.towing >= 0 && s.ship.towing < q.n && s.ship.alive) {
    const QNode &n = q.nodes[s.ship.towing];
    line(sf, s.ship.x + ox, s.ship.y + 8 + oy, n.x + ox, n.y + oy, C_CYAN, 200, 2, -phase);
    line(sf, s.ship.x + 1 + ox, s.ship.y + 8 + oy, n.x + 1 + ox, n.y + oy, C_CYAN, 90);
  }
}


// ---------------------------------------------------------------- enemies (elites wear their affixes)
void VgRenderer::drawEnemies(Surface &sf, const GameSnap &s) {
  for (int pass = 0; pass < 2; pass++)
    for (int i = 0; i < s.nEnemy; i++) {
      const Enemy &e = s.enemies[i];
      if ((pass == 0) != e.world || i == s.bossIdx) continue;
      float x = e.x + ox, y = e.y + oy;
      int fl = e.flash > 0.5f ? 200 : 0;
      uint16_t tint = 0xFFFF;
      if (e.kind == EK_BOUNTY && !fl) { fl = 70; tint = C_PLUM; }
      if (e.elite) {
        float p = 0.5f + 0.5f * sinf(t * 0.01f + i);
        gfx::glow(sf, x, y, e.r + 6, e.r + 6, 0.45f * p, 0.0f, 0.35f * p);
        if (e.elite & EL_HASTE) blitSprite(sf, e.spr, x - e.vx * 0.06f, y - e.vy * 0.06f, 80, 200, C_MAGENTA);
      }
      blitSprite(sf, e.spr, x, y, 256, fl, tint);
      if (e.courier) { gfx::glow(sf, x, y + 10, 8, 10, 0.9f, 0.8f, 0.1f); }
      if (e.elite & EL_SHIELD && e.shield > 0) progressRing(sf, x, y, e.r + 4, 6, e.shield / (float)e.shieldMax, C_MAGENTA, C_PLUM);
      if (e.elite & EL_ARMOR) { ringLine(sf, x, y, e.r + 2, C_GREY, 200); ringLine(sf, x, y, e.r + 3, C_GREY, 120); }
      if (e.elite & EL_SPLIT)
        for (int k = 0; k < 2; k++) { float a = t * 0.006f + k * 3.14f; plot(sf, (int)(x + cosf(a) * (e.r + 3)), (int)(y + sinf(a) * (e.r + 3)), C_MAGENTA); }
      if (e.kind == EK_MINE && e.phase == 1 && (t / 70) % 2) gfx::glow(sf, x, y, 12, 12, 0.8f, 0.1f, 0.6f);
    }
}

// bosses escalate every time they come round: aura, spikes, shield ring, satellites, enrage
void VgRenderer::drawBoss(Surface &sf, const GameSnap &s) {
  if (s.bossIdx < 0) return;
  const Enemy &b = s.enemies[s.bossIdx];
  float bx = b.x + ox, by = b.y + oy;
  float pct = b.hp / (float)b.maxHp;
  int gen = s.bossGen;
  float pulse = 0.6f + 0.4f * sinf(t * 0.004f);
  if (gen >= 2) gfx::glow(sf, bx, by, 46 + gen * 5, 40 + gen * 4, (0.12f + gen * 0.04f) * pulse, 0.0f, (0.09f + gen * 0.03f) * pulse);
  if (gen >= 3) {   // rotating crown of spikes
    float a0 = t * 0.0007f;
    for (int k = 0; k < 16; k++) {
      float a = a0 + k * 0.3927f;
      line(sf, bx + cosf(a) * 60, by + sinf(a) * 50, bx + cosf(a) * (68 + (k & 1) * 6), by + sinf(a) * (56 + (k & 1) * 5), C_MAGENTA, 120);
    }
  }
  int fl = b.flash > 0.5f ? 90 : 0;
  uint16_t tint = 0xFFFF;
  if (s.bossEnraged) { fl = 60 + (int)(60 * sinf(t * 0.02f)); tint = C_MAGENTA; }
  blitSprite(sf, b.spr, bx, by, 256, fl, tint);
  // shield ring: three plates with gaps (shots only get through the gaps)
  if (s.bossRing >= 0) {
    for (int seg = 0; seg < 3; seg++) {
      float a0 = s.bossRing + seg * 2.0944f + 0.6f;
      for (int i = 0; i <= 26; i++) {
        float a = a0 + i * (2.0944f - 0.6f) / 26.f;
        float rx = bx + cosf(a) * 54, ry = by + sinf(a) * 54 * 0.8f;
        plot(sf, (int)rx, (int)ry, C_MAGENTA, 220);
        plot(sf, (int)(bx + cosf(a) * 56), (int)(by + sinf(a) * 56 * 0.8f), C_PLUM, 200);
      }
    }
  }
  for (int k = 0; k < s.nParts; k++) {
    const BossPart &p = s.parts[k];
    float px = bx + p.ox, py = by + p.oy;
    if (p.orbiter) {
      if (p.alive) {
        gfx::glow(sf, px, py, 9, 9, 0.5f, 0.0f, 0.4f);
        blitSprite(sf, SPR_TURRET_B, px, py, 256, p.flash > 0.4f ? 200 : 0);
      }
      continue;
    }
    if (!p.alive) {
      gfx::circle(sf, px, py, p.r, C_DARK, 220);
      gfx::glow(sf, px, py, p.r, p.r, 0.5f, 0.15f, 0.0f);
    } else if (p.flash > 0.4f) {
      gfx::circle(sf, px, py, p.r * 0.8f, 0xFFFF, 120);
    } else if (p.hp < p.maxHp / 3 && (t / 120) % 2) {
      gfx::glow(sf, px, py, p.r, p.r, 0.6f, 0.2f, 0.0f);
    }
  }
  // enraged: lightning jumps between the surviving parts
  if (s.bossEnraged && (t / 60) % 3 == 0) {
    int last = -1;
    for (int k = 0; k < s.nParts; k++) {
      if (!s.parts[k].alive) continue;
      if (last >= 0) lightning(sf, bx + s.parts[last].ox, by + s.parts[last].oy, bx + s.parts[k].ox, by + s.parts[k].oy, C_MAGENTA, 200, t + k * 77);
      last = k;
    }
  }
  float cy = (b.kind == EK_BOSS1) ? by + 3 : by - 22;
  if (!s.bossCoreOpen) blitSprite(sf, SPR_SHIELD_BUB, bx, cy, 120, 160, C_MAGENTA);
  else {
    float k = 0.4f + (1.f - pct) * 0.6f;
    float pu = 0.6f + 0.4f * sinf(t * (0.006f + (1.f - pct) * 0.02f));
    if (b.flash > 0.3f) pu = 1.f;
    gfx::glow(sf, bx, cy, 18, 18, 0.85f * k * pu, 0.05f, 0.65f * k * pu);
  }
}

// ---------------------------------------------------------------- pickups: lime halo = grab it
static void moduleBadge(Surface &sf, int mod, float x, float y, int scale, uint16_t col) {
  // procedural cards for the four newer modules: a hex frame + glyph
  float r = 7.f * scale;
  for (int k = 0; k < 6; k++) {
    float a0 = k * 1.0472f + 0.5236f, a1 = a0 + 1.0472f;
    line(sf, x + cosf(a0) * r, y + sinf(a0) * r, x + cosf(a1) * r, y + sinf(a1) * r, col, 255, 0, 0, scale);
  }
  gfx::circle(sf, x, y, r - 1.5f * scale, C_DARK, 200);
  float g = 3.5f * scale;
  switch (mod) {
    case MOD_ARC:
      line(sf, x - g, y - g, x + 1, y - 1, C_CYAN); line(sf, x + 1, y - 1, x - 1, y + 1, C_CYAN); line(sf, x - 1, y + 1, x + g, y + g, C_CYAN);
      break;
    case MOD_ORBIT:
      ringLine(sf, x, y, g, col); plot(sf, (int)(x + g), (int)y, 0xFFFF); plot(sf, (int)(x - g), (int)y, 0xFFFF);
      break;
    case MOD_NOVA:
      for (int k = 0; k < 8; k++) { float a = k * 0.785f; line(sf, x + cosf(a) * 1.5f, y + sinf(a) * 1.5f, x + cosf(a) * g, y + sinf(a) * g, C_GOLD); }
      break;
    case MOD_BEAM:
      line(sf, x, y - g, x, y + g, 0xFFFF, 255, 0, 0, 2); line(sf, x - 2, y + g, x + 2, y + g, C_CYAN);
      break;
  }
}

void VgRenderer::drawPickups(Surface &sf, const GameSnap &s) {
  for (int i = 0; i < s.nPickup; i++) {
    const Pickup &p = s.pickups[i];
    float x = p.x + ox, y = p.y + oy + sinf(p.bob) * 1.5f;
    int spr = SPR_PK_CREDIT;
    bool badge = false;
    switch (p.kind) {
      case PU_MODULE: {
        static const int K[MOD_COUNT] = {SPR_PK_PULSE, SPR_PK_PULSE, SPR_PK_RAIL, SPR_PK_SCATTER, SPR_PK_HUNTER, SPR_PK_AEGIS, SPR_PK_TRACTOR,
                                         -1, -1, -1, -1};
        spr = K[p.mod]; badge = spr < 0;
        if (p.tier >= 2) gfx::glow(sf, x, y, 12, 10, 0.2f, 0.6f, 0.3f);
        break;
      }
      case PU_XP: spr = p.tier == 0 ? SPR_PK_XP_S : (p.tier == 1 ? SPR_PK_XP_M : SPR_PK_XP_L); break;
      case PU_REPAIR: spr = SPR_PK_REPAIR; break;
      case PU_BOMB: spr = SPR_PK_BOMB; break;
      case PU_CREDIT: spr = SPR_PK_CREDIT; break;
      case PU_SCRAP: spr = (i % 3 == 0) ? SPR_SCRAP_0 : (i % 3 == 1 ? SPR_SCRAP_1 : SPR_SCRAP_2); break;
      case PU_PILOT: spr = SPR_DRONE_SALV; break;
      case PU_DATA: spr = SPR_PK_DATA; gfx::glow(sf, x, y, 10, 10, 0.1f, 0.5f, 0.6f); break;
    }
    int a = (p.cooldown > 0 || (p.life < 2.5f && (t / 90) % 2)) ? 130 : 256;
    float pulse = 0.5f + 0.5f * sinf(t * 0.008f + i);
    float hr = 9.f + pulse * 1.5f;
    if (!badge) { const SpriteRec &rr = SPRITES[spr]; hr = (rr.w > rr.h ? rr.w : rr.h) * 0.5f + 2.5f + pulse * 1.5f; }
    ringLine(sf, x, y, hr, C_LIME, (int)(70 + 90 * pulse));
    if (badge) moduleBadge(sf, p.mod, x, y, 1, C_LIME);
    else blitSprite(sf, spr, x, y, a);
    if (p.kind == PU_PILOT && (t / 250) % 2) plot(sf, (int)x, (int)y - 7, C_LIME);
  }
}

// ---------------------------------------------------------------- the ship: escalating spectacle
static void hardpointGlyph(Surface &sf, int mod, float x, float y, int a, int lv, uint32_t t, int scale) {
  static const int MSPR[MOD_COUNT] = {-1, SPR_HP_PULSE, SPR_HP_RAIL, SPR_HP_SCATTER, SPR_HP_HUNTER, SPR_HP_AEGIS, SPR_HP_TRACTOR, -1, -1, -1, -1};
  uint16_t acc = liveryAccent565(lv);
  (void)lv;
  if (MSPR[mod] >= 0) { blitSpriteEx(sf, MSPR[mod], x, y, a, 0, 0, 0, scale); return; }
  float s = (float)scale;
  switch (mod) {
    case MOD_ARC:
      ringLine(sf, x, y - 2 * s, 2 * s, C_CYAN, a); ringLine(sf, x, y + 1 * s, 2 * s, C_CYAN, a);
      if ((t / 60) % 2) plot(sf, (int)(x + ((t / 60) % 3) - 1), (int)(y - 4 * s), 0xFFFF);
      break;
    case MOD_ORBIT: {
      float an = t * 0.012f;
      line(sf, x - cosf(an) * 3 * s, y - sinf(an) * 3 * s, x + cosf(an) * 3 * s, y + sinf(an) * 3 * s, acc, a);
      line(sf, x + sinf(an) * 3 * s, y - cosf(an) * 3 * s, x - sinf(an) * 3 * s, y + cosf(an) * 3 * s, acc, a);
      break;
    }
    case MOD_NOVA: gfx::glow(sf, x, y, 4 * s, 4 * s, 0.7f, 0.6f, 0.2f); plot(sf, (int)x, (int)y, 0xFFFF); break;
    case MOD_BEAM: gfx::circle(sf, x, y, 2.2f * s, 0xFFFF, a); gfx::glow(sf, x, y - 2 * s, 3 * s, 5 * s, 0.2f, 0.6f, 0.7f); break;
  }
}

void VgRenderer::drawShipAt(Surface &sf, const Ship &sh, float x, float y, int lv, int alpha, bool showcase) {
  float ar, ag, ab; liveryAccent(lv, ar, ag, ab);
  uint16_t acc = rgbf(ar, ag, ab);
  float pulse = 0.6f + 0.4f * sinf(t * 0.006f);
  int vt = sh.vtier;
  // --- behind the hull: halo, wing energy, outrigger pylons
  if (vt >= 3) {   // HALO
    float r = 26.f, a0 = t * 0.0015f;
    for (int i = 0; i < 48; i++) {
      if ((i / 3) % 2) continue;
      float a = a0 + i * 0.1309f;
      plot(sf, (int)(x + cosf(a) * r), (int)(y + 2 + sinf(a) * r * 0.85f), acc, 150);
    }
    gfx::glow(sf, x, y, 24, 22, ar * 0.12f, ag * 0.12f, ab * 0.12f);
  }
  if (vt >= 5 && lod == 0) {   // VOID ASCENDANT: afterimage of the hull
    int idx = (sh.trailHead - 8 + VG_TRAIL) % VG_TRAIL;
    blitSkin(sf, SKN_SHIP_S3, sh.trailX[idx] + ox + (x - sh.x - ox), sh.trailY[idx] + oy + (y - sh.y - oy), 70, 180, acc, 1);
  }
  for (int sd = -1; sd <= 1; sd += 2) {
    if (vt >= 1) {   // ENERGY WINGS: swept light-wings off the hull
      float span = vt >= 4 ? 44.f : (vt >= 2 ? 38.f : 33.f);
      float rx = x + sd * 11, ry = y - 1;
      float tx = x + sd * span, ty = y + 9;
      float bx2 = x + sd * 14, by2 = y + 11;
      int a = (int)(150 + 90 * pulse);
      uint16_t wc = acc;
      if (vt >= 5) wc = hsv565(fmodf(t * 0.12f + sd * 60, 360.f), 0.6f, 1.f);
      line(sf, rx, ry, tx, ty, wc, a, 0, 0, 2);
      line(sf, tx, ty, bx2, by2, wc, a * 2 / 3);
      line(sf, rx, ry + 3, x + sd * (span - 6), ty + 1, wc, a / 2);
      gfx::glow(sf, tx, ty, 5, 4, ar * 0.6f * pulse, ag * 0.6f * pulse, ab * 0.6f * pulse);
      if (vt >= 4) {   // SERAPH: a second, gold-white pinion and wingtip sparkles
        line(sf, rx, ry - 3, x + sd * (span + 8), y - 4, C_GOLD, a);
        line(sf, x + sd * (span + 8), y - 4, x + sd * (span - 2), y + 4, C_GOLD, a / 2);
        if ((t / 80 + (sd > 0)) % 3 == 0) plot(sf, (int)(x + sd * (span + 8)), (int)(y - 5), 0xFFFF);
      }
    }
    // pylons out to the extra hardpoints
    if (sh.sockets > 4 || vt >= 2) {
      line(sf, x + sd * 9, y + 5, x + sd * 25, y + 7, C_GREY, 220, 0, 0, 2);
      gfx::circle(sf, x + sd * 25, y + 7, 3, pack565(6, 20, 14));
    }
    if (sh.sockets > 6) line(sf, x + sd * 25, y + 7, x + sd * 33, y - 3, C_GREY, 200, 0, 0, 2);
  }
  // --- thrusters (scale with the overdrive meter; outriggers get their own)
  static const int8_t ENG[3][3][2] = {{{0, 13}, {0, 13}, {0, 13}}, {{-4, 14}, {4, 14}, {4, 14}}, {{-5, 18}, {0, 19}, {5, 18}}};
  int nEng = sh.stage + 1;
  bool od = sh.odActive > 0 || showcase;
  float meter = showcase ? 1.f : sh.overdrive;
  int pl = od ? SPR_PLUME_L : (meter > 0.35f || vt >= 2 ? SPR_PLUME_S : -1);
  if (pl >= 0) {
    for (int k = 0; k < nEng; k++) {
      float jitter = ((t / 50 + k) % 3) * 1.f;
      blitSpriteEx(sf, pl, x + ENG[sh.stage][k][0], y + ENG[sh.stage][k][1] + 7 + jitter, od ? 230 : (int)(110 + 130 * meter), 0, 0, 1, 1);
    }
    if (sh.sockets > 4 || vt >= 2)
      for (int sd = -1; sd <= 1; sd += 2) blitSpriteEx(sf, SPR_PLUME_S, x + sd * 25, y + 16 + ((t / 60) % 2), 200, 0, 0, 1, 1);
  }
  // shield bubble sits behind the hull (faint), so the ship stays the star of the show
  if (sh.shieldMax > 0 && sh.shield >= 1.f) {
    int a = (int)(35 + 60 * sh.shield / sh.shieldMax);
    if (sh.shield < sh.shieldMax && (t / 200) % 3 == 0) a -= 20;
    blitSpriteEx(sf, SPR_SHIELD_BUB, x, y, a, 0, 0, 0, 1);
  }
  // --- the hull
  int fl = 0; uint16_t tint = 0xFFFF;
  float hp = sh.hull / (sh.hullMax > 0 ? sh.hullMax : 1);
  if (sh.hitFlash > 0) { fl = (int)(sh.hitFlash * 200); tint = C_RED; }
  else if (!showcase && hp < 0.3f && (t / 160) % 2) { fl = 70; tint = C_RED; }
  if (sh.levelFlash > 0) { fl = (int)(sh.levelFlash * 200); tint = C_GOLD; }
  if (sh.evolveFlash > 0) { fl = (int)(sh.evolveFlash * 220); tint = C_LIME; }
  int hullSkn = sh.stage >= 2 ? SKN_SHIP_S3 : (sh.stage == 1 ? SKN_SHIP_S2 : SKN_SHIP_S1);
  blitSkin(sf, hullSkn, x, y, alpha, fl, tint, 1);
  // --- mounted modules (glow = level)
  static const int8_t P[3][4][2] = {{{-9, 4}, {9, 4}, {0, -11}, {0, 8}}, {{-13, 3}, {13, 3}, {0, -13}, {0, 9}}, {{-16, 1}, {16, 1}, {0, -16}, {0, 11}}};
  static const int8_t O[4][2] = {{-25, 7}, {25, 7}, {-33, -3}, {33, -3}};
  for (int i = 0; i < sh.sockets; i++) {
    const Hardpoint &h = sh.hp[i];
    if (h.mod == MOD_NONE) continue;
    float mx = x + (i < 4 ? P[sh.stage][i][0] : O[i - 4][0]), my = y + (i < 4 ? P[sh.stage][i][1] : O[i - 4][1]);
    if (h.level >= 4) {
      float g = 0.05f * (h.level / 2) + 0.06f * h.stars;
      gfx::glow(sf, mx, my, 4.f + h.level * 0.6f, 5.f + h.level * 0.6f, ar * g, ag * g * 1.6f, ab * g);
    }
    if (h.stars) { float a = t * 0.004f; plot(sf, (int)(mx + cosf(a) * 6), (int)(my + sinf(a) * 6), C_GOLD); }
    hardpointGlyph(sf, h.mod, mx, my, alpha, lv, t, 1);
    if (h.flash > 0) gfx::glow(sf, mx, my, 6, 6, h.flash, h.flash, h.flash * 0.6f);
  }
  // --- core: overdrive meter; VOID tier makes it a star
  float cx = x, cy = y + (sh.stage == 2 ? 2 : 1);
  if (vt >= 5) blitSprite(sf, SPR_FLASH_C, cx, cy, (int)(120 + 80 * pulse));
  if (od) gfx::glow(sf, cx, cy, 11, 11, 0.7f, 0.9f, 0.7f);
  else if (meter >= 1.f) { float p = 0.5f + 0.5f * sinf(t * 0.015f); gfx::glow(sf, cx, cy, 9, 9, 0.5f * p, 0.8f * p, 0.6f * p); }
  else if (meter > 0.05f) gfx::glow(sf, cx, cy, 4 + meter * 5, 4 + meter * 5, ar * 0.5f * meter, ag * 0.6f * meter, ab * 0.4f * meter);
  for (int b = 0; b < sh.bombs; b++) {
    float bx = cx + (b - (sh.bombs - 1) * 0.5f) * 4.f, by = cy + 6;
    plot(sf, (int)bx, (int)by, C_LIME); plot(sf, (int)bx + 1, (int)by, C_LIME, 150);
  }
}

void VgRenderer::drawShip(Surface &sf, const GameSnap &s) {
  const Ship &sh = s.ship;
  if (!sh.alive) return;
  int alpha = (sh.invuln > 0 && ((int)(sh.invuln * 14) & 1)) ? 110 : 256;
  drawShipAt(sf, sh, sh.x + ox, sh.y + oy, s.prof.livery, alpha, false);
}

// option drones + wingmen
void VgRenderer::drawSquadron(Surface &sf, const GameSnap &s) {
  int lv = s.prof.livery;
  float ar, ag, ab; liveryAccent(lv, ar, ag, ab);
  for (int k = 0; k < VG_MAX_ALLY; k++) {
    const Ally &a = s.allies[k];
    if (!a.alive) continue;
    float x = a.x + ox, y = a.y + oy;
    if (a.kind == AK_WINGMAN) {
      blitSpriteEx(sf, SPR_PLUME_S, x, y + 11 + ((t / 70 + k) % 2), 180, 0, 0, 1, 1);
      blitSkin(sf, SKN_ESCORT, x, y, 256, 0, 0, 1);
    } else blitSprite(sf, SPR_ESCORT_A, x, y);
  }
  if (!s.ship.alive) return;
  float px = s.ship.x + ox, py = s.ship.y + oy;
  for (int k = 0; k < s.ship.options; k++) {
    float x = s.optX[k] + ox, y = s.optY[k] + oy;
    line(sf, px, py + 4, x, y, liveryAccent565(lv), 50, 2, (int)(t / 50));
    gfx::glow(sf, x, y, 8, 8, ar * 0.55f, ag * 0.55f, ab * 0.55f);
    blitSkin(sf, SKN_DRONE, x, y, 256, 0, 0, 1);
    float a = t * 0.01f + k;
    plot(sf, (int)(x + cosf(a) * 6), (int)(y + sinf(a) * 6), 0xFFFF);
    px = x; py = y;
  }
}

// beams, orbit blades
void VgRenderer::drawWeapons(Surface &sf, const GameSnap &s) {
  int lv = s.prof.livery;
  float ar, ag, ab; liveryAccent(lv, ar, ag, ab);
  for (int i = 0; i < VG_MAX_BEAM; i++) {
    const Beam &b = s.beams[i];
    if (b.life <= 0) continue;
    float k = b.life / 0.1f;
    int w = (int)b.w;
    for (int o = -w; o <= w; o++) {
      int a = (int)((o == 0 ? 255 : 200 - abs(o) * (160 / (w + 1))) * k);
      uint16_t c = abs(o) <= w / 3 ? 0xFFFF : (abs(o) < w ? C_CYAN : liveryAccent565(lv));
      line(sf, b.x0 + o + ox, b.y0 + oy, b.x1 + o + ox, b.y1 + oy, c, a);
    }
    gfx::glow(sf, b.x1 + ox, b.y1 + oy, 6 + w, 6 + w, 0.4f * k, 0.8f * k, 0.9f * k);
  }
  // orbit blades (same maths as the sim)
  uint8_t L = 0;
  for (int i = 0; i < s.ship.sockets; i++) if (s.ship.hp[i].mod == MOD_ORBIT && s.ship.hp[i].level > L) L = s.ship.hp[i].level;
  if (L && s.ship.alive) {
    int n = 1 + L / 3; if (n > 4) n = 4;
    int rings = L >= 5 ? 2 : 1;
    for (int r = 0; r < rings; r++) {
      float rad = 20.f + L + r * 13.f;
      for (int k = 0; k < n; k++) {
        float a = (r ? -s.ship.orbitAng * 1.3f : s.ship.orbitAng) + k * 6.2832f / n;
        float bx = s.ship.x + ox + cosf(a) * rad, by = s.ship.y + oy + sinf(a) * rad;
        float tx = -sinf(a) * (r ? -1 : 1), ty = cosf(a) * (r ? -1 : 1);
        gfx::glow(sf, bx, by, 6, 6, ar * 0.5f, ag * 0.5f, ab * 0.5f);
        line(sf, bx - tx * 5, by - ty * 5, bx + tx * 4, by + ty * 4, 0xFFFF, 230, 0, 0, 2);
        line(sf, bx - tx * 8, by - ty * 8, bx - tx * 5, by - ty * 5, liveryAccent565(lv), 140);
      }
    }
  }
}

void VgRenderer::drawVfx(Surface &sf, const GameSnap &s) {
  for (int i = 0; i < s.nVfx; i++) {
    const Vfx &v = s.vfx[i];
    if (lod && (v.kind == VFX_SPARK || v.kind == VFX_WELD || v.kind == VFX_SALVAGE || v.kind == VFX_SMOKE) && (lod >= 2 || (i & 1))) continue;
    if (lod >= 2 && v.kind == VFX_HIT && (i & 1)) continue;
    float a = v.life / v.maxLife, p = 1.f - a;
    float x = v.x + ox, y = v.y + oy;
    switch (v.kind) {
      case VFX_HIT: {
        int base = v.r < 4 ? 0 : v.r < 9 ? 1 : v.r < 15 ? 2 : 3;
        int f = base + (int)(p * 2.f); if (f > 4) f = 4;
        blitSprite(sf, SPR_HIT_0 + f, x, y, (int)(a * 220) + 36);
        break;
      }
      case VFX_BOOM: blitSprite(sf, SPR_BOOM_Y, x, y, (int)(a * 230) + 20); break;
      case VFX_MUZZLE: blitSprite(sf, v.r > 7 ? SPR_MUZZLE_M : SPR_MUZZLE_S, x, y, 200); break;
      case VFX_SMOKE: gfx::circle(sf, x, y, v.r, pack565(8, 17, 9), (int)(a * 130)); break;
      case VFX_SPARK: plot(sf, (int)x, (int)y, v.col ? C_AMBER : C_LIME, (int)(a * 255)); break;
      case VFX_WELD: plot(sf, (int)x, (int)y, 0xFFE8); plot(sf, (int)x + 1, (int)y, C_AMBER, 150); break;
      case VFX_FLASH: blitSprite(sf, v.col ? SPR_FLASH_C : SPR_FLASH_G, x, y, (int)(a * 255)); break;
      case VFX_RING: ringLine(sf, x, y, v.r * (0.3f + p * 0.9f), v.col ? C_LIME : C_CYAN, (int)(a * 255)); break;
      case VFX_ARC:
        lightning(sf, x, y, v.x2 + ox, v.y2 + oy, C_CYAN, (int)(a * 255), t / 30 + i * 131);
        lightning(sf, x, y, v.x2 + ox, v.y2 + oy, 0xFFFF, (int)(a * 200), t / 30 + i * 977);
        break;
      case VFX_LEVEL: {   // a gold shockring and sparks rising off the hull
        ringLine(sf, x, y, 8 + p * 40, C_GOLD, (int)(a * 255));
        ringLine(sf, x, y, 6 + p * 30, 0xFFFF, (int)(a * 160));
        for (int k = 0; k < 8; k++) {
          float ang = k * 0.785f + p;
          plot(sf, (int)(x + cosf(ang) * (10 + p * 26)), (int)(y + sinf(ang) * (10 + p * 26) - p * 10), C_GOLD, (int)(a * 255));
        }
        break;
      }
      case VFX_SALVAGE: plot(sf, (int)x, (int)y, C_LIME, (int)(a * 255)); plot(sf, (int)x + 1, (int)y, 0xFFFF, (int)(a * 180)); break;
    }
  }
}

void VgRenderer::drawToast(Surface &sf, const GameSnap &s) {
  if (s.toastT <= 0 || !s.toast[0]) return;
  float a = fminf(1.f, s.toastT / 0.35f);
  int w = gfx::textWidth(F_SMALL, s.toast) + 16;
  int x0 = 160 - w / 2, y0 = 16;
  uint16_t c = s.toastCol == TC_DANGER ? C_MAGENTA : (s.toastCol == TC_ROUTE ? C_CYAN : (s.toastCol == TC_EPIC ? C_GOLD : C_LIME));
  if (s.toastCol == TC_DROP) {
    // a blind drop: a shimmering lime -> cyan -> gold frame, double border, white text
    float h = 70.f + 60.f * sinf(t * 0.004f);
    c = hsv565(h, 0.7f, 1.f);
    uint16_t c2 = hsv565(h + 90.f, 0.6f, 1.f);
    gfx::roundRect(sf, x0 - 3, y0 - 2, w + 6, 19, 5, C_DARK, (int)(230 * a));
    gfx::roundRectLine(sf, x0 - 3, y0 - 2, w + 6, 19, 5, c2, (int)(160 * a));
    gfx::roundRectLine(sf, x0, y0, w, 15, 4, c, (int)(240 * a));
    gfx::glow(sf, 160, y0 + 7, w * 0.55f, 12, 0.15f * a, 0.3f * a, 0.25f * a);
    int sx = x0 + (int)((t / 6) % (unsigned)(w + 20)) - 10;   // a glint sweeps across
    for (int k = 0; k < 3; k++) plot(sf, sx + k, y0 + 1, 0xFFFF, 200 - k * 60);
    gfx::text(sf, F_SMALL, 160, y0 + 3, s.toast, 0xFFFF, 1, (int)(255 * a));
    return;
  }
  gfx::roundRect(sf, x0, y0, w, 15, 4, C_DARK, (int)(210 * a));
  gfx::roundRectLine(sf, x0, y0, w, 15, 4, c, (int)(210 * a));
  if (s.toastCol == TC_EPIC) gfx::glow(sf, 160, y0 + 7, w * 0.5f, 10, 0.25f * a, 0.2f * a, 0.0f);
  gfx::text(sf, F_SMALL, 160, y0 + 3, s.toast, c, 1, (int)(255 * a));
}

#ifdef VOIDGUNNER_HOST
#include <chrono>
double g_rprof[16];
const char *g_rprofName[16] = {"backdrop", "deepspace", "stars", "haven", "setpiece", "quest", "pickups", "enemies",
                               "boss", "pshots", "weapons", "squadron", "ship", "eshots", "fx", "hud"};
static std::chrono::steady_clock::time_point s_pt;
#define RP_BEGIN() (s_pt = std::chrono::steady_clock::now())
#define RP(i) do { auto n_ = std::chrono::steady_clock::now(); g_rprof[i] += std::chrono::duration<double, std::micro>(n_ - s_pt).count(); s_pt = n_; } while (0)
#else
#define RP_BEGIN() ((void)0)
#define RP(i) ((void)0)
#endif
void VgRenderer::drawPlay(Surface &sf, const GameSnap &s) {
  RP_BEGIN();
  if (s.layer) { drawSubspace(sf, s); RP(0); }
  else { drawBackdrop(sf, s); RP(0); drawDeepSpace(sf, s); RP(1); }
  drawStars(sf, s); RP(2);
  drawHaven(sf, s); RP(3);
  drawSetPiece(sf, s); RP(4);
  drawQuest(sf, s); RP(5);
  drawPickups(sf, s); RP(6);
  drawEnemies(sf, s); RP(7);
  drawBoss(sf, s); RP(8);
  int shotA = s.nProj > 50 ? 256 - (s.nProj - 50) * 12 / 10 : 256;
  if (shotA < 140) shotA = 140;
  if (lod >= 2) shotA = 256;   // opaque copies are cheaper than blends
  for (int i = 0; i < s.nProj; i++) {
    const Projectile &p = s.projs[i];
    if (p.owner == PO_PLAYER) blitSprite(sf, p.spr, p.x + ox, p.y + oy, p.spr == SPR_SHOT_SCATTER ? shotA * 2 / 3 : (p.spr == SPR_SHOT_RAIL ? 256 : shotA));
  }
  RP(9);
  drawWeapons(sf, s); RP(10);
  drawSquadron(sf, s); RP(11);
  drawShip(sf, s); RP(12);
  for (int i = 0; i < s.nProj; i++) {   // enemy fire above everything so it always reads
    const Projectile &p = s.projs[i];
    if (p.owner != PO_ENEMY) continue;
    if (s.layer) gfx::circle(sf, p.x + ox, p.y + oy, p.r + 3, C_DARK, 170);   // a dark halo against sub-space colour
    blitSprite(sf, p.spr, p.x + ox, p.y + oy);
  }
  RP(13);
  // void lances: dashed magenta warning, then a white-hot beam
  for (int i = 0; i < VG_MAX_LANCE; i++) {
    const Lance &l = s.lances[i];
    if (!l.alive) continue;
    bool firing = l.t >= l.warn && l.t < l.warn + l.fire;
    float p = l.pos;
    if (!firing) {
      int a = (int)(90 + 140 * (l.t / l.warn));
      if (l.vertical) line(sf, p + ox, 0, p + ox, 239, C_MAGENTA, a, 4, (int)(t / 30));
      else line(sf, 0, p + oy, 319, p + oy, C_MAGENTA, a, 4, (int)(t / 30));
    } else {
      for (int o = -5; o <= 5; o++) {
        uint16_t c = abs(o) <= 1 ? 0xFFFF : (abs(o) <= 3 ? C_MAGENTA : C_PLUM);
        int a = 255 - abs(o) * 30;
        if (l.vertical) line(sf, p + o + ox, 0, p + o + ox, 239, c, a);
        else line(sf, 0, p + o + oy, 319, p + o + oy, c, a);
      }
    }
  }
  drawVfx(sf, s); RP(14);
  if (s.scene == VG_PLAY) drawToast(sf, s);
  if (s.scene == VG_PLAY || s.scene == VG_PAUSE) {
    char buf[16];
    snprintf(buf, sizeof(buf), "%lu", (unsigned long)s.score);
    gfx::text(sf, F_SMALL, 5, 3, buf, C_ICE, 0, 170);
  }
  RP(15);
}

// ---------------------------------------------------------------- title: the ship you could become
static void pill(Surface &sf, int x, int y, int w, int h, const char *txt, uint16_t c, bool hot) {
  gfx::roundRect(sf, x, y, w, h, 6, C_DARK, 220);
  gfx::roundRectLine(sf, x, y, w, h, 6, c, hot ? 255 : 170);
  gfx::text(sf, F_UI, x + w / 2, y + h / 2 - 7, txt, c, 1);
}

void VgRenderer::drawTitle(Surface &sf, const GameSnap &s) {
  drawBackdrop(sf, s);
  drawStars(sf, s);
  Ship show = s.ship;
  show.stage = 2; show.vtier = 5; show.sockets = 8; show.alive = true;
  show.hull = show.hullMax = 1; show.hitFlash = show.levelFlash = show.evolveFlash = 0; show.bombs = 0; show.shieldMax = 0;
  static const uint8_t DEMO[8] = {MOD_PULSE, MOD_PULSE, MOD_RAIL, MOD_NOVA, MOD_HUNTER, MOD_HUNTER, MOD_BEAM, MOD_BEAM};
  for (int i = 0; i < 8; i++) { show.hp[i] = Hardpoint(); show.hp[i].mod = DEMO[i]; show.hp[i].level = 10; show.hp[i].flash = 0; }
  float bob = sinf(t * 0.002f) * 3.f;
  show.x = 160; show.y = 128 + bob;
  for (int i = 0; i < VG_TRAIL; i++) { show.trailX[i] = 160; show.trailY[i] = 128 + bob; }
  gfx::glow(sf, 160, 132 + bob, 60, 40, 0.0f, 0.18f, 0.12f);
  drawShipAt(sf, show, 160, 128 + bob, s.prof.livery, 256, true);
  gfx::text(sf, F_TITLE, 160, 34, "VOIDGUNNER", C_LIME, 1);
  gfx::text(sf, F_SMALL, 160, 64, "Basalt Softworks", C_TEAL, 1);
  char buf[48];
  if (s.prof.bestLayer) snprintf(buf, sizeof(buf), "BEST %lu   SUB-SPACE %u", (unsigned long)(s.prof.bestScore > s.hiScore ? s.prof.bestScore : s.hiScore), s.prof.bestLayer);
  else snprintf(buf, sizeof(buf), "BEST %lu", (unsigned long)(s.prof.bestScore > s.hiScore ? s.prof.bestScore : s.hiScore));
  gfx::text(sf, F_SMALL, 160, 80, buf, C_DIM, 1);
  bool blink = (t / 600) % 2;
  pill(sf, 24, 186, 124, 30, "LAUNCH", C_LIME, blink);
  pill(sf, 172, 186, 124, 30, "HANGAR", C_CYAN, false);
  gfx::text(sf, F_SMALL, 86, 220, "A", C_DIM, 1);
  gfx::text(sf, F_SMALL, 234, 220, "C", C_DIM, 1);
}

// ---------------------------------------------------------------- hangar
static void signalBar(Surface &sf, int x, int y, int w, float from, float to, uint32_t t) {
  gfx::roundRectLine(sf, x, y, w, 8, 3, C_TEAL, 200);
  int fw = (int)((w - 4) * clampf(from, 0, 1)), tw = (int)((w - 4) * clampf(to, 0, 1));
  gfx::fillA(sf, x + 2, y + 2, fw, 4, C_TEAL, 230);
  if (tw > fw) gfx::fillA(sf, x + 2 + fw, y + 2, tw - fw, 4, C_LIME, 240);
  int gx = x + 2 + tw;   // the live edge breathes
  gfx::glow(sf, (float)gx, y + 4.f, 4, 4, 0.2f, 0.5f + 0.3f * sinf(t * 0.01f), 0.2f);
}

void VgRenderer::drawHangar(Surface &sf, const GameSnap &s) {
  gfx::vgrad(sf, 0, sf.y0, SCR_W, sf.h, pack565(1, 4, 5), pack565(1, 2, 2));
  // bay floor grid in perspective
  for (int k = 0; k < 9; k++) { float y = 150 + k * k * 1.2f; line(sf, 0, y, 205, y, C_TEAL, 40); }
  for (int k = -6; k <= 6; k++) line(sf, 106 + k * 6, 150, 106 + k * 26, 240, C_TEAL, 35);
  gfx::glow(sf, 106, 150, 70, 26, 0.0f, 0.2f, 0.15f);
  int lv = s.prof.livery;
  char buf[64];
  // the one visible goal: the next launch hardpoint
  int nSock = s.prof.sockets;
  if (nSock < VG_HP_SLOTS) {
    gfx::text(sf, F_SMALL, 8, 6, "HARDPOINT SIGNAL", C_DIM, 0);
    signalBar(sf, 8, 18, 186, s.signalFrac, s.signalFrac, t);
  } else gfx::text(sf, F_SMALL, 8, 6, "ALL HARDPOINTS ONLINE", C_GOLD, 0);
  // pylons to unlocked outer sockets
  int cx = 106, cy = 124;
  for (int sd = -1; sd <= 1; sd += 2) {
    if (nSock > 4) line(sf, cx + sd * 22, cy + 14, cx + sd * 66, cy + 18, C_GREY, 220, 0, 0, 3);
    if (nSock > 6) line(sf, cx + sd * 66, cy + 18, cx + sd * 90, cy - 6, C_GREY, 200, 0, 0, 3);
  }
  blitSpriteEx(sf, SPR_PLUME_L, cx, cy + 46 + ((t / 60) % 2) * 2, 200, 0, 0, 1, 2);
  blitSkin(sf, SKN_SHIP_S1, cx, cy, 256, 0, 0, 3);
  // sockets
  for (int sl = 0; sl < VG_HP_SLOTS; sl++) {
    int x, y; vgHangarSocket(sl, x, y);
    bool open = sl < nSock, sel = sl == s.hangarSel;
    uint8_t m = s.prof.loadout[sl];
    if (open && m) hardpointGlyph(sf, m, (float)x, (float)y, 256, lv, t, 2);
    float pr = sel ? 12.f + sinf(t * 0.01f) : 11.f;
    ringLine(sf, (float)x, (float)y, pr, open ? (sel ? C_GOLD : C_LIME) : C_GREY, open ? 230 : 120);
    if (sel) ringLine(sf, (float)x, (float)y, pr + 1, C_GOLD, 160);
    if (!open) {   // padlock
      gfx::fillA(sf, x - 3, y - 1, 7, 5, C_GREY, 200);
      ringLine(sf, (float)x, (float)y - 2, 2.5f, C_GREY, 200);
    }
  }
  // livery panel
  const SkinDef &sk = skinGet(lv);
  uint16_t rc = skinRarityColor(sk.rarity);
  gfx::roundRect(sf, 210, VG_HANGAR_LIV_Y0, 106, VG_HANGAR_LIV_Y1 - VG_HANGAR_LIV_Y0, 5, C_DARK, 210);
  gfx::roundRectLine(sf, 210, VG_HANGAR_LIV_Y0, 106, VG_HANGAR_LIV_Y1 - VG_HANGAR_LIV_Y0, 5, rc, 200);
  if (sk.rarity >= RA_EPIC) gfx::glow(sf, 263, VG_HANGAR_LIV_Y0 + 22, 50, 12, 0.08f, 0.06f, 0.1f);
  gfx::text(sf, F_SMALL, 263, VG_HANGAR_LIV_Y0 + 4, "LIVERY", C_DIM, 1);
  bool big = gfx::textWidth(F_UI, sk.name) <= 84;
  gfx::text(sf, big ? F_UI : F_SMALL, 263, VG_HANGAR_LIV_Y0 + (big ? 15 : 18), sk.name, rc, 1);
  gfx::text(sf, F_SMALL, 263, VG_HANGAR_LIV_Y0 + 30, skinRarityName(sk.rarity), rc, 1);
  gfx::text(sf, F_UI, 213, VG_HANGAR_LIV_Y0 + 24, "<", C_LIME, 0);
  gfx::text(sf, F_UI, 309, VG_HANGAR_LIV_Y0 + 24, ">", C_LIME, 0);
  int nOwn = 0, nb = skinBuiltinCount();
  for (int l = 0; l < nb && l < VG_PROF_LIVERIES; l++) if (s.prof.livBits[l >> 3] & (1u << (l & 7))) nOwn++;
  int nMod = skinCount() - nb;
  if (nMod) snprintf(buf, sizeof(buf), "%d/%d  +%d CUSTOM", nOwn, nb, nMod);
  else snprintf(buf, sizeof(buf), "%d/%d COLLECTED", nOwn, nb);
  gfx::text(sf, F_SMALL, 263, VG_HANGAR_LIV_Y0 + 42, buf, C_DIM, 1);
  // selected socket info
  static const char *SLOT[VG_HP_SLOTS] = {"LEFT WING", "RIGHT WING", "NOSE", "CORE", "LEFT OUTRIGGER", "RIGHT OUTRIGGER", "LEFT WINGTIP", "RIGHT WINGTIP"};
  int sel = s.hangarSel;
  gfx::text(sf, F_SMALL, 263, 100, SLOT[sel], C_DIM, 1);
  if (sel < nSock) {
    uint8_t m = s.prof.loadout[sel];
    gfx::text(sf, F_UI, 263, 112, m ? VG_MOD_NAME[m] : "EMPTY", m ? C_LIME : C_GREY, 1);
    gfx::text(sf, F_SMALL, 263, 130, VG_MOD_DESC[m], C_DIM, 1);
    if (m) {
      snprintf(buf, sizeof(buf), "START LV %d", s.prof.startLv[m] ? s.prof.startLv[m] : 1);
      gfx::text(sf, F_SMALL, 263, 143, buf, C_TEAL, 1);
      // proficiency: ten pips, the next one filling
      uint32_t xp = s.prof.prof[m];
      int tier = Game::profTier(xp);
      float part = 0;
      if (tier < 10) { uint32_t a = Game::profTierXp((uint8_t)tier), b = Game::profTierXp((uint8_t)(tier + 1)); part = (float)(xp - a) / (float)(b - a); }
      gfx::text(sf, F_SMALL, 263, 156, "PROFICIENCY", tier ? C_CYAN : C_DIM, 1);
      for (int k = 0; k < 10; k++) {
        int px = 222 + k * 8, py = 168;
        gfx::roundRectLine(sf, px, py, 6, 6, 2, C_TEAL, 180);
        if (k < tier) gfx::fillA(sf, px + 1, py + 1, 4, 4, C_CYAN, 240);
        else if (k == tier) gfx::fillA(sf, px + 1, py + 5 - (int)(4 * part), 4, (int)(4 * part), C_TEAL, 220);
      }
    }
  } else {
    gfx::text(sf, F_UI, 263, 112, "LOCKED", C_GREY, 1);
    gfx::text(sf, F_SMALL, 263, 130, "KEEP FLYING", C_DIM, 1);
  }
  // the bay: only what you've earned
  int n = 0; buf[0] = 0;
  auto add = [&](const char *lab, int v) { if (v > 0) n += snprintf(buf + n, sizeof(buf) - n, n ? "  %s %d" : "%s %d", lab, v); };
  add("SHIELD", s.prof.shieldGen); add("ARMOR", s.prof.plating); add("DRONE", s.prof.drones);
  add("WING", s.prof.wingmen); add("BOMB", s.prof.bombs ? 1 + s.prof.bombs : 0);
  if (n) gfx::text(sf, F_SMALL, 160, 184, buf, C_TEAL, 1);
  pill(sf, VG_HANGAR_BACK_X0, VG_HANGAR_BTN_Y0, VG_HANGAR_BACK_X1 - VG_HANGAR_BACK_X0, 26, "BACK", C_CYAN, false);
  pill(sf, VG_HANGAR_LAUNCH_X0, VG_HANGAR_BTN_Y0, VG_HANGAR_LAUNCH_X1 - VG_HANGAR_LAUNCH_X0, 26, "LAUNCH", C_LIME, (t / 600) % 2);
  gfx::text(sf, F_SMALL, 160, 198, "TAP A SOCKET, TAP AGAIN TO SWAP", C_TEAL, 1);
}

void VgRenderer::drawOver(Surface &sf, const GameSnap &s) {
  gfx::dim(sf, 0, sf.y0, SCR_W, sf.h, 190);
  char buf[72];
  if (s.award.n) {   // a quiet panel so the drops read over a busy battlefield
    int h = 6 + (s.award.n + (s.award.extra ? 1 : 0)) * 12;
    gfx::roundRect(sf, 50, 138, 220, h, 5, C_DARK, 200);
  }
  gfx::text(sf, F_TITLE, 160, 26, "HULL LOST", C_LIME, 1);
  snprintf(buf, sizeof(buf), "%lu", (unsigned long)s.score);
  gfx::text(sf, F_UI, 160, 58, buf, C_ICE, 1);
  if (s.layer) snprintf(buf, sizeof(buf), "SUB-SPACE %u   SECTOR %u   PILOT LV %u", s.layer, s.stats.sectors, s.ship.level);
  else snprintf(buf, sizeof(buf), "SECTOR %u   PILOT LV %u   KILLS %lu", s.stats.sectors, s.ship.level, (unsigned long)s.stats.kills);
  gfx::text(sf, F_SMALL, 160, 80, buf, s.layer ? C_CYAN : C_DIM, 1);
  snprintf(buf, sizeof(buf), "SALVAGE +%lu", (unsigned long)s.award.salvage);
  gfx::text(sf, F_UI, 160, 96, buf, C_TEAL, 1);
  if (s.prof.sockets < VG_HP_SLOTS || s.award.signalFrom < 1.f) {
    signalBar(sf, 90, 116, 140, s.award.signalFrom > s.award.signalTo ? 0.f : s.award.signalFrom, s.award.signalTo, t);
    gfx::text(sf, F_SMALL, 160, 127, "HARDPOINT SIGNAL", C_DIM, 1);
  }
  for (int i = 0; i < s.award.n; i++) {
    int y = 142 + i * 12;
    uint8_t k = s.award.kind[i];
    uint16_t c = k == AW_HARDPOINT ? C_GOLD : k == AW_HANGAR ? C_LIME : k == AW_LIVERY ? skinRarityColor(s.award.rarity[i]) : C_CYAN;
    if (k == AW_HARDPOINT) gfx::glow(sf, 160, y + 5, 80, 7, 0.2f, 0.16f, 0.0f);
    else if (k == AW_HANGAR) gfx::glow(sf, 160, y + 5, 70, 6, 0.04f, 0.12f, 0.03f);
    gfx::text(sf, F_SMALL, 160, y, s.award.line[i], c, 1);
  }
  if (s.award.extra) {
    snprintf(buf, sizeof(buf), "+%u MORE", s.award.extra);
    gfx::text(sf, F_SMALL, 160, 142 + s.award.n * 12, buf, C_DIM, 1);
  }
  gfx::text(sf, F_SMALL, 160, 229, "tap or button", C_DIM, 1);
}

void VgRenderer::strip(Surface &sf, const GameSnap &s) {
  switch (s.scene) {
    case VG_TITLE: drawTitle(sf, s); break;
    case VG_HANGAR: drawHangar(sf, s); break;
    default:
      drawPlay(sf, s);
      if (s.scene == VG_PAUSE) {
        gfx::dim(sf, 0, sf.y0, SCR_W, sf.h, 140);
        gfx::text(sf, F_TITLE, 160, 90, "PAUSED", C_ICE, 1);
        gfx::text(sf, F_SMALL, 160, 124, "B resume    C abandon run", C_DIM, 1);
      }
      if (s.scene == VG_OVER) drawOver(sf, s);
      break;
  }
  if (s.prof.fps) {
    char b[12]; snprintf(b, sizeof(b), "%d", (int)(fps + 0.5f));
    gfx::text(sf, F_SMALL, 314, 3, b, C_AMBER, 2);
  }
}
