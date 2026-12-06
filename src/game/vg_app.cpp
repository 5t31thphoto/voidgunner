// VoidGunner app shell + renderer.
// Zero-HUD: apart from the score, everything the player needs is drawn on the ship and in
// the world — hull damage, shield bubble, overdrive core glow and plume, mounted modules,
// quest rings, conduits, sirens, tethers.
#include "vg_app.h"
#include "sprites_draw.h"
#include "../engine/plat.h"
#include <string.h>
#include <stdio.h>

static const uint16_t C_ICE = 0xF7FF;
static const uint16_t C_DIM = 0x9535;
static const uint16_t C_LIME = 0x87E4;
static const uint16_t C_GREEN = 0x07E0;
static const uint16_t C_TEAL = 0x0410 | 0x0010;
static const uint16_t C_CYAN = 0x07FF;
static const uint16_t C_PLUM = 0xA817;
static const uint16_t C_RED = 0xF800;
static const uint16_t C_AMBER = 0xFD20;
static const uint16_t C_DARK = 0x18C3;
static const uint16_t C_MAGENTA = 0xF81F;

static VgApp *gApp = nullptr;

// ================================================================ app
void VgApp::init() {
  gApp = this;
  synth.init(SYNTH_RATE);
  synth.chipNotes = true;   // jingles + chimes as arcade pulse leads
  Settings st;
  if (plat::loadBlob("vg_settings", &st, sizeof(st)) && st.vol <= 10 && st.hap <= 10) settings = st;
  uint32_t h = 0;
  if (plat::loadBlob("vg_hiscore", &h, sizeof(h))) savedHi = h;
  plat::setVolume((uint8_t)(settings.vol * 25));
  hap.strength = settings.hap / 10.0f;
  synth.master = 0.85f;
  game.init();
  game.hiScore = savedHi;
  game.runSeed ^= plat::ms() * 2654435761u;   // device: different every boot; host: fixed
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
  // a fresh touch on the title / game-over screen counts as a press
  static bool prevTouch = false;
  if (gin.hasTouch && !prevTouch && game.scene == VG_OVER) gin.btnBEdge = true;
  prevTouch = gin.hasTouch;
  prev = in;
  game.input(gin);
}

void VgApp::step(float dt) {
  nowMs += (uint32_t)(dt * 1000.f);
  game.step(dt);
  if (game.hiScore > savedHi) {
    savedHi = game.hiScore;
    plat::saveBlob("vg_hiscore", &savedHi, sizeof(savedHi));
  }
}

void VgApp::snapshot(GameSnap &s) { game.snapshot(s); }

// ================================================================ renderer
void VgRenderer::begin(const GameSnap &s, float dt) {
  t += (uint32_t)(dt * 1000.f);
  if (s.shake > 0.01f) {
    float m = s.shake * 3.f;
    ox = (int)(sinf(t * 0.091f) * m); oy = (int)(cosf(t * 0.077f) * m);
  } else { ox = oy = 0; }
}

static uint16_t biomeTop(uint8_t b) { return b == BI_PLUM ? pack565(4, 0, 5) : b == BI_HIVE ? pack565(1, 5, 1) : pack565(0, 4, 5); }
static uint16_t biomeBot(uint8_t b) { return b == BI_PLUM ? pack565(2, 1, 3) : b == BI_HIVE ? pack565(1, 2, 1) : pack565(1, 2, 3); }
static uint16_t biomeCol(uint8_t b) { return b == BI_PLUM ? C_PLUM : b == BI_HIVE ? C_LIME : C_CYAN; }

