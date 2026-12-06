// VOIDGUNNER — core loop, player ship controller, combat, collisions
#include "game.h"
#include "../engine/audio.h"
#include <string.h>
#include <stdio.h>
#include <stdarg.h>

static const float XP_STAGE[3] = {26, 85, 1e9f};
static const float HULL_BY_STAGE[3] = {8, 11, 14};

// ================================================================ lifecycle
static const char *MOD_NAME[MOD_COUNT] = {"", "PULSE", "RAIL", "SCATTER", "HUNTER", "AEGIS", "TRACTOR"};
static const char *TIER_NAME[4] = {"", "I", "II", "III"};

void Game::init() {
  rng.s = 0xA5F00DU;
  memset(seenCount, 0, sizeof(seenCount));
  toastMsg[0] = 0;
  for (int i = 0; i < VG_MAX_STARS; i++) {
    stars[i].x = rng.range(0, 320);
    stars[i].y = rng.range(0, 240);
    stars[i].z = rng.range(0.15f, 1.0f);
  }
  scene = VG_TITLE;
  resetRun();
}

void Game::resetRun() {
  rng.s = runSeed ? runSeed : 0xA5F00DU;
  runSeed = runSeed * 1664525u + 1013904223u;   // next run differs
  ship = Ship();
  for (int i = 0; i < VG_HP_SLOTS; i++) ship.hp[i] = Hardpoint();
  score = 0;
  stats = GameStats();
  combo = 0; comboTimer = 0; shake = 0; bombFlash = 0; overTimer = 0; time = 0;
  toastT = 0; lastStand = true; rescueCD = 20.f; lastModuleT = 0;
  for (int i = 0; i < VG_MAX_PROJ; i++) projs[i] = Projectile();
  for (int i = 0; i < VG_MAX_ENEMY; i++) enemies[i] = Enemy();
  for (int i = 0; i < VG_MAX_PICKUP; i++) pickups[i] = Pickup();
  for (int i = 0; i < VG_MAX_VFX; i++) vfx[i] = Vfx();
  for (int i = 0; i < VG_MAX_ALLY; i++) allies[i] = Ally();
  for (int i = 0; i < VG_MAX_PART; i++) parts[i] = BossPart();
  nParts = 0; bossIdx = -1; bossCoreOpen = false;
  sp = SetPiece();
  quest = Quest();
  scroll = ScrollCtl();
  scroll.speed = scroll.base;
  dir = Director();
  for (int i = 0; i < TAG_COUNT; i++) dir.tags[i] = 0;
  dir.biome = BI_DRIFT;
  // the run opens with a pulse cannon already on the left wing
  ship.hp[SLOT_LWING].mod = MOD_PULSE; ship.hp[SLOT_LWING].tier = 1; ship.hp[SLOT_LWING].order = ship.mountSeq++;
  recalcShip();
  ship.hull = ship.hullMax;
  planSector();
}

void Game::input(const VgInput &in) {
  pin = in;
  if (scene == VG_TITLE && (in.btnAEdge || in.btnBEdge || in.btnCEdge || in.hasTouch)) {
    resetRun(); scene = VG_PLAY;
    sound(S_JINGLE_START, 0.55f);
    log("run start seed=%08x", (unsigned)rng.s);
  } else if (scene == VG_PLAY && in.btnBEdge) {
    scene = VG_PAUSE;
  } else if (scene == VG_PAUSE && in.btnBEdge) {
    scene = VG_PLAY;
  } else if (scene == VG_OVER && overTimer <= 0 && (in.btnAEdge || in.btnBEdge || in.btnCEdge)) {
    scene = VG_TITLE;
  }
}

void Game::step(float dt) {
  if (scene == VG_OVER) { if (overTimer > 0) overTimer -= dt; stepStars(dt * 0.3f); stepVfx(dt); return; }
  if (scene != VG_PLAY) { stepStars(dt * 0.3f); return; }
  time += dt;
  if (comboTimer > 0) { comboTimer -= dt; if (comboTimer <= 0) combo = 0; }
  if (shake > 0) shake = fmaxf(0, shake - dt * 8.f);
  if (toastT > 0) toastT -= dt;
  lifelines(dt);
  if (bombFlash > 0) bombFlash = fmaxf(0, bombFlash - dt * 2.5f);

  stepScroll(dt);
  stepStars(dt);
  stepShip(dt);
  fireWeapons(dt);
  stepProjectiles(dt);
  stepEnemies(dt);
  stepAllies(dt);
  stepPickups(dt);
  stepDirector(dt);
  questStep(dt);
  stepSetPiece(dt);
  bossStep(dt);
  stepTether(dt);
  stepVfx(dt);
  checkCollisions();

  if (!ship.alive) {
    overTimer -= dt;
    if (overTimer <= 0) {
      scene = VG_OVER; overTimer = 1.0f;
      if (score > hiScore) hiScore = score;
      sound(S_JINGLE_OVER, 0.65f);
      log("game over score=%u sectors=%u kills=%u quests=%u/%u", (unsigned)score, stats.sectors,
          (unsigned)stats.kills, stats.questsWon, stats.questsWon + stats.questsLost);
    }
  }
}

// ================================================================ helpers
void Game::toast(const char *msg, uint8_t col, float secs) {
  strncpy(toastMsg, msg, sizeof(toastMsg) - 1);
  toastMsg[sizeof(toastMsg) - 1] = 0;
  toastCol = col; toastT = secs;
}

bool Game::firstTimes(uint8_t key, uint8_t times) {
  if (key >= sizeof(seenCount)) return false;
  if (seenCount[key] >= times) return false;
  seenCount[key]++;
  return true;
}

int Game::enemyShots() const {
  int n = 0;
  for (int i = 0; i < VG_MAX_PROJ; i++) if (projs[i].alive && projs[i].owner == PO_ENEMY) n++;
  return n;
}

// a ring that wipes enemy fire and hits everything on screen (bomb, last stand, evolution)
void Game::shockwave(float x, float y, int dmg) {
  for (int i = 0; i < VG_MAX_PROJ; i++)
    if (projs[i].alive && projs[i].owner == PO_ENEMY) { spawnVfx(projs[i].x, projs[i].y, VFX_SPARK, 1); projs[i].alive = false; }
  if (dmg > 0) {
    for (int i = 0; i < VG_MAX_ENEMY; i++) {
      if (!enemies[i].alive || enemies[i].y < -10 || enemies[i].y > 250 || enemies[i].kind >= EK_BOSS1) continue;
      damageEnemy(i, dmg, enemies[i].x, enemies[i].y);
    }
    for (int k = 0; k < nParts; k++)
      if (parts[k].alive) { parts[k].hp -= (int16_t)(dmg * 3 / 4); parts[k].flash = 1; if (parts[k].hp <= 0) bossPartDestroyed(k); }
  }
  spawnVfx(x, y, VFX_RING, 160, 0, 0, 1);
  bombFlash = 1.f; shake = fmaxf(shake, 1.f);
}

