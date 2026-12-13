#pragma once
// ============================================================
//  VOIDGUNNER — game simulation
//  Zero-menu shmup RPG: the playfield is the interface.
//    game.cpp     loop, player ship controller (levels, sockets, telemetry), combat, pickups
//    weapons.cpp  the eleven module weapons, evolutions, option drones, beams/arcs/orbit/nova
//    world.cpp    scroll state machine, run director (tags, chunks, intensity, depth, elites)
//    quest.cpp    quest node graphs, set-pieces, the Armada arc, bosses with escalating loops
//    meta.cpp     persistent profile: rank, unlocks, liveries, starting loadout, the hangar
//  Pure C++11, no allocation, no platform calls: runs the same on the Core2 and in tools/host.
// ============================================================
#include <stdint.h>
#include "../engine/mathx.h"
#include "../gen/sprites.h"

#define VG_MAX_PROJ     160
#define VG_MAX_ENEMY    28
#define VG_MAX_PICKUP   24
#define VG_MAX_VFX      64
#define VG_MAX_STARS    56
#define VG_MAX_ALLY     8
#define VG_MAX_QNODE    12
#define VG_MAX_PART     12
#define VG_HP_SLOTS     8
#define VG_MAX_OPT      4
#define VG_MAX_BEAM     12
#define VG_TRAIL        128
#define VG_MAX_WINGMEN  4

enum VgScene : uint8_t { VG_TITLE = 0, VG_HANGAR, VG_PLAY, VG_PAUSE, VG_OVER };

struct VgInput {
  bool hasTouch = false, touchEdge = false;
  float touchX = 0, touchY = 0;
  bool btnA = false, btnB = false, btnC = false;
  bool btnAEdge = false, btnBEdge = false, btnCEdge = false;
};

// ---------------------------------------------------------------- modules
// A module mounts on a hull socket and levels 1..10 on its own XP track; past 10 it earns stars.
// Same module again = more module XP. A new module with every socket full is broken down for
// hull + XP instead of throwing anything away.
enum ModType : uint8_t {
  MOD_NONE = 0, MOD_PULSE, MOD_RAIL, MOD_SCATTER, MOD_HUNTER, MOD_AEGIS, MOD_TRACTOR,
  MOD_ARC, MOD_ORBIT, MOD_NOVA, MOD_BEAM, MOD_COUNT
};
enum SlotId : uint8_t { SLOT_LWING = 0, SLOT_RWING, SLOT_NOSE, SLOT_CORE, SLOT_LOUT, SLOT_ROUT, SLOT_LTIP, SLOT_RTIP };
#define MOD_MAX_LEVEL 10
#define MOD_MAX_STARS 5

struct Hardpoint {
  uint8_t mod = MOD_NONE;
  uint8_t level = 0;         // 1..10
  uint8_t stars = 0;         // overflow past level 10 (+damage)
  uint16_t xp = 0;           // toward next level
  uint16_t order = 0;
  float fireCD = 0, flash = 0, aux = 0;
};

struct Ship {
  float x = 160, y = 196, vx = 0, vy = 0;
  bool alive = true;
  uint16_t level = 1;        // pilot level: drives hull, sockets, options and the visual tier
  uint32_t xp = 0, xpNext = 10;
  uint8_t stage = 0;         // hull sprite 0..2
  uint8_t vtier = 0;         // procedural escalation past the sprites 0..5
  uint8_t sockets = 2;       // open hardpoints (2..8)
  uint8_t options = 0;       // trailing option drones (0..4)
  uint8_t wingmen = 0;       // rescued pilots flying with you
  float hull = 8, hullMax = 8;
  float shield = 0, shieldMax = 0, shieldRegen = 0;
  float overdrive = 0, odActive = 0;
  uint8_t bombs = 1;
  float invuln = 0, hitFlash = 0, baseCD = 0, bombCD = 0, evolveFlash = 0, levelFlash = 0;
  Hardpoint hp[VG_HP_SLOTS];
  uint16_t mountSeq = 1;
  int8_t towing = -1;
  float orbitAng = 0;        // ORBIT blades
  float trailX[VG_TRAIL], trailY[VG_TRAIL];
  uint8_t trailHead = 0;
};

#define VG_CORE_R 3.5f
#define VG_HULL_R 13.f

