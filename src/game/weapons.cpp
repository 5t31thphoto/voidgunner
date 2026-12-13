// VOIDGUNNER — weapons: ten module types, levels 1..10 (+stars), evolutions at 5 and 10,
// trailing option drones, beams, chain lightning, blade orbits and novas.
#include "game.h"
#include "../engine/audio.h"
#include <string.h>

static Hardpoint s_opt[VG_MAX_OPT];   // what each option drone carries (copied from the ship)

static float dmgMulFor(const Hardpoint &h, uint16_t pilot) {
  return (1.f + 0.14f * (h.level - 1) + 0.12f * h.stars) * (1.f + 0.015f * (pilot - 1));
}
static int idmg(float v) { int d = (int)(v + 0.5f); return d < 1 ? 1 : d; }

#define VG_SHOT_BUDGET 84
int Game::shootPlayer(uint16_t spr, float x, float y, float angDeg, float spd, int dmg, float r, float life, uint8_t flags) {
  bool fused = false;
  // sub-space runs a leaner budget: more enemy fire needs the room (and the frame time)
  int budget = dir.layer ? VG_SHOT_BUDGET * 2 / 3 : VG_SHOT_BUDGET;
  if (playerShots >= budget) {
    fuseAcc += (float)budget / (float)(playerShots + 1);
    if (fuseAcc < 1.f) { fuseBank += dmg; if (fuseBank > 20000) fuseBank = 20000; return -1; }
    fuseAcc -= 1.f;
    dmg += (int)fuseBank; fuseBank = 0;
    if (dmg > 30000) dmg = 30000;
    fused = true;
  } else if (fuseBank) { dmg += (int)fuseBank; fuseBank = 0; if (dmg > 30000) dmg = 30000; }
  int i = allocProj(); if (i < 0) return -1;
  playerShots++;
  Projectile &p = projs[i];
  p = Projectile();
  float a = angDeg * 0.0174533f;
  p.alive = true; p.owner = PO_PLAYER; p.spr = spr; p.flags = flags;
  p.x = p.bx = x; p.y = y; p.vx = sinf(a) * spd; p.vy = -cosf(a) * spd;
  p.damage = (int16_t)dmg; p.r = fused ? r * 1.35f : r; p.life = life;
  return i;
}

int Game::nearestEnemy(float x, float y, float maxD, uint32_t skipMask) const {
  int best = -1; float bd = maxD * maxD;
  for (int e = 0; e < VG_MAX_ENEMY; e++) {
    const Enemy &en = enemies[e];
    if (!en.alive || en.kind >= EK_BOSS1 || en.y < -8 || (skipMask & (1u << e))) continue;
    float d = sqr(en.x - x) + sqr(en.y - y);
    if (en.kind == EK_ROCK || en.kind == EK_ROCK_S) d += 1600.f;   // ships before rocks
    if (d < bd) { bd = d; best = e; }
  }
  return best;
}

void Game::optionPos(int k, float &x, float &y) const {
  int idx = (ship.trailHead - (k + 1) * 12 + VG_TRAIL * 4) % VG_TRAIL;
  x = ship.trailX[idx]; y = ship.trailY[idx] + 4;
  // when the ship sits still the drones fan out instead of stacking on it
  float dx = x - ship.x, dy = y - ship.y;
  if (dx * dx + dy * dy < 14 * 14) {
    float a = time * 2.2f + k * 1.5708f;
    x = ship.x + cosf(a) * (16 + k * 4); y = ship.y + 8 + sinf(a) * 8;
  }
}

void Game::stepOptions(float) {
  // each drone carries a copy of one of your weapons, best first
  int order[VG_HP_SLOTS], n = 0;
  for (int i = 0; i < slotCount(); i++) {
    uint8_t m = ship.hp[i].mod;
    if (m == MOD_NONE || m == MOD_AEGIS || m == MOD_TRACTOR || m == MOD_ORBIT || m == MOD_NOVA) continue;
    order[n++] = i;
  }
  for (int a = 0; a < n; a++)
    for (int b = a + 1; b < n; b++)
      if (ship.hp[order[b]].level > ship.hp[order[a]].level) { int t = order[a]; order[a] = order[b]; order[b] = t; }
  for (int k = 0; k < VG_MAX_OPT; k++) {
    if (k >= ship.options || n == 0) { s_opt[k].mod = MOD_NONE; continue; }
    const Hardpoint &src = ship.hp[order[k % n]];
    if (s_opt[k].mod != src.mod) { s_opt[k] = Hardpoint(); s_opt[k].fireCD = k * 0.05f; }
    s_opt[k].mod = src.mod; s_opt[k].level = src.level; s_opt[k].stars = src.stars;
  }
}

