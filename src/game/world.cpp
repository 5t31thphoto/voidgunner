// VOIDGUNNER — scroll state machine + run director (world tags, chunk queue, waves)
#include "game.h"
#include "../engine/audio.h"
#include <stdio.h>

static const char *CK_NAME[CK_COUNT] = {"combat", "field", "relay", "gates", "defend", "salvage",
                                        "jumpstart", "tow", "miniboss", "boss", "fork", "vault", "arc", "portal"};
static const char *DEPTH_NAME[6] = {"NEAR SPACE", "THE DRIFTLANDS", "NEBULA BELT", "THE DEEP", "VOID SHALLOWS", "VOID HEART"};

// enemy toughness out from Haven: gentle early, steep in the deep (the player out-scales it anyway)
float Game::hpScale() const {
  float s = (float)dir.sector;
  // sub-space has a floor of its own: deeper layers are tough however early you dive in
  if (dir.layer) s = fmaxf(s, 16.f + 4.f * dir.layer);
  return (1.f + 0.16f * s + 0.012f * s * s) * subK(1.6f, 0.4f);
}

// intensity director: build -> peak -> relief, so the run breathes
float Game::intensity() const {
  switch (dir.iphase) {
    case IP_BUILD: return (0.8f + 0.45f * clampf(dir.iT / 28.f, 0, 1)) * subK(1.25f, 0.08f);
    case IP_PEAK: return 1.6f * subK(1.2f, 0.06f);
    default: return 0.45f * subK(1.4f, 0.1f);   // sub-space relief is shorter on breath
  }
}
static const char *BI_NAME[BI_COUNT] = {"drift", "plum", "hive"};

// ================================================================ ScrollController
// CRUISE: steady downward scroll. APPROACH: a landmark is coming in; the scroll eases off
// so it comes to rest at lockAt. LOCKED: arena, scroll 0, an encounter owns the screen.
// WARP: streaking acceleration through a gate; the biome table swaps mid-streak.
void Game::beginApproach(float lockAt) {
  scroll.state = SC_APPROACH; scroll.t = 0; scroll.lockAt = lockAt;
  log("scroll: APPROACH (lock at %.0f)", lockAt);
}
void Game::releaseLock() {
  if (scroll.state == SC_CRUISE || scroll.state == SC_WARP) return;
  scroll.state = SC_CRUISE; scroll.t = 0;
  log("scroll: CRUISE");
}
void Game::beginWarp(uint8_t biome) {
  scroll.state = SC_WARP; scroll.t = 0;
  dir.pendingBiome = biome;
  sound(S_WARP, 0.7f);
  static const char *BT[BI_COUNT] = {"ENTERING THE DRIFT", "ENTERING PLUM REACH", "ENTERING THE HIVE"};
  toast(BT[biome], TC_ROUTE, 2.4f);
  rumble(0.6f);
  log("scroll: WARP -> %s", BI_NAME[biome]);
}

void Game::stepScroll(float dt) {
  scroll.t += dt;
  scroll.base = 46.f + (dir.sector < 10 ? dir.sector : 10) * 2.f;
  switch (scroll.state) {
    case SC_CRUISE:
      scroll.speed += (scroll.base - scroll.speed) * fminf(1.f, dt * (scroll.speed > scroll.base ? 1.2f : 1.5f));
      break;
    case SC_APPROACH: {
      // the owner of the approach (set-piece / gate) reports its anchor through sp.y or quest
      float anchor = -999;
      if (sp.active) anchor = sp.y;
      else if (quest.active && quest.n > 0) anchor = quest.nodes[0].y;
      float k = clampf((scroll.lockAt - anchor) / 80.f, 0, 1);
      float target = scroll.base * k;
      if (target < 8 && anchor < scroll.lockAt - 0.5f) target = 8;
      scroll.speed += (target - scroll.speed) * fminf(1.f, dt * 4.f);
      if (anchor >= scroll.lockAt - 0.5f) {
        scroll.state = SC_LOCKED; scroll.t = 0; scroll.speed = 0;
        log("scroll: LOCKED_ARENA");
      }
      break;
    }
    case SC_LOCKED:
      scroll.speed += (0 - scroll.speed) * fminf(1.f, dt * 6.f);
      break;
    case SC_WARP:
      if (scroll.t < 1.0f) scroll.speed += (720.f - scroll.speed) * fminf(1.f, dt * 2.5f);
      if (scroll.t >= 0.9f && dir.biome != dir.pendingBiome) {
        dir.biome = dir.pendingBiome;
        // anything still out there belongs to the old sector
        for (int i = 0; i < VG_MAX_ENEMY; i++)
          if (enemies[i].alive && enemies[i].world && enemies[i].y < 0) enemies[i].alive = false;
      }
      if (scroll.t > 1.4f) { scroll.state = SC_CRUISE; scroll.t = 0; log("scroll: CRUISE (%s)", BI_NAME[dir.biome]); }
      break;
  }
}

