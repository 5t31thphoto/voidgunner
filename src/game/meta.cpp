// VOIDGUNNER — meta progression: the profile that survives between runs.
//
// Everything persistent drips out blind, on gameplay, never on a calendar:
//   * Salvage (earned by flying: time, sectors, bosses, quests, data, pilots) buys HANGAR DROPS at
//     game over. Each drop is one random unlock from a gated pool: a module type for the loadout,
//     +1 start level for one module, a shield generator, hull plating, a start bomb, a wingman bay,
//     a drone bay. Costs climb with every drop, so a fully maxed ship is a very long grind.
//   * LAUNCH HARDPOINTS come from the hardpoint signal: total flight time (2 -> 8 over ~28 hours).
//     The signal bar is the one goal the hangar shows.
//   * PROFICIENCY: every module you fly with gains proficiency (its in-run XP plus time equipped).
//     Tiers 1..10 boost that module whenever it is equipped (damage, fire rate, module XP).
//     It never unlocks anything.
//   * LIVERIES are the generous payout: rolls at game over plus feat drops mid-run.
// Every run still launches from Haven at pilot level 1.
#include "game.h"
#include "skins.h"
#include "../engine/audio.h"
#include <string.h>
#include <stdio.h>

const char *VG_MOD_DESC[MOD_COUNT] = {"empty socket", "rapid bolts", "piercing lance", "plasma fan", "homing missiles",
                                      "shield charges", "magnet + tow beam", "chain lightning", "blade ring",
                                      "radial blast", "continuous lance"};

// hardpoint signal: hours of total flight for launch hardpoints 3..8
static const float SIGNAL_H[6] = {3.f, 7.f, 11.5f, 16.5f, 22.f, 28.f};
static uint32_t signalSec(int sockets) { return sockets < 2 ? 0 : (uint32_t)(SIGNAL_H[sockets - 2 < 6 ? sockets - 2 : 5] * 3600.f); }
static uint32_t dropCost(uint32_t n) { return 2000u + 80u * n; }
#define VG_START_LV_MAX 8

uint32_t Game::profTierXp(uint8_t t) { return 900u * t * t; }
uint8_t Game::profTier(uint32_t xp) {
  uint8_t t = 0;
  while (t < 10 && xp >= profTierXp((uint8_t)(t + 1))) t++;
  return t;
}
float Game::signalFrac() const {
  if (prof.sockets >= VG_HP_SLOTS) return 1.f;
  uint32_t a = prof.sockets > 2 ? signalSec(prof.sockets - 1) : 0, b = signalSec(prof.sockets);
  float f = (float)((int32_t)prof.flightSec - (int32_t)a) / (float)(b - a);
  return f < 0 ? 0 : (f > 1 ? 1 : f);
}
bool Game::liveryOwned(int id) const {
  if (id < 0) return false;
  if (id < skinBuiltinCount()) return id < VG_PROF_LIVERIES && (prof.livBits[id >> 3] & (1u << (id & 7)));
  return id < skinCount();   // mod skins from the SD card are always yours
}

void Game::sanitizeProfile() {
  prof.startLv[MOD_PULSE] = prof.startLv[MOD_PULSE] ? prof.startLv[MOD_PULSE] : 1;
  for (int m = 1; m < MOD_COUNT; m++) {
    if (prof.startLv[m] > VG_START_LV_MAX) prof.startLv[m] = VG_START_LV_MAX;
    if (prof.startLv[m]) prof.modUnlocked |= (uint16_t)(1u << m);
    else if (prof.modUnlocked & (1u << m)) prof.startLv[m] = 1;
  }
  prof.modUnlocked |= 1u << MOD_PULSE;
  if (prof.sockets < 2) prof.sockets = 2;
  if (prof.sockets > VG_HP_SLOTS) prof.sockets = VG_HP_SLOTS;
  if (prof.shieldGen > 3) prof.shieldGen = 3;
  if (prof.plating > 5) prof.plating = 5;
  if (prof.bombs > 2) prof.bombs = 2;
  if (prof.drones > 2) prof.drones = 2;
  if (prof.wingmen > 2) prof.wingmen = 2;
  prof.livBits[0] |= 1;
  if (!liveryOwned(prof.livery)) prof.livery = 0;
  uint16_t used = 0;
  for (int s = 0; s < VG_PROF_SLOTS; s++) {
    uint8_t m = prof.loadout[s];
    if (s >= VG_HP_SLOTS || m >= MOD_COUNT || !(prof.modUnlocked & (1u << m)) || (used & (1u << m))) m = MOD_NONE;
    if (m) used |= (uint16_t)(1u << m);
    prof.loadout[s] = m;
  }
  bool any = false;
  for (int s = 0; s < prof.sockets; s++) if (prof.loadout[s]) any = true;
  if (!any) prof.loadout[0] = MOD_PULSE;
}

