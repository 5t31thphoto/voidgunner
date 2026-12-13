// VOIDGUNNER — kinetic spatial quests ("pinball logic"), set-pieces, bosses
// Every quest is a little node graph living in the playfield. Nothing pauses, nothing pops
// up: progress is read off rings, conduits, sirens, hull welds and rising chimes. A failed
// quest never ends the run; it resolves and nudges the run director's world tags instead.
#include "game.h"
#include "../engine/audio.h"
#include <stdio.h>

static const char *Q_NAME[] = {"none", "relay", "gates", "defend", "salvage", "jumpstart", "tow", "fork", "boss", "courier", "portal"};

int Game::addNode(uint8_t type, float x, float y, float r) {
  if (quest.n >= VG_MAX_QNODE) return -1;
  int i = quest.n++;
  QNode &n = quest.nodes[i];
  n = QNode();
  n.type = type; n.x = x; n.y = y; n.r = r;
  return i;
}

// raiders that go for the protected entity
static void raid(Game &g, Rng &rng, int n, EnemyKind k) {
  for (int i = 0; i < n; i++) {
    float x = rng.f01() < 0.5f ? rng.range(20, 70) : rng.range(250, 300);
    g.spawnEnemy(k, x, -20.f - i * 24.f, (uint8_t)(rng.next() % 3));
  }
}

void Game::questStart(uint8_t kind) {
  quest = Quest();
  quest.kind = kind; quest.active = true;
  ship.towing = -1;
  int sec = dir.sector;
  bool arcQ = dir.chunk == CK_ARC;   // the Armada versions are longer and meaner
  switch (kind) {
    case Q_COURIER: {
      int e = spawnEnemy(EK_INTER, rng.f01() < 0.5f ? 60.f : 260.f, -20);
      if (e >= 0) {
        Enemy &c = enemies[e];
        c.courier = true; c.elite = EL_SHIELD;
        c.hp = c.maxHp = (int16_t)(c.hp * 3);
        c.shield = c.shieldMax = (int16_t)(c.maxHp / 2);
      }
      for (int k = 0; k < 2; k++) spawnEnemy(EK_BOUNTY, 80.f + k * 160.f, -50.f);
      break;
    }
    case Q_RELAY: {
      // 3-5 relays scroll in; the conduit order is not top-to-bottom, so the player has to
      // line up under the cued relay without clipping another one first
      int n = 3 + (sec >= 2 ? 1 : 0) + (sec >= 5 ? 1 : 0);
      if (n > 6) n = 6;
      uint8_t ord[6] = {0, 1, 2, 3, 4, 5};
      for (int i = n - 1; i > 0; i--) { int j = rng.next() % (i + 1); uint8_t t = ord[i]; ord[i] = ord[j]; ord[j] = t; }
      float px = rng.range(60, 260);
      for (int i = 0; i < n; i++) {
        float x = clampf(px + rng.range(-110, 110), 36, 284);
        int k = addNode(QN_RELAY, x, -24.f - i * 34.f, 9);
        quest.nodes[k].order = ord[i];
        px = x;
      }
      int c = addNode(QN_CACHE, rng.range(100, 220), -24.f - n * 34.f - 30.f, 10);
      (void)c;
      quest.need = (uint8_t)n; quest.window = 7.f + n + (arcQ ? 6.f : 0.f);
      break;
    }
    case Q_GATES: {
      int n = 4 + (sec >= 3 ? 1 : 0);
      float x = rng.range(90, 230);
      for (int i = 0; i < n; i++) {
        x = clampf(x + rng.range(-100, 100), 60, 260);
        int k = addNode(QN_GATE, x, -20.f - i * 92.f, 24.f - (sec > 4 ? 3 : 0));
        quest.nodes[k].order = (uint8_t)i;
      }
      quest.need = (uint8_t)n;
      break;
    }
    case Q_DEFEND: {
      sp = SetPiece();
      sp.kind = SP_FREIGHTER; sp.active = true; sp.x = 160; sp.y = -30;
      sp.hpMax = sp.hp = (20.f + sec * 2.5f) * (arcQ ? 1.5f : 1.f);
      addNode(QN_BEACON, sp.x, sp.y - 16, 12);
      quest.window = 24.f + (sec > 4 ? 4 : sec) + (arcQ ? 8.f : 0.f);
      beginApproach(64);
      sound(S_TILT, 0.3f);
      break;
    }
    case Q_SALVAGE: {
      sp = SetPiece();
      sp.kind = SP_WRECK; sp.active = true; sp.x = 160; sp.y = -34;
      sp.hpMax = sp.hp = 1;
      static const int8_t W[3][2] = {{-28, -4}, {4, 6}, {30, -6}};
      for (int i = 0; i < 3; i++) { int k = addNode(QN_WELD, sp.x + W[i][0], sp.y + W[i][1], 8); quest.nodes[k].order = (uint8_t)i; }
      quest.need = 3;
      beginApproach(76);
      break;
    }
    case Q_JUMPSTART: {
      sp = SetPiece();   // the gate is the anchor
      int v = addNode(QN_VORTEX, 160, -40, 16);
      (void)v;
      static const int8_t R[3][2] = {{-62, 18}, {62, 18}, {0, 58}};
      for (int i = 0; i < 3; i++) { int k = addNode(QN_RECEPT, 160 + R[i][0], -40 + R[i][1], 9); quest.nodes[k].order = (uint8_t)i; }
      quest.need = 3; quest.window = 50.f;
      beginApproach(62);
      break;
    }
    case Q_TOW: {
      sp = SetPiece();
      sp.kind = SP_FREIGHTER; sp.active = true; sp.x = 160; sp.y = -30;
      sp.hpMax = sp.hp = 999;    // the hauler is not the target, the pod is
      addNode(QN_RECEPT, sp.x, sp.y + 20, 10);
      quest.window = 45.f;
      beginApproach(30);
      break;
    }
    case Q_PORTAL: {
      // a dormant sub-space portal drifts past; tow the anchor into its frame to open it (optional)
      float rx = rng.range(100, 220);
      addNode(QN_PORTAL, rx, -40, 24);
      int c = addNode(QN_CELL, rx < 160 ? 286.f : 34.f, 236, 7);   // the anchor rises in from a low corner
      if (c >= 0) { quest.nodes[c].vy = -50.f; quest.nodes[c].aux = 1; }
      quest.window = 0; quest.aux = 0;
      toast(dir.layer ? "DEEPER PORTAL: TOW ANCHOR IN" : "SUB-SPACE PORTAL: TOW ANCHOR", TC_EPIC, 3.0f);
      sound(S_ARC, 0.5f);
      break;
    }
    case Q_FORK: {
      // two physical routes; colours signpost the biome behind each vortex
      float w[BI_COUNT] = {1.f + dir.tags[TAG_CONVOY_SAVED] * 0.3f,
                           1.f + dir.tags[TAG_PLUM_HOSTILITY] * 0.4f,
                           1.f + dir.tags[TAG_BIO_MUTATION] * 0.4f};
      w[dir.biome] *= 0.6f;
      static const uint8_t opts[BI_COUNT] = {BI_DRIFT, BI_PLUM, BI_HIVE};
      uint8_t a = pickWeighted(opts, w, BI_COUNT);
      w[a] = 0;
      uint8_t b = pickWeighted(opts, w, BI_COUNT);
      int l = addNode(QN_VORTEX, 78, -40, 18), r = addNode(QN_VORTEX, 242, -40, 18);
      quest.nodes[l].aux = a; quest.nodes[r].aux = b; quest.nodes[l].state = quest.nodes[r].state = QS_CUED;
      // the split itself: a spine of rocks down the middle
      for (int k = 0; k < 4; k++) {
        int e = spawnEnemy(k % 2 ? EK_ROCK_S : EK_ROCK, 160 + rng.range(-6, 6), -10.f - k * 22.f);
        if (e >= 0) { enemies[e].vx = 0; enemies[e].vy = 0; enemies[e].hp = 30; }
      }
      log("fork: left=%d right=%d", a, b);
      break;
    }
    default: break;
  }
  static const char *HOWTO[] = {"", "SHOOT RELAYS IN ORDER", "FLY THROUGH THE GATES", "DEFEND THE FREIGHTER",
                                "COVER THE SALVAGE DRONE", "TOW 3 CORES TO THE GATE", "TOW THE POD - GENTLY", "PICK A ROUTE"};
  if (kind >= Q_RELAY && kind <= Q_FORK && firstTimes((uint8_t)kind, 2)) toast(HOWTO[kind], kind == Q_FORK ? TC_ROUTE : TC_GOOD, 2.8f);
  log("quest start: %s", Q_NAME[kind]);
}