void Game::fireWeapons(float dt) {
  if (!ship.alive) return;
  playerShots = 0;
  for (int i = 0; i < VG_MAX_PROJ; i++) if (projs[i].alive && projs[i].owner == PO_PLAYER) playerShots++;
  bool od = ship.odActive > 0;
  // hull gun: always there, grows with the pilot
  ship.baseCD -= dt;
  if (ship.baseCD <= 0) {
    ship.baseCD = (0.15f - ship.stage * 0.02f) * (od ? 0.5f : 1.f);
    int n = ship.stage >= 2 ? 3 : 2;
    int dmg = 1 + ship.level / 8;
    for (int k = 0; k < n; k++) {
      float off = (n == 2) ? (k ? 3.f : -3.f) : (k - 1) * 4.f;
      shootPlayer(SPR_SHOT_BASE, ship.x + off, ship.y - 12, n == 3 ? (k - 1) * 4.f : 0, 400, dmg, 3, 0.9f, 0);
    }
    sound(S_POP, 0.12f);
  }
  static const float TOE[VG_HP_SLOTS] = {-5, 5, 0, 0, -9, 9, -14, 14};
  for (int i = 0; i < slotCount(); i++) {
    Hardpoint &h = ship.hp[i];
    if (h.mod == MOD_NONE) continue;
    h.fireCD -= dt * (od ? 2.f : 1.f) * profRate[h.mod];
    if (h.aux > 0) h.aux -= dt;
    if (h.fireCD <= 0) {
      float sx, sy; socketPos(i, sx, sy);
      fireModule(h, sx, sy, TOE[i], dmgMulFor(h, ship.level) * profDmg[h.mod], dt, false);
    }
  }
  for (int k = 0; k < ship.options; k++) {
    Hardpoint &h = s_opt[k];
    if (h.mod == MOD_NONE) continue;
    h.fireCD -= dt * (od ? 2.f : 1.f) * profRate[h.mod];
    if (h.aux > 0) h.aux -= dt;
    if (h.fireCD <= 0) {
      float ox, oy; optionPos(k, ox, oy);
      fireModule(h, ox, oy, 0, dmgMulFor(h, ship.level) * profDmg[h.mod] * 0.55f, dt, true);
    }
  }
}

