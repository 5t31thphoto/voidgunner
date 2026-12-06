#pragma once
// ============================================================
//  VOIDGUNNER — game simulation
//  Zero-menu shmup RPG: the playfield is the interface.
//    game.cpp   loop, player ship (hardpoints, telemetry), combat, collisions
//    world.cpp  scroll state machine, run director (tags, chunk queue), waves, forks
//    quest.cpp  quest node graphs (relay/gate/tether/clamp), set-pieces, bosses
//  Pure C++11, no allocation, no platform calls: runs the same on the Core2 and
//  in the PC harness (tools/host).
// ============================================================
#include <stdint.h>
#include "../engine/mathx.h"
#include "../gen/sprites.h"

#define VG_MAX_PROJ     96
#define VG_MAX_ENEMY    24
#define VG_MAX_PICKUP   20
#define VG_MAX_VFX      48
#define VG_MAX_STARS    56
#define VG_MAX_ALLY     3
#define VG_MAX_QNODE    12
#define VG_MAX_PART     8
#define VG_HP_SLOTS     4
#define VG_FIELD_L      10.f
#define VG_FIELD_R      310.f

enum VgScene : uint8_t { VG_TITLE = 0, VG_PLAY, VG_PAUSE, VG_OVER };

struct VgInput {
  bool hasTouch = false;
  float touchX = 0, touchY = 0;
  bool btnA = false, btnB = false, btnC = false;
  bool btnAEdge = false, btnBEdge = false, btnCEdge = false;
};

// ---------------------------------------------------------------- player ship
// Modules mount onto physical hull sockets. Same module again = tier up (stacking firepower);
// a new module with every socket full ejects the oldest back into space (FIFO).
enum ModType : uint8_t { MOD_NONE = 0, MOD_PULSE, MOD_RAIL, MOD_SCATTER, MOD_HUNTER, MOD_AEGIS, MOD_TRACTOR, MOD_COUNT };
enum SlotId : uint8_t { SLOT_LWING = 0, SLOT_RWING, SLOT_NOSE, SLOT_CORE };

struct Hardpoint {
  uint8_t mod = MOD_NONE;
  uint8_t tier = 0;          // 1..3
  uint16_t order = 0;        // mount sequence (FIFO eject = lowest)
  float fireCD = 0;
  float flash = 0;           // mount / tier-up glint
};

struct Ship {
  float x = 160, y = 196, vx = 0, vy = 0;
  bool alive = true;
  uint8_t stage = 0;         // 0..2: hull sprite + socket count (2/3/4)
  uint16_t xp = 0;
  float hull = 8, hullMax = 8;
  float shield = 0, shieldMax = 0;   // charges, from AEGIS pods
  float shieldRegen = 0;
  float overdrive = 0;       // 0..1 meter (core glow), A fires it when full
  float odActive = 0;        // seconds of overdrive left (big plume, double fire)
  uint8_t bombs = 1;
  float invuln = 0, hitFlash = 0, baseCD = 0, bombCD = 0, evolveFlash = 0;
  Hardpoint hp[VG_HP_SLOTS];
  uint16_t mountSeq = 1;
  int8_t towing = -1;        // quest node on the tractor tether
};

// Player_Core: tiny hitbox for damage. Player_Hull: pickups, tether and proximity triggers.
#define VG_CORE_R 3.5f
#define VG_HULL_R 13.f

// ---------------------------------------------------------------- combat entities
enum ProjOwner : uint8_t { PO_PLAYER = 0, PO_ENEMY = 1 };
enum ProjFlag : uint8_t { PF_PIERCE = 1, PF_HOMING = 2, PF_ALLY = 4 };

struct Projectile {
  bool alive = false;
  uint8_t owner = 0, flags = 0;
  uint16_t spr = 0;
  int16_t damage = 1;
  float x = 0, y = 0, vx = 0, vy = 0, r = 3, life = 0;
  uint32_t hitMask = 0;      // pierce: enemies already hit
};