void Game::questResolve(uint8_t outcome) {
  if (quest.result != OUT_NONE) return;
  quest.result = outcome; quest.resolveT = 0; quest.flash = 1.f;
  bool ok = outcome == OUT_SUCCESS;
  if (quest.kind != Q_FORK && quest.kind != Q_PORTAL) { if (ok) stats.questsWon++; else stats.questsLost++; }
  float cx = (sp.active || quest.kind == Q_BOSS) ? sp.x : 160, cy = (sp.active || quest.kind == Q_BOSS) ? sp.y : 80;
  switch (quest.kind) {
    case Q_RELAY:
      if (ok) {
        dir.tags[TAG_RELAY_HIDDEN]++;
        for (int i = 0; i < quest.n; i++) if (quest.nodes[i].type == QN_CACHE) { cx = quest.nodes[i].x; cy = quest.nodes[i].y; quest.nodes[i].state = QS_DONE; }
        spawnPickup(cx, cy, PU_MODULE, (uint8_t)(1 + rng.next() % (MOD_COUNT - 1)), 1);
        for (int k = 0; k < 3; k++) spawnPickup(cx + rng.range(-16, 16), cy, PU_XP, 0, 1);
        sound(S_JINGLE_AWARD, 0.55f);
      } else {
        dir.tags[TAG_PLUM_HOSTILITY]++;   // the tripped alarm carries
        sound(S_TILT, 0.5f);
      }
      break;
    case Q_GATES:
      if (ok) {
        dir.tags[TAG_GATE_ACE]++;
        for (int k = 0; k < 5; k++) spawnPickup(ship.x + rng.range(-30, 30), ship.y - 40 - k * 8, PU_XP, 0, (uint8_t)(k == 0 ? 2 : 1));
        sound(S_JINGLE_AWARD, 0.55f);
      }
      break;
    case Q_DEFEND:
      if (ok) {
        sp.state = 2; sp.t = 0;
        dir.tags[TAG_CONVOY_SAVED]++;
        stats.freighters++;
        callAllies();
        spawnPickup(cx, cy + 20, PU_MODULE, (uint8_t)(1 + rng.next() % (MOD_COUNT - 1)), 1);
        spawnPickup(cx - 20, cy + 20, PU_REPAIR);
        for (int k = 0; k < 2; k++) spawnPickup(cx + 20 + k * 8, cy + 20, PU_CREDIT);
        sound(S_JINGLE_BIG, 0.6f);
      } else {
        sp.state = 3; sp.t = 0;
        dir.tags[TAG_CONVOY_LOST]++; dir.tags[TAG_PLUM_HOSTILITY]++;
        for (int k = 0; k < 6; k++) spawnVfx(sp.x + rng.range(-40, 40), sp.y + rng.range(-12, 12), VFX_BOOM, 22);
        for (int k = 0; k < 4; k++) spawnPickup(sp.x + rng.range(-40, 40), sp.y, PU_SCRAP);
        shake = 1.2f;
        sound(S_NUDGE, 0.9f); rumble(0.8f);
      }
      releaseLock();
      break;
    case Q_SALVAGE:
      if (ok) {
        sp.state = 2; sp.t = 0; sp.repair = 1;
        dir.tags[TAG_SALVAGE]++;
        for (int k = 0; k < 2; k++) spawnPickup(cx - 12 + k * 24, cy + 18, PU_MODULE, (uint8_t)(1 + rng.next() % (MOD_COUNT - 1)), (uint8_t)(dir.tags[TAG_SALVAGE] >= 3 ? 2 : 1));
        sound(S_JINGLE_BIG, 0.6f);
      } else {
        // the hulk vents; hive scavengers will smell it
        dir.tags[TAG_BIO_MUTATION]++;
        for (int k = 0; k < 6; k++) spawnPickup(sp.x + rng.range(-40, 40), sp.y + rng.range(-8, 8), PU_SCRAP);
        for (int k = 0; k < 4; k++) spawnVfx(sp.x + rng.range(-40, 40), sp.y, VFX_SMOKE, 6, 0, -10);
        sound(S_DRAIN, 0.6f);
      }
      releaseLock();
      break;
    case Q_JUMPSTART:
      if (ok) {
        for (int k = 0; k < 4; k++) spawnPickup(160 + rng.range(-40, 40), 100, PU_XP, 0, 1);
        sound(S_JINGLE_BIG, 0.6f);
      } else {
        dir.tags[TAG_PLUM_HOSTILITY]++;
        quest.nodes[0].state = QS_FAILED;
        for (int k = 0; k < 3; k++) spawnEnemy(EK_MINE, 120.f + k * 40, quest.nodes[0].y);
        sound(S_DRAIN, 0.6f);
        releaseLock();
      }
      break;
    case Q_TOW:
      if (ok) {
        sp.state = 2; sp.t = 0;
        dir.tags[TAG_CONVOY_SAVED]++;
        for (int k = 0; k < 4; k++) spawnPickup(sp.x + rng.range(-30, 30), sp.y + 30, PU_CREDIT);
        spawnPickup(sp.x, sp.y + 36, PU_MODULE, (uint8_t)(1 + rng.next() % (MOD_COUNT - 1)), 1);
        sound(S_JINGLE_BIG, 0.6f);
      } else {
        sp.state = 2; sp.t = 0;   // the hauler gives up and leaves
        dir.tags[TAG_PLUM_HOSTILITY]++; dir.tags[TAG_CONVOY_LOST]++;
        sound(S_DRAIN, 0.5f);
      }
      releaseLock();
      break;
    case Q_COURIER:
      if (!ok) sound(S_DRAIN, 0.5f);
      break;
    case Q_PORTAL:
      if (ok) { sound(S_JINGLE_BIG, 0.6f); rumble(0.6f); shake = 0.6f; }
      break;
    case Q_BOSS:
      if (ok) {
        stats.bosses++;
        featLivery(0.06f);
        // the boss's heart upgrades every weapon you carry
        for (int s = 0; s < slotCount(); s++) if (ship.hp[s].mod) gainModXp(s, 3 + bossGen);
        spawnPickup(cx + 20, cy, PU_DATA);
        for (int k = 0; k < 2; k++) spawnPickup(cx - 14 + k * 28, cy, PU_MODULE, (uint8_t)(1 + rng.next() % (MOD_COUNT - 1)), 2);
        for (int k = 0; k < 4; k++) spawnPickup(cx + rng.range(-30, 30), cy + rng.range(-10, 10), PU_XP, 0, 2);
        spawnPickup(cx, cy + 16, PU_REPAIR);
        spawnPickup(cx, cy + 26, PU_BOMB);
      }
      break;
    default: break;
  }
  ship.towing = -1;
  if (quest.arc) { if (ok) arcAdvance(); else toast("ARMADA: TRY AGAIN NEXT SECTOR", TC_DANGER, 2.4f); }
  {
    static const char *WIN[] = {"", "CACHE OPEN", "GATE ACE", "FREIGHTER SAVED", "HULL SALVAGED", "GATE LIT - FLY IN!", "DELIVERED", "", "", "COURIER DOWN", "PORTAL OPEN - FLY IN!"};
    static const char *LOSE[] = {"", "ALARM TRIPPED", "", "FREIGHTER LOST", "DRONE LOST", "GATE COLLAPSED", "POD LOST", "", "", "COURIER ESCAPED", "THE PORTAL FADES"};
    const char *m = ok ? WIN[quest.kind] : LOSE[quest.kind];
    if (quest.kind == Q_PORTAL) toast(m, ok ? TC_EPIC : TC_ROUTE, 2.4f);
    else if (m[0]) toast(m, ok ? TC_GOOD : TC_DANGER, 2.0f);
  }
  log("quest %s: %s  tags plum=%d bio=%d saved=%d lost=%d relay=%d salv=%d ace=%d", Q_NAME[quest.kind],
      ok ? "SUCCESS" : "FAILED", dir.tags[0], dir.tags[1], dir.tags[2], dir.tags[3], dir.tags[4], dir.tags[5], dir.tags[6]);
}