// ---------------------------------------------------------------- combat entities
enum ProjOwner : uint8_t { PO_PLAYER = 0, PO_ENEMY = 1 };
enum ProjFlag : uint8_t { PF_PIERCE = 1, PF_HOMING = 2, PF_ALLY = 4, PF_HELIX = 8, PF_FLAK = 16, PF_CLUSTER = 32, PF_ARCHIT = 64 };

struct Projectile {
  bool alive = false;
  uint8_t owner = 0, flags = 0;
  uint16_t spr = 0;
  int16_t damage = 1;
  float x = 0, y = 0, vx = 0, vy = 0, r = 3, life = 0;
  float bx = 0, ph = 0, amp = 0;   // helix weave
  uint32_t hitMask = 0;
};

enum EnemyKind : uint8_t {
  EK_SCOUT = 0, EK_INTER, EK_BUG, EK_SPIDER, EK_GUNSHIP, EK_HEAVY, EK_BOUNTY,
  EK_TURRET, EK_ROCK, EK_ROCK_S, EK_MINE,
  EK_BOSS1, EK_BOSS2
};
enum EliteFlag : uint8_t { EL_SHIELD = 1, EL_ARMOR = 2, EL_SPLIT = 4, EL_HASTE = 8 };

struct Enemy {
  bool alive = false;
  uint8_t kind = 0, elite = 0;
  uint16_t spr = 0;
  bool world = false, huntsTarget = false, courier = false;
  int16_t hp = 1, maxHp = 1, shield = 0, shieldMax = 0;
  float x = 0, y = 0, vx = 0, vy = 0, r = 10, t = 0, fireCD = 1, flash = 0, orbitCD = 0;
  uint8_t phase = 0, pattern = 0;
  float ax = 0, ay = 0;
};

struct BossPart {
  bool alive = false, orbiter = false;
  float ox = 0, oy = 0, r = 8;
  float ang = 0, orad = 0, aspd = 0;     // orbiting satellites
  int16_t hp = 0, maxHp = 0;
  float fireCD = 1, flash = 0;
  uint8_t regrown = 0;
};

enum PickupKind : uint8_t { PU_MODULE = 0, PU_XP, PU_REPAIR, PU_BOMB, PU_CREDIT, PU_SCRAP, PU_PILOT, PU_DATA };

struct Pickup {
  bool alive = false;
  uint8_t kind = 0, mod = 0, tier = 0;
  float x = 0, y = 0, vx = 0, vy = 0, life = 0, cooldown = 0, bob = 0;
};

enum VfxKind : uint8_t { VFX_HIT = 0, VFX_BOOM, VFX_MUZZLE, VFX_SMOKE, VFX_SPARK, VFX_FLASH, VFX_RING, VFX_WELD, VFX_ARC, VFX_LEVEL, VFX_SALVAGE };

struct Vfx {
  bool alive = false;
  uint8_t kind = 0, col = 0;
  float x = 0, y = 0, vx = 0, vy = 0, r = 8, life = 0, maxLife = 1;
  float x2 = 0, y2 = 0;      // arcs: second endpoint
};

struct Beam {                // BEAM module lances, re-traced each fire tick
  float x0 = 0, y0 = 0, x1 = 0, y1 = 0, w = 2, life = 0;
};

enum AllyKind : uint8_t { AK_ESCORT = 0, AK_COURIER, AK_WINGMAN };
struct Ally {
  bool alive = false;
  uint8_t kind = 0, slot = 0;
  bool dropped = false;
  float x = 0, y = 0, vx = 0, vy = 0, fireCD = 0, life = 0;
};

// Void lance (depth 3+): a telegraphed beam across the screen — the threat no shield or blade can
// swat, so the deep stays white-knuckle. Warning line first, then the beam.
#define VG_MAX_LANCE 3
struct Lance {
  bool alive = false, vertical = true;
  float pos = 0, t = 0, warn = 1.1f, fire = 0.45f;
};

struct Star { float x, y, z; };

// ---------------------------------------------------------------- scroll state machine
enum ScrollState : uint8_t { SC_CRUISE = 0, SC_APPROACH, SC_LOCKED, SC_WARP };
struct ScrollCtl {
  uint8_t state = SC_CRUISE;
  float speed = 0, base = 46, t = 0, lockAt = 70;
  float dist = 0;            // total distance flown this run (backdrop parallax)
};

