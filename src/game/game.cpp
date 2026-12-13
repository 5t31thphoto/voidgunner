// VOIDGUNNER — core loop, player ship controller (levels, sockets, salvage), combat, pickups
#include "game.h"
#include "../engine/audio.h"
#include <string.h>
#include <stdio.h>
#include <stdarg.h>

const char *VG_MOD_NAME[MOD_COUNT] = {"", "PULSE", "RAIL", "SCATTER", "HUNTER", "AEGIS", "TRACTOR", "ARC", "ORBIT", "NOVA", "BEAM"};
static const char *TIER_NAME[6] = {"", "ENERGY WINGS", "OUTRIGGERS", "HALO", "SERAPH", "VOID ASCENDANT"};

// ---------------------------------------------------------------- progression curves
static uint32_t xpNeed(uint16_t L) { uint32_t k = L - 1u; return 12u + 7u * k + (k * k * 35u) / 100u; }
static uint8_t socketsAt(uint16_t L) { return L >= 24 ? 8 : L >= 15 ? 6 : L >= 9 ? 4 : L >= 4 ? 3 : 2; }
static uint8_t optionsAt(uint16_t L) { return L >= 46 ? 4 : L >= 40 ? 3 : L >= 35 ? 2 : L >= 30 ? 1 : 0; }
static uint8_t vtierAt(uint16_t L) { return L >= 48 ? 5 : L >= 38 ? 4 : L >= 30 ? 3 : L >= 22 ? 2 : L >= 15 ? 1 : 0; }
static uint8_t stageAt(uint16_t L) { return L >= 9 ? 2 : L >= 4 ? 1 : 0; }
static int modXpNeed(uint8_t level) { return level >= MOD_MAX_LEVEL ? 40 : 5 + level * 3; }

// ================================================================ lifecycle
void Game::init() {
  rng.s = 0xA5F00DU;
  memset(seenCount, 0, sizeof(seenCount));
  toastMsg[0] = 0;
  for (int i = 0; i < VG_MAX_STARS; i++) {
    stars[i].x = rng.range(0, 320);
    stars[i].y = rng.range(0, 240);
    stars[i].z = rng.range(0.15f, 1.0f);
  }
  sanitizeProfile();
  scene = VG_TITLE;
  resetRun();
}

void Game::resetRun() {
  rng.s = runSeed ? runSeed : 0xA5F00DU;
  runSeed = runSeed * 1664525u + 1013904223u;
  ship = Ship();
  for (int i = 0; i < VG_TRAIL; i++) { ship.trailX[i] = ship.x; ship.trailY[i] = ship.y; }
  score = 0;
  stats = GameStats();
  combo = 0; comboTimer = 0; shake = 0; bombFlash = 0; overTimer = 0; time = 0;
  toastT = 0; lastStand = true; rescueCD = 20.f; lastModuleT = 0; trailT = 0;
  for (int i = 0; i < VG_MAX_PROJ; i++) projs[i] = Projectile();
  for (int i = 0; i < VG_MAX_ENEMY; i++) enemies[i] = Enemy();
  for (int i = 0; i < VG_MAX_PICKUP; i++) pickups[i] = Pickup();
  for (int i = 0; i < VG_MAX_VFX; i++) vfx[i] = Vfx();
  for (int i = 0; i < VG_MAX_BEAM; i++) beams[i] = Beam();
  for (int i = 0; i < VG_MAX_LANCE; i++) lances[i] = Lance();
  lanceT = 6.f;
  for (int i = 0; i < VG_MAX_ALLY; i++) allies[i] = Ally();
  for (int i = 0; i < VG_MAX_PART; i++) parts[i] = BossPart();
  nParts = 0; bossIdx = -1; bossCoreOpen = false; bossEnraged = false; bossGen = 0; bossRing = -1;
  sp = SetPiece();
  quest = Quest();
  scroll = ScrollCtl();
  scroll.speed = scroll.base;
  dir = Director();
  for (int i = 0; i < TAG_COUNT; i++) dir.tags[i] = 0;
  dir.bossCount[0] = dir.bossCount[1] = 0;
  dir.biome = BI_DRIFT;
  award = RunAward();
  applyLoadout();      // the hangar decides what's bolted on at launch (meta.cpp)
  recalcShip();
  ship.hull = ship.hullMax;
  ship.shield = ship.shieldMax;
  award.signalFrom = signalFrac();
  planSector();
}

void Game::input(const VgInput &in) {
  pin = in;
  switch (scene) {
    case VG_TITLE: {
      // two pills: LAUNCH (left) and HANGAR (right); A launches, C opens the hangar
      bool tapLaunch = in.touchEdge && in.touchY > 176 && in.touchX < 160;
      bool tapHangar = in.touchEdge && in.touchY > 176 && in.touchX >= 160;
      if (in.btnAEdge || tapLaunch) {
        resetRun(); scene = VG_PLAY;
        sound(S_JINGLE_START, 0.55f);
        toast("LAUNCHING FROM HAVEN", TC_ROUTE, 2.4f);
        log("run start seed=%08x sockets=%d drops=%d", (unsigned)rng.s, prof.sockets, prof.drops);
      } else if (in.btnCEdge || tapHangar) {
        scene = VG_HANGAR; hangarSel = 0;
        sound(S_UI_OK, 0.4f);
      }
      break;
    }
    case VG_HANGAR: hangarInput(in); break;
    case VG_PLAY: if (in.btnBEdge) scene = VG_PAUSE; break;
    case VG_PAUSE:
      if (in.btnBEdge) scene = VG_PLAY;
      else if (in.btnCEdge) {   // abandon: the run still counts toward rank
        ship.alive = false; overTimer = 0.01f;
        scene = VG_PLAY;
        log("run abandoned");
      }
      break;
    case VG_OVER:
      if (overTimer <= 0 && (in.btnAEdge || in.btnBEdge || in.btnCEdge || in.touchEdge)) scene = VG_TITLE;
      break;
  }
}