void Game::applyLoadout() {
  sanitizeProfile();
  ship.sockets = prof.sockets;
  for (int s = 0; s < ship.sockets; s++) {
    if (!prof.loadout[s]) continue;
    Hardpoint &h = ship.hp[s];
    h = Hardpoint();
    h.mod = prof.loadout[s]; h.level = prof.startLv[h.mod] ? prof.startLv[h.mod] : 1; h.order = ship.mountSeq++;
  }
  ship.bombs = (uint8_t)(1 + prof.bombs);
  ship.options = (uint8_t)(prof.drones < VG_MAX_OPT ? prof.drones : VG_MAX_OPT);
  for (int k = 0; k < prof.wingmen && k < VG_MAX_ALLY; k++) {
    Ally &a = allies[k];
    a = Ally();
    a.alive = true; a.kind = AK_WINGMAN; a.slot = ship.wingmen++;
    a.x = ship.x; a.y = ship.y + 20; a.life = 1e9f;
  }
  for (int m = 0; m < MOD_COUNT; m++) {
    uint8_t t = profTierOf((uint8_t)m);
    profDmg[m] = 1.f + 0.04f * t; profRate[m] = 1.f + 0.02f * t; profXp[m] = 1.f + 0.08f * t;
  }
  runFlightStart = prof.flightSec;
  metaRng.s = 0x9E3779B9u ^ (prof.flightSec * 2654435761u) ^ ((uint32_t)prof.runs << 16) ^ prof.salvageTotal;
  if (!metaRng.s) metaRng.s = 1;
  flightAcc = 0; profAcc = 0; subSalvage = 0;
}

// ---------------------------------------------------------------- awards (game-over list)
static uint8_t awardPri(uint8_t k) { return k == AW_HARDPOINT ? 3 : k == AW_HANGAR ? 2 : k == AW_LIVERY ? 1 : 0; }
void Game::addAward(const char *s, uint8_t kind, uint8_t rarity) {
  RunAward &a = award;
  int at = a.n;
  if (a.n >= 6) {   // full: bump the lowest-priority line if this one outranks it
    int lo = -1;
    for (int i = 0; i < 6; i++) if (awardPri(a.kind[i]) < awardPri(kind) && (lo < 0 || awardPri(a.kind[i]) < awardPri(a.kind[lo]))) lo = i;
    a.extra++;
    if (lo < 0) { log("award (hidden): %s", s); return; }
    at = lo;
  } else a.n++;
  strncpy(a.line[at], s, sizeof(a.line[0]) - 1);
  a.line[at][sizeof(a.line[0]) - 1] = 0;
  a.kind[at] = kind; a.rarity[at] = rarity;
  log("award: %s", s);
}

// ---------------------------------------------------------------- hangar drops
enum DropType : uint8_t { DR_MOD = 0, DR_LV, DR_SHIELD, DR_PLATE, DR_BOMB, DR_WING, DR_DRONE };
struct DropCand { uint8_t type, mod; uint8_t w; };