enum EnemyKind : uint8_t {
  EK_SCOUT = 0, EK_INTER, EK_BUG, EK_SPIDER, EK_GUNSHIP, EK_HEAVY, EK_BOUNTY,
  EK_TURRET, EK_ROCK, EK_ROCK_S, EK_MINE,      // world-anchored: ride the scroll
  EK_BOSS1, EK_BOSS2
};

struct Enemy {
  bool alive = false;
  uint8_t kind = 0;
  uint16_t spr = 0;
  bool world = false;        // moves with the scroll
  bool huntsTarget = false;  // set-piece raider: attacks the freighter / drone / pod
  int16_t hp = 1, maxHp = 1;
  float x = 0, y = 0, vx = 0, vy = 0, r = 10, t = 0, fireCD = 1, flash = 0;
  uint8_t phase = 0, pattern = 0;
  float ax = 0, ay = 0;      // pattern parameters
};

struct BossPart {            // StructuralClamp / turret pod: own HP, rides the boss
  bool alive = false;
  float ox = 0, oy = 0, r = 8;
  int16_t hp = 0, maxHp = 0;
  float fireCD = 1, flash = 0;
};

enum PickupKind : uint8_t { PU_MODULE = 0, PU_XP, PU_REPAIR, PU_BOMB, PU_CREDIT, PU_SCRAP };

struct Pickup {
  bool alive = false;
  uint8_t kind = 0, mod = 0, tier = 0;
  float x = 0, y = 0, vx = 0, vy = 0, life = 0, cooldown = 0, bob = 0;
};

enum VfxKind : uint8_t { VFX_HIT = 0, VFX_BOOM, VFX_MUZZLE, VFX_SMOKE, VFX_SPARK, VFX_FLASH, VFX_RING, VFX_WELD };

struct Vfx {
  bool alive = false;
  uint8_t kind = 0, col = 0;
  float x = 0, y = 0, vx = 0, vy = 0, r = 8, life = 0, maxLife = 1;
};

struct Ally {                // convoy escorts after a saved freighter; couriers bring rescue drops
  bool alive = false;
  uint8_t kind = 0;          // 0 escort wingman, 1 supply courier
  bool dropped = false;
  float x = 0, y = 0, vx = 0, vy = 0, fireCD = 0, life = 0;
};

struct Star { float x, y, z; };

// ---------------------------------------------------------------- scroll state machine
enum ScrollState : uint8_t { SC_CRUISE = 0, SC_APPROACH, SC_LOCKED, SC_WARP };

struct ScrollCtl {
  uint8_t state = SC_CRUISE;
  float speed = 0;           // px/s the world moves down
  float base = 46;
  float t = 0;               // time in state
  float lockAt = 70;         // anchor y where an approach comes to rest
};

// ---------------------------------------------------------------- run director
enum Biome : uint8_t { BI_DRIFT = 0, BI_PLUM, BI_HIVE, BI_COUNT };
enum WorldTag : uint8_t {
  TAG_PLUM_HOSTILITY = 0, TAG_BIO_MUTATION, TAG_CONVOY_SAVED, TAG_CONVOY_LOST,
  TAG_RELAY_HIDDEN, TAG_SALVAGE, TAG_GATE_ACE, TAG_COUNT
};
enum ChunkKind : uint8_t {
  CK_COMBAT = 0, CK_FIELD, CK_RELAY, CK_GATES,     // flowing chunks
  CK_DEFEND, CK_SALVAGE, CK_JUMPSTART, CK_TOW,      // scroll-lock set-pieces
  CK_MINIBOSS, CK_BOSS, CK_FORK, CK_VAULT, CK_COUNT
};