void Game::fireModule(Hardpoint &h, float sx, float sy, float toe, float dm, float, bool option) {
  int L = h.level;
  switch (h.mod) {
    case MOD_PULSE: {
      h.fireCD = fmaxf(0.06f, 0.13f - L * 0.006f);
      int bolts = 1 + (L - 1) / 3; if (bolts > 4) bolts = 4;
      for (int k = 0; k < bolts; k++) {
        float a = toe + (k - (bolts - 1) * 0.5f) * 6.f;
        int i = shootPlayer(SPR_SHOT_PULSE, sx, sy - 6, a, 390, idmg((1.1f + L * 0.08f) * dm), 3, 0.9f, L >= 5 ? PF_HELIX : 0);
        if (i >= 0 && L >= 5) { projs[i].amp = 5.f + L * 0.4f; projs[i].ph = (k & 1) ? 3.14f : 0.f; }
      }
      // NOVA PULSE: a ring of bolts every 1.4 s
      if (L >= 10 && h.aux <= 0) {
        h.aux = 1.4f;
        for (int k = 0; k < 12; k++) shootPlayer(SPR_SHOT_PULSE, sx, sy, k * 30.f, 300, idmg(1.5f * dm), 3, 0.7f, 0);
      }
      if (!option) spawnVfx(sx, sy - 8, VFX_MUZZLE, 6);
      break;
    }
    case MOD_RAIL: {
      h.fireCD = fmaxf(0.2f, 0.62f - L * 0.04f);
      int dmg = idmg((3 + L) * dm);
      uint8_t f = PF_PIERCE | (L >= 10 ? PF_ARCHIT : 0);
      if (L >= 5) {
        shootPlayer(SPR_SHOT_RAIL, sx - 4, sy - 8, toe * 0.3f, 560, dmg, 3.5f, 0.7f, f);
        shootPlayer(SPR_SHOT_RAIL, sx + 4, sy - 8, toe * 0.3f, 560, dmg, 3.5f, 0.7f, f);
      } else shootPlayer(SPR_SHOT_RAIL, sx, sy - 8, toe * 0.3f, 560, dmg, 3.5f, 0.7f, f);
      if (!option) { spawnVfx(sx, sy - 10, VFX_MUZZLE, 9); sound(S_METAL, 0.2f); }
      break;
    }
    case MOD_SCATTER: {
      h.fireCD = fmaxf(0.2f, 0.46f - L * 0.025f);
      int n = 3 + 2 * ((L - 1) / 4);   // 3 / 5 / 7 shells; damage carries the rest
      float fan = 14.f + 2.5f * L;
      uint8_t f = (L >= 5 ? PF_FLAK : 0) | (L >= 10 ? PF_PIERCE : 0);
      for (int k = 0; k < n; k++)
        shootPlayer(SPR_SHOT_SCATTER, sx, sy - 6, toe + (k / (float)(n - 1) - 0.5f) * 2.f * fan, 250, idmg((2.f + L * 0.15f) * dm), 5, L >= 10 ? 0.6f : 0.5f, f);
      if (!option) sound(S_CUSHION, 0.22f);
      break;
    }
    case MOD_HUNTER: {
      h.fireCD = fmaxf(0.35f, 1.05f - L * 0.07f);
      int n = 1 + L / 4;
      if (L >= 5) n *= 2;   // SWARM: twice the missiles, a little lighter
      float d = 5.f * dm * (L >= 5 ? 0.7f : 1.f);
      for (int k = 0; k < n; k++)
        shootPlayer(SPR_SHOT_MISSILE, sx, sy - 4, toe * 3.f + (k - (n - 1) * 0.5f) * 22.f, 170, idmg(d), 4, 2.6f,
                    PF_HOMING | (L >= 10 ? PF_CLUSTER : 0));
      if (!option) sound(S_LAUNCH, 0.28f);
      break;
    }
    case MOD_ARC: {
      h.fireCD = fmaxf(0.25f, 0.7f - L * 0.04f);
      int chains = 1 + L / 3;
      int forks = L >= 5 ? 2 : 1;
      int dmg = idmg((2.f + L * 0.8f) * dm);
      float range = 110.f + L * 6.f;
      uint32_t hit = 0;
      bool any = false;
      for (int f = 0; f < forks; f++) {
        float x0 = sx, y0 = sy;
        int e = nearestEnemy(x0, y0, range, hit);
        for (int c = 0; c <= chains && e >= 0; c++) {
          Enemy &en = enemies[e];
          arcVfx(x0, y0, en.x, en.y);
          hit |= 1u << e;
          x0 = en.x; y0 = en.y;
          damageEnemy(e, dmg, en.x, en.y);
          any = true;
          e = nearestEnemy(x0, y0, 72.f, hit);
        }
      }
      // no ships in reach: arc into a boss clamp (or the open core)
      if (!any && bossIdx >= 0) {
        Enemy &b = enemies[bossIdx];
        for (int k = 0; k < nParts; k++) {
          if (!parts[k].alive) continue;
          float px = b.x + parts[k].ox, py = b.y + parts[k].oy;
          if (sqr(px - sx) + sqr(py - sy) > range * range * 1.6f) continue;
          arcVfx(sx, sy, px, py);
          parts[k].hp -= (int16_t)dmg; parts[k].flash = 1;
          if (parts[k].hp <= 0) bossPartDestroyed(k);
          any = true; break;
        }
      }
      // TEMPEST ARC: also zaps enemy fire out of the air
      if (L >= 10) {
        int zapped = 0;
        for (int i = 0; i < VG_MAX_PROJ && zapped < 3; i++) {
          Projectile &p = projs[i];
          if (!p.alive || p.owner != PO_ENEMY || sqr(p.x - sx) + sqr(p.y - sy) > 70 * 70) continue;
          arcVfx(sx, sy, p.x, p.y); p.alive = false; zapped++;
        }
      }
      if (any && !option) sound(S_ARC, 0.25f);
      break;
    }
    case MOD_NOVA: {
      h.fireCD = fmaxf(1.2f, 3.4f - L * 0.2f);
      float rad = 56.f + L * 7.f + (L >= 5 ? 30.f : 0.f);
      int dmg = idmg((6.f + 2.f * L) * dm);
      for (int e = 0; e < VG_MAX_ENEMY; e++) {
        Enemy &en = enemies[e];
        if (!en.alive || en.kind >= EK_BOSS1) continue;
        if (sqr(en.x - sx) + sqr(en.y - sy) < sqr(rad + en.r)) damageEnemy(e, dmg, en.x, en.y);
      }
      for (int k = 0; k < nParts && bossIdx >= 0; k++) {
        if (!parts[k].alive) continue;
        float px = enemies[bossIdx].x + parts[k].ox, py = enemies[bossIdx].y + parts[k].oy;
        if (sqr(px - sx) + sqr(py - sy) < rad * rad) { parts[k].hp -= (int16_t)(dmg / 2); parts[k].flash = 1; if (parts[k].hp <= 0) bossPartDestroyed(k); }
      }
      if (L >= 5)
        for (int i = 0; i < VG_MAX_PROJ; i++)
          if (projs[i].alive && projs[i].owner == PO_ENEMY && sqr(projs[i].x - sx) + sqr(projs[i].y - sy) < rad * rad * 0.5f) projs[i].alive = false;
      spawnVfx(sx, sy, VFX_RING, rad, 0, 0, 1);
      if (L >= 10 && h.aux <= 0) { h.aux = 0.35f; h.fireCD = 0.3f; }   // SUPERNOVA CORE: a second pulse
      sound(S_NOVA, 0.4f);
      rumble(0.15f);
      break;
    }
    case MOD_BEAM: {
      h.fireCD = 0.09f;
      float w = 2.f + L / 3.f;
      int dmg = idmg((0.8f + 0.35f * L) * dm);
      int nb = L >= 5 ? 3 : 1;
      for (int b = 0; b < nb; b++) {
        float ang = (b == 0 ? 0.f : (b == 1 ? -12.f : 12.f)) + toe * 0.3f;
        float a = ang * 0.0174533f, dx = sinf(a), dy = -cosf(a);
        // hitscan along the lance: everything it touches, nearest first; stops at the first ship
        // unless it's an ANNIHILATOR (level 10)
        float endT = 260.f;
        bool pierceAll = L >= 10;
        uint32_t done = 0;
        for (int pass = 0; pass < 6; pass++) {
          int best = -1; float bt = endT;
          for (int e = 0; e < VG_MAX_ENEMY; e++) {
            const Enemy &en = enemies[e];
            if (!en.alive || en.kind >= EK_BOSS1 || (done & (1u << e))) continue;
            float rx = en.x - sx, ry = en.y - sy;
            float t = rx * dx + ry * dy;
            if (t < 0 || t > bt) continue;
            float px = rx - dx * t, py = ry - dy * t;
            if (px * px + py * py > sqr(w + en.r)) continue;
            best = e; bt = t;
          }
          if (best < 0) break;
          done |= 1u << best;
          damageEnemy(best, dmg, sx + dx * bt, sy + dy * bt);
          if (!pierceAll) { endT = bt; break; }
        }
        if (bossIdx >= 0) {   // boss: clamps take it; a shielded core stops the lance
          Enemy &bo = enemies[bossIdx];
          for (int k = 0; k < nParts; k++) {
            if (!parts[k].alive) continue;
            float rx = bo.x + parts[k].ox - sx, ry = bo.y + parts[k].oy - sy;
            float t = rx * dx + ry * dy;
            if (t < 0 || t > endT) continue;
            float px = rx - dx * t, py = ry - dy * t;
            if (px * px + py * py > sqr(w + parts[k].r)) continue;
            parts[k].hp -= (int16_t)dmg; parts[k].flash = 1;
            if (parts[k].hp <= 0) bossPartDestroyed(k);
            if (!pierceAll) endT = t;
          }
        }
        for (int i = 0; i < VG_MAX_BEAM; i++) {
          if (beams[i].life > 0) continue;
          Beam &bm = beams[i];
          bm.x0 = sx; bm.y0 = sy - 4; bm.x1 = sx + dx * endT; bm.y1 = sy + dy * endT; bm.w = w; bm.life = 0.1f;
          break;
        }
      }
      if (!option && h.aux <= 0) { h.aux = 0.28f; sound(S_BEAM, 0.18f); }
      break;
    }
    default: h.fireCD = 1.f; break;   // AEGIS / TRACTOR / ORBIT: passive (ORBIT runs in stepOrbit)
  }
}