bool Game::dropHangar() {
  DropCand c[40];
  int n = 0, wsum = 0;
  uint32_t d = prof.drops;
  bool inLoad[MOD_COUNT] = {};
  for (int s = 0; s < prof.sockets; s++) if (prof.loadout[s] < MOD_COUNT) inLoad[prof.loadout[s]] = true;
  for (int m = MOD_PULSE; m < MOD_COUNT && n < 38; m++) {
    if (!prof.startLv[m]) { c[n].type = DR_MOD; c[n].mod = (uint8_t)m; c[n].w = 6; n++; continue; }
    uint8_t next = (uint8_t)(prof.startLv[m] + 1);
    if (next <= VG_START_LV_MAX && d >= (uint32_t)(next - 2) * 6u) { c[n].type = DR_LV; c[n].mod = (uint8_t)m; c[n].w = inLoad[m] ? 6 : 3; n++; }
  }
  if (prof.shieldGen < 3 && d >= 5u + 20u * prof.shieldGen) { c[n].type = DR_SHIELD; c[n].mod = 0; c[n].w = 5; n++; }
  if (prof.plating < 5 && d >= 2u + 10u * prof.plating) { c[n].type = DR_PLATE; c[n].mod = 0; c[n].w = 4; n++; }
  if (prof.bombs < 2 && d >= 6u + 25u * prof.bombs) { c[n].type = DR_BOMB; c[n].mod = 0; c[n].w = 3; n++; }
  if (prof.wingmen < 2 && d >= 14u + 36u * prof.wingmen) { c[n].type = DR_WING; c[n].mod = 0; c[n].w = 5; n++; }
  if (prof.drones < 2 && d >= 20u + 40u * prof.drones) { c[n].type = DR_DRONE; c[n].mod = 0; c[n].w = 5; n++; }
  for (int i = 0; i < n; i++) wsum += c[i].w;
  if (!wsum) return false;
  int r = (int)(metaRng.f01() * wsum), k = 0;
  while (k < n - 1 && r >= c[k].w) { r -= c[k].w; k++; }
  char b[30];
  const DropCand &x = c[k];
  switch (x.type) {
    case DR_MOD:
      prof.startLv[x.mod] = 1; prof.modUnlocked |= (uint16_t)(1u << x.mod);
      snprintf(b, sizeof(b), "NEW MODULE: %s", VG_MOD_NAME[x.mod]); break;
    case DR_LV: prof.startLv[x.mod]++; snprintf(b, sizeof(b), "%s START LV %d", VG_MOD_NAME[x.mod], prof.startLv[x.mod]); break;
    case DR_SHIELD: prof.shieldGen++; snprintf(b, sizeof(b), "SHIELD GENERATOR MK%d", prof.shieldGen); break;
    case DR_PLATE: prof.plating++; snprintf(b, sizeof(b), "HULL PLATING MK%d", prof.plating); break;
    case DR_BOMB: prof.bombs++; snprintf(b, sizeof(b), "BOMB RACK: %d AT LAUNCH", 1 + prof.bombs); break;
    case DR_WING: prof.wingmen++; snprintf(b, sizeof(b), "WINGMAN BAY %d", prof.wingmen); break;
    default: prof.drones++; snprintf(b, sizeof(b), "DRONE BAY %d", prof.drones); break;
  }
  prof.drops++;
  addAward(b, AW_HANGAR);
  return true;
}

int Game::dropLivery() {
  static const uint8_t RW[4] = {60, 27, 10, 3};
  int nb = skinBuiltinCount(); if (nb > VG_PROF_LIVERIES) nb = VG_PROF_LIVERIES;
  int cnt[4] = {0, 0, 0, 0};
  for (int i = 0; i < nb; i++) if (!liveryOwned(i)) cnt[skinGet(i).rarity & 3]++;
  int wsum = 0;
  for (int r = 0; r < 4; r++) if (cnt[r]) wsum += RW[r];
  if (!wsum) return -1;
  int r = (int)(metaRng.f01() * wsum), ra = 0;
  for (ra = 0; ra < 4; ra++) { if (!cnt[ra]) continue; if (r < RW[ra]) break; r -= RW[ra]; }
  if (ra > 3) ra = 3;
  int pick = (int)(metaRng.f01() * cnt[ra]);
  for (int i = 0; i < nb; i++) {
    if (liveryOwned(i) || (skinGet(i).rarity & 3) != ra) continue;
    if (pick-- == 0) {
      prof.livBits[i >> 3] |= (uint8_t)(1u << (i & 7));
      char b[30]; snprintf(b, sizeof(b), "LIVERY: %s", skinGet(i).name);
      addAward(b, AW_LIVERY, (uint8_t)ra);
      profileDirty = true;
      return i;
    }
  }
  return -1;
}