// ---------------------------------------------------------------- per-frame
void Game::questStep(float dt) {
  if (quest.flash > 0) quest.flash -= dt * 2.f;
  if (!quest.active) return;
  Quest &q = quest;
  // world-anchored nodes ride the scroll (a towed node follows the ship instead)
  for (int i = 0; i < q.n; i++) {
    QNode &n = q.nodes[i];
    if (n.type != QN_POD) n.t += dt;   // (pods use t as heat)
    if (ship.towing == i && n.state == QS_CUED) continue;
    n.x += n.vx * dt; n.y += n.vy * dt + scroll.speed * dt;
    n.vx *= 1.f - dt * 1.5f; n.vy *= 1.f - dt * 1.5f;
  }
  if (q.result != OUT_NONE) {
    q.resolveT += dt;
    bool done = q.resolveT > 2.0f;
    if (q.kind == Q_JUMPSTART && q.result == OUT_SUCCESS) {
      // the lit gate stays open a while: fly in for a warp shortcut, or leave it
      QNode &v = q.nodes[0];
      if (sqr(ship.x - v.x) + sqr(ship.y - v.y) < sqr(v.r + 6) && ship.alive) {
        uint8_t nb = (uint8_t)((dir.biome + 1 + rng.next() % 2) % BI_COUNT);
        beginWarp(nb);
        dir.qPos = (uint8_t)(dir.qLen - 1);   // skip ahead: the fork is behind us
        q.active = false; dir.chunkBusy = false;
        log("jumpstart warp shortcut");
        releaseLock();
        scroll.state = SC_WARP;
        return;
      }
      done = q.resolveT > 9.f;
      if (done) releaseLock();
    }
    if (q.kind == Q_PORTAL && q.result == OUT_SUCCESS) {
      // the open portal hangs high on screen for a while. Entering is a choice: hold the ship
      // inside it for 0.7 s (it never drifts down onto you). Leave it and it seals.
      QNode &v = q.nodes[0];
      v.y += (70.f - v.y) * fminf(1.f, dt * 2.f) - scroll.speed * dt;
      bool inside = ship.alive && sqr(ship.x - v.x) + sqr(ship.y - v.y) < sqr(v.r + 2);
      if (!inside) q.aux = 1;                         // you've let go of it: from now on, entering is a choice
      bool settled = fabsf(v.y - 70.f) < 12.f;
      q.window = (inside && q.aux && settled) ? q.window + dt : fmaxf(0.f, q.window - dt * 2.f);   // dwell
      q.progress = clampf(q.window / 0.7f, 0, 1);
      if (q.window >= 0.7f) {
        q.active = false; dir.chunkBusy = false;
        dir.qPos = (uint8_t)(dir.qLen - 1);   // the fork is behind us
        enterSubspace();
        return;
      }
      done = q.resolveT > 14.f;
      if (done) toast("THE PORTAL SEALS", TC_ROUTE, 2.0f);
    }
    if (q.kind == Q_BOSS) done = q.resolveT > 2.6f;
    if (done) { q.active = false; dir.chunkBusy = false; }
    return;
  }
  int sec = dir.sector;
  switch (q.kind) {
    case Q_RELAY: {
      if (q.seq > 0) {
        q.timer += dt;
        if (q.timer > q.window) {
          // window lapsed: the lit relays drop out, back to the first one
          for (int i = 0; i < q.n; i++) if (q.nodes[i].type == QN_RELAY) q.nodes[i].state = QS_IDLE;
          q.seq = 0; q.timer = 0; q.flash = 1.f;
          sound(S_TILT, 0.35f);
          log("relay window lapsed");
        }
      }
      for (int i = 0; i < q.n; i++) {
        QNode &n = q.nodes[i];
        if (n.type != QN_RELAY) continue;
        if (n.state != QS_DONE) n.state = (n.order == q.seq) ? QS_CUED : QS_IDLE;
        if (n.state != QS_DONE && n.y > 250) { questResolve(OUT_FAILED); break; }
      }
      q.progress = q.need ? q.seq / (float)q.need : 0;
      break;
    }
    case Q_GATES: {
      int passed = 0, hit = 0;
      for (int i = 0; i < q.n; i++) {
        QNode &n = q.nodes[i];
        if (n.state == QS_IDLE && ship.alive && n.y >= ship.y && n.y - scroll.speed * dt * 1.5f < ship.y + 1) {
          bool through = fabsf(ship.x - n.x) < n.r - 3;
          n.state = through ? QS_DONE : QS_FAILED;
          if (through) { q.seq++; sound(S_STEP, 0.45f, (uint8_t)(12 + q.seq * 3)); spawnVfx(n.x, n.y, VFX_RING, n.r, 0, 0, 0); gainXp(1); }
          else sound(S_GATE, 0.3f);
        }
        if (n.state == QS_IDLE && n.y > ship.y + 4) n.state = QS_FAILED;
        if (n.state != QS_IDLE) passed++;
        if (n.state == QS_DONE) hit++;
        // the brackets are solid
        if (ship.alive && n.state == QS_IDLE)
          for (int s = -1; s <= 1; s += 2)
            if (sqr(ship.x - (n.x + s * (n.r + 4))) + sqr(ship.y - n.y) < 7 * 7) playerHit(1);
        if (n.state == QS_IDLE && n.order == q.seq) n.aux = 1; else n.aux = 0;   // cue the next ring
      }
      q.progress = q.need ? hit / (float)q.need : 0;
      if (passed == q.n) questResolve(hit >= q.n - 1 ? OUT_SUCCESS : OUT_FAILED);
      break;
    }
    case Q_DEFEND: {
      QNode &b = q.nodes[0];
      b.x = sp.x; b.y = sp.y - 16;
      if (sp.state == 0 && scroll.state == SC_LOCKED) { sp.state = 1; sp.t = 0; log("freighter held, defend %.0fs", q.window); }
      if (sp.state != 1) break;
      q.timer += dt;
      q.progress = clampf(q.timer / q.window, 0, 1);
      b.state = q.progress < 1 ? QS_CUED : QS_DONE;
      if ((int)(q.progress * 8) != b.aux) { b.aux = (uint8_t)(q.progress * 8); sound(S_STEP, 0.3f, (uint8_t)(10 + b.aux * 2)); }
      if (dir.spawnT <= 0 && q.timer < q.window - 2) {
        dir.spawnT = clampf(3.0f - sec * 0.15f, 1.8f, 3.0f);
        EnemyKind k = (dir.biome == BI_HIVE) ? EK_BUG : (rng.f01() < 0.35f ? EK_INTER : EK_SCOUT);
        raid(*this, rng, (k == EK_SCOUT ? 3 : 2) + (sec >= 3 ? 1 : 0), k);
        for (int i = 0; i < VG_MAX_ENEMY; i++)
          if (enemies[i].alive && enemies[i].t == 0 && !enemies[i].world) enemies[i].huntsTarget = true;
      }
      if (sp.hp <= 0) questResolve(OUT_FAILED);
      else if (q.timer >= q.window) questResolve(OUT_SUCCESS);
      break;
    }
    case Q_SALVAGE: {
      for (int i = 0; i < q.n; i++) {
        static const int8_t W[3][2] = {{-28, -4}, {4, 6}, {30, -6}};
        q.nodes[i].x = sp.x + W[i][0]; q.nodes[i].y = sp.y + W[i][1];
      }
      if (sp.state == 0 && scroll.state == SC_LOCKED) {
        sp.state = 1; sp.drone = true; sp.dx = -20; sp.dy = sp.y + 30; sp.dhp = 8; sp.weld = 0;
        log("salvage drone deployed");
      }
      if (sp.state != 1 || !sp.drone) break;
      QNode &w = q.nodes[sp.weld];
      float tx = w.x, ty = w.y + 6;
      float ddx = tx - sp.dx, ddy = ty - sp.dy, d = sqrtf(ddx * ddx + ddy * ddy);
      if (d > 2) { float s = fminf(60.f * dt, d); sp.dx += ddx / d * s; sp.dy += ddy / d * s; }
      else {
        w.state = QS_CUED;
        float weldTime = 5.f + sec * 0.3f;
        sp.t += dt;
        if (rng.f01() < dt * 20) spawnVfx(w.x + rng.range(-5, 5), w.y + rng.range(-3, 3), VFX_WELD, 1, rng.range(-30, 30), rng.range(-40, 0));
        if (rng.f01() < dt * 4) sound(S_METAL, 0.12f);
        if (sp.t >= weldTime) {
          w.state = QS_DONE; sp.t = 0; sp.weld++;
          sound(S_STEP, 0.45f, (uint8_t)(12 + sp.weld * 4));
          if (sp.weld >= q.need) { sp.repair = 1; questResolve(OUT_SUCCESS); break; }
        }
        sp.repair = (sp.weld + sp.t / weldTime) / q.need;
      }
      q.progress = sp.repair;
      if (dir.spawnT <= 0) {
        dir.spawnT = clampf(3.6f - sec * 0.15f, 2.4f, 3.6f);
        EnemyKind k = (dir.biome == BI_DRIFT) ? EK_SCOUT : EK_BUG;
        raid(*this, rng, (k == EK_SCOUT ? 3 : 2) + (sec >= 3 ? 1 : 0), k);
        for (int i = 0; i < VG_MAX_ENEMY; i++)
          if (enemies[i].alive && enemies[i].t == 0 && !enemies[i].world) enemies[i].huntsTarget = true;
      }
      if (sp.dhp <= 0) {
        sp.drone = false;
        burst(sp.dx, sp.dy, 16);
        questResolve(OUT_FAILED);
      }
      break;
    }
    case Q_JUMPSTART: {
      QNode &v = q.nodes[0];
      bool held = scroll.state == SC_LOCKED;
      if (!held) break;
      // energy cores tumble in from the edges one at a time, each into a different corner
      if (q.aux < 3 && q.timer >= q.aux * 7.f) {
        int k = q.aux++;
        bool left = (k + (rng.next() & 1)) & 1;
        int c = addNode(QN_CELL, left ? -10.f : 330.f, rng.range(150, 215), 7);
        if (c >= 0) { q.nodes[c].vx = left ? 70.f : -70.f; q.nodes[c].vy = rng.range(-10, 10); }
        log("energy core %d adrift", k + 1);
      }
      q.timer += dt;
      int lit = 0;
      for (int i = 0; i < q.n; i++) {
        QNode &n = q.nodes[i];
        if (n.type == QN_RECEPT && n.state == QS_DONE) lit++;
        if (n.type != QN_CELL || n.state == QS_DONE) continue;
        if (n.x > 12 && n.x < 308) { n.x = clampf(n.x, 12, 308); n.y = clampf(n.y, 20, 228); }
        else if (n.state == QS_IDLE) n.vx = n.x < 160 ? 70.f : -70.f;   // keep it coming in
        // a cell brought to a free receptacle snaps in
        for (int j = 0; j < q.n; j++) {
          QNode &r = q.nodes[j];
          if (r.type != QN_RECEPT || r.state == QS_DONE) continue;
          if (sqr(n.x - r.x) + sqr(n.y - r.y) < sqr(r.r + 6)) {
            r.state = QS_DONE; n.state = QS_DONE; n.x = r.x; n.y = r.y; n.link = (uint8_t)j;
            if (ship.towing == i) ship.towing = -1;
            spawnVfx(r.x, r.y, VFX_FLASH, 10, 0, 0, 1);
            sound(S_STEP, 0.5f, (uint8_t)(12 + (lit + 1) * 5));
            rumble(0.3f);
            lit++;
            break;
          }
        }
      }
      q.progress = lit / 3.f;
      v.state = lit >= 3 ? QS_CUED : QS_IDLE;
      if (dir.spawnT <= 0) {
        dir.spawnT = clampf(4.2f - sec * 0.15f, 2.8f, 4.2f);
        raid(*this, rng, 2, dir.biome == BI_HIVE ? EK_SPIDER : EK_SCOUT);
      }
      if (lit >= 3) { questResolve(OUT_SUCCESS); log("warp gate lit"); }
      else if (q.timer > q.window) questResolve(OUT_FAILED);
      break;
    }
    case Q_TOW: {
      QNode &r = q.nodes[0];
      r.x = sp.x; r.y = sp.y + 22;
      if (sp.state == 0 && scroll.state == SC_LOCKED) {
        sp.state = 1;
        addNode(QN_POD, rng.f01() < 0.5f ? 34.f : 286.f, 214, 7);   // released in a far corner
        q.nodes[1].hp = (int16_t)(6 - (sec > 4 ? 1 : 0));
        // the hazard band is already moving when the pod is released
        for (int k = 0; k < 3; k++) {
          int e = spawnEnemy(EK_MINE, k % 2 ? 330.f : -10.f, 80.f + k * 35.f);
          if (e >= 0) { enemies[e].vx = k % 2 ? -45.f : 45.f; enemies[e].vy = 0; }
        }
        log("volatile pod waiting");
      }
      if (sp.state != 1 || q.n < 2) break;
      QNode &p = q.nodes[1];
      p.x = clampf(p.x, 12, 308); p.y = clampf(p.y, 20, 232);
      q.timer += dt;
      q.progress = clampf(1.f - (p.y - r.y) / 170.f, 0, 1);
      // hazard band: mines and rocks sliding across between pod and hauler
      if (dir.spawnT <= 0) {
        dir.spawnT = 1.5f;
        bool left = rng.f01() < 0.5f;
        int e = spawnEnemy(rng.f01() < 0.5f ? EK_MINE : EK_ROCK_S, left ? -10.f : 330.f, rng.range(70, 160));
        if (e >= 0) { enemies[e].vx = left ? rng.range(35, 60) : -rng.range(35, 60); enemies[e].vy = 0; }
        if (rng.f01() < 0.35f) { raid(*this, rng, 2, EK_SCOUT); }
        for (int i = 0; i < VG_MAX_ENEMY; i++)
          if (enemies[i].alive && enemies[i].t == 0 && !enemies[i].world) enemies[i].huntsTarget = true;
      }
      // pod vs hazards
      for (int i = 0; i < VG_MAX_ENEMY; i++) {
        Enemy &e = enemies[i];
        if (!e.alive || !e.world) continue;
        if (sqr(e.x - p.x) + sqr(e.y - p.y) < sqr(e.r + p.r)) {
          p.hp -= 2; spawnVfx(p.x, p.y, VFX_HIT, 6);
          killEnemy(i, false);
          if (ship.towing == 1) { ship.towing = -1; sound(S_GATE, 0.4f); }
        }
      }
      p.state = (ship.towing == 1) ? QS_CUED : QS_IDLE;
      // volatile: hauling it fast heats it (t holds heat 0..1); slow and steady keeps it stable
      float spd = sqrtf(p.vx * p.vx + p.vy * p.vy);
      if (ship.towing == 1 && spd > 38.f) p.t += (spd - 38.f) / 40.f * dt;
      else p.t = fmaxf(0.f, p.t - dt * 0.5f);
      if (p.t >= 1.f) {
        p.t = 0.45f; p.hp--;
        spawnVfx(p.x, p.y - 4, VFX_SMOKE, 5, 0, -20);
        spawnVfx(p.x, p.y, VFX_SPARK, 1, rng.range(-40, 40), -40, 1);
        sound(S_TILT, 0.3f);
      }
      if (p.hp <= 0) {
        p.state = QS_FAILED;
        burst(p.x, p.y, 26);
        for (int i = 0; i < VG_MAX_ENEMY; i++)
          if (enemies[i].alive && sqr(enemies[i].x - p.x) + sqr(enemies[i].y - p.y) < 50 * 50 && enemies[i].kind < EK_BOSS1) damageEnemy(i, 20, enemies[i].x, enemies[i].y);
        if (sqr(ship.x - p.x) + sqr(ship.y - p.y) < 40 * 40) playerHit(2);
        shake = 1.f;
        questResolve(OUT_FAILED);
      } else if (sqr(p.x - r.x) + sqr(p.y - r.y) < sqr(r.r + 8)) {
        r.state = QS_DONE; p.state = QS_DONE; p.x = r.x; p.y = r.y;
        spawnVfx(r.x, r.y, VFX_FLASH, 12, 0, 0, 1);
        questResolve(OUT_SUCCESS);
      } else if (q.timer > q.window) questResolve(OUT_FAILED);
      break;
    }
    case Q_PORTAL: {
      QNode &v = q.nodes[0];
      // the frame crawls past (scroll eased), the anchor stays on screen until it is used
      if (v.y > -10.f && v.y < 200.f) scroll.speed = fminf(scroll.speed, scroll.base * 0.3f);
      q.timer += dt;
      if (q.n > 1) {
        QNode &c = q.nodes[1];
        if (ship.towing != 1) {
          c.y -= scroll.speed * dt;               // the anchor hangs in place instead of scrolling away
          if (c.y < 150.f) c.vy = fmaxf(c.vy, 0.f);
          c.x = clampf(c.x, 14, 306); c.y = clampf(c.y, 30, 236);
        }
        q.progress = clampf(1.f - (sqrtf(sqr(c.x - v.x) + sqr(c.y - v.y)) - v.r) / 180.f, 0, 1);
        if (c.state != QS_DONE && v.y > 30.f && sqr(c.x - v.x) + sqr(c.y - v.y) < sqr(v.r + 4)) {
          c.state = QS_DONE; v.state = QS_CUED; c.x = v.x; c.y = v.y;
          if (ship.towing == 1) ship.towing = -1;
          spawnVfx(v.x, v.y, VFX_RING, 40, 0, 0, 0);
          spawnVfx(v.x, v.y, VFX_FLASH, 16, 0, 0, 1);
          questResolve(OUT_SUCCESS);
          log("sub-space portal open (layer %d -> %d)", dir.layer, dir.layer + 1);
          break;
        }
      }
      if (dir.spawnT <= 0) {   // something on the other side has noticed
        dir.spawnT = 4.5f;
        raid(*this, rng, 2, dir.biome == BI_HIVE ? EK_SPIDER : EK_SCOUT);
      }
      if (v.y > 250.f) questResolve(OUT_FAILED);
      break;
    }
    case Q_COURIER: {
      bool alive = false;
      for (int i = 0; i < VG_MAX_ENEMY; i++) if (enemies[i].alive && enemies[i].courier) alive = true;
      if (!alive) questResolve(OUT_FAILED);   // (a kill resolves it as a success first)
      break;
    }
    case Q_FORK: {
      if (scroll.state == SC_CRUISE && q.nodes[0].y > 30) scroll.speed = fminf(scroll.speed, scroll.base * 0.7f);
      for (int i = 0; i < q.n; i++) {
        QNode &v = q.nodes[i];
        if (ship.alive && sqr(ship.x - v.x) + sqr(ship.y - v.y) < sqr(v.r + 4)) {
          v.state = QS_DONE;
          beginWarp(v.aux);
          questResolve(OUT_SUCCESS);
          return;
        }
      }
      if (q.nodes[0].y > 260) {
        uint8_t pick = ship.x < 160 ? q.nodes[0].aux : q.nodes[1].aux;
        beginWarp(pick);
        questResolve(OUT_SUCCESS);
      }
      break;
    }
    default: break;
  }
}