void Game::stepOrbit(float dt) {
  if (!ship.alive) return;
  // ORBIT: blades circle the hull, cut ships and swat enemy fire out of the air
  uint8_t L = modLevel(MOD_ORBIT);
  if (L) {
    int best = 0;
    for (int i = 0; i < slotCount(); i++) if (ship.hp[i].mod == MOD_ORBIT && ship.hp[i].level == L) best = i;
    float dm = dmgMulFor(ship.hp[best], ship.level) * profDmg[MOD_ORBIT];
    ship.orbitAng += dt * (3.f + L * 0.15f);
    int n = 1 + L / 3; if (n > 4) n = 4;
    int rings = L >= 5 ? 2 : 1;
    int dmg = idmg((2.f + L * 0.6f) * dm);
    for (int r = 0; r < rings; r++) {
      float rad = 20.f + L + r * 13.f;
      for (int k = 0; k < n; k++) {
        float a = (r ? -ship.orbitAng * 1.3f : ship.orbitAng) + k * 6.2832f / n;
        float bx = ship.x + cosf(a) * rad, by = ship.y + sinf(a) * rad;
        for (int e = 0; e < VG_MAX_ENEMY; e++) {
          Enemy &en = enemies[e];
          if (!en.alive || en.kind >= EK_BOSS1 || en.orbitCD > 0) continue;
          if (sqr(en.x - bx) + sqr(en.y - by) < sqr(en.r + 5)) { en.orbitCD = 0.25f; damageEnemy(e, dmg, bx, by); }
        }
        for (int i = 0; i < VG_MAX_PROJ; i++) {
          Projectile &p = projs[i];
          if (p.alive && p.owner == PO_ENEMY && sqr(p.x - bx) + sqr(p.y - by) < 7 * 7) { p.alive = false; spawnVfx(bx, by, VFX_SPARK, 1); }
        }
        // BLADE STORM: blades throw bolts outward
        if (L >= 10 && fmodf(time + k * 0.15f, 0.6f) < dt)
          shootPlayer(SPR_SHOT_PULSE, bx, by, a * 57.2958f + 90.f, 300, idmg(1.5f * dm), 3, 0.5f, 0);
      }
    }
  }
  // SINGULARITY (tractor lv10): every 6 s, enemy fire near the ship is torn apart
  if (modLevel(MOD_TRACTOR) >= 10 && fmodf(time, 6.f) < dt) {
    for (int i = 0; i < VG_MAX_PROJ; i++)
      if (projs[i].alive && projs[i].owner == PO_ENEMY && sqr(projs[i].x - ship.x) + sqr(projs[i].y - ship.y) < 80 * 80) {
        spawnVfx(projs[i].x, projs[i].y, VFX_SALVAGE, 1); projs[i].alive = false;
      }
    spawnVfx(ship.x, ship.y, VFX_RING, 80, 0, 0, 0);
    sound(S_NOVA, 0.3f);
  }
}