void Game::featLivery(float chance) {
  if (scene != VG_PLAY || metaRng.f01() >= chance) return;
  int id = dropLivery();
  if (id < 0) return;
  char b[30]; snprintf(b, sizeof(b), "LIVERY: %s", skinGet(id).name);
  toast(b, TC_DROP, 2.8f);
  sound(S_DATA, 0.55f);
}

// ---------------------------------------------------------------- in-flight: signal + proficiency
void Game::stepMeta(float dt) {
  flightAcc += dt;
  while (flightAcc >= 1.f) {
    flightAcc -= 1.f;
    prof.flightSec++;
    if (dir.layer) prof.subspaceSec++;
    profileDirty = true;
    if (prof.sockets < VG_HP_SLOTS && prof.flightSec >= signalSec(prof.sockets)) {
      prof.sockets++;
      char b[30]; snprintf(b, sizeof(b), "HARDPOINT %d ONLINE", prof.sockets);
      toast(b, TC_DROP, 3.4f);
      sound(S_JINGLE_AWARD, 0.6f);
      snprintf(b, sizeof(b), "LAUNCH HARDPOINT %d", prof.sockets);
      addAward(b, AW_HARDPOINT);
      saveUrgent = true;
    }
  }
  // sub-space pays a salvage bonus on top of flight time: half again, plus a quarter per layer
  if (dir.layer) subSalvage += dt * (0.5f + 0.25f * dir.layer);
  // time equipped: one proficiency point every 3 s for each module type aboard
  profAcc += dt;
  if (profAcc >= 3.f) {
    profAcc -= 3.f;
    uint16_t seen = 0;
    for (int s = 0; s < slotCount(); s++) {
      uint8_t m = ship.hp[s].mod;
      if (!m || (seen & (1u << m))) continue;
      seen |= (uint16_t)(1u << m);
      gainProf(m, 1);
    }
  }
}

void Game::gainProf(uint8_t m, uint32_t xp) {
  if (!m || m >= MOD_COUNT) return;
  uint8_t before = profTier(prof.prof[m]);
  prof.prof[m] += xp;
  uint8_t after = profTier(prof.prof[m]);
  if (after <= before) return;
  // takes effect at once: it's a class bonus for flying this module
  profDmg[m] = 1.f + 0.04f * after; profRate[m] = 1.f + 0.02f * after; profXp[m] = 1.f + 0.08f * after;
  static const char *ROMAN[11] = {"", "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X"};
  char b[30]; snprintf(b, sizeof(b), "%s PROFICIENCY %s", VG_MOD_NAME[m], ROMAN[after]);
  if (scene == VG_PLAY && (toastT <= 0 || toastCol == TC_GOOD)) toast(b, TC_DROP, 2.2f);
  addAward(b, AW_PROF);
  sound(S_UI_OK, 0.5f);
}

// ---------------------------------------------------------------- game over
void Game::finishRun() {
  uint32_t secs = prof.flightSec - runFlightStart;
  uint32_t salvage = secs + stats.sectors * 15u + stats.bosses * 60u + stats.questsWon * 10u + stats.data * 20u +
                     stats.pilots * 10u + ship.level * 5u + (uint32_t)subSalvage;
  award.salvage = salvage;
  award.signalTo = signalFrac();
  prof.salvage += salvage; prof.salvageTotal += salvage;
  while (prof.salvage >= dropCost(prof.drops)) {
    uint32_t cost = dropCost(prof.drops);
    if (!dropHangar()) break;
    prof.salvage -= cost;
  }
  // liveries: one roll plus one per 20 minutes flown
  int rolls = 1 + (int)(secs / 1200u);
  for (int i = 0; i < rolls; i++) if (metaRng.f01() < 0.35f) dropLivery();
  if (score > prof.bestScore) prof.bestScore = score;
  if (stats.sectors > prof.bestSector) prof.bestSector = stats.sectors;
  if (ship.level > prof.bestLevel) prof.bestLevel = ship.level;
  prof.bosses += stats.bosses; prof.freighters += stats.freighters; prof.pilots += stats.pilots;
  prof.runs++;
  // the summary lists the serious rewards first
  RunAward &a = award;
  for (int i = 0; i < a.n; i++)
    for (int j = i + 1; j < a.n; j++)
      if (awardPri(a.kind[j]) > awardPri(a.kind[i])) {
        char t[30]; memcpy(t, a.line[i], 30); memcpy(a.line[i], a.line[j], 30); memcpy(a.line[j], t, 30);
        uint8_t k = a.kind[i]; a.kind[i] = a.kind[j]; a.kind[j] = k;
        k = a.rarity[i]; a.rarity[i] = a.rarity[j]; a.rarity[j] = k;
      }
  sanitizeProfile();
  profileDirty = true; saveUrgent = true;
  log("run over: %us salvage+%u (bank %u, next drop %u) drops=%u sockets=%u flight=%.2fh", (unsigned)secs, (unsigned)salvage,
      (unsigned)prof.salvage, (unsigned)dropCost(prof.drops), prof.drops, prof.sockets, prof.flightSec / 3600.f);
}