// Lifelines: the run should feel like white-knuckle comebacks, not attrition.
void Game::lifelines(float dt) {
  if (!ship.alive) return;
  if (rescueCD > 0) rescueCD -= dt;
  // supply courier: a friendly ship streaks across and drops a repair cell when the hull is failing
  if (rescueCD <= 0 && ship.hull <= ship.hullMax * 0.34f) {
    for (int k = 0; k < VG_MAX_ALLY; k++) {
      if (allies[k].alive) continue;
      Ally &a = allies[k];
      a = Ally();
      a.alive = true; a.kind = 1;
      bool left = ship.x > 160;
      a.x = left ? -20.f : 340.f; a.y = 46; a.vx = left ? 210.f : -210.f; a.vy = 0; a.life = 3.f;
      rescueCD = 32.f;
      sound(S_FLIP_UP, 0.5f);
      if (firstTimes(20, 2)) toast("SUPPLY DROP INBOUND");
      log("supply courier");
      break;
    }
  }
}

void Game::addScore(uint32_t pts) {
  float mult = 1.f + combo * 0.05f;
  if (mult > 3.f) mult = 3.f;
  score += (uint32_t)(pts * mult);
  combo++; comboTimer = 2.0f;
}
void Game::sound(uint8_t id, float amp, uint8_t param) { if (soundCb) soundCb(id, amp, param); }
void Game::rumble(float s) { if (rumbleCb) rumbleCb(s); }
void Game::log(const char *fmt, ...) {
  if (!logCb) return;
  char buf[120];
  int n = snprintf(buf, sizeof(buf), "[%7.2f] ", time);
  va_list ap; va_start(ap, fmt);
  vsnprintf(buf + n, sizeof(buf) - n, fmt, ap);
  va_end(ap);
  logCb(buf);
}

void Game::spawnVfx(float x, float y, VfxKind k, float r, float vx, float vy, uint8_t col) {
  for (int i = 0; i < VG_MAX_VFX; i++) {
    if (vfx[i].alive) continue;
    Vfx &v = vfx[i];
    v.alive = true; v.kind = k; v.x = x; v.y = y; v.r = r; v.vx = vx; v.vy = vy; v.col = col;
    switch (k) {
      case VFX_HIT: v.maxLife = 0.22f + r * 0.012f; break;
      case VFX_BOOM: v.maxLife = 0.45f; break;
      case VFX_MUZZLE: v.maxLife = 0.06f; break;
      case VFX_SMOKE: v.maxLife = 0.9f; break;
      case VFX_SPARK: v.maxLife = 0.3f; break;
      case VFX_FLASH: v.maxLife = 0.35f; break;
      case VFX_RING: v.maxLife = 0.5f; break;
      case VFX_WELD: v.maxLife = 0.25f; break;
    }
    v.life = v.maxLife;
    return;
  }
}

void Game::burst(float x, float y, float size) {
  spawnVfx(x, y, VFX_HIT, size);
  if (size > 14) spawnVfx(x, y, VFX_BOOM, size);
  int n = size > 20 ? 6 : 3;
  for (int i = 0; i < n; i++) {
    float a = rng.range(0, 6.283f), s = rng.range(30, 90);
    spawnVfx(x, y, VFX_SPARK, 1, cosf(a) * s, sinf(a) * s, (uint8_t)(i & 1));
  }
}

int Game::allocProj() {
  for (int i = 0; i < VG_MAX_PROJ; i++) if (!projs[i].alive) return i;
  return -1;
}

int Game::countEnemies(bool includeWorld) const {
  int n = 0;
  for (int i = 0; i < VG_MAX_ENEMY; i++)
    if (enemies[i].alive && (includeWorld || !enemies[i].world)) n++;
  return n;
}

float Game::playerPower() const {
  float p = ship.stage;
  for (int i = 0; i < VG_HP_SLOTS; i++) {
    const Hardpoint &h = ship.hp[i];
    if (h.mod != MOD_NONE && h.mod != MOD_AEGIS && h.mod != MOD_TRACTOR) p += h.tier;
  }
  return p;
}

// ================================================================ player ship controller
void Game::socketPos(int slot, float &x, float &y) const {
  // socket coordinates per hull stage (sprite-relative); they move out as the hull grows
  static const int8_t P[3][4][2] = {
    {{-9, 4}, {9, 4}, {0, -11}, {0, 8}},
    {{-13, 3}, {13, 3}, {0, -13}, {0, 9}},
    {{-16, 1}, {16, 1}, {0, -16}, {0, 11}},
  };
  x = ship.x + P[ship.stage][slot][0];
  y = ship.y + P[ship.stage][slot][1];
}

void Game::recalcShip() {
  float aegis = 0;
  for (int i = 0; i < VG_HP_SLOTS; i++)
    if (ship.hp[i].mod == MOD_AEGIS && i < slotCount()) aegis += ship.hp[i].tier;
  ship.shieldMax = aegis > 3 ? 3 : aegis;
  if (ship.shield > ship.shieldMax) ship.shield = ship.shieldMax;
  float oldMax = ship.hullMax;
  ship.hullMax = HULL_BY_STAGE[ship.stage];
  if (ship.hullMax > oldMax) ship.hull += ship.hullMax - oldMax;
}

void Game::mountModule(uint8_t mod, uint8_t tier) {
  int n = slotCount();
  // same module already mounted -> stack its tier (the overflow becomes XP)
  for (int i = 0; i < n; i++) {
    Hardpoint &h = ship.hp[i];
    if (h.mod != mod) continue;
    int nt = h.tier + tier;
    if (nt > 3) { gainXp((nt - 3) * 4); nt = 3; }
    h.tier = (uint8_t)nt; h.flash = 1.f;
    sound(S_UI_OK, 0.5f);
    { char b[30]; snprintf(b, sizeof(b), "%s %s", MOD_NAME[mod], TIER_NAME[h.tier]); toast(b, TC_GOOD, 1.4f); }
    lastModuleT = time;
    recalcShip();
    log("module %d tier->%d slot %d", mod, h.tier, i);
    return;
  }
  // free socket?
  int slot = -1;
  for (int i = 0; i < n; i++) if (ship.hp[i].mod == MOD_NONE) { slot = i; break; }
  if (slot < 0) {
    // FIFO: oldest module detaches and drifts back into space, catchable for 5 s
    uint16_t oldest = 0xFFFF;
    for (int i = 0; i < n; i++) if (ship.hp[i].order < oldest) { oldest = ship.hp[i].order; slot = i; }
    Hardpoint &o = ship.hp[slot];
    float sx, sy; socketPos(slot, sx, sy);
    for (int k = 0; k < VG_MAX_PICKUP; k++) {
      if (pickups[k].alive) continue;
      Pickup &p = pickups[k];
      p = Pickup();
      p.alive = true; p.kind = PU_MODULE; p.mod = o.mod; p.tier = o.tier;
      float side = (sx < ship.x) ? -1.f : (sx > ship.x ? 1.f : (rng.f01() < 0.5f ? -1.f : 1.f));
      p.x = sx; p.y = sy; p.vx = side * 120.f; p.vy = -40.f;
      p.life = 5.f; p.cooldown = 0.6f;
      break;
    }
    spawnVfx(sx, sy, VFX_SPARK, 1, (sx - ship.x) * 4, -30);
    sound(S_KICKOUT, 0.45f);
    if (firstTimes(21, 2)) { char b[30]; snprintf(b, sizeof(b), "%s EJECTED - CATCH IT", MOD_NAME[o.mod]); toast(b, TC_GOOD, 2.4f); }
    log("eject module %d t%d from slot %d", o.mod, o.tier, slot);
  }
  Hardpoint &h = ship.hp[slot];
  h = Hardpoint();
  h.mod = mod; h.tier = tier; h.order = ship.mountSeq++; h.flash = 1.f;
  sound(S_UI_OK, 0.45f);
  lastModuleT = time;
  if (toastT <= 0 || toastCol == TC_GOOD) { char b[30]; snprintf(b, sizeof(b), "%s %s", MOD_NAME[mod], TIER_NAME[tier]); toast(b, TC_GOOD, 1.4f); }
  rumble(0.2f);
  recalcShip();
  log("mount module %d t%d slot %d", mod, tier, slot);
}