// ---------------------------------------------------------------- sub-space
void Game::enterSubspace() {
  dir.layer++;
  dir.layerSector = dir.sector;
  // portal transit merges the volley: pairs of player shots fuse into one heavier shot, and the
  // shot budget shrinks for sub-space (see shootPlayer). Nobody notices; the frame rate does.
  int keep = -1;
  for (int i = 0; i < VG_MAX_PROJ; i++) {
    Projectile &p = projs[i];
    if (!p.alive) continue;
    if (p.owner == PO_ENEMY) { p.alive = false; continue; }   // nothing hostile follows you through
    if (keep < 0) { keep = i; continue; }
    projs[keep].damage = (int16_t)fminf((float)projs[keep].damage + p.damage, 30000.f);
    p.alive = false; keep = -1;
  }
  fuseBank = 0; fuseAcc = 0;
  for (int i = 0; i < VG_MAX_ENEMY; i++) if (enemies[i].alive && enemies[i].kind < EK_BOSS1) enemies[i].alive = false;
  uint8_t nb = (uint8_t)(rng.next() % BI_COUNT);
  scroll.state = SC_WARP; scroll.t = 0;
  dir.pendingBiome = nb;
  sound(S_WARP, 0.8f); sound(S_NOVA, 0.5f);
  rumble(0.9f); shake = 1.f;
  releaseLock();
  char b[30];
  bool first = dir.layer > prof.bestLayer;
  if (first) { prof.bestLayer = dir.layer; profileDirty = true; }
  snprintf(b, sizeof(b), first ? "NEW DEPTH: SUB-SPACE %d" : "SUB-SPACE LAYER %d", dir.layer);
  toast(b, first ? TC_DROP : TC_EPIC, 3.4f);
  if (first) { snprintf(b, sizeof(b), "REACHED SUB-SPACE %d", dir.layer); addAward(b, AW_HARDPOINT); }
  featLivery(first ? 1.f : 0.25f);
  log("SUB-SPACE layer %d (sector %d, power %.1f)", dir.layer, dir.sector, playerPower());
}