void Game::projectileHit(Projectile &p, int e) {
  Enemy &en = enemies[e];
  float x = en.x, y = en.y;
  damageEnemy(e, p.damage, p.x, p.y);
  if (p.flags & PF_ARCHIT) {   // STORM RAIL: each hit throws lightning to two more
    uint32_t mask = 1u << e;
    float x0 = x, y0 = y;
    for (int c = 0; c < 2; c++) {
      int n = nearestEnemy(x0, y0, 70, mask);
      if (n < 0) break;
      arcVfx(x0, y0, enemies[n].x, enemies[n].y);
      mask |= 1u << n; x0 = enemies[n].x; y0 = enemies[n].y;
      damageEnemy(n, p.damage / 2 + 1, x0, y0);
    }
  }
  if (p.flags & PF_CLUSTER) {  // CLUSTER HUNTER: splash
    spawnVfx(x, y, VFX_BOOM, 14);
    for (int j = 0; j < VG_MAX_ENEMY; j++)
      if (j != e && enemies[j].alive && enemies[j].kind < EK_BOSS1 && sqr(enemies[j].x - x) + sqr(enemies[j].y - y) < 26 * 26)
        damageEnemy(j, p.damage / 2 + 1, enemies[j].x, enemies[j].y);
  }
}

void Game::projectileExpired(Projectile &p) {
  if (p.flags & PF_FLAK) {     // FLAK SCATTER: shells burst into shards at the end of their run
    for (int k = 0; k < 4; k++)
      shootPlayer(SPR_SHOT_PULSE, p.x, p.y, 45.f + k * 90.f, 220, p.damage / 2 + 1, 3, 0.3f, 0);
    spawnVfx(p.x, p.y, VFX_HIT, 4);
  }
}