void Game::gainXp(int n) {
  ship.xp = (uint16_t)(ship.xp + n);
  ship.overdrive = fminf(1.f, ship.overdrive + n * 0.012f);
  if (ship.stage < 2 && ship.xp >= XP_STAGE[ship.stage]) {
    ship.stage++;
    ship.evolveFlash = 1.f;
    recalcShip();
    ship.hull = ship.hullMax;
    if (ship.stage == 2) dir.tags[TAG_BIO_MUTATION] += 2;   // the stage-3 hull is grown, not built
    burst(ship.x, ship.y, 26);
    shockwave(ship.x, ship.y, 12);   // growing a new hull is a moment: clear the air
    sound(S_JINGLE_AWARD, 0.6f);
    toast(ship.stage == 2 ? "HULL MUTATED" : "HULL EVOLVED", TC_GOOD);
    rumble(0.6f);
    log("EVOLVE -> stage %d (xp %u)", ship.stage + 1, ship.xp);
  }
}

void Game::stepShip(float dt) {
  Ship &s = ship;
  if (!s.alive) return;
  if (pin.hasTouch) {
    // finger sits below the ship so it never hides it
    float tx = clampf(pin.touchX, 16, 304);
    float ty = clampf(pin.touchY - 26.f, 24, 222);
    s.vx = (tx - s.x) * 12.f;
    s.vy = (ty - s.y) * 12.f;
    // cargo on the tractor beam is heavy: the ship labours while towing
    float vmax = 520.f;
    if (s.towing >= 0 && s.towing < quest.n) vmax = quest.nodes[s.towing].type == QN_POD ? 110.f : 190.f;
    float spd = sqrtf(s.vx * s.vx + s.vy * s.vy);
    if (spd > vmax) { s.vx *= vmax / spd; s.vy *= vmax / spd; }
  } else {
    s.vx *= 0.85f; s.vy *= 0.85f;
  }
  s.x = clampf(s.x + s.vx * dt, 14, 306);
  s.y = clampf(s.y + s.vy * dt, 22, 226);

  if (s.invuln > 0) s.invuln -= dt;
  if (s.hitFlash > 0) s.hitFlash -= dt * 3.f;
  if (s.bombCD > 0) s.bombCD -= dt;
  if (s.evolveFlash > 0) s.evolveFlash -= dt * 0.8f;
  for (int i = 0; i < VG_HP_SLOTS; i++) if (s.hp[i].flash > 0) s.hp[i].flash -= dt * 2.f;

  // shield pods recharge the hex bubble
  if (s.shieldMax > 0 && s.shield < s.shieldMax) {
    float best = 0;
    for (int i = 0; i < slotCount(); i++) if (s.hp[i].mod == MOD_AEGIS) best = fmaxf(best, s.hp[i].tier);
    s.shieldRegen += dt;
    float need = 9.f - best * 1.5f;
    if (s.shieldRegen >= need) { s.shieldRegen = 0; s.shield = fminf(s.shieldMax, s.shield + 1); sound(S_STEP, 0.25f, 19); }
  }

  // overdrive: A when the core glows full
  if (s.odActive > 0) s.odActive -= dt;
  if (s.overdrive >= 1.f && s.odActive <= 0 && firstTimes(22, 3) ) toast("OVERDRIVE READY - PRESS A", TC_GOOD, 2.6f);
  if (pin.btnAEdge && s.overdrive >= 1.f && s.odActive <= 0) {
    s.odActive = 6.f; s.overdrive = 0;
    spawnVfx(s.x, s.y, VFX_RING, 26, 0, 0, 0);
    sound(S_WARP, 0.5f);
    rumble(0.4f);
    log("overdrive");
  }
  if (pin.btnCEdge) fireBomb();

  // hull telemetry: damaged hull trails smoke and sparks
  float hp = s.hull / s.hullMax;
  if (hp < 0.6f && rng.f01() < dt * (hp < 0.3f ? 8.f : 3.f))
    spawnVfx(s.x + rng.range(-6, 6), s.y + rng.range(2, 8), VFX_SMOKE, hp < 0.3f ? 5 : 3.5f, rng.range(-20, 20), 22);
  if (hp < 0.3f && rng.f01() < dt * 6.f)
    spawnVfx(s.x + rng.range(-8, 8), s.y + rng.range(-6, 6), VFX_SPARK, 1, rng.range(-50, 50), rng.range(-50, 20), 1);
}

void Game::fireWeapons(float dt) {
  if (!ship.alive) return;
  float od = ship.odActive > 0 ? 0.5f : 1.f;
  // hull gun (always there)
  ship.baseCD -= dt;
  if (ship.baseCD <= 0) {
    ship.baseCD = (0.15f - ship.stage * 0.02f) * od;
    int n = ship.stage >= 2 ? 3 : 2;
    for (int k = 0; k < n; k++) {
      int i = allocProj(); if (i < 0) break;
      Projectile &p = projs[i];
      p = Projectile();
      float off = (n == 2) ? (k ? 3.f : -3.f) : (k - 1) * 4.f;
      p.alive = true; p.owner = PO_PLAYER; p.spr = SPR_SHOT_BASE;
      p.x = ship.x + off; p.y = ship.y - 12; p.vx = (n == 3) ? (k - 1) * 30.f : 0; p.vy = -400;
      p.r = 3; p.damage = 1; p.life = 0.9f;
    }
    sound(S_POP, 0.12f);
  }
  for (int i = 0; i < slotCount(); i++) {
    Hardpoint &h = ship.hp[i];
    if (h.mod == MOD_NONE) continue;
    h.fireCD -= dt * (ship.odActive > 0 ? 2.f : 1.f);
    if (h.fireCD <= 0) fireModule(h, i, dt);
  }
}