// ---------------------------------------------------------------- run director
enum Biome : uint8_t { BI_DRIFT = 0, BI_PLUM, BI_HIVE, BI_COUNT };
enum WorldTag : uint8_t {
  TAG_PLUM_HOSTILITY = 0, TAG_BIO_MUTATION, TAG_CONVOY_SAVED, TAG_CONVOY_LOST,
  TAG_RELAY_HIDDEN, TAG_SALVAGE, TAG_GATE_ACE, TAG_COUNT
};
enum ChunkKind : uint8_t {
  CK_COMBAT = 0, CK_FIELD, CK_RELAY, CK_GATES,
  CK_DEFEND, CK_SALVAGE, CK_JUMPSTART, CK_TOW,
  CK_MINIBOSS, CK_BOSS, CK_FORK, CK_VAULT, CK_ARC, CK_PORTAL, CK_COUNT
};
enum IntensityPhase : uint8_t { IP_BUILD = 0, IP_PEAK, IP_RELIEF };

struct Director {
  uint8_t biome = BI_DRIFT;
  uint16_t sector = 0;
  uint8_t depth = 0;                   // 0..5: how far out from Haven (backdrop, elites, score)
  int16_t tags[TAG_COUNT];
  uint8_t queue[12];
  uint8_t qLen = 0, qPos = 0;
  uint8_t chunk = CK_COMBAT;
  float chunkDist = 0, chunkLen = 0, spawnT = 0;
  uint8_t waves = 0;
  bool chunkBusy = false;
  uint8_t pendingBiome = 0;
  uint8_t iphase = IP_BUILD;           // intensity director
  float iT = 0;
  uint8_t arcStep = 0;                 // The Plum Armada, 0..4
  uint8_t bossCount[2];                // how many times each boss has come round (its generation)
  // SUB-SPACE: the prestige realm behind the portal. 0 = normal space; 1, 2, 3... = ever deeper layers.
  // Harder by design (medium difficulty, not the main game's power fantasy) and endless.
  uint8_t layer = 0;
  uint16_t layerSector = 0;            // sector at which the current layer was entered
};

// ---------------------------------------------------------------- quests
enum QuestKind : uint8_t { Q_NONE = 0, Q_RELAY, Q_GATES, Q_DEFEND, Q_SALVAGE, Q_JUMPSTART, Q_TOW, Q_FORK, Q_BOSS, Q_COURIER, Q_PORTAL };
enum QNodeType : uint8_t { QN_RELAY = 0, QN_GATE, QN_CELL, QN_POD, QN_RECEPT, QN_BEACON, QN_CACHE, QN_WELD, QN_VORTEX, QN_PORTAL };
enum QState : uint8_t { QS_IDLE = 0, QS_CUED, QS_DONE, QS_FAILED };
enum Outcome : uint8_t { OUT_NONE = 0, OUT_SUCCESS, OUT_FAILED };

struct QNode {
  uint8_t type = 0, state = 0, order = 0, link = 0, aux = 0;
  float x = 0, y = 0, vx = 0, vy = 0, t = 0, r = 10;
  int16_t hp = 0;
};

struct Quest {
  uint8_t kind = Q_NONE;
  bool active = false, arc = false;
  uint8_t n = 0;
  QNode nodes[VG_MAX_QNODE];
  float progress = 0, timer = 0, window = 0;
  uint8_t seq = 0, need = 0, aux = 0;
  uint8_t result = OUT_NONE;
  float resolveT = 0, flash = 0;
};

enum SetPieceKind : uint8_t { SP_NONE = 0, SP_FREIGHTER, SP_WRECK };
struct SetPiece {
  uint8_t kind = SP_NONE;
  bool active = false;
  float x = 160, y = -40, vy = 0, hp = 0, hpMax = 1, repair = 0;
  uint8_t state = 0;
  float t = 0;
  bool drone = false;
  float dx = 0, dy = 0, dhp = 0;
  uint8_t weld = 0;
};

struct GameStats {
  uint32_t kills = 0;
  uint16_t questsWon = 0, questsLost = 0, sectors = 0, bosses = 0, freighters = 0, data = 0, pilots = 0;
};

enum ToastCol : uint8_t { TC_GOOD = 0, TC_DANGER, TC_ROUTE, TC_EPIC, TC_DROP };