struct Director {
  uint8_t biome = BI_DRIFT;
  uint16_t sector = 0;
  int16_t tags[TAG_COUNT];
  uint8_t queue[12];
  uint8_t qLen = 0, qPos = 0;
  uint8_t chunk = CK_COMBAT;
  float chunkDist = 0, chunkLen = 0;  // scrolled distance into the chunk / its length
  float spawnT = 0;
  uint8_t waves = 0;
  bool chunkBusy = false;              // set-piece / boss / fork still running
  uint8_t pendingBiome = 0;
};

// ---------------------------------------------------------------- quests
// A quest is a small spatial state graph embedded in the playfield. Progress shows on the
// world itself (rings, conduits, sirens, hull welds), resolution is always fail-forward.
enum QuestKind : uint8_t { Q_NONE = 0, Q_RELAY, Q_GATES, Q_DEFEND, Q_SALVAGE, Q_JUMPSTART, Q_TOW, Q_FORK, Q_BOSS };
enum QNodeType : uint8_t {
  QN_RELAY = 0,   // shoot in sequence inside the time window
  QN_GATE,        // fly between the brackets
  QN_CELL,        // energy core: tractor-tow it
  QN_POD,         // volatile cargo: tow it, it burns when hit
  QN_RECEPT,      // tow receptacle
  QN_BEACON,      // siren + segmented progress ring
  QN_CACHE,       // sealed reward node
  QN_WELD,        // salvage drone weld point on a hull
  QN_VORTEX       // warp / fork vortex: fly into it
};
enum QState : uint8_t { QS_IDLE = 0, QS_CUED, QS_DONE, QS_FAILED };
enum Outcome : uint8_t { OUT_NONE = 0, OUT_SUCCESS, OUT_FAILED };

struct QNode {
  uint8_t type = 0, state = 0, order = 0, link = 0, aux = 0;
  float x = 0, y = 0, vx = 0, vy = 0, t = 0, r = 10;
  int16_t hp = 0;
};

struct Quest {
  uint8_t kind = Q_NONE;
  bool active = false;
  uint8_t n = 0;
  QNode nodes[VG_MAX_QNODE];
  float progress = 0;        // 0..1, drives rings / conduits / audio pitch
  float timer = 0, window = 0;
  uint8_t seq = 0, need = 0, aux = 0;
  uint8_t result = OUT_NONE;
  float resolveT = 0;        // time since resolution (outro)
  float flash = 0;           // reset / success flash
};

// the protected / central entity of a set-piece
enum SetPieceKind : uint8_t { SP_NONE = 0, SP_FREIGHTER, SP_WRECK };
struct SetPiece {
  uint8_t kind = SP_NONE;
  bool active = false;
  float x = 160, y = -40, vy = 0;
  float hp = 0, hpMax = 1;
  float repair = 0;          // 0..1 salvage weld progress
  uint8_t state = 0;         // 0 arriving, 1 held, 2 saved/leaving, 3 destroyed
  float t = 0;
  // salvage drone
  bool drone = false;
  float dx = 0, dy = 0, dhp = 0;
  uint8_t weld = 0;
};

enum ToastCol : uint8_t { TC_GOOD = 0, TC_DANGER, TC_ROUTE };

struct GameStats {
  uint32_t kills = 0;
  uint16_t questsWon = 0, questsLost = 0, sectors = 0;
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
  Ally allies[VG_MAX_ALLY];
  Star stars[VG_MAX_STARS];
  Quest quest;
  SetPiece sp;
  BossPart parts[VG_MAX_PART];
  uint8_t nParts = 0;
  int8_t bossIdx = -1;       // index into enemies[] of this snapshot
  bool bossCoreOpen = false;
  ScrollCtl scroll;
  uint8_t biome = 0, nextBiome = 0;
  int16_t tags[TAG_COUNT];
  GameStats stats;
  float shake = 0;
  float bombFlash = 0;
  char toast[30];
  float toastT = 0;          // seconds left on screen
  uint8_t toastCol = 0;
  bool lastStandReady = true;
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
  void (*logCb)(const char *line) = nullptr;   // host harness event log