void VgRenderer::strip(Surface &sf, const GameSnap &s) {
  if (s.scene == VG_TITLE) { drawTitle(sf, s); return; }
  drawPlay(sf, s);
  if (s.scene == VG_PAUSE) {
    gfx::dim(sf, 0, sf.y0, SCR_W, sf.h, 140);
    gfx::text(sf, F_TITLE, 160, 96, "PAUSED", C_ICE, 1);
    gfx::text(sf, F_SMALL, 160, 128, "B resume", C_DIM, 1);
  }
  if (s.scene == VG_OVER) {
    gfx::dim(sf, 0, sf.y0, SCR_W, sf.h, 150);
    char buf[72];
    gfx::text(sf, F_TITLE, 160, 62, "HULL LOST", C_LIME, 1);
    snprintf(buf, sizeof(buf), "%lu", (unsigned long)s.score);
    gfx::text(sf, F_UI, 160, 100, buf, C_ICE, 1);
    snprintf(buf, sizeof(buf), "sectors %u   kills %lu   quests %u/%u", s.stats.sectors, (unsigned long)s.stats.kills,
             s.stats.questsWon, s.stats.questsWon + s.stats.questsLost);
    gfx::text(sf, F_SMALL, 160, 128, buf, C_DIM, 1);
    snprintf(buf, sizeof(buf), "best %lu", (unsigned long)s.hiScore);
    gfx::text(sf, F_SMALL, 160, 146, buf, C_TEAL, 1);
    gfx::text(sf, F_SMALL, 160, 176, "tap or button", C_DIM, 1);
  }
}

void VgRenderer::drawBackdrop(Surface &sf, const GameSnap &s) {
  // biome tint: the colour of space tells you where the route went (2x2 dithered ramp,
  // computed per row so strips join seamlessly)
  int r0, g0, b0, r1, g1, b1;
  unpack565(biomeTop(s.biome), r0, g0, b0); unpack565(biomeBot(s.biome), r1, g1, b1);
  static const uint8_t BAY[4] = {0, 2, 3, 1};
  for (int y = sf.y0; y < sf.y0 + sf.h; y++) {
    float k = y / 239.f;
    int fr = (int)((r0 + (r1 - r0) * k) * 4), fg = (int)((g0 + (g1 - g0) * k) * 4), fb = (int)((b0 + (b1 - b0) * k) * 4);
    uint16_t *row = sf.px + (y - sf.y0) * SCR_W;
    for (int x = 0; x < SCR_W; x++) {
      int th = BAY[(x & 1) | ((y & 1) << 1)];
      row[x] = pack565((fr + th) >> 2, (fg + th) >> 2, (fb + th) >> 2);
    }
  }
  if (s.bombFlash > 0) gfx::fillA(sf, 0, sf.y0, SCR_W, sf.h, 0xFFFF, (int)(s.bombFlash * 110));
}