void Game::step(float dt) {
  if (scene == VG_OVER) { if (overTimer > 0) overTimer -= dt; stepStars(dt * 0.3f); stepVfx(dt); return; }
  if (scene != VG_PLAY) { stepStars(dt * 0.3f); return; }
  time += dt;
  if (comboTimer > 0) { comboTimer -= dt; if (comboTimer <= 0) combo = 0; }
  if (shake > 0) shake = fmaxf(0, shake - dt * 8.f);
  if (bombFlash > 0) bombFlash = fmaxf(0, bombFlash - dt * 2.5f);
  if (toastT > 0) toastT -= dt;
  lifelines(dt);

  stepScroll(dt);
  stepStars(dt);
  stepShip(dt);
  stepOptions(dt);
  fireWeapons(dt);
  stepOrbit(dt);
  stepProjectiles(dt);
  stepEnemies(dt);
  stepAllies(dt);
  stepPickups(dt);
  stepDirector(dt);
  questStep(dt);
  stepSetPiece(dt);
  bossStep(dt);
  stepTether(dt);
  stepLances(dt);
  stepVfx(dt);
  checkCollisions();
  if (ship.alive) stepMeta(dt);

  if (!ship.alive) {
    overTimer -= dt;
    if (overTimer <= 0) {
      scene = VG_OVER; overTimer = 1.2f;
      if (score > hiScore) hiScore = score;
      finishRun();
      sound(S_JINGLE_OVER, 0.65f);
      log("game over score=%u sectors=%u level=%u kills=%u quests=%u/%u salvage+%u", (unsigned)score, stats.sectors, ship.level,
          (unsigned)stats.kills, stats.questsWon, stats.questsWon + stats.questsLost, (unsigned)award.salvage);
    }
  }
}