void Game::fireModule(Hardpoint &h, int slot, float) {
  float sx, sy; socketPos(slot, sx, sy);
  // wing sockets toe out a little: where a module is mounted changes how it fires
  float toe = (slot == SLOT_LWING) ? -5.f : (slot == SLOT_RWING ? 5.f : 0.f);
  auto shot = [&](uint16_t spr, float angDeg, float spd, int dmg, float r, float life, uint8_t flags) {
    int i = allocProj(); if (i < 0) return;
    Projectile &p = projs[i];
    p = Projectile();
    float a = angDeg * 0.0174533f;
    p.alive = true; p.owner = PO_PLAYER; p.spr = spr; p.flags = flags;
    p.x = sx; p.y = sy - 6; p.vx = sinf(a) * spd; p.vy = -cosf(a) * spd;
    p.damage = (int16_t)dmg; p.r = r; p.life = life;
  };
  switch (h.mod) {
    case MOD_PULSE: {
      h.fireCD = 0.13f - h.tier * 0.012f;
      for (int k = 0; k < h.tier; k++) shot(SPR_SHOT_PULSE, toe + (k - (h.tier - 1) * 0.5f) * 7.f, 380, 1, 3, 0.9f, 0);
      spawnVfx(sx, sy - 8, VFX_MUZZLE, 6);
      break;
    }
    case MOD_RAIL:
      h.fireCD = 0.6f - h.tier * 0.1f;
      shot(SPR_SHOT_RAIL, toe * 0.3f, 560, 3 + h.tier, 3.5f, 0.7f, PF_PIERCE);
      spawnVfx(sx, sy - 10, VFX_MUZZLE, 9);
      sound(S_METAL, 0.22f);
      break;
    case MOD_SCATTER: {
      h.fireCD = 0.44f - h.tier * 0.05f;
      int n = 1 + 2 * h.tier;
      float fan = 12.f + 7.f * h.tier;
      for (int k = 0; k < n; k++) shot(SPR_SHOT_SCATTER, toe + (k / (float)(n - 1) - 0.5f) * 2.f * fan, 250, 2, 5, 0.5f, 0);
      sound(S_CUSHION, 0.25f);
      break;
    }
    case MOD_HUNTER: {
      h.fireCD = 1.05f - h.tier * 0.2f;
      int n = h.tier >= 3 ? 2 : 1;
      for (int k = 0; k < n; k++) shot(SPR_SHOT_MISSILE, toe * 3.f + (k ? 25.f : -25.f) * (n - 1), 170, 5, 4, 2.6f, PF_HOMING);
      sound(S_LAUNCH, 0.3f);
      break;
    }
    default: h.fireCD = 1.f; break;   // AEGIS / TRACTOR are passive
  }
}

void Game::fireBomb() {
  if (!ship.alive || ship.bombs == 0 || ship.bombCD > 0) return;
  ship.bombs--; ship.bombCD = 1.2f;
  shockwave(ship.x, ship.y, 40 + dir.sector * 6);
  ship.invuln = fmaxf(ship.invuln, 1.0f);
  sound(S_KNOCKER, 0.9f);
  rumble(1.0f);
  log("bomb (%d left)", ship.bombs);
}

void Game::playerHit(float dmg) {
  Ship &s = ship;
  if (!s.alive || s.invuln > 0) return;
  if (s.towing >= 0) { s.towing = -1; sound(S_GATE, 0.4f); }   // a hit snaps the tether
  if (s.shield >= 1.f) {
    s.shield -= 1.f; s.shieldRegen = 0; s.invuln = 0.6f;
    log("shield absorbs (%.0f left)", s.shield);
    spawnVfx(s.x, s.y, VFX_RING, 20, 0, 0, 0);
    sound(S_RUBBER, 0.5f);
    rumble(0.3f);
    return;
  }
  if (s.hull - dmg <= 0 && lastStand) {
    // CORE OVERLOAD: once per sector the reactor refuses to die
    lastStand = false;
    s.hull = 1; s.invuln = 2.6f; s.hitFlash = 1.f;
    s.odActive = 6.f; s.overdrive = 0;
    shockwave(s.x, s.y, 30 + dir.sector * 5);
    spawnVfx(s.x, s.y, VFX_RING, 40, 0, 0, 0);
    toast("CORE OVERLOAD!", TC_DANGER, 2.4f);
    sound(S_KNOCKER, 0.8f); sound(S_WARP, 0.5f, 0);
    rumble(1.f);
    log("last stand: core overload");
    return;
  }
  s.hull -= dmg;
  log("hit hull=%.0f/%.0f", s.hull, s.hullMax);
  s.invuln = 1.1f; s.hitFlash = 1.f; shake = fmaxf(shake, 0.5f);
  burst(s.x, s.y, 12);
  sound(S_DRAIN, 0.6f);
  rumble(0.7f);
  if (s.hull <= 0) {
    s.hull = 0; s.alive = false;
    burst(s.x, s.y, 30);
    for (int k = 0; k < 6; k++) spawnVfx(s.x + rng.range(-14, 14), s.y + rng.range(-14, 14), VFX_BOOM, 20);
    shake = 1.5f; overTimer = 2.4f;
    sound(S_NUDGE, 0.9f);
    rumble(1.f);
    log("ship destroyed");
  }
}

// ================================================================ projectiles
void Game::stepProjectiles(float dt) {
  for (int i = 0; i < VG_MAX_PROJ; i++) {
    Projectile &p = projs[i];
    if (!p.alive) continue;
    if (p.flags & PF_HOMING) {
      float bestD = 1e9f, tx = 0, ty = 0; bool got = false;
      for (int e = 0; e < VG_MAX_ENEMY; e++) {
        const Enemy &en = enemies[e];
        if (!en.alive || en.y < -10 || en.kind == EK_ROCK || en.kind == EK_ROCK_S) continue;
        float dx = en.x - p.x, dy = en.y - p.y, d = dx * dx + dy * dy;
        if (d < bestD) { bestD = d; tx = en.x; ty = en.y; got = true; }
      }
      for (int k = 0; k < nParts && bossIdx >= 0; k++) {
        if (!parts[k].alive) continue;
        float px = enemies[bossIdx].x + parts[k].ox, py = enemies[bossIdx].y + parts[k].oy;
        float d = sqr(px - p.x) + sqr(py - p.y);
        if (d < bestD) { bestD = d; tx = px; ty = py; got = true; }
      }
      if (got) {
        float dx = tx - p.x, dy = ty - p.y, l = sqrtf(dx * dx + dy * dy);
        if (l > 1) { p.vx += dx / l * 520.f * dt; p.vy += dy / l * 520.f * dt; }
      }
      float spd = sqrtf(p.vx * p.vx + p.vy * p.vy);
      if (spd > 280) { p.vx *= 280 / spd; p.vy *= 280 / spd; }
      if (rng.f01() < dt * 30) spawnVfx(p.x, p.y + 4, VFX_SMOKE, 1.5f, 0, 20);
    }
    p.x += p.vx * dt; p.y += p.vy * dt;
    p.life -= dt;
    if (p.life <= 0 || p.y < -30 || p.y > 270 || p.x < -30 || p.x > 350) p.alive = false;
  }
}