// ---------------------------------------------------------------- tractor tether
void Game::stepTether(float dt) {
  if (!quest.active || quest.result != OUT_NONE || !ship.alive) { if (!quest.active) ship.towing = -1; return; }
  float reach = 30.f;
  for (int i = 0; i < slotCount(); i++) if (ship.hp[i].mod == MOD_TRACTOR) reach = fmaxf(reach, 36.f + 4.f * ship.hp[i].level);
  if (ship.towing < 0) {
    for (int i = 0; i < quest.n; i++) {
      QNode &n = quest.nodes[i];
      if ((n.type != QN_CELL && n.type != QN_POD) || n.state != QS_IDLE) continue;
      if (sqr(n.x - ship.x) + sqr(n.y - ship.y) < reach * reach) {
        ship.towing = (int8_t)i; n.state = QS_CUED;
        sound(S_FLIP_UP, 0.35f);
        log("tether on node %d", i);
        break;
      }
    }
    return;
  }
  QNode &n = quest.nodes[ship.towing];
  if (n.state == QS_DONE || n.state == QS_FAILED) { ship.towing = -1; return; }
  n.state = QS_CUED;
  // the load swings on the beam, trailing behind the ship's motion
  float tx = ship.x - ship.vx * 0.05f, ty = ship.y + 20.f - ship.vy * 0.05f;
  float k = (n.type == QN_POD) ? 4.f : 6.f;
  n.vx += (tx - n.x) * k * dt * 6.f; n.vy += (ty - n.y) * k * dt * 6.f;
  n.vx *= 1.f - dt * 5.f; n.vy *= 1.f - dt * 5.f;
  n.x += n.vx * dt; n.y += n.vy * dt;
  if (sqr(n.x - ship.x) + sqr(n.y - ship.y) > sqr(reach * 2.6f)) { ship.towing = -1; n.state = QS_IDLE; sound(S_GATE, 0.4f); }
}