// ================================================================ RunDirector
uint8_t Game::pickWeighted(const uint8_t *opts, const float *w, int n) {
  float tot = 0;
  for (int i = 0; i < n; i++) tot += w[i] > 0 ? w[i] : 0;
  float r = rng.f01() * tot;
  for (int i = 0; i < n; i++) { if (w[i] <= 0) continue; r -= w[i]; if (r <= 0) return opts[i]; }
  return opts[n - 1];
}

void Game::planSector() {
  lastStand = true;   // CORE OVERLOAD recharges every sector
  uint8_t s = (uint8_t)(dir.sector > 255 ? 255 : dir.sector);
  uint8_t depth = s < 3 ? 0 : s < 6 ? 1 : s < 9 ? 2 : s < 12 ? 3 : s < 16 ? 4 : 5;
  if (depth != dir.depth) {
    dir.depth = depth;
    char b[30]; snprintf(b, sizeof(b), "DEPTH %d: %s", depth + 1, DEPTH_NAME[depth]);
    toast(b, TC_EPIC, 3.0f);
    log("depth -> %d", depth);
    if (depth >= 1) featLivery(0.08f);
  }
  const int16_t *T = dir.tags;
  uint8_t b = dir.biome;
  dir.qLen = 0; dir.qPos = 0;
  if (dir.sector == 0 && stats.sectors == 0) {
    // first sector is hand-ordered so every system shows up once
    static const uint8_t first[] = {CK_COMBAT, CK_RELAY, CK_COMBAT, CK_DEFEND, CK_COMBAT, CK_FORK};
    for (unsigned i = 0; i < sizeof(first); i++) dir.queue[dir.qLen++] = first[i];
    log("sector 0 (%s) planned", BI_NAME[b]);
    startChunk(dir.queue[0]);
    return;
  }
  if (T[TAG_RELAY_HIDDEN] > 0) { dir.queue[dir.qLen++] = CK_VAULT; dir.tags[TAG_RELAY_HIDDEN]--; }

  static const uint8_t mid[] = {CK_FIELD, CK_RELAY, CK_GATES};
  float wMid[3] = {b == BI_DRIFT ? 2.5f : 1.5f, 1.5f + (b == BI_PLUM ? 1.f : 0), 1.2f + T[TAG_GATE_ACE] * 0.3f};
  static const uint8_t setp[] = {CK_DEFEND, CK_SALVAGE, CK_JUMPSTART, CK_TOW};
  float wSet[4] = {
    (b == BI_DRIFT ? 3.f : b == BI_PLUM ? 1.5f : 0.7f) + T[TAG_CONVOY_SAVED] * 0.5f,
    (b == BI_HIVE ? 2.5f : b == BI_DRIFT ? 2.f : 1.f) + T[TAG_SALVAGE] * 0.5f + T[TAG_BIO_MUTATION] * 0.3f,
    (b == BI_PLUM ? 2.5f : 1.5f),
    (b == BI_PLUM ? 3.f : b == BI_DRIFT ? 1.5f : 0.5f) + T[TAG_PLUM_HOSTILITY] * 0.3f,
  };
  static const uint8_t late[] = {CK_FIELD, CK_RELAY, CK_GATES, CK_MINIBOSS};
  float wLate[4] = {1.5f, 1.2f, 1.2f, 0.6f + dir.sector * 0.25f + T[TAG_PLUM_HOSTILITY] * 0.2f};

  dir.queue[dir.qLen++] = CK_COMBAT;
  // The Plum Armada: a four-step story arc woven through the run (a failed step comes back)
  if (dir.arcStep < 4 && dir.sector >= 2 + dir.arcStep * 2) dir.queue[dir.qLen++] = CK_ARC;
  uint8_t m = pickWeighted(mid, wMid, 3);
  dir.queue[dir.qLen++] = m;
  dir.queue[dir.qLen++] = CK_COMBAT;
  dir.queue[dir.qLen++] = pickWeighted(setp, wSet, 4);
  dir.queue[dir.qLen++] = CK_COMBAT;
  float wl[4]; for (int i = 0; i < 4; i++) wl[i] = wLate[i] * (late[i] == m ? 0.3f : 1.f);
  dir.queue[dir.qLen++] = pickWeighted(late, wl, 4);
  if (dir.sector % 2 == 1) dir.queue[dir.qLen++] = CK_BOSS;
  // the sub-space portal: an optional way into sub-space (out in the Void Shallows), then ever deeper
  // (each deeper portal takes longer to turn up: 3 sectors into layer 1, 4 into layer 2, ...)
  int inLayer = dir.sector - dir.layerSector, gap = 2 + dir.layer;
  bool portal = dir.layer == 0 ? (dir.depth >= 4 && dir.sector % 2 == 0)
                             : (inLayer >= gap && (inLayer - gap) % 2 == 0);
  if (portal) dir.queue[dir.qLen++] = CK_PORTAL;
  dir.queue[dir.qLen++] = CK_FORK;

  char line[100]; int k = 0;
  for (int i = 0; i < dir.qLen && k < 90; i++) k += snprintf(line + k, sizeof(line) - k, "%s ", CK_NAME[dir.queue[i]]);
  log("sector %u (%s) planned: %s", dir.sector, BI_NAME[b], line);
  startChunk(dir.queue[0]);
}