void VgRenderer::drawStars(Surface &sf, const GameSnap &s) {
  float sp = s.scene == VG_PLAY ? s.scroll.speed : 40.f;
  uint16_t tint = biomeCol(s.biome);
  for (int i = 0; i < VG_MAX_STARS; i++) {
    const Star &st = s.stars[i];
    int x = (int)st.x + ox, y = (int)st.y + oy;
    float len = st.z * sp * 0.035f;
    int br = 6 + (int)(st.z * 24);
    uint16_t c = pack565(br / 2 + 2, br + 4, br);
    if (len > 2.5f) {
      // warp streaks
      line(sf, (float)x, (float)y - len, (float)x, (float)y, (i % 5 == 0) ? tint : c, 200);
    } else {
      if (y < sf.y0 - 1 || y > sf.y0 + sf.h) continue;
      plot(sf, x, y, c);
      if (st.z > 0.8f) plot(sf, x + 1, y, c, 160);
    }
  }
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

// ---------------------------------------------------------------- enemies & bosses
void VgRenderer::drawEnemies(Surface &sf, const GameSnap &s) {
  // world objects first (they are "below" the ships)
  for (int pass = 0; pass < 2; pass++)
    for (int i = 0; i < s.nEnemy; i++) {
      const Enemy &e = s.enemies[i];
      if ((pass == 0) != e.world) continue;
      if (i == s.bossIdx) continue;
      int fl = e.flash > 0.5f ? 200 : 0;
      if (e.kind == EK_BOUNTY) fl = fl ? fl : 70;   // bounty hunters wear plum
      blitSprite(sf, e.spr, e.x + ox, e.y + oy, 256, fl, e.kind == EK_BOUNTY && e.flash <= 0.5f ? C_PLUM : 0xFFFF);
      if (e.kind == EK_MINE && e.phase == 1 && (t / 70) % 2) gfx::glow(sf, e.x + ox, e.y + oy, 12, 12, 0.8f, 0.1f, 0.6f);
    }
  if (s.bossIdx < 0) return;
  const Enemy &b = s.enemies[s.bossIdx];
  float bx = b.x + ox, by = b.y + oy;
  float pct = b.hp / (float)b.maxHp;
  blitSprite(sf, b.spr, bx, by, 256, b.flash > 0.5f ? 90 : 0);
  for (int k = 0; k < s.nParts; k++) {
    const BossPart &p = s.parts[k];
    float px = bx + p.ox, py = by + p.oy;
    if (!p.alive) {
      // torn-off clamp: scorched socket
      gfx::circle(sf, px, py, p.r, C_DARK, 220);
      gfx::glow(sf, px, py, p.r, p.r, 0.5f, 0.15f, 0.0f);
    } else if (p.flash > 0.4f) {
      gfx::circle(sf, px, py, p.r * 0.8f, 0xFFFF, 120);
    } else if (p.hp < p.maxHp / 3 || (p.maxHp < 0 && p.hp < -p.maxHp / 3)) {
      if ((t / 120) % 2) gfx::glow(sf, px, py, p.r, p.r, 0.6f, 0.2f, 0.0f);
    }
  }
  float cy = (b.kind == EK_BOSS1) ? by + 3 : by - 22;
  if (!s.bossCoreOpen) {
    blitSprite(sf, SPR_SHIELD_BUB, bx, cy, 120);   // core still clamped behind a hex shield
  } else {
    float k = 0.4f + (1.f - pct) * 0.6f;
    float pulse = 0.6f + 0.4f * sinf(t * (0.006f + (1.f - pct) * 0.02f));
    if (b.flash > 0.3f) pulse = 1.f;
    gfx::glow(sf, bx, cy, 18, 18, 0.85f * k * pulse, 0.05f, 0.65f * k * pulse);   // hostile core: magenta
  }
}

// ---------------------------------------------------------------- the player ship as its own HUD
void VgRenderer::drawShip(Surface &sf, const GameSnap &s) {
  const Ship &sh = s.ship;
  if (!sh.alive) return;
  float x = sh.x + ox, y = sh.y + oy;
  static const int8_t ENG[3][3][2] = {{{0, 13}, {0, 13}, {0, 13}}, {{-4, 14}, {4, 14}, {4, 14}}, {{-5, 18}, {0, 19}, {5, 18}}};
  int nEng = sh.stage + 1;
  // thruster plume grows with the overdrive meter; full = flickering long burn
  bool od = sh.odActive > 0;
  float meter = sh.overdrive;
  int pl = od ? SPR_PLUME_L : (meter > 0.35f ? SPR_PLUME_S : -1);
  if (pl >= 0) {
    for (int k = 0; k < nEng; k++) {
      float jitter = ((t / 50 + k) % 3) * 1.f;
      int a = od ? 230 : (int)(90 + 140 * meter);
      blitSprite(sf, pl, x + ENG[sh.stage][k][0], y + ENG[sh.stage][k][1] + 7 + jitter, a);
    }
  }
  int alpha = 256;
  if (sh.invuln > 0 && ((int)(sh.invuln * 14) & 1)) alpha = 110;
  float hp = sh.hull / sh.hullMax;
  int fl = 0; uint16_t tint = 0xFFFF;
  if (sh.hitFlash > 0) { fl = (int)(sh.hitFlash * 200); tint = C_RED; }
  else if (hp < 0.3f && (t / 160) % 2) { fl = 70; tint = C_RED; }   // critical hull flicker
  if (sh.evolveFlash > 0) { fl = (int)(sh.evolveFlash * 220); tint = C_LIME; }
  int hullSpr = sh.stage >= 2 ? SPR_SHIP_S3 : (sh.stage == 1 ? SPR_SHIP_S2 : SPR_SHIP_S1);
  blitSprite(sf, hullSpr, x, y, alpha, fl, tint);

  // mounted modules: their glow says the tier
  static const int8_t P[3][4][2] = {{{-9, 4}, {9, 4}, {0, -11}, {0, 8}}, {{-13, 3}, {13, 3}, {0, -13}, {0, 9}}, {{-16, 1}, {16, 1}, {0, -16}, {0, 11}}};
  static const int MSPR[MOD_COUNT] = {-1, SPR_HP_PULSE, SPR_HP_RAIL, SPR_HP_SCATTER, SPR_HP_HUNTER, SPR_HP_AEGIS, SPR_HP_TRACTOR};
  int nSlots = 2 + sh.stage;
  for (int i = 0; i < nSlots; i++) {
    const Hardpoint &h = sh.hp[i];
    if (h.mod == MOD_NONE) continue;
    float mx = x + P[sh.stage][i][0], my = y + P[sh.stage][i][1];
    if (h.tier >= 2) gfx::glow(sf, mx, my, 4.f + h.tier * 2, 5.f + h.tier * 2, 0.05f * h.tier, 0.25f * h.tier, 0.12f * h.tier);
    blitSprite(sf, MSPR[h.mod], mx, my, alpha, h.flash > 0 ? (int)(h.flash * 230) : 0);
  }
  // overdrive core: glows with the meter, pulses white when ready, blazes when lit
  float cx = x, cy = y + (sh.stage == 2 ? 2 : 1);
  if (od) gfx::glow(sf, cx, cy, 11, 11, 0.7f, 0.9f, 0.7f);
  else if (meter >= 1.f) { float p = 0.5f + 0.5f * sinf(t * 0.015f); gfx::glow(sf, cx, cy, 9, 9, 0.5f * p, 0.8f * p, 0.6f * p); }
  else if (meter > 0.05f) gfx::glow(sf, cx, cy, 4 + meter * 5, 4 + meter * 5, 0.0f, 0.6f * meter, 0.25f * meter);
  // bomb rack: lime lights on the belly
  for (int b = 0; b < sh.bombs; b++) {
    float bx = cx + (b - (sh.bombs - 1) * 0.5f) * 4.f, by = cy + 6;
    plot(sf, (int)bx, (int)by, C_LIME); plot(sf, (int)bx + 1, (int)by, C_LIME, 150);
  }
  // hex shield bubble: opacity = charge
  if (sh.shieldMax > 0 && sh.shield >= 1.f) {
    int a = (int)(50 + 130 * sh.shield / sh.shieldMax);
    if (sh.shield < sh.shieldMax && (t / 200) % 3 == 0) a -= 30;
    blitSprite(sf, SPR_SHIELD_BUB, x, y, a);
  }
}

void VgRenderer::drawVfx(Surface &sf, const GameSnap &s) {
  for (int i = 0; i < s.nVfx; i++) {
    const Vfx &v = s.vfx[i];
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
    }
  }
}