int Game::enemyShootAt(float x, float y, float tx, float ty, uint16_t spr, float speed, float spreadDeg, int dmg) {
  // intense, not a bullet-hell soup: enemy fire on screen is capped
  int cap = 16 + (dir.sector < 9 ? dir.sector : 9) * 2;
  if (enemyShots() >= cap) return -1;
  int i = allocProj(); if (i < 0) return -1;
  float dx = tx - x, dy = ty - y, l = sqrtf(dx * dx + dy * dy);
  if (l < 1) { dx = 0; dy = 1; l = 1; }
  dx /= l; dy /= l;
  if (spreadDeg != 0) {
    float a = spreadDeg * 0.0174533f, c = cosf(a), s = sinf(a);
    float nx = dx * c - dy * s, ny = dx * s + dy * c; dx = nx; dy = ny;
  }
  speed *= 1.f + (dir.sector < 10 ? dir.sector : 10) * 0.025f;
  Projectile &p = projs[i];
  p = Projectile();
  p.alive = true; p.owner = PO_ENEMY; p.spr = spr;
  p.x = x; p.y = y; p.vx = dx * speed; p.vy = dy * speed;
  p.r = (spr == SPR_EBEAM) ? 3.5f : 3.f; p.damage = (int16_t)dmg; p.life = 4.f;
  return i;
}

// ================================================================ enemies
int Game::spawnEnemy(EnemyKind k, float x, float y, uint8_t pattern) {
  int i = -1;
  for (int j = 0; j < VG_MAX_ENEMY; j++) if (!enemies[j].alive) { i = j; break; }
  if (i < 0) return -1;
  Enemy &e = enemies[i];
  e = Enemy();
  e.alive = true; e.kind = k; e.x = x; e.y = y; e.pattern = pattern;
  e.fireCD = 0.8f + rng.f01() * 1.2f;
  int sec = dir.sector;
  switch (k) {
    case EK_SCOUT: {
      static const uint16_t SP[3][2] = {{SPR_SCOUT_A, SPR_SCOUT_B}, {SPR_SCOUT_D, SPR_SCOUT_C}, {SPR_SCOUT_E, SPR_SCOUT_C}};
      e.spr = SP[dir.biome][rng.f01() < 0.5f ? 0 : 1];
      e.r = 9; e.hp = (int16_t)(2 + sec / 2); e.vy = 60 + rng.range(0, 20);
      break;
    }
    case EK_INTER: e.spr = SPR_INTER_A; e.r = 11; e.hp = (int16_t)(7 + sec); e.vy = 70; break;
    case EK_BUG: e.spr = SPR_BUG_A; e.r = 10; e.hp = (int16_t)(6 + sec); e.vy = 34; break;
    case EK_SPIDER: e.spr = SPR_SPIDER_A; e.r = 11; e.hp = (int16_t)(9 + sec); e.vy = 50; e.vx = rng.f01() < 0.5f ? -90 : 90; break;
    case EK_GUNSHIP: e.spr = SPR_GUNSHIP_A; e.r = 14; e.hp = (int16_t)((24 + 3 * sec) * (1.f + playerPower() * 0.12f)); e.vy = 40; break;
    case EK_HEAVY: e.spr = SPR_HEAVY_A; e.r = 13; e.hp = (int16_t)((38 + 4 * sec) * (1.f + playerPower() * 0.15f)); e.vy = 22; break;
    case EK_BOUNTY: e.spr = SPR_INTER_A; e.r = 11; e.hp = (int16_t)(12 + sec); e.vy = 90; e.pattern = 9; break;
    case EK_TURRET: e.spr = SPR_TURRET_A; e.world = true; e.r = 9; e.hp = (int16_t)(10 + sec); e.fireCD = 1.2f + rng.f01(); break;
    case EK_ROCK: e.spr = SPR_ROCK_0; e.world = true; e.r = 10; e.hp = 9; e.vx = rng.range(-12, 12); e.vy = rng.range(0, 14); break;
    case EK_ROCK_S: e.spr = SPR_ROCK_S; e.world = true; e.r = 6; e.hp = 3; e.vx = rng.range(-20, 20); e.vy = rng.range(4, 22); break;
    case EK_MINE: e.spr = SPR_MINE_A; e.world = true; e.r = 6; e.hp = 2; e.vx = rng.range(-6, 6); break;
    case EK_BOSS1: e.spr = SPR_BOSS_LEVI; e.r = 18; e.hp = e.maxHp = 1; e.vy = 30; break;
    case EK_BOSS2: e.spr = SPR_BOSS_CITA; e.r = 20; e.hp = e.maxHp = 1; e.vy = 26; break;
  }
  if (e.maxHp <= 1) e.maxHp = e.hp;
  return i;
}

bool Game::worldTarget(float &tx, float &ty) const {
  if (sp.active && sp.state == 1) {
    if (sp.kind == SP_WRECK && sp.drone) { tx = sp.dx; ty = sp.dy; return true; }
    if (sp.kind == SP_FREIGHTER) { tx = sp.x + rng.s % 50 - 25.f; ty = sp.y; return true; }
  }
  if (quest.active && quest.kind == Q_TOW) {
    for (int i = 0; i < quest.n; i++)
      if (quest.nodes[i].type == QN_POD && quest.nodes[i].state != QS_FAILED) { tx = quest.nodes[i].x; ty = quest.nodes[i].y; return true; }
  }
  return false;
}