void Game::startChunk(uint8_t ck) {
  dir.chunk = ck;
  dir.chunkDist = 0;
  dir.spawnT = 1.2f;
  dir.waves = 0;
  dir.chunkBusy = false;
  switch (ck) {
    case CK_COMBAT: dir.chunkLen = 820 + (dir.sector > 10 ? 10 : dir.sector) * 30; break;
    case CK_FIELD: dir.chunkLen = 700; break;
    case CK_VAULT: dir.chunkLen = 420; break;
    default: dir.chunkLen = 120; break;
  }
  log("chunk: %s", CK_NAME[ck]);
  switch (ck) {
    case CK_COMBAT:
      if (dir.tags[TAG_CONVOY_SAVED] > 0 && rng.f01() < 0.35f + 0.1f * dir.tags[TAG_CONVOY_SAVED]) callAllies();
      break;
    case CK_RELAY: questStart(Q_RELAY); dir.chunkBusy = true; break;
    case CK_GATES: questStart(Q_GATES); dir.chunkBusy = true; break;
    case CK_DEFEND: questStart(Q_DEFEND); dir.chunkBusy = true; break;
    case CK_SALVAGE: questStart(Q_SALVAGE); dir.chunkBusy = true; break;
    case CK_JUMPSTART: questStart(Q_JUMPSTART); dir.chunkBusy = true; break;
    case CK_TOW: questStart(Q_TOW); dir.chunkBusy = true; break;
    case CK_FORK: questStart(Q_FORK); dir.chunkBusy = true; break;
    case CK_PORTAL: questStart(Q_PORTAL); dir.chunkBusy = true; break;
    case CK_BOSS: {
      EnemyKind k = dir.biome == BI_HIVE ? EK_BOSS1 : dir.biome == BI_PLUM ? EK_BOSS2 : ((dir.sector / 2) % 2 ? EK_BOSS2 : EK_BOSS1);
      bossStart(k);
      dir.chunkBusy = true;
      break;
    }
    case CK_ARC: {
      static const char *ARC_T[4] = {"ARMADA 1/4: STOP THE COURIER", "ARMADA 2/4: CUT THEIR SIGNAL",
                                     "ARMADA 3/4: SAVE THE DEFECTOR", "ARMADA 4/4: THE FLAGSHIP"};
      dir.chunkBusy = true;
      if (dir.arcStep == 0) questStart(Q_COURIER);
      else if (dir.arcStep == 1) questStart(Q_RELAY);
      else if (dir.arcStep == 2) questStart(Q_DEFEND);
      else bossStart(EK_BOSS2, 2);
      quest.arc = true;
      toast(ARC_T[dir.arcStep], TC_EPIC, 3.0f);
      log("armada arc step %d", dir.arcStep);
      break;
    }
    case CK_MINIBOSS: {
      // a heavy with an escort screen; the scroll holds until it is down
      int h = spawnEnemy(EK_HEAVY, 160, -30);
      if (h >= 0) { enemies[h].hp = enemies[h].maxHp = (int16_t)(enemies[h].hp * 2); enemies[h].huntsTarget = false; }
      for (int s = 0; s < 2; s++) spawnEnemy(EK_GUNSHIP, s ? 230.f : 90.f, -60.f);
      scroll.state = SC_LOCKED; scroll.t = 0;
      log("scroll: LOCKED_ARENA (miniboss)");
      dir.chunkBusy = true;
      break;
    }
    case CK_VAULT: {
      // the hidden relay paid off: a ring of rocks around a sealed cache
      spawnField(5);
      int q = 0;
      for (int s = 0; s < 3; s++) { spawnPickup(rng.range(60, 260), -40.f - s * 30, PU_CREDIT); q++; }
      spawnPickup(160, -60, PU_MODULE, (uint8_t)(1 + rng.next() % (MOD_COUNT - 1)), 2);
      spawnPickup(120, -80, PU_DATA);
      sound(S_JINGLE_AWARD, 0.5f);
      toast("HIDDEN VAULT", TC_GOOD);
      break;
    }
    default: break;
  }
}

