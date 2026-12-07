// VOIDGUNNER — meta progression: the profile that survives between runs.
// Rank (from rank XP earned every run) unlocks starting hardpoints, modules and levels for the
// hangar loadout; achievements unlock liveries; reaching level 6 with a module in a run
// ("mastery") unlocks it for the loadout too. Every run still launches from Haven.
#include "game.h"
#include "../engine/audio.h"
#include <string.h>
#include <stdio.h>

const char *VG_MOD_DESC[MOD_COUNT] = {"empty socket", "rapid bolts", "piercing lance", "plasma fan", "homing missiles",
                                      "shield charges", "magnet + tow beam", "chain lightning", "blade ring",
                                      "radial blast", "continuous lance"};
const char *VG_LIVERY_NAME[LV_COUNT] = {"STANDARD", "ARCTIC", "VERDANT", "COBALT", "SOLAR", "OBSIDIAN", "SERAPH", "PRISM"};
const char *VG_LIVERY_REQ[LV_COUNT] = {"", "REACH SECTOR 5", "SAVE 5 FREIGHTERS", "DEFEAT 10 BOSSES", "REACH PILOT LV 25",
                                       "COMPLETE A STAR CHART", "BREAK THE ARMADA", "REACH SECTOR 20"};

enum RewardType : uint8_t { RR_MOD = 0, RR_SOCKETS, RR_LEVEL, RR_BOMB, RR_WING };
struct RankReward { uint8_t type, val; };
// rank n (1-based) gives REWARDS[n-1]; past the table, every 3rd rank raises the start level (to 7)
static const RankReward REWARDS[] = {
  {RR_MOD, MOD_RAIL}, {RR_SOCKETS, 3}, {RR_MOD, MOD_SCATTER}, {RR_LEVEL, 2}, {RR_MOD, MOD_HUNTER},
  {RR_SOCKETS, 4}, {RR_MOD, MOD_AEGIS}, {RR_BOMB, 1}, {RR_MOD, MOD_TRACTOR}, {RR_LEVEL, 3},
  {RR_MOD, MOD_ARC}, {RR_WING, 1}, {RR_SOCKETS, 6}, {RR_MOD, MOD_ORBIT}, {RR_LEVEL, 4},
  {RR_MOD, MOD_NOVA}, {RR_BOMB, 1}, {RR_MOD, MOD_BEAM}, {RR_SOCKETS, 8}, {RR_LEVEL, 5},
};
static const int NREW = (int)(sizeof(REWARDS) / sizeof(REWARDS[0]));

uint32_t Game::rankXpAt(uint8_t r) { return (uint32_t)r * 250u + (uint32_t)r * r * 75u; }
uint8_t Game::rankOf(uint32_t xp) {
  uint8_t r = 0;
  while (r < 60 && rankXpAt((uint8_t)(r + 1)) <= xp) r++;
  return r;
}

uint8_t Game::startSockets() const {
  uint8_t s = 2, r = rank();
  for (int i = 0; i < NREW && i < r; i++) if (REWARDS[i].type == RR_SOCKETS) s = REWARDS[i].val;
  return s;
}
uint8_t Game::startLevel() const {
  uint8_t l = 1, r = rank();
  for (int i = 0; i < NREW && i < r; i++) if (REWARDS[i].type == RR_LEVEL) l = REWARDS[i].val;
  if (r > NREW) { int extra = (r - NREW) / 3; l = (uint8_t)(l + extra); }
  return l > 7 ? 7 : l;
}
static uint8_t countRewards(uint8_t r, uint8_t type) {
  uint8_t n = 0;
  for (int i = 0; i < NREW && i < r; i++) if (REWARDS[i].type == type) n++;
  return n;
}

const char *vgRankRewardText(uint8_t rank, char *buf, int n) {
  if (rank == 0) { snprintf(buf, n, "-"); return buf; }
  if (rank > NREW) {
    if ((rank - NREW) % 3 == 0 && 5 + (rank - NREW) / 3 <= 7) snprintf(buf, n, "START LV %d", 5 + (rank - NREW) / 3);
    else snprintf(buf, n, "BRAGGING RIGHTS");
    return buf;
  }
  const RankReward &rw = REWARDS[rank - 1];
  switch (rw.type) {
    case RR_MOD: snprintf(buf, n, "%s FOR LOADOUT", VG_MOD_NAME[rw.val]); break;
    case RR_SOCKETS: snprintf(buf, n, "%d START HARDPOINTS", rw.val); break;
    case RR_LEVEL: snprintf(buf, n, "START MODULES LV %d", rw.val); break;
    case RR_BOMB: snprintf(buf, n, "+1 START BOMB"); break;
    default: snprintf(buf, n, "START WITH A WINGMAN"); break;
  }
  return buf;
}

void Game::sanitizeProfile() {
  if (prof.magic != VG_PROFILE_MAGIC) { prof = Profile(); memset(prof.loadout, 0, sizeof(prof.loadout)); prof.loadout[0] = MOD_PULSE; }
  prof.modUnlocked |= 1u << MOD_PULSE;
  uint8_t r = rank();
  for (int i = 0; i < NREW && i < r; i++) if (REWARDS[i].type == RR_MOD) prof.modUnlocked |= (uint16_t)(1u << REWARDS[i].val);
  prof.livUnlocked |= 1u << LV_STANDARD;
  if (prof.livery >= LV_COUNT || !(prof.livUnlocked & (1u << prof.livery))) prof.livery = LV_STANDARD;
  uint16_t used = 0;
  for (int s = 0; s < VG_HP_SLOTS; s++) {
    uint8_t m = prof.loadout[s];
    if (m >= MOD_COUNT || !(prof.modUnlocked & (1u << m)) || (used & (1u << m))) m = MOD_NONE;
    if (m) used |= (uint16_t)(1u << m);
    prof.loadout[s] = m;
  }
  bool any = false;
  for (int s = 0; s < startSockets(); s++) if (prof.loadout[s]) any = true;
  if (!any) prof.loadout[0] = MOD_PULSE;
}

