// VoidGunner PC harness: runs the real game headless, flown by a small autopilot that plays
// the quests (relays, gates, towing, forks) and dodges, prints the game's event log, and
// optionally writes frames (PPM) for inspection.
//   build: tools/host/build.sh
//   run:   tools/host/vghost <outdir|-> <seconds> [seed] [frameEvery] [runs]
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <chrono>
#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>
#include "../../src/game/vg_app.h"
#include "../../src/engine/plat.h"
#include "../../src/engine/render.h"

static double g_simMs = 0;

namespace plat {
uint32_t ms() { return (uint32_t)g_simMs; }
void motor(uint8_t) {}
void *bigAlloc(size_t b) { return calloc(1, b); }
bool loadImage(const char *, const uint8_t *, uint32_t, uint16_t *dst, int w, int h) {
  if (dst) memset(dst, 0, (size_t)w * h * 2);
  return true;
}
// the save folder: $VG_SD (default ./sd/voidgunner). VG_NOSD=1 simulates a missing card; then
// "flash" blobs land in <folder>/../nvs_<key>.bin so the fallback path can be exercised too.
static std::string sdDir() { const char *e = getenv("VG_SD"); return e ? e : "sd/voidgunner"; }
static bool noSd() { return getenv("VG_NOSD") != nullptr; }
int g_writes = 0;
static int readAll(const std::string &p, void *buf, size_t cap) {
  FILE *f = fopen(p.c_str(), "rb"); if (!f) return -1;
  int n = (int)fread(buf, 1, cap, f); fclose(f); return n;
}
static bool writeAll(const std::string &p, const void *buf, size_t len) {
  std::string t = p + ".tmp";
  FILE *f = fopen(t.c_str(), "wb"); if (!f) return false;
  bool ok = fwrite(buf, 1, len, f) == len; fclose(f);
  if (!ok) { remove(t.c_str()); return false; }
  g_writes++;
  if (getenv("VG_LOGSAVES")) printf("SAVE %s\n", p.c_str());
  return rename(t.c_str(), p.c_str()) == 0;
}
int loadBlob(const char *key, void *buf, size_t cap) { int n = readAll(sdDir() + "/../nvs_" + key + ".bin", buf, cap); return n < 0 ? 0 : n; }
void saveBlob(const char *key, const void *buf, size_t len) { std::string c = "mkdir -p '" + sdDir() + "/..'"; if (system(c.c_str())) {} writeAll(sdDir() + "/../nvs_" + key + ".bin", buf, len); }
bool storageReady() {
  if (noSd()) return false;
  std::string d = sdDir();
  std::string cmd = "mkdir -p '" + d + "/skins'";
  static bool made = false; if (!made) { made = true; if (system(cmd.c_str())) {} }
  return true;
}
int fileRead(const char *name, void *buf, size_t cap) { return storageReady() ? readAll(sdDir() + "/" + name, buf, cap) : -1; }
bool fileWrite(const char *name, const void *buf, size_t len) { return storageReady() && writeAll(sdDir() + "/" + name, buf, len); }
int forEachSkinFile(void (*cb)(const char *, int, void *), void *ctx, int maxFiles) {
  if (!storageReady()) return 0;
  std::string d = sdDir() + "/skins";
  DIR *dir = opendir(d.c_str()); if (!dir) return 0;
  int n = 0; static char text[1024];
  for (dirent *e; (e = readdir(dir)) && n < maxFiles;) {
    size_t L = strlen(e->d_name);
    if (L < 5 || strcasecmp(e->d_name + L - 4, ".txt")) continue;
    int r = readAll(d + "/" + e->d_name, text, sizeof(text) - 1);
    if (r > 0) { text[r] = 0; cb(text, r, ctx); n++; }
  }
  closedir(dir);
  return n;
}
void setVolume(uint8_t) {}
void setScreenFlip(bool) {}
}  // namespace plat