void VgRenderer::drawPlay(Surface &sf, const GameSnap &s) {
  drawBackdrop(sf, s);
  drawStars(sf, s);
  drawSetPiece(sf, s);
  drawQuest(sf, s);
  for (int i = 0; i < s.nPickup; i++) {
    const Pickup &p = s.pickups[i];
    float x = p.x + ox, y = p.y + oy + sinf(p.bob) * 1.5f;
    int spr = SPR_PK_CREDIT;
    switch (p.kind) {
      case PU_MODULE: {
        static const int K[MOD_COUNT] = {SPR_PK_PULSE, SPR_PK_PULSE, SPR_PK_RAIL, SPR_PK_SCATTER, SPR_PK_HUNTER, SPR_PK_AEGIS, SPR_PK_TRACTOR};
        spr = K[p.mod];
        if (p.tier >= 2) gfx::glow(sf, x, y, 12, 10, 0.2f, 0.6f, 0.3f);
        break;
      }
      case PU_XP: spr = p.tier == 0 ? SPR_PK_XP_S : (p.tier == 1 ? SPR_PK_XP_M : SPR_PK_XP_L); break;
      case PU_REPAIR: spr = SPR_PK_REPAIR; break;
      case PU_BOMB: spr = SPR_PK_BOMB; break;
      case PU_CREDIT: spr = SPR_PK_CREDIT; break;
      case PU_SCRAP: spr = (i % 3 == 0) ? SPR_SCRAP_0 : (i % 3 == 1 ? SPR_SCRAP_1 : SPR_SCRAP_2); break;
    }
    // an ejected module blinks while it can be re-caught
    int a = (p.cooldown > 0 || (p.life < 2.5f && (t / 90) % 2)) ? 130 : 256;
    // friend/foe language: everything you collect wears a pulsing lime halo
    float pulse = 0.5f + 0.5f * sinf(t * 0.008f + i);
    const SpriteRec &rr = SPRITES[spr];
    float hr = (rr.w > rr.h ? rr.w : rr.h) * 0.5f + 2.5f + pulse * 1.5f;
    ringLine(sf, x, y, hr, C_LIME, (int)(70 + 90 * pulse));
    blitSprite(sf, spr, x, y, a);
  }
  drawEnemies(sf, s);
  for (int i = 0; i < s.nProj; i++) {
    const Projectile &p = s.projs[i];
    if (p.owner == PO_PLAYER) blitSprite(sf, p.spr, p.x + ox, p.y + oy, p.spr == SPR_SHOT_SCATTER ? 170 : 256);
  }
  for (int k = 0; k < VG_MAX_ALLY; k++)
    if (s.allies[k].alive) blitSprite(sf, SPR_ESCORT_A, s.allies[k].x + ox, s.allies[k].y + oy);
  drawShip(sf, s);
  // enemy fire on top of everything so it always reads
  for (int i = 0; i < s.nProj; i++) {
    const Projectile &p = s.projs[i];
    if (p.owner == PO_ENEMY) blitSprite(sf, p.spr, p.x + ox, p.y + oy);
  }
  drawVfx(sf, s);
  if (s.scene == VG_PLAY && s.toastT > 0 && s.toast[0]) {
    // minimal toast: a dark pill under the top edge, colour = good (lime) / danger (magenta) / route (cyan)
    float a = fminf(1.f, fminf(s.toastT / 0.35f, 1.f));
    int w = gfx::textWidth(F_SMALL, s.toast) + 16;
    int x0 = 160 - w / 2, y0 = 16;
    uint16_t c = s.toastCol == TC_DANGER ? C_MAGENTA : (s.toastCol == TC_ROUTE ? C_CYAN : C_LIME);
    gfx::roundRect(sf, x0, y0, w, 15, 4, C_DARK, (int)(200 * a));
    gfx::roundRectLine(sf, x0, y0, w, 15, 4, c, (int)(200 * a));
    gfx::text(sf, F_SMALL, 160, y0 + 3, s.toast, c, 1, (int)(255 * a));
  }
  if (s.scene == VG_PLAY || s.scene == VG_PAUSE) {
    char buf[16];
    snprintf(buf, sizeof(buf), "%lu", (unsigned long)s.score);
    gfx::text(sf, F_SMALL, 5, 3, buf, C_ICE, 0, 170);
  }
}