void Game::enemyAI(int i, float dt) {
  Enemy &e = enemies[i];
  float px = ship.x, py = ship.y;
  float tx = px, ty = py;
  bool raid = e.huntsTarget && worldTarget(tx, ty) && (((int)(e.t * 0.7f) + i) % 3 != 0);
  if (!raid) { tx = px; ty = py; }
  bool onScreen = e.y > 4 && e.y < 210;
  // the deeper the run, the angrier the guns
  float aggr = 1.f + (dir.sector < 10 ? dir.sector : 10) * 0.06f + dir.tags[TAG_PLUM_HOSTILITY] * 0.02f;
  e.fireCD -= dt * aggr;
  switch (e.kind) {
    case EK_SCOUT:
      if (e.pattern == 1) { if (e.t > 0.8f) { e.vy = 110; e.vx += (px - e.x) * 0.6f * dt; } }
      else if (e.pattern == 2) { e.vx = cosf(e.t * 1.6f + e.ax) * 90.f; e.vy = 55; }
      else e.vx = sinf(e.t * 2.6f + e.ax) * 60.f;
      if (e.fireCD <= 0 && onScreen) { e.fireCD = 1.9f; enemyShootAt(e.x, e.y + 6, tx, ty, SPR_EORB_M, 120); }
      break;
    case EK_INTER:
      if (e.t < 1.2f) { e.vy = 70 - e.t * 55; e.vx = sinf(e.t * 2.f + e.ax) * 50; }
      else if (e.t < 2.6f) { e.vy = 4; e.vx = (px - e.x) * 1.2f; }
      else { e.vy = 150; e.vx *= 0.97f; }
      if (e.fireCD <= 0 && onScreen && e.t < 2.6f) {
        e.fireCD = 1.1f;
        enemyShootAt(e.x, e.y + 8, tx, ty, SPR_EBOLT_M, 170);
      }
      break;
    case EK_BUG:
      e.vx = sinf(e.t * 1.3f + e.ax) * 45.f;
      if (e.y > 90) e.vy = 18;
      if (e.fireCD <= 0 && onScreen) {
        e.fireCD = 2.0f;
        for (int k = -1; k <= 1; k++) enemyShootAt(e.x, e.y + 6, tx, ty, SPR_ESWIRL, 90, k * 18.f);
      }
      break;
    case EK_SPIDER:
      if (e.x < 30) e.vx = fabsf(e.vx); else if (e.x > 290) e.vx = -fabsf(e.vx);
      e.vy = e.y < 70 ? 50 : 6;
      if (e.fireCD <= 0 && onScreen) { e.fireCD = 1.3f; enemyShootAt(e.x, e.y + 8, tx, ty, SPR_EORB_V, 150); }
      break;
    case EK_GUNSHIP:
      e.vx = sinf(e.t * 0.7f + e.ax) * 32.f;
      e.vy = e.y < 58 ? 40 : (e.t > 14 ? 30 : 0);
      if (e.fireCD <= 0 && onScreen) {
        e.fireCD = 0.85f;
        enemyShootAt(e.x - 8, e.y + 10, tx, ty, SPR_EORB_P, 130, -6);
        enemyShootAt(e.x + 8, e.y + 10, tx, ty, SPR_EORB_P, 130, 6);
      }
      break;
    case EK_HEAVY:
      e.vx = sinf(e.t * 0.45f + e.ax) * 26.f;
      e.vy = e.y < 80 ? 22 : (e.t > 16 ? 25 : 3);
      if (e.fireCD <= 0 && onScreen) {
        e.fireCD = 1.0f;
        for (int k = -1; k <= 1; k++) enemyShootAt(e.x, e.y + 18, e.x + k * 30.f, e.y + 200, SPR_EBEAM, 150, 0, 2);
      }
      break;
    case EK_BOUNTY:
      e.vx = clampf((px - e.x) * 2.2f, -140, 140);
      e.vy = e.y < 50 ? 90 : (e.t > 9 ? 120 : sinf(e.t * 2) * 30);
      if (e.fireCD <= 0 && onScreen) {
        e.fireCD = 1.4f;
        for (int k = 0; k < 3; k++) enemyShootAt(e.x, e.y + 8, px, py, SPR_EBOLT_P, 175 + k * 25);
      }
      break;
    case EK_TURRET:
      if (e.fireCD <= 0 && onScreen) {
        e.fireCD = 1.6f - fminf(0.6f, dir.tags[TAG_PLUM_HOSTILITY] * 0.1f);
        enemyShootAt(e.x, e.y + 6, tx, ty, SPR_EORB_P, 120);
      }
      break;
    case EK_ROCK:
      e.spr = e.hp > 6 ? SPR_ROCK_0 : (e.hp > 3 ? SPR_ROCK_1 : SPR_ROCK_2);
      break;
    case EK_MINE: {
      float d2 = sqr(px - e.x) + sqr(py - e.y);
      if (e.phase == 0 && d2 < 46 * 46 && ship.alive) { e.phase = 1; e.t = 0; e.spr = SPR_MINE_HOT; sound(S_TILT, 0.25f); }
      if (e.phase == 1) {
        e.vx += (px - e.x) * 0.8f * dt; e.vy += (py - e.y) * 0.8f * dt;
        if (e.t > 0.9f) killEnemy(i, false);   // detonates (ring of shrapnel in killEnemy)
      }
      break;
    }
    default: break;   // bosses: quest.cpp
  }
}

void Game::stepEnemies(float dt) {
  for (int i = 0; i < VG_MAX_ENEMY; i++) {
    Enemy &e = enemies[i];
    if (!e.alive) continue;
    e.t += dt;
    if (e.flash > 0) e.flash -= dt * 5.f;
    if (e.kind < EK_BOSS1) enemyAI(i, dt);
    if (!e.alive) continue;
    e.x += e.vx * dt;
    e.y += e.vy * dt + (e.world ? scroll.speed * dt : 0);
    if (!e.world && e.kind < EK_BOSS1) e.x = clampf(e.x, 12, 308);
    if (e.y > 280 || e.y < -260 || e.x < -60 || e.x > 380) { e.alive = false; continue; }
  }
}

void Game::damageEnemy(int i, int dmg, float hx, float hy) {
  Enemy &e = enemies[i];
  if (!e.alive) return;
  e.hp -= (int16_t)dmg;
  e.flash = 1.f;
  spawnVfx(hx, hy, VFX_HIT, 3);
  if (e.hp <= 0) killEnemy(i);
}

void Game::killEnemy(int i, bool scored) {
  Enemy &e = enemies[i];
  if (!e.alive) return;
  e.alive = false;
  float x = e.x, y = e.y;
  uint8_t k = e.kind;
  if (k == EK_MINE) {
    // mines go off as a shrapnel ring that hurts everything nearby, chains included
    for (int a = 0; a < 8; a++) {
      int p = enemyShootAt(x, y, x + cosf(a * 0.785f) * 10, y + sinf(a * 0.785f) * 10, SPR_EORB_P, 110);
      if (p >= 0) projs[p].life = 0.6f;
    }
    for (int j = 0; j < VG_MAX_ENEMY; j++)
      if (enemies[j].alive && enemies[j].kind < EK_BOSS1 && sqr(enemies[j].x - x) + sqr(enemies[j].y - y) < 34 * 34)
        damageEnemy(j, 8, enemies[j].x, enemies[j].y);
    if (sqr(ship.x - x) + sqr(ship.y - y) < 22 * 22) playerHit(2);
    burst(x, y, 18);
    sound(S_KNOCKER, 0.45f);
    if (!scored) return;
  }
  bool big = k == EK_GUNSHIP || k == EK_HEAVY || k >= EK_BOSS1;
  burst(x, y, big ? 24 : (k == EK_ROCK_S ? 8 : 13));
  sound(big ? S_NUDGE : S_CLACK, big ? 0.7f : 0.35f);
  rumble(big ? 0.5f : 0.15f);
  if (k == EK_ROCK || k == EK_ROCK_S) {
    if (k == EK_ROCK) for (int s = 0; s < 2; s++) { int j = spawnEnemy(EK_ROCK_S, x + (s ? 6 : -6), y); if (j >= 0) enemies[j].vx = s ? 40.f : -40.f; }
    if (rng.f01() < 0.35f) spawnPickup(x, y, PU_SCRAP);
  }
  if (!scored) return;
  static const uint16_t PTS[] = {100, 250, 200, 300, 600, 900, 700, 300, 50, 20, 80, 5000, 8000};
  addScore(PTS[k]);
  stats.kills++;
  ship.overdrive = fminf(1.f, ship.overdrive + (big ? 0.14f : 0.035f));
  int rich = 0;
  if (k == EK_INTER || k == EK_SPIDER || k == EK_BUG || k == EK_TURRET) rich = 1;
  if (k == EK_GUNSHIP || k == EK_BOUNTY) rich = 2;
  if (k == EK_HEAVY) rich = 3;
  if (k != EK_ROCK && k != EK_ROCK_S && k != EK_MINE) dropLoot(x, y, rich);
}