// ---------------------------------------------------------------- set-pieces
void Game::stepSetPiece(float dt) {
  if (!sp.active) return;
  if (sp.state == 0 || sp.state == 3 || sp.state == 1) sp.y += scroll.speed * dt;
  if (sp.state == 2) {
    sp.t += dt;
    if (sp.t > 1.2f) { sp.vy -= 60 * dt; sp.y += sp.vy * dt; }
    if (rng.f01() < dt * 10) spawnVfx(sp.x + rng.range(-40, -30), sp.y + rng.range(-6, 6), VFX_SPARK, 1, -60, 0, 0);
  }
  if (sp.state == 1 && sp.kind == SP_FREIGHTER && quest.kind == Q_DEFEND) {
    float f = sp.hp / sp.hpMax;
    if (f < 0.66f && rng.f01() < dt * (f < 0.33f ? 10 : 4)) spawnVfx(sp.x + rng.range(-30, 30), sp.y - 6, VFX_SMOKE, 4, 0, -20);
  }
  if (sp.state == 3 && rng.f01() < dt * 6) spawnVfx(sp.x + rng.range(-40, 40), sp.y, VFX_SMOKE, 5, 0, -15);
  if (sp.y < -80 || sp.y > 300) { sp.active = false; sp.kind = SP_NONE; }
}

bool Game::setPieceHit(float x, float y, float r, float dmg) {
  if (sp.active && sp.state == 1) {
    if (sp.kind == SP_FREIGHTER && quest.kind == Q_DEFEND && fabsf(x - sp.x) < 44 && fabsf(y - sp.y) < 14 + r) {
      sp.hp -= dmg;
      spawnVfx(x, y, VFX_HIT, 4);
      return true;
    }
    if (sp.kind == SP_WRECK && sp.drone && sqr(x - sp.dx) + sqr(y - sp.dy) < sqr(r + 7)) {
      sp.dhp -= dmg;
      spawnVfx(x, y, VFX_HIT, 4);
      sound(S_METAL, 0.3f);
      return true;
    }
  }
  if (quest.active && quest.kind == Q_TOW && quest.result == OUT_NONE && quest.n > 1) {
    QNode &p = quest.nodes[1];
    if (p.state != QS_DONE && sqr(x - p.x) + sqr(y - p.y) < sqr(r + p.r)) {
      p.hp -= (int16_t)dmg;
      spawnVfx(x, y, VFX_HIT, 4);
      sound(S_METAL, 0.3f);
      return true;
    }
  }
  return false;
}

void Game::questOnShot(int pi) {
  if (!quest.active || quest.result != OUT_NONE) return;
  Projectile &p = projs[pi];
  if (quest.kind != Q_RELAY) return;
  for (int i = 0; i < quest.n; i++) {
    QNode &n = quest.nodes[i];
    if (n.type != QN_RELAY || n.state == QS_DONE || n.y < 4) continue;
    if (sqr(p.x - n.x) + sqr(p.y - n.y) > sqr(p.r + n.r)) continue;
    p.alive = false;
    if (n.order == quest.seq) {
      n.state = QS_DONE; quest.seq++; quest.timer = 0;
      sound(S_STEP, 0.5f, (uint8_t)(12 + quest.seq * 3));
      spawnVfx(n.x, n.y, VFX_FLASH, 10, 0, 0, 0);
      if (quest.seq >= quest.need) questResolve(OUT_SUCCESS);
    } else {
      // wrong relay: the whole chain resets
      for (int j = 0; j < quest.n; j++) if (quest.nodes[j].type == QN_RELAY) quest.nodes[j].state = QS_IDLE;
      quest.seq = 0; quest.timer = 0; quest.flash = 1.f;
      spawnVfx(n.x, n.y, VFX_SPARK, 1, 0, -40, 1);
      sound(S_TILT, 0.4f);
    }
    return;
  }
}