void Game::stepDirector(float dt) {
  dir.chunkDist += scroll.speed * dt;
  scroll.dist += scroll.speed * dt;
  // intensity cycle
  dir.iT += dt;
  float len = dir.iphase == IP_BUILD ? 30.f : dir.iphase == IP_PEAK ? 14.f : 9.f;
  if (dir.iT >= len) {
    dir.iT = 0;
    dir.iphase = (uint8_t)((dir.iphase + 1) % 3);
    if (dir.iphase == IP_PEAK && dir.sector >= 1 && firstTimes(25, 2)) toast("INCOMING", TC_DANGER, 1.6f);
    if (dir.iphase == IP_RELIEF && scroll.state == SC_CRUISE) {
      // the breather pays out: a drift of crystals
      for (int k = 0; k < 4 + dir.depth; k++) spawnPickup(rng.range(30, 290), -10.f - k * 14.f, PU_XP, 0, (uint8_t)(k % 3 == 0 ? 2 : 1));
    }
  }
  stepChunk(dt);
  if (scroll.state == SC_WARP) return;
  if (dir.chunkBusy || dir.chunkDist < dir.chunkLen) return;
  // combat chunks finish their last wave before moving on
  if ((dir.chunk == CK_COMBAT || dir.chunk == CK_MINIBOSS) && countEnemies(false) > 1 && dir.chunkDist < dir.chunkLen * 1.6f) return;
  dir.qPos++;
  if (dir.qPos >= dir.qLen) {
    dir.sector++; stats.sectors++;
    planSector();
    return;
  }
  startChunk(dir.queue[dir.qPos]);
}

void Game::stepChunk(float dt) {
  dir.spawnT -= dt;
  int sec = dir.sector;
  switch (dir.chunk) {
    case CK_COMBAT: {
      if (dir.chunkDist > dir.chunkLen) break;
      float in = intensity();
      int cap = (int)((8 + (sec > 10 ? 10 : sec)) * (0.6f + 0.4f * in));
      if (dir.spawnT <= 0 && countEnemies(false) < cap) {
        spawnWave();
        dir.spawnT = clampf(2.6f - sec * 0.12f, 1.0f, 2.6f) / in;
      }
      // ambient world dressing by biome
      if (rng.f01() < dt * (dir.biome == BI_DRIFT ? 0.35f : 0.15f)) spawnField(1);
      if (dir.biome == BI_PLUM && rng.f01() < dt * (0.08f + dir.tags[TAG_PLUM_HOSTILITY] * 0.03f)) spawnTurretPost();
      break;
    }
    case CK_FIELD:
      if (dir.chunkDist > dir.chunkLen) break;
      if (dir.spawnT <= 0) { spawnField(2); dir.spawnT = 1.1f; }
      if (dir.biome == BI_PLUM && rng.f01() < dt * 0.25f) spawnTurretPost();
      if (rng.f01() < dt * 0.25f && countEnemies(false) < 4) spawnWave();
      break;
    case CK_RELAY:
    case CK_GATES:
      // light traffic while the corridor runs
      if (dir.spawnT <= 0 && countEnemies(false) < 4) { spawnWave(); dir.spawnT = 4.5f; }
      break;
    case CK_MINIBOSS:
      if (dir.chunkBusy) {
        bool any = false;
        for (int i = 0; i < VG_MAX_ENEMY; i++) if (enemies[i].alive && enemies[i].kind == EK_HEAVY) any = true;
        if (!any) { dir.chunkBusy = false; releaseLock(); spawnPickup(160, 80, PU_MODULE, (uint8_t)(1 + rng.next() % 4), 1); }
        else if (dir.spawnT <= 0 && countEnemies(false) < 5) { spawnWave(); dir.spawnT = 5.f; }
      }
      break;
    default: break;
  }
}