void Game::dropLoot(float x, float y, int rich) {
  float r = rng.f01();
  if (rich == 0) { if (r < 0.35f) spawnPickup(x, y, PU_XP, 0, 0); return; }
  spawnPickup(x, y, PU_XP, 0, (uint8_t)(rich >= 2 ? 1 : 0));
  if (rich >= 2) spawnPickup(x + 6, y - 4, PU_XP, 0, (uint8_t)(rich >= 3 ? 2 : 0));
  float modChance = rich == 1 ? 0.07f : (rich == 2 ? 0.45f : 0.8f);
  if (time - lastModuleT > 38.f) modChance = 1.f;   // never let the power curve stall for long
  if (rng.f01() < modChance) {
    lastModuleT = time;
    // loot table: weighted by what the run has done
    float w[MOD_COUNT] = {0, 3, 2, 2, 1.5f, 1.2f, 1.f};
    for (int m = 1; m < MOD_COUNT; m++)   // favour what you already fly (stacking) or haven't got yet
      for (int s = 0; s < slotCount(); s++) if (ship.hp[s].mod == m && ship.hp[s].tier < 3) w[m] += 1.5f;
    w[MOD_HUNTER] += dir.tags[TAG_PLUM_HOSTILITY] * 0.3f;
    w[MOD_AEGIS] += dir.tags[TAG_CONVOY_LOST] * 0.6f + (ship.hull < ship.hullMax * 0.5f ? 1.5f : 0);
    w[MOD_TRACTOR] += dir.tags[TAG_SALVAGE] * 0.5f;
    w[MOD_SCATTER] += dir.tags[TAG_BIO_MUTATION] * 0.3f;
    float tot = 0; for (int m = 1; m < MOD_COUNT; m++) tot += w[m];
    float pick = rng.f01() * tot; uint8_t mod = MOD_PULSE;
    for (int m = 1; m < MOD_COUNT; m++) { pick -= w[m]; if (pick <= 0) { mod = (uint8_t)m; break; } }
    uint8_t tier = (rng.f01() < 0.12f * dir.tags[TAG_SALVAGE]) ? 2 : 1;
    spawnPickup(x, y + 4, PU_MODULE, mod, tier);
  }
  if (ship.hull < ship.hullMax * 0.5f && rng.f01() < 0.06f * rich) spawnPickup(x - 6, y, PU_REPAIR);
  if (rich >= 2 && rng.f01() < 0.12f) spawnPickup(x, y - 8, PU_BOMB);
}

// ================================================================ pickups
void Game::spawnPickup(float x, float y, PickupKind k, uint8_t mod, uint8_t tier) {
  for (int i = 0; i < VG_MAX_PICKUP; i++) {
    if (pickups[i].alive) continue;
    Pickup &p = pickups[i];
    p = Pickup();
    p.alive = true; p.kind = k; p.mod = mod; p.tier = tier;
    p.x = clampf(x, 10, 310); p.y = y; p.vx = rng.range(-20, 20); p.vy = rng.range(-30, 0);
    p.life = 10.f; p.bob = rng.range(0, 6);
    return;
  }
}

void Game::stepPickups(float dt) {
  float magnet = 22.f;
  for (int i = 0; i < slotCount(); i++) if (ship.hp[i].mod == MOD_TRACTOR) magnet = fmaxf(magnet, 30.f + 26.f * ship.hp[i].tier);
  for (int i = 0; i < VG_MAX_PICKUP; i++) {
    Pickup &p = pickups[i];
    if (!p.alive) continue;
    p.bob += dt * 4.f;
    if (p.cooldown > 0) p.cooldown -= dt;
    p.vx *= 1.f - dt * 1.5f;
    p.vy += (28.f - p.vy) * dt * 1.2f;   // settle into a slow drift down the screen
    float dx = ship.x - p.x, dy = ship.y - p.y, d = sqrtf(dx * dx + dy * dy);
    if (ship.alive && p.cooldown <= 0 && d < magnet && d > 1) {
      float pull = 260.f * (1.f - d / magnet) + 60.f;
      p.vx += dx / d * pull * dt * 6.f; p.vy += dy / d * pull * dt * 6.f;
    }
    p.x += p.vx * dt; p.y += p.vy * dt + scroll.speed * dt * 0.25f;
    p.life -= dt;
    if (p.life <= 0 || p.y > 252 || p.x < -20 || p.x > 340) { p.alive = false; continue; }
    if (!ship.alive || p.cooldown > 0 || d > VG_HULL_R + 6) continue;
    switch (p.kind) {
      case PU_MODULE: mountModule(p.mod, p.tier); break;
      case PU_XP: gainXp(p.tier == 0 ? 1 : (p.tier == 1 ? 3 : 6)); addScore(25); sound(S_STEP, 0.2f, (uint8_t)(24 + p.tier * 3)); break;
      case PU_REPAIR:
        ship.hull = fminf(ship.hullMax, ship.hull + 2);
        log("repair hull=%.0f", ship.hull);
        sound(S_UI_OK, 0.4f);
        for (int k = 0; k < 4; k++) spawnVfx(ship.x + rng.range(-8, 8), ship.y + rng.range(-8, 8), VFX_WELD, 1);
        break;
      case PU_BOMB: if (ship.bombs < 3) ship.bombs++; sound(S_TARGET, 0.4f); break;
      case PU_CREDIT: addScore(500); sound(S_STEP, 0.3f, 31); break;
      case PU_SCRAP: addScore(60); gainXp(1); sound(S_METAL, 0.2f); break;
    }
    spawnVfx(p.x, p.y, VFX_FLASH, 8, 0, 0, 0);
    p.alive = false;
  }
}

// ================================================================ fx, stars, allies
void Game::stepVfx(float dt) {
  for (int i = 0; i < VG_MAX_VFX; i++) {
    Vfx &v = vfx[i];
    if (!v.alive) continue;
    v.life -= dt;
    v.x += v.vx * dt; v.y += v.vy * dt;
    if (v.kind == VFX_SMOKE) { v.vx *= 0.97f; v.r += dt * 6.f; v.y += scroll.speed * dt * 0.5f; }
    if (v.kind == VFX_SPARK) { v.vx *= 0.94f; v.vy *= 0.94f; }
    if (v.life <= 0) v.alive = false;
  }
}