// ---------------------------------------------------------------- bosses with structural clamps
void Game::arcAdvance() {
  dir.arcStep++;
  if (dir.arcStep >= 4) {
    toast("ARMADA BROKEN", TC_EPIC, 3.2f);
    if (!prof.arcDone) { prof.arcDone = 1; profileDirty = true; }
    for (int s = 0; s < slotCount(); s++) if (ship.hp[s].mod) gainModXp(s, 10);
    addWingman();
    featLivery(0.5f);
    log("armada arc complete");
  } else log("armada arc -> step %d", dir.arcStep);
}

void Game::bossStart(EnemyKind k, uint8_t extraGen) {
  int i = spawnEnemy(k, 160, -70);
  if (i < 0) { for (int j = 0; j < VG_MAX_ENEMY; j++) if (enemies[j].kind < EK_BOSS1 && enemies[j].alive) { enemies[j].alive = false; break; } i = spawnEnemy(k, 160, -70); }
  if (i < 0) return;
  bossIdx = (int8_t)i;
  int sec = dir.sector;
  Enemy &b = enemies[i];
  nParts = 0; bossCoreOpen = false; bossEnraged = false; bossRing = -1;
  // each time a boss comes back it returns bigger: more parts, satellites, a shield ring, an enrage
  uint8_t &cnt = dir.bossCount[k == EK_BOSS1 ? 0 : 1];
  if (cnt < 250) cnt++;
  bossGen = (uint8_t)(cnt + extraGen);
  float scale = (1.f + playerPower() * 0.3f) * (1.f + (bossGen - 1) * 0.22f) * subK(1.4f, 0.3f);
  if (k == EK_BOSS1) {
    // Mantis Leviathan: six gun-arms clamp a shielded core
    static const int8_t A[6][2] = {{-27, -29}, {27, -29}, {-37, 1}, {37, 1}, {-30, 17}, {30, 17}};
    for (int a = 0; a < 6; a++) {
      BossPart &p = parts[nParts++];
      p = BossPart();
      p.alive = true; p.ox = A[a][0]; p.oy = A[a][1]; p.r = 8;
      p.hp = p.maxHp = (int16_t)fminf((16 + sec * 3) * scale, 30000.f); p.fireCD = 1.f + a * 0.3f;
    }
    b.hp = b.maxHp = (int16_t)fminf((80 + sec * 10) * scale, 30000.f);
  } else {
    // Plum Citadel: four turret pods guard the reactor tanks
    static const int8_t A[4][2] = {{-34, -9}, {34, -9}, {-24, 13}, {24, 13}};
    for (int a = 0; a < 4; a++) {
      BossPart &p = parts[nParts++];
      p = BossPart();
      p.alive = true; p.ox = A[a][0]; p.oy = A[a][1]; p.r = 9;
      p.hp = p.maxHp = (int16_t)fminf((22 + sec * 3) * scale, 30000.f); p.fireCD = 1.2f + a * 0.4f;
    }
    b.hp = b.maxHp = (int16_t)fminf((100 + sec * 10) * scale, 30000.f);
  }
  int partHp = parts[0].maxHp;
  if (bossGen >= 2) {   // orbiting satellite turrets
    int ns = bossGen >= 5 ? 4 : 2;
    for (int a = 0; a < ns && nParts < VG_MAX_PART; a++) {
      BossPart &p = parts[nParts++];
      p = BossPart();
      p.alive = true; p.orbiter = true; p.r = 8;
      p.ang = a * 6.2832f / ns; p.orad = 66; p.aspd = 0.8f + bossGen * 0.05f;
      p.hp = p.maxHp = (int16_t)(partHp * 0.6f); p.fireCD = 1.5f + a * 0.5f;
    }
  }
  if (bossGen >= 3) bossRing = 0;   // a segmented shield ring with gaps, rotating
  if (b.maxHp > 30000) b.hp = b.maxHp = 30000;
  quest = Quest();
  quest.kind = Q_BOSS; quest.active = true;
  scroll.state = SC_LOCKED; scroll.t = 0;
  {
    static const char *MK[6] = {"", "", " MK II", " MK III", " MK IV", " OMEGA"};
    char b2[30];
    if (dir.chunk == CK_ARC) snprintf(b2, sizeof(b2), "ARMADA FLAGSHIP");
    else snprintf(b2, sizeof(b2), "%s%s", k == EK_BOSS1 ? "MANTIS LEVIATHAN" : "PLUM CITADEL", MK[bossGen > 5 ? 5 : bossGen]);
    toast(b2, TC_DANGER, 2.6f);
  }
  sound(S_JINGLE_BIG, 0.7f);
  rumble(0.5f);
  log("BOSS %s gen %d (parts %d x %d hp, core %d, power %.0f)", k == EK_BOSS1 ? "Mantis Leviathan" : "Plum Citadel", bossGen, nParts, parts[0].hp, b.hp, playerPower());
}

void Game::bossPartDestroyed(int k) {
  BossPart &p = parts[k];
  if (!p.alive) return;
  p.alive = false; p.hp = 0;
  if (bossIdx >= 0) {
    Enemy &b = enemies[bossIdx];
    burst(b.x + p.ox, b.y + p.oy, 18);
    b.flash = 1.f;
  }
  addScore(400);
  sound(S_DROP, 0.6f);
  // every clamp torn off pays out: the fight should snowball in the player's favour
  if (bossIdx >= 0) {
    float px = enemies[bossIdx].x + p.ox, py = enemies[bossIdx].y + p.oy;
    if (ship.hull < ship.hullMax * 0.7f) spawnPickup(px, py, PU_REPAIR);
    else if (ship.bombs == 0) spawnPickup(px, py, PU_BOMB);
    else spawnPickup(px, py, PU_XP, 0, 2);
    if (k == 0) spawnPickup(px + 8, py, PU_MODULE, (uint8_t)(1 + rng.next() % 4), 1);
  }
  rumble(0.4f);
  shake = fmaxf(shake, 0.5f);
  int alive = 0;
  for (int j = 0; j < nParts; j++) if (parts[j].alive) alive++;
  int need = (bossIdx >= 0 && enemies[bossIdx].kind == EK_BOSS1) ? 3 : 1;
  if (!bossCoreOpen && alive <= need) {
    bossCoreOpen = true;
    sound(S_JINGLE_SHORT, 0.5f);
    toast("CORE EXPOSED", TC_GOOD, 1.8f);
    log("boss core exposed");
  }
}