// ---------------------------------------------------------------- persistent profile (meta.cpp)
// Saved to the SD card (/voidgunner/profile.sav) behind a small versioned header (storage.h).
// APPEND-ONLY: add new fields at the END with defaults; never reorder, resize or remove one.
// Old saves load into new builds (missing tail fields keep their defaults). Array sizes are fixed
// caps, not MOD_COUNT etc., so adding modules / liveries / ships never moves anything.
#define VG_PROF_MODS 24        // modules the save has room for
#define VG_PROF_SLOTS 12       // hardpoints the save has room for
#define VG_PROF_LIVERIES 256   // built-in liveries the save has room for (bits)

struct Profile {
  uint32_t salvage = 0;              // banked toward the next hangar drop
  uint32_t salvageTotal = 0;
  uint16_t drops = 0;                // hangar drops received so far
  uint16_t pad0 = 0;
  uint32_t flightSec = 0;            // total seconds flown: the hardpoint signal
  uint8_t sockets = 2;               // launch hardpoints (2..8)
  uint8_t shieldGen = 0, plating = 0, bombs = 0, drones = 0, wingmen = 0;
  uint16_t modUnlocked = 1u << MOD_PULSE;          // mirrors startLv[m] > 0
  uint8_t startLv[VG_PROF_MODS] = {0, 1};          // 0 = locked; index = ModType (PULSE = 1)
  uint32_t prof[VG_PROF_MODS] = {};                // proficiency XP per module
  uint8_t livBits[VG_PROF_LIVERIES / 8] = {1};     // STANDARD owned
  uint16_t livery = 0;                             // >= built-in count: a mod skin
  uint8_t loadout[VG_PROF_SLOTS] = {MOD_PULSE};    // ModType per launch socket, 0 = empty
  uint8_t shipType = 0, fps = 0;
  uint32_t bestScore = 0;
  uint16_t bestSector = 0, bestLevel = 0, bosses = 0, freighters = 0, dataCards = 0, sets = 0, runs = 0, pilots = 0;
  uint8_t arcDone = 0, pad1[3] = {};
  // ---- append new fields below this line ----
  uint8_t bestLayer = 0, pad3[3] = {};             // deepest sub-space layer ever reached
  uint32_t subspaceSec = 0;                        // total seconds flown in sub-space
};

enum AwardKind : uint8_t { AW_HANGAR = 0, AW_HARDPOINT, AW_PROF, AW_LIVERY };
struct RunAward {            // filled at game over for the summary screen
  uint32_t salvage = 0;
  float signalFrom = 0, signalTo = 0;
  uint8_t n = 0, extra = 0;          // lines shown / drops that didn't fit
  char line[6][30];
  uint8_t kind[6], rarity[6];
};

// ---------------------------------------------------------------- render snapshot
struct GameSnap {
  VgScene scene = VG_TITLE;
  uint32_t frameNo = 0, score = 0, hiScore = 0;
  float time = 0;
  Ship ship;
  Projectile projs[VG_MAX_PROJ];
  uint8_t nProj = 0;
  Enemy enemies[VG_MAX_ENEMY];
  uint8_t nEnemy = 0;
  Pickup pickups[VG_MAX_PICKUP];
  uint8_t nPickup = 0;
  Vfx vfx[VG_MAX_VFX];
  uint8_t nVfx = 0;
  Beam beams[VG_MAX_BEAM];
  Lance lances[VG_MAX_LANCE];
  Ally allies[VG_MAX_ALLY];
  Star stars[VG_MAX_STARS];
  float optX[VG_MAX_OPT], optY[VG_MAX_OPT];
  Quest quest;
  SetPiece sp;
  BossPart parts[VG_MAX_PART];
  uint8_t nParts = 0;
  int8_t bossIdx = -1;
  bool bossCoreOpen = false, bossEnraged = false;
  uint8_t bossGen = 0;
  float bossRing = 0;        // rotating shield ring angle (gen 3+), <0 = none
  ScrollCtl scroll;
  uint8_t biome = 0, nextBiome = 0, depth = 0, layer = 0;
  uint16_t sector = 0, layerSector = 0;
  int16_t tags[TAG_COUNT];
  GameStats stats;
  float shake = 0, bombFlash = 0;
  char toast[30];
  float toastT = 0;
  uint8_t toastCol = 0;
  bool lastStandReady = true;
  // meta (title / hangar / game over)
  Profile prof;
  uint8_t hangarSel = 0;
  float signalFrac = 0;      // progress to the next launch hardpoint (the one visible goal)
  RunAward award;
};