static void writePPM(const char *path, const uint16_t *fb) {
  FILE *f = fopen(path, "wb");
  if (!f) return;
  fprintf(f, "P6\n%d %d\n255\n", SCR_W, SCR_H);
  for (int i = 0; i < SCR_W * SCR_H; i++) {
    uint16_t c = fb[i];
    unsigned char rgb[3] = {(unsigned char)(((c >> 11) & 31) * 255 / 31), (unsigned char)(((c >> 5) & 63) * 255 / 63),
                            (unsigned char)((c & 31) * 255 / 31)};
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
}

static void logLine(const char *s) { printf("%s\n", s); }

// ---------------------------------------------------------------- autopilot
struct Bot {
  float tx = 160, ty = 190;
  int forkPref = 0;
  bool noDodge = getenv("VG_NODODGE") != nullptr;   // a clumsy pilot: exercises death/restart
  void decide(const GameSnap &s, RawInput &in, double t) {
    const Ship &sh = s.ship;
    tx = 160; ty = 188;
    // default: sit under the nearest threat
    float best = 1e9f;
    for (int i = 0; i < s.nEnemy; i++) {
      const Enemy &e = s.enemies[i];
      if (e.y < 0 || e.y > sh.y - 20) continue;
      float d = fabsf(e.x - sh.x) + (e.world ? 60 : 0);
      if (d < best) { best = d; tx = e.x; }
    }
    if (s.bossIdx >= 0) {
      const Enemy &b = s.enemies[s.bossIdx];
      tx = b.x;
      for (int k = 0; k < s.nParts; k++) if (s.parts[k].alive) { tx = b.x + s.parts[k].ox; break; }
    }
    // pickups worth a detour
    for (int i = 0; i < s.nPickup; i++) {
      const Pickup &p = s.pickups[i];
      if (p.y < 70 || p.cooldown > 0) continue;
      if (fabsf(p.x - sh.x) < 90) { tx = p.x; ty = fmaxf(120.f, p.y); break; }
    }
    // quests
    const Quest &q = s.quest;
    if (q.active && q.result == OUT_NONE) {
      switch (q.kind) {
        case Q_RELAY:
          for (int i = 0; i < q.n; i++) if (q.nodes[i].type == QN_RELAY && q.nodes[i].state == QS_CUED && q.nodes[i].y > -10) { tx = q.nodes[i].x; ty = 190; }
          break;
        case Q_GATES:
          for (int i = 0; i < q.n; i++) if (q.nodes[i].aux && q.nodes[i].y > -30) { tx = q.nodes[i].x; ty = 190; break; }
          break;
        case Q_JUMPSTART:
        case Q_TOW: {
          if (sh.towing >= 0) {
            float bd = 1e9f;
            for (int i = 0; i < q.n; i++) {
              if (q.nodes[i].type != QN_RECEPT || q.nodes[i].state == QS_DONE) continue;
              float d = fabsf(q.nodes[i].x - sh.x) + fabsf(q.nodes[i].y - sh.y);
              if (d < bd) { bd = d; tx = q.nodes[i].x; ty = q.nodes[i].y - 20; }
            }
          } else {
            for (int i = 0; i < q.n; i++)
              if ((q.nodes[i].type == QN_CELL || q.nodes[i].type == QN_POD) && q.nodes[i].state == QS_IDLE) { tx = q.nodes[i].x; ty = q.nodes[i].y - 10; break; }
          }
          break;
        }
        case Q_PORTAL: {   // VG_PORTAL=0: ignore sub-space portals; otherwise tow the anchor in
          if (getenv("VG_PORTAL") && atoi(getenv("VG_PORTAL")) == 0) break;
          if (q.n > 1 && q.nodes[1].state != QS_DONE) {
            if (sh.towing == 1) { tx = q.nodes[0].x; ty = q.nodes[0].y + 4; }
            else { tx = q.nodes[1].x; ty = q.nodes[1].y - 10; }
          }
          break;
        }
        case Q_FORK: {
          const QNode &v = q.nodes[forkPref % 2];
          if (v.y > 40) { tx = v.x; ty = v.y; }
          break;
        }
        default: break;
      }
    }
    if (q.active && q.kind == Q_JUMPSTART && q.result == OUT_SUCCESS && ((int)t % 2)) { tx = q.nodes[0].x; ty = q.nodes[0].y; }
    if (q.active && q.kind == Q_PORTAL && q.result == OUT_SUCCESS && !(getenv("VG_PORTAL") && atoi(getenv("VG_PORTAL")) == 0)) {
      tx = q.nodes[0].x; ty = q.aux ? q.nodes[0].y : q.nodes[0].y + 70;   // back off first, then fly in
    }
    // dodge: push away from bullets heading for the core
    float px = 0, py = 0;
    for (int i = 0; i < s.nProj && !noDodge; i++) {
      const Projectile &p = s.projs[i];
      if (p.owner != PO_ENEMY) continue;
      for (float la = 0.f; la <= 0.4f; la += 0.1f) {
        float fx = p.x + p.vx * la, fy = p.y + p.vy * la;
        float dx = sh.x - fx, dy = sh.y - fy, d2 = dx * dx + dy * dy;
        if (d2 < 22 * 22) { float d = sqrtf(d2) + 1; px += dx / d * (30 - d); py += dy / d * (30 - d) * 0.4f; break; }
      }
    }
    // a volatile pod wants a gentle pull
    if (sh.towing >= 0 && q.kind == Q_TOW) {
      float dx = tx - sh.x, dy = ty - sh.y, d = sqrtf(dx * dx + dy * dy);
      if (d > 3) { tx = sh.x + dx / d * 3; ty = sh.y + dy / d * 3; }
    }
    tx = fminf(fmaxf(tx + px * 1.6f, 16.f), 304.f);
    ty = fminf(fmaxf(ty + py, 40.f), 220.f);
    in.n = 1; in.t[0].down = true;
    in.t[0].x = (int16_t)tx; in.t[0].y = (int16_t)(ty + 26);
    in.btnA = sh.overdrive >= 1.f;
    int near = 0;
    for (int i = 0; i < s.nProj; i++) if (s.projs[i].owner == PO_ENEMY && fabsf(s.projs[i].x - sh.x) + fabsf(s.projs[i].y - sh.y) < 50) near++;
    in.btnC = sh.bombs > 0 && (near >= 5 || (sh.hull <= 2 && near >= 2));
  }
};

int main(int argc, char **argv) {
  const char *outdir = argc > 1 ? argv[1] : "-";
  double seconds = argc > 2 ? atof(argv[2]) : 60.0;
  uint32_t seed = argc > 3 ? (uint32_t)strtoul(argv[3], 0, 0) : 1;
  int frameEvery = argc > 4 ? atoi(argv[4]) : 15;
  int runs = argc > 5 ? atoi(argv[5]) : 1;
  bool frames = strcmp(outdir, "-") != 0;
  double framesFrom = getenv("VG_FRAMES_FROM") ? atof(getenv("VG_FRAMES_FROM")) : 0.0;   // skip ahead before dumping
  // VG_SHOTS="12.5,40,88.2": also capture a frame at each of these sim times (shot_<t>.ppm)
  double shots[64]; int nShots = 0, nextShot = 0;
  if (getenv("VG_SHOTS")) {
    char tmp[1024]; strncpy(tmp, getenv("VG_SHOTS"), sizeof(tmp) - 1); tmp[sizeof(tmp) - 1] = 0;
    for (char *tk = strtok(tmp, ","); tk && nShots < 64; tk = strtok(nullptr, ",")) shots[nShots++] = atof(tk);
  }
  if (frames) { char cmd[512]; snprintf(cmd, sizeof(cmd), "mkdir -p %s", outdir); if (system(cmd)) {} }

  static VgApp app;
  static VgRenderer renderer;
  static GameSnap snap;
  app.init();
  app.game.runSeed = seed;
  app.game.logCb = logLine;

  uint16_t *fb = (uint16_t *)calloc(SCR_W * SCR_H, 2);
  const float simDt = 1.0f / 120.0f, rendDt = 1.0f / 30.0f;
  int frame = 0, written = 0, runsDone = 0;
  double acc = 0;
  Bot bot;
  uint32_t bestScore = 0;
  unsigned totalSectors = 0;
  VgScene prevScene = VG_PLAY;

  if (getenv("VG_DEMO_PROFILE")) {   // a veteran profile, for hangar screenshots
    Profile &p = app.game.prof;
    p.sockets = 6; p.drops = 31; p.flightSec = 19 * 3600; p.shieldGen = 1; p.plating = 2; p.drones = 1; p.wingmen = 1; p.bombs = 1;
    for (int m = 1; m < MOD_COUNT; m++) { p.startLv[m] = (uint8_t)(m < 7 ? 3 + (m % 3) : 1); p.prof[m] = 900u * (uint32_t)(m % 6) * (m % 6) + 900; }
    for (int i = 0; i < 64; i += 3) p.livBits[i >> 3] |= (uint8_t)(1u << (i & 7));
    p.livery = getenv("VG_LIVERY") ? (uint16_t)atoi(getenv("VG_LIVERY")) : 58;
    p.livBits[p.livery >> 3] |= (uint8_t)(1u << (p.livery & 7));
    p.bestScore = 7217910; p.bestSector = 19; p.bestLevel = 48; p.runs = 14; p.sets = 2; p.bosses = 23; p.freighters = 9; p.arcDone = 1;
    uint8_t lo[8] = {MOD_PULSE, MOD_RAIL, MOD_ARC, MOD_AEGIS, MOD_HUNTER, MOD_SCATTER, 0, 0};
    memcpy(p.loadout, lo, 8);
    app.game.sanitizeProfile();
  }
  if (frames) {   // title + hangar screens
    auto shoot = [&](const char *name) {
      app.snapshot(snap); renderer.begin(snap, 0.7f);
      for (int y = 0; y < SCR_H; y += 40) { Surface sf; sf.px = fb + y * SCR_W; sf.y0 = y; sf.h = 40; renderer.strip(sf, snap); }
      char path[512]; snprintf(path, sizeof(path), "%s/%s.ppm", outdir, name); writePPM(path, fb);
    };
    shoot("title");
    RawInput in; in.btnC = true; app.input(in); in.btnC = false; app.input(in);
    // select the nose socket so the info panel has something to say
    in.n = 1; in.t[0].down = true; int hx, hy; vgHangarSocket(2, hx, hy); in.t[0].x = (int16_t)hx; in.t[0].y = (int16_t)hy;
    app.input(in); in.n = 0; in.t[0].down = false; app.input(in);
    shoot("hangar");
    in.btnB = true; app.input(in); in.btnB = false; app.input(in);
  }
  // launch
  { RawInput in; in.btnA = true; app.input(in); in.btnA = false; app.input(in); }
  for (double t = 0; t < seconds; t += simDt) {
    g_simMs = t * 1000.0;
    app.snapshot(snap);
    RawInput in;
    if (snap.scene == VG_PLAY && getenv("VG_LAYER") && app.game.dir.layer == 0 && t >= (getenv("VG_LAYER_AT") ? atof(getenv("VG_LAYER_AT")) : 0)) {   // drop into sub-space (tests, shots)
      app.game.dir.layer = (uint8_t)atoi(getenv("VG_LAYER")); app.game.dir.layerSector = app.game.dir.sector;
    }
    if (snap.scene == VG_PLAY) bot.decide(snap, in, t);
    else if (snap.scene == VG_OVER) {
      if (prevScene != VG_OVER) {
        if (snap.score > bestScore) bestScore = snap.score;
        totalSectors += snap.stats.sectors;
        runsDone++;
        if (runsDone >= runs) break;
      }
      static int k = 0;
      in.btnB = (k++ % 20) < 10;   // tap through to title, then start again
      bot.forkPref++;
      static bool shotOver = false;   // one game-over summary per session, half a second in
      static double overAt = 0;
      if (prevScene != VG_OVER) overAt = t;
      if (frames && !shotOver && t - overAt > 0.5) {
        shotOver = true;
        renderer.begin(snap, rendDt);
        for (int y = 0; y < SCR_H; y += 40) { Surface sf; sf.px = fb + y * SCR_W; sf.y0 = y; sf.h = 40; renderer.strip(sf, snap); }
        char path[512]; snprintf(path, sizeof(path), "%s/over.ppm", outdir); writePPM(path, fb);
      }
    } else if (snap.scene == VG_TITLE) { in.btnA = ((int)(t * 10) % 2) == 0; }
    prevScene = snap.scene;
    app.input(in);
    {
      auto s0 = std::chrono::steady_clock::now();
      app.step(simDt);
      double su = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - s0).count();
      static double simAcc = 0, simMax = 0; static int simN = 0;
      simAcc += su; simN++; if (su > simMax) simMax = su;
      if (getenv("VG_PERF") && simN >= 1200) {   // every 10 s of game time
        printf("SIM t=%.0f step_avg_us=%.1f step_max_us=%.0f proj=%d enemies=%d\n", t, simAcc / simN, simMax, snap.nProj, snap.nEnemy);
        simAcc = 0; simMax = 0; simN = 0;
      }
    }
    if (app.storagePending()) app.serviceStorage();
    acc += simDt;
    if (acc >= rendDt) {
      acc -= rendDt;
      if (frames && nextShot < nShots && t >= shots[nextShot]) {
        app.snapshot(snap);
        renderer.begin(snap, rendDt);
        for (int y = 0; y < SCR_H; y += 40) { Surface sf; sf.px = fb + y * SCR_W; sf.y0 = y; sf.h = 40; renderer.strip(sf, snap); }
        char path[512]; snprintf(path, sizeof(path), "%s/shot_%.1f.ppm", outdir, shots[nextShot]);
        writePPM(path, fb);
        snprintf(path, sizeof(path), "%s/shot_%.1f.txt", outdir, shots[nextShot]);
        FILE *tf = fopen(path, "w"); if (tf) { fprintf(tf, "%.0f %.0f\n", snap.ship.x, snap.ship.y); fclose(tf); }
        nextShot++;
      }
      if (frames && frameEvery > 0 && (frame % frameEvery) == 0 && t >= framesFrom) {
        app.snapshot(snap);
        if (getenv("VG_LOD")) renderer.lod = (uint8_t)atoi(getenv("VG_LOD"));
              renderer.begin(snap, rendDt * frameEvery);
        auto t0 = std::chrono::steady_clock::now();
        for (int y = 0; y < SCR_H; y += 40) {
          Surface sf; sf.px = fb + y * SCR_W; sf.y0 = y; sf.h = 40;
          renderer.strip(sf, snap);
        }
        double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
        if (getenv("VG_PERF")) printf("PERF t=%.0f render_us=%.0f proj=%d enemies=%d vfx=%d\n", t, us, snap.nProj, snap.nEnemy, snap.nVfx);
        char path[512];
        snprintf(path, sizeof(path), "%s/f_%05d.ppm", outdir, frame);
        writePPM(path, fb);
        written++;
      }
      frame++;
    }
  }
  app.snapshot(snap);
  if (snap.scene == VG_PLAY) { totalSectors += snap.stats.sectors; if (snap.score > bestScore) bestScore = snap.score; }
  {
    extern double g_rprof[16]; extern const char *g_rprofName[16];
    double tot = 0; for (int i = 0; i < 16; i++) tot += g_rprof[i];
    if (getenv("VG_PERF") && tot > 0) { printf("RENDER BREAKDOWN:"); for (int i = 0; i < 16; i++) printf(" %s=%.1f%%", g_rprofName[i], 100 * g_rprof[i] / tot); printf("\n"); }
  }
  printf("SUMMARY t=%.0fs runs_finished=%d best=%u sectors_total=%u stage=%d hull=%.1f/%.0f frames=%d\n", seconds, runsDone,
         (unsigned)bestScore, totalSectors, snap.ship.stage + 1, snap.ship.hull, snap.ship.hullMax, written);
  free(fb);
  return 0;
}