void Game::bossStep(float dt) {
  if (bossIdx < 0) return;
  Enemy &b = enemies[bossIdx];
  if (!b.alive) {
    bossIdx = -1; nParts = 0;
    if (quest.kind == Q_BOSS && quest.result == OUT_NONE) questResolve(OUT_SUCCESS);
    releaseLock();
    return;
  }
  // enter, then hold the top of the arena
  if (b.y < 62) b.vy = 34; else { b.vy = sinf(b.t * 0.7f) * 6.f; b.vx = sinf(b.t * 0.42f) * 48.f; }
  b.x = clampf(b.x, 70, 250);
  bool lev = b.kind == EK_BOSS1;
  for (int k = 0; k < nParts; k++) {   // satellites ride an ellipse around the hull
    BossPart &p = parts[k];
    if (!p.orbiter) continue;
    p.ang += p.aspd * dt;
    p.ox = cosf(p.ang) * p.orad; p.oy = sinf(p.ang) * p.orad * 0.55f + 6;
  }
  if (bossRing >= 0) bossRing += dt * (0.9f + bossGen * 0.08f) * (bossEnraged ? 1.6f : 1.f);
  if (bossGen >= 4 && bossCoreOpen && !bossEnraged) {
    bossEnraged = true;
    toast("ENRAGED", TC_DANGER, 1.8f);
    sound(S_ALARM, 0.6f);
    shake = 1.f;
  }
  if (bossEnraged && fmodf(b.t, 0.22f) < dt && ship.alive && fmodf(b.t, 6.3f) <= 4.5f) {
    // enraged spiral
    float a = b.t * 3.1f;
    enemyShootAt(b.x, b.y, b.x + cosf(a) * 10, b.y + sinf(a) * 10, SPR_EORB_V, 100);
  }
  int alive = 0;
  for (int k = 0; k < nParts; k++) {
    BossPart &p = parts[k];
    float px = b.x + p.ox, py = b.y + p.oy;
    if (p.flash > 0) p.flash -= dt * 5;
    if (!p.alive) {
      if (rng.f01() < dt * 5) spawnVfx(px + rng.range(-3, 3), py, VFX_SMOKE, 3, rng.range(-6, 6), -18);
      // a mutated Leviathan grows its arms back
      if (lev && dir.tags[TAG_BIO_MUTATION] >= 3 && !p.regrown && !p.orbiter) {
        p.fireCD -= dt;
        if (p.fireCD < -14.f) { p.alive = true; p.hp = p.maxHp / 2; p.regrown = 1; p.fireCD = 1; burst(px, py, 10); log("leviathan arm regrows"); }
      }
      continue;
    }
    alive++;
    p.fireCD -= dt;
    // rhythm: ~4.5 s volleys, then a 1.8 s breather where the guns recycle
    bool breather = fmodf(b.t, 6.3f) > 4.5f;
    if (p.fireCD <= 0 && b.y > 30 && ship.alive && !breather) {
      if (lev) {
        p.fireCD = 1.6f - fminf(0.6f, dir.sector * 0.05f);
        enemyShootAt(px, py + 6, ship.x, ship.y, SPR_EORB_M, 140, (k % 2 ? 6.f : -6.f));
      } else {
        p.fireCD = 1.3f;
        for (int s = -1; s <= 1; s++) enemyShootAt(px, py + 6, ship.x, ship.y, SPR_EORB_P, 125, s * 12.f);
      }
    }
  }
  b.fireCD -= dt;
  if (bossCoreOpen && b.fireCD <= 0 && ship.alive && fmodf(b.t, 6.3f) <= 4.5f) {
    float pct = b.hp / (float)b.maxHp;
    b.fireCD = pct < 0.4f ? 0.35f : 0.6f;
    if (lev) {
      for (int s = 0; s < 5; s++) {
        float a = b.t * 2.f + s * 1.2566f;
        enemyShootAt(b.x, b.y + 4, b.x + cosf(a) * 10, b.y + 4 + sinf(a) * 10, SPR_ESWIRL, 95);
      }
    } else {
      for (int s = -2; s <= 2; s++) enemyShootAt(b.x, b.y - 18, ship.x, ship.y, SPR_EBEAM, 150, s * 10.f, 2);
    }
  }
  // the Citadel launches interceptors when the Plum faction is out for blood
  if (!lev && dir.tags[TAG_PLUM_HOSTILITY] >= 3 && rng.f01() < dt * 0.18f && countEnemies(false) < 5) {
    int e = spawnEnemy(EK_BOUNTY, b.x + (rng.f01() < 0.5f ? -30.f : 30.f), b.y + 20);
    if (e >= 0) enemies[e].vy = 60;
  }
  // core smoke = health telemetry
  float pct = b.hp / (float)b.maxHp;
  if (bossCoreOpen && pct < 0.5f && rng.f01() < dt * (pct < 0.25f ? 12 : 5))
    spawnVfx(b.x + rng.range(-20, 20), b.y + rng.range(-20, 20), VFX_SMOKE, 5, 0, -20);
  // body contact
  if (ship.alive && sqr(ship.x - b.x) + sqr(ship.y - b.y) < sqr(b.r + 10)) playerHit(2);
  (void)alive;
}

bool Game::bossShot(int pi) {
  if (bossIdx < 0) return false;
  Projectile &p = projs[pi];
  Enemy &b = enemies[bossIdx];
  if (!b.alive) return false;
  if (bossRing >= 0) {   // the shield ring soaks shots except through its three gaps
    float dx = p.x - b.x, dy = (p.y - b.y) / 0.8f, d = sqrtf(dx * dx + dy * dy);
    if (d > 50 && d < 58) {
      float a = atan2f(dy, dx) - bossRing;
      a = fmodf(a, 2.0944f); if (a < 0) a += 2.0944f;   // three segments of 120 degrees
      if (a > 0.6f) { spawnVfx(p.x, p.y, VFX_SPARK, 1, 0, 30, 0); p.alive = false; return true; }
    }
  }
  for (int k = 0; k < nParts; k++) {
    BossPart &bp = parts[k];
    if (!bp.alive) continue;
    if (sqr(p.x - (b.x + bp.ox)) + sqr(p.y - (b.y + bp.oy)) > sqr(p.r + bp.r)) continue;
    bp.hp -= p.damage; bp.flash = 1;
    spawnVfx(p.x, p.y, VFX_HIT, 3);
    if (bp.hp <= 0) bossPartDestroyed(k);
    if (!(p.flags & PF_PIERCE)) p.alive = false;
    return !p.alive;
  }
  float cy = b.kind == EK_BOSS1 ? b.y + 3 : b.y - 22;
  if (sqr(p.x - b.x) + sqr(p.y - cy) < sqr(p.r + 14)) {
    if (bossCoreOpen) {
      b.hp -= p.damage;   // (core hits flicker the core glow, not the whole hull)
      spawnVfx(p.x, p.y, VFX_HIT, 4);
      if (b.hp <= 0) {
        float x = b.x, y = b.y;
        for (int s = 0; s < 8; s++) spawnVfx(x + rng.range(-40, 40), y + rng.range(-40, 40), VFX_BOOM, 26);
        killEnemy(bossIdx);
        shake = 2.f;
        sp.x = x; sp.y = y;
        log("boss destroyed");
      }
    } else {
      // shielded: shots skip off the core
      spawnVfx(p.x, p.y, VFX_SPARK, 1, rng.range(-60, 60), -40, 0);
    }
    p.alive = false;
    return true;
  }
  return false;
}