class Game {
 public:
  void init();
  void resetRun();
  void input(const VgInput &in);
  void step(float dt);
  void snapshot(GameSnap &s) const;

  void (*soundCb)(uint8_t id, float amp, uint8_t param) = nullptr;
  void (*rumbleCb)(float s) = nullptr;
  void (*logCb)(const char *line) = nullptr;

  VgScene scene = VG_TITLE;
  uint32_t score = 0, hiScore = 0;
  uint32_t runSeed = 0xA5F00Du;
  Ship ship;
  GameStats stats;
  ScrollCtl scroll;
  Director dir;
  Quest quest;
  Profile prof;
  bool profileDirty = false;   // VgApp saves it
  RunAward award;

  // ---- shared helpers ----
  void addScore(uint32_t pts);
  void sound(uint8_t id, float amp, uint8_t param = 0);
  void rumble(float s);
  void log(const char *fmt, ...);
  void spawnVfx(float x, float y, VfxKind k, float r = 10, float vx = 0, float vy = 0, uint8_t col = 0);
  void arcVfx(float x0, float y0, float x1, float y1);
  void burst(float x, float y, float size);
  int spawnEnemy(EnemyKind k, float x, float y, uint8_t pattern = 0);
  void killEnemy(int i, bool scored = true);
  void damageEnemy(int i, int dmg, float hx, float hy);
  void spawnPickup(float x, float y, PickupKind k, uint8_t mod = 0, uint8_t tier = 1);
  void dropLoot(float x, float y, int richness);
  int enemyShootAt(float x, float y, float tx, float ty, uint16_t spr, float speed, float spreadDeg = 0, int dmg = 1);
  int countEnemies(bool includeWorld) const;
  bool worldTarget(float &tx, float &ty) const;
  float playerPower() const;
  void toast(const char *msg, uint8_t col = TC_GOOD, float secs = 2.2f);
  bool firstTimes(uint8_t key, uint8_t times = 2);
  uint8_t slotCount() const { return ship.sockets; }
  uint8_t modLevel(uint8_t mod) const;           // highest level of a module you carry (0 = none)
  void gainModXp(int slot, int xp);
  void gainXp(int n);

  // ---- meta (meta.cpp) ----
  static uint8_t profTier(uint32_t xp);            // proficiency tier 0..10
  static uint32_t profTierXp(uint8_t tier);
  float signalFrac() const;                        // progress to the next launch hardpoint
  bool liveryOwned(int id) const;
  uint8_t profTierOf(uint8_t mod) const { return mod < VG_PROF_MODS ? profTier(prof.prof[mod]) : 0; }
  void sanitizeProfile();
  bool saveUrgent = false;                         // VgApp writes the profile at the next safe moment