  VgScene scene = VG_TITLE;
  uint32_t score = 0, hiScore = 0;
  uint32_t runSeed = 0xA5F00Du;
  Ship ship;
  GameStats stats;
  ScrollCtl scroll;
  Director dir;
  Quest quest;

  // ---- shared helpers (used across game/world/quest) ----
  void addScore(uint32_t pts);
  void sound(uint8_t id, float amp, uint8_t param = 0);
  void rumble(float s);
  void log(const char *fmt, ...);
  void spawnVfx(float x, float y, VfxKind k, float r = 10, float vx = 0, float vy = 0, uint8_t col = 0);
  void burst(float x, float y, float size);
  int spawnEnemy(EnemyKind k, float x, float y, uint8_t pattern = 0);
  void killEnemy(int i, bool scored = true);
  void damageEnemy(int i, int dmg, float hx, float hy);
  void spawnPickup(float x, float y, PickupKind k, uint8_t mod = 0, uint8_t tier = 1);
  void dropLoot(float x, float y, int richness);
  int enemyShootAt(float x, float y, float tx, float ty, uint16_t spr, float speed, float spreadDeg = 0, int dmg = 1);
  int countEnemies(bool includeWorld) const;
  bool worldTarget(float &tx, float &ty) const;   // what set-piece raiders shoot at
  void toast(const char *msg, uint8_t col = TC_GOOD, float secs = 2.2f);
  bool firstTimes(uint8_t key, uint8_t times = 2);  // true the first N times this power-on (keeps toasts rare)
  float playerPower() const;                      // stage + weapon tiers: bosses scale to it

 private:
  // game.cpp
  void stepShip(float dt);
  void fireWeapons(float dt);
  void fireModule(Hardpoint &h, int slot, float dt);
  void socketPos(int slot, float &x, float &y) const;
  uint8_t slotCount() const { return (uint8_t)(2 + ship.stage); }
  void mountModule(uint8_t mod, uint8_t tier);
  void recalcShip();
  void gainXp(int n);
  void fireBomb();
  void playerHit(float dmg);
  void stepProjectiles(float dt);
  void stepEnemies(float dt);
  void enemyAI(int i, float dt);
  void stepPickups(float dt);
  void stepVfx(float dt);
  void stepStars(float dt);
  void stepAllies(float dt);
  void checkCollisions();
  int allocProj();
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
  // quest.cpp
  void questStart(uint8_t kind);
  void questStep(float dt);
  void questResolve(uint8_t outcome);
  void questOnShot(int p);                        // player projectile vs quest nodes
  int addNode(uint8_t type, float x, float y, float r);
  void stepTether(float dt);
  void stepSetPiece(float dt);
  bool setPieceHit(float x, float y, float r, float dmg);
  void bossStart(EnemyKind k);
  void bossStep(float dt);
  bool bossShot(int p);
  void bossPartDestroyed(int k);

  VgInput pin;
  Rng rng;
  Projectile projs[VG_MAX_PROJ];
  Enemy enemies[VG_MAX_ENEMY];
  Pickup pickups[VG_MAX_PICKUP];
  Vfx vfx[VG_MAX_VFX];
  Star stars[VG_MAX_STARS];
  Ally allies[VG_MAX_ALLY];
  SetPiece sp;
  BossPart parts[VG_MAX_PART];
  uint8_t nParts = 0;
  int8_t bossIdx = -1;
  bool bossCoreOpen = false;
  float time = 0, comboTimer = 0, shake = 0, bombFlash = 0;
  char toastMsg[30];
  float toastT = 0;
  uint8_t toastCol = 0;
  uint8_t seenCount[32];     // toast "first N times" counters; not reset between runs
  bool lastStand = true;     // CORE OVERLOAD: one save per sector
  float rescueCD = 0, lastModuleT = 0;
  int enemyShots() const;
  void lifelines(float dt);
  void shockwave(float x, float y, int dmg);
  uint16_t combo = 0;
  float overTimer = 0;
};