void Game::applyLoadout() {
  sanitizeProfile();
  ship.sockets = startSockets();
  uint8_t lv = startLevel();
  for (int s = 0; s < ship.sockets; s++) {
    if (!prof.loadout[s]) continue;
    Hardpoint &h = ship.hp[s];
    h = Hardpoint();
    h.mod = prof.loadout[s]; h.level = lv; h.order = ship.mountSeq++;
  }
  ship.bombs = (uint8_t)(1 + countRewards(rank(), RR_BOMB));
  uint8_t w = countRewards(rank(), RR_WING);
  for (int k = 0; k < w && k < VG_MAX_ALLY; k++) {
    Ally &a = allies[k];
    a = Ally();
    a.alive = true; a.kind = AK_WINGMAN; a.slot = ship.wingmen++;
    a.x = ship.x; a.y = ship.y + 20; a.life = 1e9f;
  }
}

void Game::unlockNote(const char *s) {
  if (award.nUnlock < 4) {
    strncpy(award.unlock[award.nUnlock], s, sizeof(award.unlock[0]) - 1);
    award.unlock[award.nUnlock][sizeof(award.unlock[0]) - 1] = 0;
    award.nUnlock++;
  }
  if (scene == VG_PLAY) toast(s, TC_EPIC, 2.4f);
  log("unlock: %s", s);
}

void Game::checkLiveries() {
  bool ok[LV_COUNT] = {true,
    prof.bestSector >= 5, prof.freighters >= 5, prof.bosses >= 10, prof.bestLevel >= 25,
    prof.sets >= 1, prof.arcDone != 0, prof.bestSector >= 20};
  for (int l = 0; l < LV_COUNT; l++) {
    if (!ok[l] || (prof.livUnlocked & (1u << l))) continue;
    prof.livUnlocked |= (uint16_t)(1u << l);
    char b[30]; snprintf(b, sizeof(b), "LIVERY: %s", VG_LIVERY_NAME[l]);
    unlockNote(b);
  }
}

void Game::finishRun() {
  uint32_t xp = ship.level * 12u + stats.sectors * 20u + stats.bosses * 60u + stats.questsWon * 8u +
                stats.data * 15u + stats.pilots * 10u + score / 5000u;
  award.rankXp = xp;
  // rank rewards and liveries list first; in-run masteries (already toasted) fill what's left
  char kept[4][30]; uint8_t nk = award.nUnlock;
  memcpy(kept, award.unlock, sizeof(kept));
  award.nUnlock = 0;
  award.rankBefore = rank();
  prof.rankXp += xp;
  award.rankAfter = rank();
  for (uint8_t r = (uint8_t)(award.rankBefore + 1); r <= award.rankAfter; r++) {
    char t[24], b[30];
    vgRankRewardText(r, t, sizeof(t));
    snprintf(b, sizeof(b), "R%d: %s", r, t);
    unlockNote(b);
  }
  if (score > prof.bestScore) prof.bestScore = score;
  if (stats.sectors > prof.bestSector) prof.bestSector = stats.sectors;
  if (ship.level > prof.bestLevel) prof.bestLevel = ship.level;
  prof.bosses += stats.bosses; prof.freighters += stats.freighters; prof.pilots += stats.pilots;
  prof.runs++;
  checkLiveries();
  for (int i = 0; i < nk && award.nUnlock < 4; i++) unlockNote(kept[i]);
  sanitizeProfile();
  profileDirty = true;
}

void Game::hangarInput(const VgInput &in) {
  float tx = in.touchX, ty = in.touchY;
  bool tap = in.touchEdge;
  if (in.btnBEdge || (tap && ty >= VG_HANGAR_BTN_Y0 && tx < VG_HANGAR_BACK_X1)) {
    scene = VG_TITLE; sound(S_KICKOUT, 0.35f);
    profileDirty = true;
    return;
  }
  if (in.btnAEdge || (tap && ty >= VG_HANGAR_BTN_Y0 && tx >= VG_HANGAR_LAUNCH_X0)) {
    profileDirty = true;
    resetRun(); scene = VG_PLAY;
    sound(S_JINGLE_START, 0.55f);
    toast("LAUNCHING FROM HAVEN", TC_ROUTE, 2.4f);
    log("run start (hangar) rank=%d", rank());
    return;
  }
  // liveries: cycle through the unlocked ones
  int dirn = 0;
  if (in.btnCEdge) dirn = 1;
  if (tap && tx >= 210 && ty >= VG_HANGAR_LIV_Y0 && ty <= VG_HANGAR_LIV_Y1) dirn = tx < 263 ? -1 : 1;
  if (dirn) {
    int l = prof.livery;
    for (int k = 0; k < LV_COUNT; k++) {
      l = (l + dirn + LV_COUNT) % LV_COUNT;
      if (prof.livUnlocked & (1u << l)) break;
    }
    prof.livery = (uint8_t)l; profileDirty = true;
    sound(S_STEP, 0.4f, (uint8_t)(18 + l));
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
  if (best >= startSockets()) { sound(S_GATE, 0.3f); return; }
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