void VgRenderer::drawTitle(Surface &sf, const GameSnap &s) {
  gfx::vgrad(sf, 0, sf.y0, SCR_W, sf.h, pack565(0, 3, 4), pack565(2, 1, 3));
  drawStars(sf, s);
  float bob = sinf(t * 0.002f) * 3.f;
  gfx::glow(sf, 160, 150 + bob, 40, 30, 0.0f, 0.25f, 0.15f);
  blitSprite(sf, SPR_SHIP_S3, 160, 150 + bob);
  blitSprite(sf, SPR_PLUME_L, 155, 177 + bob + (t / 60) % 2, 200);
  blitSprite(sf, SPR_PLUME_L, 165, 177 + bob + (t / 70) % 2, 200);
  gfx::text(sf, F_TITLE, 160, 46, "VOIDGUNNER", C_LIME, 1);
  gfx::text(sf, F_SMALL, 160, 80, "Basalt Softworks", C_TEAL, 1);
  if ((t / 600) % 2) gfx::text(sf, F_UI, 160, 204, "touch to launch", C_ICE, 1);
  gfx::text(sf, F_SMALL, 160, 226, "drag fly  A overdrive  C bomb  B pause", C_DIM, 1);
  if (s.hiScore) {
    char buf[24]; snprintf(buf, sizeof(buf), "best %lu", (unsigned long)s.hiScore);
    gfx::text(sf, F_SMALL, 160, 100, buf, C_DIM, 1);
  }
}