 private:
  // game.cpp
  void stepShip(float dt);
  void socketPos(int slot, float &x, float &y) const;
  void mountModule(uint8_t mod, uint8_t tier);
  void salvageModule(uint8_t mod, uint8_t tier, float x, float y);
  void recalcShip();
  void fireBomb();
  void playerHit(float dmg, bool pierceShield = false);
  void stepProjectiles(float dt);
  void stepEnemies(float dt);
  void enemyAI(int i, float dt);
  void stepPickups(float dt);
  void stepVfx(float dt);
  void stepStars(float dt);
  void stepAllies(float dt);
  void checkCollisions();
  int allocProj();
  int enemyShots() const;
  void lifelines(float dt);
  void shockwave(float x, float y, int dmg);
  void addWingman();
  void makeElite(int i);
  // weapons.cpp
  void fireWeapons(float dt);
  void fireModule(Hardpoint &h, float sx, float sy, float toe, float dmgMul, float dt, bool option);
  void stepOptions(float dt);
  void optionPos(int k, float &x, float &y) const;
  void stepOrbit(float dt);
  void projectileExpired(Projectile &p);
  void projectileHit(Projectile &p, int enemyIdx);
  int nearestEnemy(float x, float y, float maxD, uint32_t skipMask) const;
  int shootPlayer(uint16_t spr, float x, float y, float angDeg, float spd, int dmg, float r, float life, uint8_t flags);
  // shot fusing: past the budget, volleys fuse into fewer, heavier bolts (same total damage), so
  // the pool never fills, enemy fire is never starved and the renderer keeps its frame rate
  int playerShots = 0;
  float fuseAcc = 0;
  int32_t fuseBank = 0;
  // world.cpp
  void stepScroll(float dt);
  void beginApproach(float lockAt);
  void releaseLock();
  void beginWarp(uint8_t biome);
  void stepDirector(float dt);
  void planSector();
  void startChunk(uint8_t ck);
  void stepChunk(float dt);
  void spawnWave();
  void spawnField(int n);
  void spawnTurretPost();
  uint8_t pickWeighted(const uint8_t *opts, const float *w, int n);
  void callAllies();
  float intensity() const;
  float hpScale() const;
  // sub-space: k(base, per) = base + per * layer inside sub-space, 1 outside (normal space untouched)
  float subK(float base, float per) const { return dir.layer ? base + per * dir.layer : 1.f; }
  void enterSubspace();
  float subSalvage = 0;                            // bonus salvage earned in sub-space this run
  // quest.cpp
  void questStart(uint8_t kind);
  void questStep(float dt);
  void questResolve(uint8_t outcome);
  void questOnShot(int p);
  int addNode(uint8_t type, float x, float y, float r);
  void stepTether(float dt);
  void stepSetPiece(float dt);
  bool setPieceHit(float x, float y, float r, float dmg);
  void bossStart(EnemyKind k, uint8_t extraGen = 0);
  void bossStep(float dt);
  bool bossShot(int p);
  void bossPartDestroyed(int k);
  void arcAdvance();
  // meta.cpp
  void hangarInput(const VgInput &in);
  void applyLoadout();
  void finishRun();
  void addAward(const char *s, uint8_t kind, uint8_t rarity = 0);
  bool dropHangar();                               // one blind hangar unlock
  int dropLivery();                                // one blind livery, returns id or -1
  void featLivery(float chance);                   // mid-run livery chance with a special toast
  void stepMeta(float dt);                         // flight time, proficiency, the hardpoint signal
  void gainProf(uint8_t mod, uint32_t xp);
  float flightAcc = 0, profAcc = 0;
  uint32_t runFlightStart = 0;
  float profDmg[MOD_COUNT], profRate[MOD_COUNT], profXp[MOD_COUNT];   // proficiency boosts while equipped

  VgInput pin;
  Rng rng;
  Rng metaRng;   // drops roll on their own stream so they never change how a run plays
  Projectile projs[VG_MAX_PROJ];
  Enemy enemies[VG_MAX_ENEMY];
  Pickup pickups[VG_MAX_PICKUP];
  Vfx vfx[VG_MAX_VFX];
  Beam beams[VG_MAX_BEAM];
  Lance lances[VG_MAX_LANCE];
  float lanceT = 0;
  void stepLances(float dt);
  Star stars[VG_MAX_STARS];
  Ally allies[VG_MAX_ALLY];
  SetPiece sp;
  BossPart parts[VG_MAX_PART];
  uint8_t nParts = 0;
  int8_t bossIdx = -1;
  bool bossCoreOpen = false, bossEnraged = false;
  uint8_t bossGen = 0;
  float bossRing = -1;
  float time = 0, comboTimer = 0, shake = 0, bombFlash = 0;
  uint16_t combo = 0;
  float overTimer = 0;
  char toastMsg[30];
  float toastT = 0;
  uint8_t toastCol = 0;
  uint8_t seenCount[40];
  bool lastStand = true;
  float rescueCD = 0, lastModuleT = 0, trailT = 0;
  uint8_t hangarSel = 0;
};

// ---------------------------------------------------------------- shared tables + hangar layout
extern const char *VG_MOD_NAME[MOD_COUNT];
extern const char *VG_MOD_DESC[MOD_COUNT];

// hangar: ship preview at 3x, centre (106,124); sockets beyond the hull sit on pylons
static inline void vgHangarSocket(int slot, int &x, int &y) {
  static const int8_t P[VG_HP_SLOTS][2] = {{-27, 12}, {27, 12}, {0, -33}, {0, 24}, {-66, 18}, {66, 18}, {-90, -6}, {90, -6}};
  x = 106 + P[slot][0]; y = 124 + P[slot][1];
}
#define VG_HANGAR_BACK_X0 6
#define VG_HANGAR_BACK_X1 86
#define VG_HANGAR_LAUNCH_X0 226
#define VG_HANGAR_LAUNCH_X1 314
#define VG_HANGAR_BTN_Y0 208
#define VG_HANGAR_LIV_Y0 36
#define VG_HANGAR_LIV_Y1 92