// ================================================================ helpers
void Game::toast(const char *msg, uint8_t col, float secs) {
  // a fresh drop (livery / hardpoint / proficiency) holds the banner for a moment
  if (toastCol == TC_DROP && toastT > 1.2f && col != TC_DROP && col != TC_DANGER) return;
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

float Game::playerPower() const {
  float p = ship.stage + ship.level * 0.15f;
  for (int i = 0; i < VG_HP_SLOTS; i++) {
    const Hardpoint &h = ship.hp[i];
    if (h.mod != MOD_NONE && h.mod != MOD_AEGIS && h.mod != MOD_TRACTOR) p += h.level * 0.5f + h.stars * 0.3f;
  }
  return p + ship.options * 1.5f;
}

uint8_t Game::modLevel(uint8_t mod) const {
  uint8_t best = 0;
  for (int i = 0; i < slotCount(); i++) if (ship.hp[i].mod == mod && ship.hp[i].level > best) best = ship.hp[i].level;
  return best;
}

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

void Game::lifelines(float dt) {
  if (!ship.alive) return;
  if (rescueCD > 0) rescueCD -= dt;
  if (rescueCD <= 0 && ship.hull <= ship.hullMax * 0.34f) {
    for (int k = 0; k < VG_MAX_ALLY; k++) {
      if (allies[k].alive) continue;
      Ally &a = allies[k];
      a = Ally();
      a.alive = true; a.kind = AK_COURIER;
      bool left = ship.x > 160;
      a.x = left ? -20.f : 340.f; a.y = 46; a.vx = left ? 210.f : -210.f; a.life = 3.f;
      rescueCD = dir.layer ? 50.f + 8.f * dir.layer : 32.f;   // fewer bailouts in sub-space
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
  mult *= 1.f + dir.depth * 0.25f;   // further out pays more
  if (dir.layer) mult *= 2.f + dir.layer;
  score += (uint32_t)(pts * mult);
  combo++; comboTimer = 2.0f;
}
void Game::sound(uint8_t id, float amp, uint8_t param) { if (soundCb) soundCb(id, amp, param); }
void Game::rumble(float s) { if (rumbleCb) rumbleCb(s); }
void Game::log(const char *fmt, ...) {
  if (!logCb) return;
  char buf[140];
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
    v = Vfx();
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
      case VFX_ARC: v.maxLife = 0.14f; break;
      case VFX_LEVEL: v.maxLife = 0.9f; break;
      case VFX_SALVAGE: v.maxLife = 0.5f; break;
    }
    v.life = v.maxLife;
    return;
  }
}

void Game::arcVfx(float x0, float y0, float x1, float y1) {
  for (int i = 0; i < VG_MAX_VFX; i++) {
    if (vfx[i].alive) continue;
    spawnVfx(x0, y0, VFX_ARC, 1);
    vfx[i].x2 = x1; vfx[i].y2 = y1;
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

// ================================================================ the ship: sockets, levels, salvage
void Game::socketPos(int slot, float &x, float &y) const {
  static const int8_t P[3][4][2] = {
    {{-9, 4}, {9, 4}, {0, -11}, {0, 8}},
    {{-13, 3}, {13, 3}, {0, -13}, {0, 9}},
    {{-16, 1}, {16, 1}, {0, -16}, {0, 11}},
  };
  static const int8_t O[4][2] = {{-25, 7}, {25, 7}, {-33, -3}, {33, -3}};   // outriggers + wingtips
  if (slot < 4) { x = ship.x + P[ship.stage][slot][0]; y = ship.y + P[ship.stage][slot][1]; }
  else { x = ship.x + O[slot - 4][0]; y = ship.y + O[slot - 4][1]; }
}

void Game::recalcShip() {
  float aegis = 0;
  for (int i = 0; i < slotCount(); i++)
    if (ship.hp[i].mod == MOD_AEGIS) aegis += 1 + ship.hp[i].level / 4 + (ship.hp[i].level >= 10 ? 1 : 0);
  aegis = (aegis > 4 ? 4 : aegis) + prof.shieldGen;   // hangar shield generators stack on top
  ship.shieldMax = aegis > 5 ? 5 : aegis;
  if (ship.shield > ship.shieldMax) ship.shield = ship.shieldMax;
  float oldMax = ship.hullMax;
  ship.hullMax = 8.f + (ship.level - 1) * 0.55f + prof.plating * 1.5f;
  if (ship.hullMax > oldMax) ship.hull += ship.hullMax - oldMax;
}

void Game::gainModXp(int slot, int xp) {
  Hardpoint &h = ship.hp[slot];
  if (h.mod == MOD_NONE) return;
  gainProf(h.mod, (uint32_t)xp);
  xp = (int)(xp * profXp[h.mod] + 0.5f);
  h.xp = (uint16_t)(h.xp + xp);
  bool up = false;
  while (h.xp >= modXpNeed(h.level)) {
    h.xp = (uint16_t)(h.xp - modXpNeed(h.level));
    if (h.level < MOD_MAX_LEVEL) h.level++;
    else if (h.stars < MOD_MAX_STARS) h.stars++;
    else { h.xp = 0; addScore(2000); break; }
    up = true;
    // milestone evolutions at 5 and 10 are the big moments
    if (h.level == 5 || (h.level == 10 && h.stars == 0)) {
      static const char *EVO5[MOD_COUNT] = {"", "HELIX PULSE", "TWIN RAIL", "FLAK SCATTER", "SWARM HUNTER", "REFLECT AEGIS",
                                            "VACUUM TRACTOR", "FORKED ARC", "TWIN ORBIT", "WIDE NOVA", "PRISM BEAM"};
      static const char *EVO10[MOD_COUNT] = {"", "NOVA PULSE", "STORM RAIL", "SUPERNOVA", "CLUSTER HUNTER", "BASTION AEGIS",
                                             "SINGULARITY", "TEMPEST ARC", "BLADE STORM", "SUPERNOVA CORE", "ANNIHILATOR"};
      toast(h.level == 5 ? EVO5[h.mod] : EVO10[h.mod], TC_EPIC, 2.4f);
      shockwave(ship.x, ship.y, 0);
      bombFlash = 0.35f;   // a pulse, not a whiteout
      sound(S_JINGLE_AWARD, 0.6f);
      log("EVOLVE module %s -> level %d", VG_MOD_NAME[h.mod], h.level);
    }
  }
  if (up) {
    h.flash = 1.f;
    if (toastT <= 0 || toastCol == TC_GOOD) {
      char b[30];
      if (h.stars) snprintf(b, sizeof(b), "%s LV10 +%d*", VG_MOD_NAME[h.mod], h.stars);
      else snprintf(b, sizeof(b), "%s LV %d", VG_MOD_NAME[h.mod], h.level);
      toast(b, TC_GOOD, 1.3f);
    }
    sound(S_UI_OK, 0.45f);
    recalcShip();
  }
}

// a module card: same module = module XP; a free socket = mount; full = break it down
void Game::mountModule(uint8_t mod, uint8_t tier) {
  lastModuleT = time;
  int n = slotCount(), best = -1;
  for (int i = 0; i < n; i++) if (ship.hp[i].mod == mod && (best < 0 || ship.hp[i].level < ship.hp[best].level)) best = i;
  if (best >= 0) { gainModXp(best, 6 * tier); return; }
  int slot = -1;
  for (int i = 0; i < n; i++) if (ship.hp[i].mod == MOD_NONE) { slot = i; break; }
  if (slot < 0) { salvageModule(mod, tier, ship.x, ship.y - 10); return; }
  Hardpoint &h = ship.hp[slot];
  h = Hardpoint();
  h.mod = mod; h.level = tier; h.order = ship.mountSeq++; h.flash = 1.f;
  sound(S_UI_OK, 0.5f);
  rumble(0.2f);
  recalcShip();
  char b[30]; snprintf(b, sizeof(b), "%s MOUNTED", VG_MOD_NAME[mod]);
  toast(b, TC_GOOD, 1.5f);
  log("mount %s lv%d slot %d", VG_MOD_NAME[mod], tier, slot);
}

void Game::salvageModule(uint8_t mod, uint8_t tier, float x, float y) {
  ship.hull = fminf(ship.hullMax, ship.hull + 1.f + tier);
  gainXp(3 * tier);
  // the parts go into your weakest weapon
  int low = -1;
  for (int i = 0; i < slotCount(); i++) {
    const Hardpoint &h = ship.hp[i];
    if (h.mod == MOD_NONE || h.mod == MOD_AEGIS || h.mod == MOD_TRACTOR) continue;
    if (low < 0 || h.level * 10 + h.stars < ship.hp[low].level * 10 + ship.hp[low].stars) low = i;
  }
  if (low >= 0) gainModXp(low, 4 * tier);
  for (int k = 0; k < 6; k++) spawnVfx(x + rng.range(-8, 8), y + rng.range(-6, 6), VFX_SALVAGE, 1, 0, 0, (uint8_t)k);
  sound(S_SALVAGE, 0.5f);
  if (firstTimes(24, 3)) toast("SALVAGED: +HULL +XP", TC_GOOD, 1.8f);
  (void)mod;
}

void Game::gainXp(int n) {
  ship.xp += (uint32_t)n;
  ship.overdrive = fminf(1.f, ship.overdrive + n * 0.008f);
  while (ship.xp >= ship.xpNext) {
    ship.xp -= ship.xpNext;
    ship.level++;
    ship.xpNext = xpNeed(ship.level);
    ship.levelFlash = 1.f;
    uint8_t oldStage = ship.stage, oldSockets = ship.sockets, oldOpt = ship.options, oldTier = ship.vtier;
    ship.stage = stageAt(ship.level);
    uint8_t s = socketsAt(ship.level);
    if (s > ship.sockets) ship.sockets = s;
    ship.options = optionsAt(ship.level) + prof.drones;
    if (ship.options > VG_MAX_OPT) ship.options = VG_MAX_OPT;
    ship.vtier = vtierAt(ship.level);
    recalcShip();
    ship.hull = fminf(ship.hullMax, ship.hull + ship.hullMax * 0.25f);   // levelling patches you up
    spawnVfx(ship.x, ship.y, VFX_LEVEL, 26);
    sound(S_LEVEL, 0.55f);
    rumble(0.3f);
    if (ship.vtier > oldTier) {
      char b[30]; snprintf(b, sizeof(b), "ASCENSION: %s", TIER_NAME[ship.vtier]);
      toast(b, TC_EPIC, 2.8f);
      shockwave(ship.x, ship.y, 20 + dir.sector * 4);
      sound(S_JINGLE_BIG, 0.6f);
    } else if (ship.stage > oldStage) {
      toast(ship.stage == 2 ? "HULL MUTATED" : "HULL EVOLVED", TC_EPIC, 2.2f);
      shockwave(ship.x, ship.y, 12);
      if (ship.stage == 2) dir.tags[TAG_BIO_MUTATION] += 2;
      sound(S_JINGLE_AWARD, 0.6f);
    } else if (ship.sockets > oldSockets) {
      toast(ship.sockets - oldSockets > 1 ? "HARDPOINTS ONLINE" : "HARDPOINT ONLINE", TC_EPIC, 2.2f);
    } else if (ship.options > oldOpt) {
      toast("OPTION DRONE ONLINE", TC_EPIC, 2.2f);
    } else if (toastT <= 0) {
      char b[30]; snprintf(b, sizeof(b), "LEVEL %u", ship.level);
      toast(b, TC_GOOD, 1.2f);
    }
    log("LEVEL %u (sockets %u options %u tier %u)", ship.level, ship.sockets, ship.options, ship.vtier);
  }
}

void Game::stepShip(float dt) {
  Ship &s = ship;
  if (!s.alive) return;
  if (pin.hasTouch) {
    float tx = clampf(pin.touchX, 16, 304);
    float ty = clampf(pin.touchY - 26.f, 24, 222);
    s.vx = (tx - s.x) * 12.f;
    s.vy = (ty - s.y) * 12.f;
    float vmax = 520.f;
    if (s.towing >= 0 && s.towing < quest.n) vmax = quest.nodes[s.towing].type == QN_POD ? 110.f : 190.f;
    float spd = sqrtf(s.vx * s.vx + s.vy * s.vy);
    if (spd > vmax) { s.vx *= vmax / spd; s.vy *= vmax / spd; }
  } else {
    s.vx *= 0.85f; s.vy *= 0.85f;
  }
  s.x = clampf(s.x + s.vx * dt, 14, 306);
  s.y = clampf(s.y + s.vy * dt, 22, 226);
  // path history for the trailing option drones
  trailT += dt;
  if (trailT >= 1.f / 60.f) {
    trailT -= 1.f / 60.f;
    s.trailHead = (uint8_t)((s.trailHead + 1) % VG_TRAIL);
    s.trailX[s.trailHead] = s.x; s.trailY[s.trailHead] = s.y;
  }

  if (s.invuln > 0) s.invuln -= dt;
  if (s.hitFlash > 0) s.hitFlash -= dt * 3.f;
  if (s.bombCD > 0) s.bombCD -= dt;
  if (s.evolveFlash > 0) s.evolveFlash -= dt * 0.8f;
  if (s.levelFlash > 0) s.levelFlash -= dt * 1.2f;
  for (int i = 0; i < VG_HP_SLOTS; i++) if (s.hp[i].flash > 0) s.hp[i].flash -= dt * 2.f;

  if (s.shieldMax > 0 && s.shield < s.shieldMax) {
    float best = 0;
    for (int i = 0; i < slotCount(); i++) if (s.hp[i].mod == MOD_AEGIS) best = fmaxf(best, s.hp[i].level);
    s.shieldRegen += dt;
    float need = fmaxf(3.5f, 8.f - best * 0.45f);
    if (s.shieldRegen >= need) { s.shieldRegen = 0; s.shield = fminf(s.shieldMax, s.shield + 1); sound(S_STEP, 0.25f, 19); }
  }

  if (s.odActive > 0) s.odActive -= dt;
  if (s.overdrive >= 1.f && s.odActive <= 0 && firstTimes(22, 3)) toast("OVERDRIVE READY - PRESS A", TC_GOOD, 2.6f);
  if (pin.btnAEdge && s.overdrive >= 1.f && s.odActive <= 0) {
    s.odActive = 6.f; s.overdrive = 0;
    spawnVfx(s.x, s.y, VFX_RING, 26, 0, 0, 0);
    sound(S_WARP, 0.5f);
    rumble(0.4f);
    log("overdrive");
  }
  if (pin.btnCEdge) fireBomb();

  float hp = s.hull / s.hullMax;
  if (hp < 0.6f && rng.f01() < dt * (hp < 0.3f ? 8.f : 3.f))
    spawnVfx(s.x + rng.range(-6, 6), s.y + rng.range(2, 8), VFX_SMOKE, hp < 0.3f ? 5 : 3.5f, rng.range(-20, 20), 22);
  if (hp < 0.3f && rng.f01() < dt * 6.f)
    spawnVfx(s.x + rng.range(-8, 8), s.y + rng.range(-6, 6), VFX_SPARK, 1, rng.range(-50, 50), rng.range(-50, 20), 1);
}

void Game::fireBomb() {
  if (!ship.alive || ship.bombs == 0 || ship.bombCD > 0) return;
  ship.bombs--; ship.bombCD = 1.2f;
  shockwave(ship.x, ship.y, (int)((40 + dir.sector * 8) * (1.f + ship.level * 0.03f)));
  ship.invuln = fmaxf(ship.invuln, 1.0f);
  sound(S_KNOCKER, 0.9f);
  rumble(1.0f);
  log("bomb (%d left)", ship.bombs);
}

void Game::playerHit(float dmg, bool pierceShield) {
  Ship &s = ship;
  if (!s.alive || s.invuln > 0) return;
  if (s.towing >= 0) { s.towing = -1; sound(S_GATE, 0.4f); }
  if (s.shield >= 1.f && !pierceShield) {
    s.shield -= 1.f; s.shieldRegen = 0; s.invuln = 0.6f;
    log("shield absorbs (%.0f left)", s.shield);
    spawnVfx(s.x, s.y, VFX_RING, 20, 0, 0, 0);
    sound(S_RUBBER, 0.5f);
    rumble(0.3f);
    // REFLECT AEGIS (lv5+): the bubble throws the hit back as a ring of bolts
    if (modLevel(MOD_AEGIS) >= 5)
      for (int k = 0; k < 10; k++) shootPlayer(SPR_SHOT_PULSE, s.x, s.y, k * 36.f, 300, 2 + modLevel(MOD_AEGIS) / 2, 3, 0.6f, 0);
    return;
  }
  if (s.hull - dmg <= 0 && lastStand) {
    lastStand = false;
    s.hull = 1; s.invuln = 2.6f; s.hitFlash = 1.f;
    s.odActive = 6.f; s.overdrive = 0;
    shockwave(s.x, s.y, 30 + dir.sector * 6);
    spawnVfx(s.x, s.y, VFX_RING, 40, 0, 0, 0);
    toast("CORE OVERLOAD!", TC_DANGER, 2.4f);
    sound(S_KNOCKER, 0.8f); sound(S_WARP, 0.5f);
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
      int e = nearestEnemy(p.x, p.y, 400, 0);
      float tx = 0, ty = 0; bool got = false;
      if (e >= 0) { tx = enemies[e].x; ty = enemies[e].y; got = true; }
      for (int k = 0; k < nParts && bossIdx >= 0; k++) {
        if (!parts[k].alive) continue;
        float px = enemies[bossIdx].x + parts[k].ox, py = enemies[bossIdx].y + parts[k].oy;
        if (!got || sqr(px - p.x) + sqr(py - p.y) < sqr(tx - p.x) + sqr(ty - p.y)) { tx = px; ty = py; got = true; }
      }
      if (got) {
        float dx = tx - p.x, dy = ty - p.y, l = sqrtf(dx * dx + dy * dy);
        if (l > 1) { p.vx += dx / l * 560.f * dt; p.vy += dy / l * 560.f * dt; }
      }
      float spd = sqrtf(p.vx * p.vx + p.vy * p.vy);
      if (spd > 290) { p.vx *= 290 / spd; p.vy *= 290 / spd; }
      if (rng.f01() < dt * 24) spawnVfx(p.x, p.y + 4, VFX_SMOKE, 1.5f, 0, 20);
    }
    if (p.flags & PF_HELIX) {
      p.ph += dt * 16.f;
      p.bx += p.vx * dt;
      p.x = p.bx + sinf(p.ph) * p.amp;
    } else {
      p.x += p.vx * dt;
    }
    p.y += p.vy * dt;
    p.life -= dt;
    if (p.life <= 0) { if (p.owner == PO_PLAYER) projectileExpired(p); p.alive = false; continue; }
    if (p.y < -30 || p.y > 270 || p.x < -30 || p.x > 350) p.alive = false;
  }
}

int Game::enemyShootAt(float x, float y, float tx, float ty, uint16_t spr, float speed, float spreadDeg, int dmg) {
  int cap = 16 + (dir.sector < 9 ? dir.sector : 9) * 2;
  if (dir.layer) cap = 34 + 8 * dir.layer > 60 ? 60 : 34 + 8 * dir.layer;
  if (enemyShots() >= cap) return -1;
  int i = allocProj(); if (i < 0) return -1;
  float dx = tx - x, dy = ty - y, l = sqrtf(dx * dx + dy * dy);
  if (l < 1) { dx = 0; dy = 1; l = 1; }
  dx /= l; dy /= l;
  if (spreadDeg != 0) {
    float a = spreadDeg * 0.0174533f, c = cosf(a), s = sinf(a);
    float nx = dx * c - dy * s, ny = dx * s + dy * c; dx = nx; dy = ny;
  }
  speed *= 1.f + (dir.sector < 12 ? dir.sector : 12) * 0.022f;
  dmg += dir.sector / 10;   // deep space hits harder (the hull grows to match)
  if (dir.layer) {          // sub-space: hits that matter, a little faster
    speed *= fminf(1.35f, subK(1.1f, 0.04f));
    dmg = (int)(dmg * subK(1.6f, 0.3f) + 0.5f);
  }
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
  // toughness follows depth, and (gently) your firepower, so the deep never turns into a shooting gallery
  float hs = hpScale() * (1.f + playerPower() * 0.045f);
  if (hs > 380.f) hs = 380.f;   // int16 hit points
  switch (k) {
    case EK_SCOUT: {
      static const uint16_t SP[3][2] = {{SPR_SCOUT_A, SPR_SCOUT_B}, {SPR_SCOUT_D, SPR_SCOUT_C}, {SPR_SCOUT_E, SPR_SCOUT_C}};
      e.spr = SP[dir.biome][rng.f01() < 0.5f ? 0 : 1];
      e.r = 9; e.hp = (int16_t)(2 * hs + sec / 3); e.vy = 60 + rng.range(0, 20);
      break;
    }
    case EK_INTER: e.spr = SPR_INTER_A; e.r = 11; e.hp = (int16_t)(7 * hs); e.vy = 70; break;
    case EK_BUG: e.spr = SPR_BUG_A; e.r = 10; e.hp = (int16_t)(6 * hs); e.vy = 34; break;
    case EK_SPIDER: e.spr = SPR_SPIDER_A; e.r = 11; e.hp = (int16_t)(9 * hs); e.vy = 50; e.vx = rng.f01() < 0.5f ? -90 : 90; break;
    case EK_GUNSHIP: e.spr = SPR_GUNSHIP_A; e.r = 14; e.hp = (int16_t)(26 * hs); e.vy = 40; break;
    case EK_HEAVY: e.spr = SPR_HEAVY_A; e.r = 13; e.hp = (int16_t)(42 * hs); e.vy = 22; break;
    case EK_BOUNTY: e.spr = SPR_INTER_A; e.r = 11; e.hp = (int16_t)(13 * hs); e.vy = 90; e.pattern = 9; break;
    case EK_TURRET: e.spr = SPR_TURRET_A; e.world = true; e.r = 9; e.hp = (int16_t)(10 * hs); e.fireCD = 1.2f + rng.f01(); break;
    case EK_ROCK: e.spr = SPR_ROCK_0; e.world = true; e.r = 10; e.hp = (int16_t)(9 * (1 + sec * 0.1f)); e.vx = rng.range(-12, 12); e.vy = rng.range(0, 14); break;
    case EK_ROCK_S: e.spr = SPR_ROCK_S; e.world = true; e.r = 6; e.hp = (int16_t)(3 * (1 + sec * 0.1f)); e.vx = rng.range(-20, 20); e.vy = rng.range(4, 22); break;
    case EK_MINE: e.spr = SPR_MINE_A; e.world = true; e.r = 6; e.hp = 2; e.vx = rng.range(-6, 6); break;
    case EK_BOSS1: e.spr = SPR_BOSS_LEVI; e.r = 18; e.hp = 1; e.vy = 30; break;
    case EK_BOSS2: e.spr = SPR_BOSS_CITA; e.r = 20; e.hp = 1; e.vy = 26; break;
  }
  if (e.hp < 1) e.hp = 1;
  e.maxHp = e.hp;
  // elites: rarer near Haven, common out in the deep (and at intensity peaks)
  if (k <= EK_BOUNTY) {
    float chance = dir.depth * 0.06f + (dir.iphase == IP_PEAK ? 0.08f : 0.f) + (dir.layer ? 0.08f + 0.06f * dir.layer : 0.f);
    if (chance > 0.75f) chance = 0.75f;
    if (dir.sector >= 3 && rng.f01() < chance) makeElite(i);
  }
  return i;
}

void Game::makeElite(int i) {
  Enemy &e = enemies[i];
  static const uint8_t F[4] = {EL_SHIELD, EL_ARMOR, EL_SPLIT, EL_HASTE};
  e.elite = F[rng.next() % 4];
  if (dir.depth >= 3 && rng.f01() < 0.4f) e.elite |= F[rng.next() % 4];
  e.hp = e.maxHp = (int16_t)fminf(e.hp * 1.6f + 2, 30000.f);
  if (e.elite & EL_SHIELD) e.shield = e.shieldMax = (int16_t)(e.maxHp * 0.6f + 2);
  if (e.elite & EL_HASTE) { e.vx *= 1.5f; e.vy *= 1.4f; }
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
  float aggr = (1.f + (dir.sector < 10 ? dir.sector : 10) * 0.06f + dir.tags[TAG_PLUM_HOSTILITY] * 0.02f) * fminf(1.8f, subK(1.2f, 0.08f));
  if (e.elite & EL_HASTE) aggr *= 1.35f;
  e.fireCD -= dt * aggr;
  if (e.courier) {   // the Armada courier runs, it doesn't fight
    e.vx = sinf(e.t * 1.7f) * 120.f; e.vy = 46;
    return;
  }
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
      if (e.fireCD <= 0 && onScreen && e.t < 2.6f) { e.fireCD = 1.1f; enemyShootAt(e.x, e.y + 8, tx, ty, SPR_EBOLT_M, 170); }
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
      e.spr = e.hp > e.maxHp * 2 / 3 ? SPR_ROCK_0 : (e.hp > e.maxHp / 3 ? SPR_ROCK_1 : SPR_ROCK_2);
      break;
    case EK_MINE: {
      float d2 = sqr(px - e.x) + sqr(py - e.y);
      if (e.phase == 0 && d2 < 46 * 46 && ship.alive) { e.phase = 1; e.t = 0; e.spr = SPR_MINE_HOT; sound(S_TILT, 0.25f); }
      if (e.phase == 1) {
        e.vx += (px - e.x) * 0.8f * dt; e.vy += (py - e.y) * 0.8f * dt;
        if (e.t > 0.9f) killEnemy(i, false);
      }
      break;
    }
    default: break;
  }
}

void Game::stepEnemies(float dt) {
  for (int i = 0; i < VG_MAX_ENEMY; i++) {
    Enemy &e = enemies[i];
    if (!e.alive) continue;
    e.t += dt;
    if (e.flash > 0) e.flash -= dt * 5.f;
    if (e.orbitCD > 0) e.orbitCD -= dt;
    if (e.kind < EK_BOSS1) enemyAI(i, dt);
    if (!e.alive) continue;
    e.x += e.vx * dt;
    e.y += e.vy * dt + (e.world ? scroll.speed * dt : 0);
    if (!e.world && e.kind < EK_BOSS1) e.x = clampf(e.x, 12, 308);
    if (e.y > 280 || e.y < -260 || e.x < -60 || e.x > 380) {
      if (e.courier && quest.active && quest.kind == Q_COURIER && quest.result == OUT_NONE) questResolve(OUT_FAILED);
      e.alive = false; continue;
    }
  }
}

void Game::damageEnemy(int i, int dmg, float hx, float hy) {
  Enemy &e = enemies[i];
  if (!e.alive) return;
  if (e.elite & EL_ARMOR) dmg = dmg > 1 ? (dmg + 1) / 2 : 1;
  if (e.shield > 0) {   // elite shield plates go first
    e.shield -= (int16_t)dmg;
    spawnVfx(hx, hy, VFX_SPARK, 1, rng.range(-40, 40), -30, 0);
    if (e.shield <= 0) { e.shield = 0; spawnVfx(e.x, e.y, VFX_RING, e.r + 6, 0, 0, 0); sound(S_GATE, 0.3f); }
    return;
  }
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
  uint8_t k = e.kind, elite = e.elite;
  bool courier = e.courier;
  if (k == EK_MINE) {
    for (int a = 0; a < 8; a++) {
      int p = enemyShootAt(x, y, x + cosf(a * 0.785f) * 10, y + sinf(a * 0.785f) * 10, SPR_EORB_P, 110);
      if (p >= 0) projs[p].life = 0.6f;
    }
    for (int j = 0; j < VG_MAX_ENEMY; j++)
      if (enemies[j].alive && enemies[j].kind < EK_BOSS1 && sqr(enemies[j].x - x) + sqr(enemies[j].y - y) < 34 * 34)
        damageEnemy(j, 8 + dir.sector * 2, enemies[j].x, enemies[j].y);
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
  if (elite & EL_SPLIT) for (int s = 0; s < 2; s++) { int j = spawnEnemy(EK_SCOUT, x + (s ? 8 : -8), y); if (j >= 0) enemies[j].vx = s ? 70.f : -70.f; }
  if (courier && quest.active && quest.kind == Q_COURIER && quest.result == OUT_NONE) {
    spawnPickup(x, y, PU_DATA);
    questResolve(OUT_SUCCESS);
  }
  if (!scored) return;
  static const uint16_t PTS[] = {100, 250, 200, 300, 600, 900, 700, 300, 50, 20, 80, 5000, 8000};
  addScore(PTS[k] * (elite ? 3 : 1));
  stats.kills++;
  ship.overdrive = fminf(1.f, ship.overdrive + (big ? 0.14f : 0.035f));
  int rich = 0;
  if (k == EK_INTER || k == EK_SPIDER || k == EK_BUG || k == EK_TURRET) rich = 1;
  if (k == EK_GUNSHIP || k == EK_BOUNTY) rich = 2;
  if (k == EK_HEAVY) rich = 3;
  if (elite) rich++;
  if (k != EK_ROCK && k != EK_ROCK_S && k != EK_MINE) dropLoot(x, y, rich);
}

void Game::dropLoot(float x, float y, int rich) {
  float r = rng.f01();
  if (rich == 0) { if (r < 0.4f) spawnPickup(x, y, PU_XP, 0, 0); return; }
  spawnPickup(x, y, PU_XP, 0, (uint8_t)(rich >= 2 ? 1 : 0));
  if (rich >= 2) spawnPickup(x + 6, y - 4, PU_XP, 0, (uint8_t)(rich >= 3 ? 2 : 1));
  float modChance = rich == 1 ? 0.07f : (rich == 2 ? 0.4f : 0.75f);
  if (time - lastModuleT > 34.f) modChance = 1.f;
  if (rng.f01() < modChance) {
    lastModuleT = time;
    // loot favours stacking what you fly; unlocked-in-hangar modules show up more
    float w[MOD_COUNT] = {0, 3, 2, 2, 1.5f, 1.2f, 1.f, 1.3f, 1.2f, 1.1f, 1.1f};
    for (int m = 1; m < MOD_COUNT; m++) {
      for (int s = 0; s < slotCount(); s++) if (ship.hp[s].mod == m) w[m] += 2.5f;
      if (prof.modUnlocked & (1u << m)) w[m] += 0.5f;
    }
    w[MOD_HUNTER] += dir.tags[TAG_PLUM_HOSTILITY] * 0.3f;
    w[MOD_AEGIS] += dir.tags[TAG_CONVOY_LOST] * 0.5f + (ship.hull < ship.hullMax * 0.5f ? 1.5f : 0);
    w[MOD_TRACTOR] += dir.tags[TAG_SALVAGE] * 0.4f;
    w[MOD_SCATTER] += dir.tags[TAG_BIO_MUTATION] * 0.3f;
    float tot = 0; for (int m = 1; m < MOD_COUNT; m++) tot += w[m];
    float pick = rng.f01() * tot; uint8_t mod = MOD_PULSE;
    for (int m = 1; m < MOD_COUNT; m++) { pick -= w[m]; if (pick <= 0) { mod = (uint8_t)m; break; } }
    uint8_t tier = (rng.f01() < 0.1f * dir.tags[TAG_SALVAGE] + dir.depth * 0.08f) ? 2 : 1;
    spawnPickup(x, y + 4, PU_MODULE, mod, tier);
  }
  if (ship.hull < ship.hullMax * 0.5f && rng.f01() < 0.06f * rich) spawnPickup(x - 6, y, PU_REPAIR);
  if (rich >= 2 && rng.f01() < 0.1f) spawnPickup(x, y - 8, PU_BOMB);
}

// ================================================================ pickups
void Game::spawnPickup(float x, float y, PickupKind k, uint8_t mod, uint8_t tier) {
  for (int i = 0; i < VG_MAX_PICKUP; i++) {
    if (pickups[i].alive) continue;
    Pickup &p = pickups[i];
    p = Pickup();
    p.alive = true; p.kind = k; p.mod = mod; p.tier = tier;
    p.x = clampf(x, 10, 310); p.y = y; p.vx = rng.range(-20, 20); p.vy = rng.range(-30, 0);
    p.life = (k == PU_PILOT || k == PU_DATA) ? 16.f : 10.f;
    p.bob = rng.range(0, 6);
    return;
  }
}

void Game::stepPickups(float dt) {
  float magnet = 22.f + ship.level * 0.6f;
  uint8_t tl = modLevel(MOD_TRACTOR);
  if (tl) magnet = fmaxf(magnet, 34.f + 10.f * tl);
  bool vacuum = tl >= 5 && fmodf(time, 4.f) < dt * 1.5f;   // VACUUM TRACTOR: periodic screen-wide pull
  for (int i = 0; i < VG_MAX_PICKUP; i++) {
    Pickup &p = pickups[i];
    if (!p.alive) continue;
    p.bob += dt * 4.f;
    if (p.cooldown > 0) p.cooldown -= dt;
    p.vx *= 1.f - dt * 1.5f;
    p.vy += (28.f - p.vy) * dt * 1.2f;
    float dx = ship.x - p.x, dy = ship.y - p.y, d = sqrtf(dx * dx + dy * dy);
    if (vacuum && p.kind != PU_MODULE && d > 1) { p.vx += dx / d * 260; p.vy += dy / d * 260; }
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
      case PU_XP: {
        int v = p.tier == 0 ? 1 : (p.tier == 1 ? 3 : 7);
        v += dir.depth;                       // deep-space crystals are richer
        gainXp(v); addScore(25);
        sound(S_STEP, 0.2f, (uint8_t)(24 + p.tier * 3));
        break;
      }
      case PU_REPAIR:
        ship.hull = fminf(ship.hullMax, ship.hull + 2 + ship.hullMax * 0.08f);
        sound(S_UI_OK, 0.4f);
        for (int k = 0; k < 4; k++) spawnVfx(ship.x + rng.range(-8, 8), ship.y + rng.range(-8, 8), VFX_WELD, 1);
        break;
      case PU_BOMB: if (ship.bombs < 3) ship.bombs++; else gainXp(5); sound(S_TARGET, 0.4f); break;
      case PU_CREDIT: addScore(500); gainXp(2); sound(S_STEP, 0.3f, 31); break;
      case PU_SCRAP: addScore(60); gainXp(1); sound(S_METAL, 0.2f); break;
      case PU_PILOT: addWingman(); break;
      case PU_DATA: {
        stats.data++; prof.dataCards++; profileDirty = true;
        gainXp(8);
        sound(S_DATA, 0.6f);
        if (prof.dataCards % 5 == 0) {
          prof.sets++;
          dir.tags[TAG_RELAY_HIDDEN]++;
          toast("STAR CHART COMPLETE", TC_EPIC, 2.8f);
          featLivery(0.3f);
          for (int k = 0; k < 6; k++) spawnPickup(ship.x + rng.range(-40, 40), 20.f - k * 10, PU_XP, 0, 2);
          log("star chart complete (%u sets)", prof.sets);
        } else {
          char b[30]; snprintf(b, sizeof(b), "DATA CARD %u/5", (unsigned)(prof.dataCards % 5));
          toast(b, TC_GOOD, 1.8f);
        }
        break;
      }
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
    if (v.kind == VFX_SALVAGE) {   // parts streak into the ship
      v.vx += (ship.x - v.x) * 30.f * dt; v.vy += (ship.y - v.y) * 30.f * dt;
      v.vx *= 0.9f; v.vy *= 0.9f;
    }
    v.x += v.vx * dt; v.y += v.vy * dt;
    if (v.kind == VFX_SMOKE) { v.vx *= 0.97f; v.r += dt * 6.f; v.y += scroll.speed * dt * 0.5f; }
    if (v.kind == VFX_SPARK) { v.vx *= 0.94f; v.vy *= 0.94f; }
    if (v.kind == VFX_LEVEL) { v.x = ship.x; v.y = ship.y; }
    if (v.life <= 0) v.alive = false;
  }
  for (int i = 0; i < VG_MAX_BEAM; i++) if (beams[i].life > 0) beams[i].life -= dt;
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
    a.alive = true; a.kind = AK_ESCORT; a.slot = (uint8_t)(n & 1);
    a.x = a.slot ? 60.f : 260.f; a.y = 260; a.vy = -90; a.life = 10.f;
    n--;
  }
  sound(S_JINGLE_SHORT, 0.4f);
  log("convoy escorts join");
}

void Game::addWingman() {
  if (ship.wingmen >= VG_MAX_WINGMEN) { gainXp(10); addScore(2000); toast("PILOT RESCUED", TC_GOOD, 1.6f); return; }
  for (int k = 0; k < VG_MAX_ALLY; k++) {
    if (allies[k].alive) continue;
    Ally &a = allies[k];
    a = Ally();
    a.alive = true; a.kind = AK_WINGMAN; a.slot = ship.wingmen;
    a.x = ship.x; a.y = ship.y + 10; a.life = 1e9f;
    ship.wingmen++;
    stats.pilots++;
    sound(S_RESCUE, 0.6f);
    char b[30]; snprintf(b, sizeof(b), "WINGMAN %u JOINS", ship.wingmen);
    toast(b, TC_EPIC, 2.0f);
    log("wingman %u", ship.wingmen);
    return;
  }
}

void Game::stepAllies(float dt) {
  static const int8_t FORM[VG_MAX_WINGMEN][2] = {{-30, 16}, {30, 16}, {-54, 28}, {54, 28}};
  for (int k = 0; k < VG_MAX_ALLY; k++) {
    Ally &a = allies[k];
    if (!a.alive) continue;
    a.life -= dt;
    if (a.kind == AK_COURIER) {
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
    float hx, hy;
    if (a.kind == AK_WINGMAN) {
      if (!ship.alive) { a.vy -= 200 * dt; a.y += a.vy * dt; if (a.y < -30) a.alive = false; continue; }
      hx = clampf(ship.x + FORM[a.slot][0], 10, 310); hy = fminf(ship.y + FORM[a.slot][1], 232.f);
      a.vx = (hx - a.x) * 5.f; a.vy = (hy - a.y) * 5.f;
    } else {
      hx = ship.x + (a.slot ? -34.f : 34.f); hy = fminf(ship.y + 6, 220.f);
      if (a.life > 0) { a.vx = (hx - a.x) * 3.f; a.vy = (hy - a.y) * 3.f; }
      else { a.vy -= 300 * dt; a.vx *= 0.95f; }
    }
    a.x += a.vx * dt; a.y += a.vy * dt;
    if (a.kind == AK_ESCORT && a.life < 0 && a.y < -30) { a.alive = false; continue; }
    a.fireCD -= dt;
    if (a.fireCD <= 0 && (a.life > 0 || a.kind == AK_WINGMAN)) {
      // wingmen grow with you: more bolts, harder hits
      int bolts = a.kind == AK_WINGMAN ? 1 + ship.level / 14 : 1;
      a.fireCD = a.kind == AK_WINGMAN ? 0.2f : 0.22f;
      for (int b = 0; b < bolts; b++)
        shootPlayer(SPR_SHOT_PULSE, a.x + (b - (bolts - 1) * 0.5f) * 4, a.y - 8, (b - (bolts - 1) * 0.5f) * 4, 360,
                    1 + ship.level / 10, 3, 0.9f, PF_ALLY);
    }
  }
}

// ================================================================ collisions
void Game::checkCollisions() {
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
        projectileHit(pr, e);
        if (pr.flags & PF_PIERCE) pr.hitMask |= 1u << e;
        else { pr.alive = false; consumed = true; }
      }
    }
    if (pr.alive) questOnShot(p);
  }
  if (!ship.alive) return;
  for (int p = 0; p < VG_MAX_PROJ; p++) {
    Projectile &pr = projs[p];
    if (!pr.alive || pr.owner != PO_ENEMY) continue;
    float rr = pr.r + VG_CORE_R;
    if (sqr(pr.x - ship.x) + sqr(pr.y - ship.y) < rr * rr) { pr.alive = false; playerHit((float)pr.damage); continue; }
    if (setPieceHit(pr.x, pr.y, pr.r, (float)pr.damage)) { pr.alive = false; continue; }
  }
  for (int e = 0; e < VG_MAX_ENEMY; e++) {
    Enemy &en = enemies[e];
    if (!en.alive || en.kind >= EK_BOSS1) continue;
    float rr = en.r * 0.7f + VG_CORE_R + 2;
    if (sqr(en.x - ship.x) + sqr(en.y - ship.y) < rr * rr) {
      if (en.kind == EK_MINE) { killEnemy(e, false); continue; }
      playerHit(en.kind == EK_ROCK_S ? 1.f : 2.f);
      damageEnemy(e, 4 + ship.level, en.x, en.y);
    }
  }
}