// ---------------------------------------------------------------- hangar input
void Game::hangarInput(const VgInput &in) {
  float tx = in.touchX, ty = in.touchY;
  bool tap = in.touchEdge;
  if (in.btnBEdge || (tap && ty >= VG_HANGAR_BTN_Y0 && tx < VG_HANGAR_BACK_X1)) {
    scene = VG_TITLE; sound(S_KICKOUT, 0.35f);
    saveUrgent = true;
    return;
  }
  if (in.btnAEdge || (tap && ty >= VG_HANGAR_BTN_Y0 && tx >= VG_HANGAR_LAUNCH_X0)) {
    saveUrgent = true;
    resetRun(); scene = VG_PLAY;
    sound(S_JINGLE_START, 0.55f);
    toast("LAUNCHING FROM HAVEN", TC_ROUTE, 2.4f);
    log("run start (hangar) sockets=%d drops=%d", prof.sockets, prof.drops);
    return;
  }
  // liveries: cycle through the owned ones (built-in + SD mods)
  int dirn = 0;
  if (in.btnCEdge) dirn = 1;
  if (tap && tx >= 210 && ty >= VG_HANGAR_LIV_Y0 && ty <= VG_HANGAR_LIV_Y1) dirn = tx < 263 ? -1 : 1;
  if (dirn) {
    int n = skinCount(), l = prof.livery;
    for (int k = 0; k < n; k++) {
      l = (l + dirn + n) % n;
      if (liveryOwned(l)) break;
    }
    prof.livery = (uint16_t)l; profileDirty = true;
    sound(S_STEP, 0.4f, (uint8_t)(18 + (l & 7)));
    return;
  }
  if (tap && tx < 120 && ty < 28) { prof.fps ^= 1; profileDirty = true; return; }   // hidden: FPS readout
  if (!tap) return;
  // sockets: tap selects; tapping the selected one cycles its module
  int best = -1; float bd = 18 * 18;
  for (int s = 0; s < VG_HP_SLOTS; s++) {
    int sx, sy; vgHangarSocket(s, sx, sy);
    float d = sqr(tx - sx) + sqr(ty - sy);
    if (d < bd) { bd = d; best = s; }
  }
  if (best < 0) return;
  bool wasSel = hangarSel == best;
  hangarSel = (uint8_t)best;
  if (best >= prof.sockets) { sound(S_GATE, 0.3f); return; }
  if (!wasSel && prof.loadout[best]) { sound(S_STEP, 0.3f, 20); return; }
  uint16_t used = 0;
  for (int s = 0; s < VG_HP_SLOTS; s++) if (s != best && prof.loadout[s]) used |= (uint16_t)(1u << prof.loadout[s]);
  uint8_t m = prof.loadout[best];
  for (int k = 0; k < MOD_COUNT; k++) {
    m = (uint8_t)((m + 1) % MOD_COUNT);
    if (m == MOD_NONE) break;
    if ((prof.modUnlocked & (1u << m)) && !(used & (1u << m))) break;
  }
  prof.loadout[best] = m;
  sanitizeProfile();
  profileDirty = true;
  sound(S_UI_OK, 0.35f);
}