void Game::stepStars(float dt) {
  float spd = scene == VG_PLAY ? scroll.speed : 40.f;
  for (int i = 0; i < VG_MAX_STARS; i++) {
    stars[i].y += (6.f + stars[i].z * spd * 1.5f) * dt;
    if (stars[i].y > 244) {
      stars[i].y -= 250; stars[i].x = rng.range(0, 320);
      stars[i].z = rng.range(0.15f, 1.f);
    }
  }
}

void Game::callAllies() {
  int n = dir.tags[TAG_CONVOY_SAVED] >= 2 ? 2 : 1;
  for (int k = 0; k < VG_MAX_ALLY && n > 0; k++) {
    if (allies[k].alive) continue;
    Ally &a = allies[k];
    a = Ally();
    a.alive = true; a.x = k == 0 ? 60.f : 260.f; a.y = 260; a.vy = -90; a.life = 10.f;
    n--;
  }
  sound(S_JINGLE_SHORT, 0.4f);
  log("convoy escorts join");
}

void Game::stepAllies(float dt) {
  for (int k = 0; k < VG_MAX_ALLY; k++) {
    Ally &a = allies[k];
    if (!a.alive) continue;
    a.life -= dt;
    if (a.kind == 1) {   // courier: straight pass, drops its cargo over the player
      a.x += a.vx * dt;
      if (!a.dropped && fabsf(a.x - ship.x) < 14) {
        a.dropped = true;
        spawnPickup(a.x, a.y + 8, PU_REPAIR);
        if (ship.bombs == 0) spawnPickup(a.x + 10, a.y + 6, PU_BOMB);
        sound(S_KICKOUT, 0.4f);
      }
      if (a.x < -40 || a.x > 360) a.alive = false;
      continue;
    }
    float hx = ship.x + (k == 0 ? -34.f : 34.f), hy = fminf(ship.y + 6, 220.f);
    if (a.life > 0) { a.vx = (hx - a.x) * 3.f; a.vy = (hy - a.y) * 3.f; }
    else { a.vy -= 300 * dt; a.vx *= 0.95f; }
    a.x += a.vx * dt; a.y += a.vy * dt;
    if (a.life < 0 && a.y < -30) { a.alive = false; continue; }
    a.fireCD -= dt;
    if (a.fireCD <= 0 && a.life > 0) {
      a.fireCD = 0.22f;
      int i = allocProj();
      if (i >= 0) {
        Projectile &p = projs[i];
        p = Projectile();
        p.alive = true; p.owner = PO_PLAYER; p.flags = PF_ALLY; p.spr = SPR_SHOT_PULSE;
        p.x = a.x; p.y = a.y - 8; p.vy = -360; p.r = 3; p.damage = 1; p.life = 0.9f;
      }
    }
  }
}

// ================================================================ collisions
void Game::checkCollisions() {
  // player shots
  for (int p = 0; p < VG_MAX_PROJ; p++) {
    Projectile &pr = projs[p];
    if (!pr.alive || pr.owner != PO_PLAYER) continue;
    if (bossShot(p)) continue;
    bool consumed = false;
    for (int e = 0; e < VG_MAX_ENEMY && !consumed; e++) {
      Enemy &en = enemies[e];
      if (!en.alive || en.kind >= EK_BOSS1) continue;
      if ((pr.flags & PF_PIERCE) && (pr.hitMask & (1u << e))) continue;
      float rr = pr.r + en.r;
      if (sqr(pr.x - en.x) + sqr(pr.y - en.y) < rr * rr) {
        damageEnemy(e, pr.damage, pr.x, pr.y);
        if (pr.flags & PF_PIERCE) pr.hitMask |= 1u << e;
        else { pr.alive = false; consumed = true; }
      }
    }
    if (pr.alive) questOnShot(p);
  }
  if (!ship.alive) return;
  // enemy shots: the small cockpit core is all that counts (classic shmup forgiveness)
  for (int p = 0; p < VG_MAX_PROJ; p++) {
    Projectile &pr = projs[p];
    if (!pr.alive || pr.owner != PO_ENEMY) continue;
    float rr = pr.r + VG_CORE_R;
    if (sqr(pr.x - ship.x) + sqr(pr.y - ship.y) < rr * rr) {
      pr.alive = false;
      playerHit((float)pr.damage);
      continue;
    }
    if (setPieceHit(pr.x, pr.y, pr.r, (float)pr.damage)) { pr.alive = false; continue; }
  }
  // body contact
  for (int e = 0; e < VG_MAX_ENEMY; e++) {
    Enemy &en = enemies[e];
    if (!en.alive || en.kind >= EK_BOSS1) continue;
    float rr = en.r * 0.7f + VG_CORE_R + 2;
    if (sqr(en.x - ship.x) + sqr(en.y - ship.y) < rr * rr) {
      if (en.kind == EK_MINE) { killEnemy(e, false); continue; }
      playerHit(en.kind == EK_ROCK_S ? 1.f : 2.f);
      damageEnemy(e, 4, en.x, en.y);
    }
  }
}

// ================================================================ snapshot
void Game::snapshot(GameSnap &s) const {
  s.scene = scene; s.score = score; s.hiScore = hiScore; s.time = time;
  s.ship = ship;
  s.nProj = 0;
  for (int i = 0; i < VG_MAX_PROJ; i++) if (projs[i].alive) s.projs[s.nProj++] = projs[i];
  s.nEnemy = 0; s.bossIdx = -1;
  for (int i = 0; i < VG_MAX_ENEMY; i++) {
    if (!enemies[i].alive) continue;
    if (i == bossIdx) s.bossIdx = (int8_t)s.nEnemy;
    s.enemies[s.nEnemy++] = enemies[i];
  }
  s.nPickup = 0;
  for (int i = 0; i < VG_MAX_PICKUP; i++) if (pickups[i].alive) s.pickups[s.nPickup++] = pickups[i];
  s.nVfx = 0;
  for (int i = 0; i < VG_MAX_VFX; i++) if (vfx[i].alive) s.vfx[s.nVfx++] = vfx[i];
  memcpy(s.allies, allies, sizeof(allies));
  memcpy(s.stars, stars, sizeof(stars));
  s.quest = quest;
  s.sp = sp;
  memcpy(s.parts, parts, sizeof(parts));
  s.nParts = nParts; s.bossCoreOpen = bossCoreOpen;
  s.scroll = scroll;
  s.biome = dir.biome; s.nextBiome = dir.pendingBiome;
  memcpy(s.tags, dir.tags, sizeof(dir.tags));
  s.stats = stats;
  s.shake = shake; s.bombFlash = bombFlash;
  memcpy(s.toast, toastMsg, sizeof(s.toast));
  s.toastT = toastT; s.toastCol = toastCol; s.lastStandReady = lastStand;
}