void Game::spawnWave() {
  uint8_t b = dir.biome;
  int sec = dir.sector;
  const int16_t *T = dir.tags;
  // bounty hunters show up once the run has made enemies
  int heat = T[TAG_CONVOY_LOST] + T[TAG_PLUM_HOSTILITY];
  if (heat >= 2 && rng.f01() < 0.06f * heat) {
    for (int s = 0; s < 2; s++) spawnEnemy(EK_BOUNTY, s ? 250.f : 70.f, -20.f - s * 30);
    log("bounty hunters (heat %d)", heat);
    if (firstTimes(23, 2)) toast("BOUNTY HUNTERS", TC_DANGER);
    dir.waves++;
    return;
  }
  static const uint8_t K[] = {EK_SCOUT, EK_INTER, EK_BUG, EK_SPIDER, EK_GUNSHIP, EK_HEAVY};
  float w[6];
  if (b == BI_DRIFT)      { float t[6] = {5, 3, 0, 0, sec >= 1 ? 1.f : 0, sec >= 2 ? 0.5f : 0}; for (int i = 0; i < 6; i++) w[i] = t[i]; }
  else if (b == BI_PLUM)  { float t[6] = {3, 2, 0, 0, 2.f + T[TAG_PLUM_HOSTILITY] * 0.4f, sec >= 1 ? 1.f : 0}; for (int i = 0; i < 6; i++) w[i] = t[i]; }
  else                    { float t[6] = {2, 0.5f, 4.f + T[TAG_BIO_MUTATION] * 0.3f, 3, 0, sec >= 2 ? 0.5f : 0}; for (int i = 0; i < 6; i++) w[i] = t[i]; }
  if (dir.waves < 2 && sec == 0) { w[4] = 0; w[5] = 0; }
  EnemyKind k = (EnemyKind)pickWeighted(K, w, 6);
  // a stranded pilot now and then: grab the pod and your squadron grows
  if (dir.sector >= 1 && ship.wingmen < VG_MAX_WINGMEN && rng.f01() < 0.018f + dir.depth * 0.004f) {
    spawnPickup(rng.range(40, 280), -14, PU_PILOT);
    if (firstTimes(26, 2)) toast("PILOT POD: GRAB IT", TC_GOOD, 2.2f);
  }
  int n = 1;
  switch (k) {
    case EK_SCOUT: n = 3 + (int)(rng.f01() * (sec >= 2 ? 3 : 2)) + (dir.iphase == IP_PEAK ? 2 : 0); break;
    case EK_INTER: n = 2 + (sec >= 3 ? 1 : 0); break;
    case EK_BUG: n = 2 + (int)(rng.f01() * 2); break;
    case EK_SPIDER: n = 2; break;
    case EK_GUNSHIP: n = sec >= 3 ? 2 : 1; break;
    default: n = 1; break;
  }
  int form = rng.next() % 4;
  float baseX = rng.range(70, 250);
  uint8_t pat = (uint8_t)(rng.next() % 3);
  for (int i = 0; i < n; i++) {
    float x = baseX, y = -16.f - i * 22.f;
    if (form == 0) x = baseX + (i - (n - 1) * 0.5f) * 28.f;
    else if (form == 1) x = 40 + (i + 1) * (240.f / (n + 1));
    else if (form == 2) { x = (i % 2) ? 70.f : 250.f; y = -16.f - (i / 2) * 26.f; }
    else { x = baseX + sinf(i * 1.3f) * 40.f; }
    int e = spawnEnemy(k, clampf(x, 24, 296), y, pat);
    if (e >= 0) enemies[e].ax = i * 0.7f;
  }
  dir.waves++;
}

void Game::spawnField(int n) {
  for (int i = 0; i < n; i++) {
    float x = rng.range(24, 296), y = -20.f - rng.range(0, 60);
    float r = rng.f01();
    EnemyKind k = r < 0.45f ? EK_ROCK : EK_ROCK_S;
    if (dir.biome != BI_DRIFT && r > 0.75f) k = EK_MINE;
    spawnEnemy(k, x, y);
  }
}

void Game::spawnTurretPost() {
  float x = rng.range(40, 280);
  int r = spawnEnemy(EK_ROCK, x, -24);
  if (r >= 0) { enemies[r].vx = 0; enemies[r].vy = 0; enemies[r].hp = 14; }
  int t = spawnEnemy(EK_TURRET, x, -26);
  if (t >= 0) enemies[t].spr = (dir.tags[TAG_PLUM_HOSTILITY] >= 2) ? SPR_TURRET_B : SPR_TURRET_A;
}