// ================================================================ void lances
void Game::stepLances(float dt) {
  for (int i = 0; i < VG_MAX_LANCE; i++) {
    Lance &l = lances[i];
    if (!l.alive) continue;
    l.t += dt;
    if (l.t >= l.warn && l.t - dt < l.warn) {
      sound(S_ARC, 0.5f); shake = fmaxf(shake, 0.4f);
    }
    if (l.t >= l.warn && l.t < l.warn + l.fire && ship.alive) {
      float d = l.vertical ? fabsf(ship.x - l.pos) : fabsf(ship.y - l.pos);
      if (d < 6.f) playerHit(2.f + dir.depth * 0.5f, true);   // lances burn through shields
    }
    if (l.t > l.warn + l.fire + 0.2f) l.alive = false;
  }
  if (dir.depth < 3 || !ship.alive || scroll.state == SC_WARP || dir.iphase == IP_RELIEF) return;
  lanceT -= dt * (dir.iphase == IP_PEAK ? 2.2f : 0.7f) * (1.f + (dir.depth - 3) * 0.3f);
  if (lanceT > 0) return;
  lanceT = 5.f;
  for (int i = 0; i < VG_MAX_LANCE; i++) {
    if (lances[i].alive) continue;
    Lance &l = lances[i];
    l = Lance();
    l.alive = true;
    l.vertical = rng.f01() < 0.65f;
    l.pos = l.vertical ? clampf(ship.x + rng.range(-6, 6), 12, 308) : clampf(ship.y + rng.range(-6, 6), 30, 226);
    l.warn = fmaxf(0.75f, 1.2f - dir.depth * 0.06f);
    if (firstTimes(27, 2)) toast("VOID LANCE - DODGE IT", TC_DANGER, 2.0f);
    break;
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
  memcpy(s.beams, beams, sizeof(beams));
  memcpy(s.lances, lances, sizeof(lances));
  memcpy(s.allies, allies, sizeof(allies));
  memcpy(s.stars, stars, sizeof(stars));
  for (int k = 0; k < VG_MAX_OPT; k++) optionPos(k, s.optX[k], s.optY[k]);
  s.quest = quest;
  s.sp = sp;
  memcpy(s.parts, parts, sizeof(parts));
  s.nParts = nParts; s.bossCoreOpen = bossCoreOpen; s.bossEnraged = bossEnraged; s.bossGen = bossGen; s.bossRing = bossRing;
  s.scroll = scroll;
  s.biome = dir.biome; s.nextBiome = dir.pendingBiome; s.depth = dir.depth; s.sector = dir.sector;
  s.layer = dir.layer; s.layerSector = dir.layerSector;
  memcpy(s.tags, dir.tags, sizeof(dir.tags));
  s.stats = stats;
  s.shake = shake; s.bombFlash = bombFlash;
  memcpy(s.toast, toastMsg, sizeof(s.toast));
  s.toastT = toastT; s.toastCol = toastCol; s.lastStandReady = lastStand;
  s.prof = prof;
  s.hangarSel = hangarSel;
  s.signalFrac = signalFrac();
  s.award = award;
}
