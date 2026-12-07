#if defined(ARDUINO)
#pragma GCC optimize("O2")
#endif
#include "audio.h"
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// ------------------------------------------------------------------------------------------
// Resonator recipes {Hz, T60 s, gain}. Each kind of hit has its own identity:
//   wood: a hollow "tok"          rubber: a "thup" that drops in pitch
//   metal: a short steel ping     ball-on-ball: a hard click
//   coil: low thump + electric hum + mechanical clack
// ------------------------------------------------------------------------------------------
static const float MD_WOODKNOCK[][3] = {{420, 0.035f, 0.70f}, {980, 0.020f, 0.30f}, {1900, 0.010f, 0.10f}};
static const float MD_RUBTHUP[][3]   = {{300, 0.050f, 0.90f}, {640, 0.025f, 0.25f}};
static const float MD_TINK[][3]      = {{2250, 0.070f, 0.35f}, {3350, 0.050f, 0.25f}, {5100, 0.035f, 0.14f}};
static const float MD_STEELCLICK[][3] = {{3100, 0.020f, 0.60f}, {4600, 0.014f, 0.30f}};
static const float MD_PHENOLIC[][3]  = {{2500, 0.022f, 0.60f}, {3700, 0.015f, 0.30f}, {1250, 0.012f, 0.15f}};
static const float MD_CUSHION[][3]   = {{125, 0.070f, 0.90f}, {260, 0.040f, 0.30f}};
static const float MD_FLIPRUB[][3]   = {{340, 0.035f, 0.80f}, {760, 0.020f, 0.30f}};
static const float MD_COIL[][3]      = {{72, 0.090f, 1.00f}, {150, 0.050f, 0.45f}};
static const float MD_HUM[][3]       = {{120, 0.040f, 0.25f}, {240, 0.030f, 0.18f}, {360, 0.025f, 0.12f}};
static const float MD_CLACKUP[][3]   = {{1250, 0.018f, 0.50f}, {2600, 0.012f, 0.25f}};
static const float MD_CLACKDN[][3]   = {{1050, 0.015f, 0.40f}, {2200, 0.010f, 0.20f}};
static const float MD_BAND[][3]      = {{620, 0.060f, 0.70f}, {1240, 0.030f, 0.20f}};
static const float MD_SNAP[][3]      = {{2400, 0.008f, 0.40f}};
static const float MD_POP[][3]       = {{110, 0.110f, 1.00f}, {230, 0.060f, 0.40f}};
static const float MD_SKIRT[][3]     = {{1800, 0.020f, 0.40f}, {3000, 0.012f, 0.20f}};
static const float MD_SAUCER[][3]    = {{1150, 0.060f, 0.35f}, {2300, 0.040f, 0.15f}};
static const float MD_PLASTIC[][3]   = {{880, 0.025f, 0.60f}, {1960, 0.015f, 0.30f}};
static const float MD_DROPCLK[][3]   = {{1300, 0.020f, 0.50f}, {2700, 0.012f, 0.25f}};
static const float MD_DROPTHK[][3]   = {{160, 0.050f, 0.60f}, {330, 0.030f, 0.20f}};
static const float MD_SWITCH[][3]    = {{2000, 0.006f, 0.40f}, {3500, 0.004f, 0.20f}, {140, 0.020f, 0.30f}};
static const float MD_FLAP[][3]      = {{1250, 0.020f, 0.50f}, {2600, 0.012f, 0.20f}, {180, 0.025f, 0.30f}};
static const float MD_WIRE[][3]      = {{2700, 0.035f, 0.40f}, {4300, 0.022f, 0.15f}};
static const float MD_CUPTHK[][3]    = {{170, 0.060f, 0.80f}, {420, 0.030f, 0.30f}};
static const float MD_CUP[][3]       = {{1350, 0.070f, 0.50f}, {2400, 0.050f, 0.25f}, {3700, 0.030f, 0.10f}};
static const float MD_GULLY[][3]     = {{480, 0.030f, 0.55f}, {1050, 0.020f, 0.25f}};
static const float MD_DUMP[][3]      = {{95, 0.080f, 0.80f}, {210, 0.050f, 0.30f}};
static const float MD_TROUGH[][3]    = {{520, 0.030f, 0.50f}, {1150, 0.020f, 0.25f}};
static const float MD_STACK[][3]     = {{2800, 0.030f, 0.50f}, {4300, 0.020f, 0.25f}, {120, 0.030f, 0.40f}};
static const float MD_SPRING[][3]    = {{620, 0.120f, 0.50f}, {1650, 0.070f, 0.20f}};
static const float MD_CREAK[][3]     = {{700, 0.020f, 0.20f}, {1650, 0.015f, 0.10f}};
static const float MD_THUMP[][3]     = {{90, 0.060f, 0.70f}};
static const float MD_LANETICK[][3]  = {{1900, 0.030f, 0.30f}, {3000, 0.020f, 0.12f}};
static const float MD_KNOCKER[][3]   = {{55, 0.250f, 1.00f}, {130, 0.120f, 0.40f}};
static const float MD_CRACK[][3]     = {{620, 0.050f, 0.40f}, {1450, 0.035f, 0.25f}};
static const float MD_CABINET[][3]   = {{48, 0.160f, 1.00f}, {105, 0.080f, 0.40f}};
static const float MD_LEGS[][3]      = {{900, 0.015f, 0.20f}};
static const float MD_BUZZ[][3]      = {{110, 0.500f, 0.50f}, {220, 0.450f, 0.35f}, {330, 0.400f, 0.25f}, {440, 0.350f, 0.15f}};
#define N(arr) (int)(sizeof(arr) / sizeof(arr[0]))

// ---- VoidGunner sci-fi voices (driven through glide: modes sweep pitch for pews/booms) ----
static const float MD_VG_ZAP[][3]    = {{1500, 0.030f, 1.0f}, {2400, 0.020f, 0.5f}};   // player pulse
static const float MD_VG_ZAPLO[][3]  = {{520, 0.045f, 1.0f}, {900, 0.025f, 0.5f}};     // rail / charged
static const float MD_VG_SPIT[][3]   = {{750, 0.030f, 1.0f}, {1400, 0.020f, 0.6f}};    // scatter
static const float MD_VG_BOOM[][3]   = {{66, 0.26f, 1.0f}, {128, 0.16f, 0.5f}, {250, 0.09f, 0.2f}};
static const float MD_VG_BOOMB[][3]  = {{40, 0.40f, 1.0f}, {88, 0.22f, 0.5f}, {165, 0.12f, 0.2f}};
static const float MD_VG_CRACKLE[][3]= {{320, 0.08f, 1.0f}, {760, 0.05f, 0.4f}};       // small kill
static const float MD_VG_CLANK[][3]  = {{460, 0.05f, 1.0f}, {950, 0.03f, 0.5f}, {1700, 0.02f, 0.2f}};
static const float MD_VG_SHIMMER[][3]= {{1800, 0.05f, 1.0f}, {2600, 0.04f, 0.6f}, {3500, 0.03f, 0.3f}};
static const float MD_VG_POWDN[][3]  = {{640, 0.12f, 1.0f}, {300, 0.08f, 0.5f}};       // power-down
static const float MD_VG_WHOOSH[][3] = {{210, 0.12f, 1.0f}, {360, 0.08f, 0.4f}};       // warp / launch
static const float MD_VG_WIRE[][3]   = {{1200, 0.025f, 1.0f}};                         // tether

// ------------------------------------------------------------------------------------------
// Jingles: each table has its own composed set, played on its own instrument.
// {semitone from the table's root, step}; 127 ends a phrase. Order: start, short, award,
// jackpot, game over.
// ------------------------------------------------------------------------------------------
#define E {127, 0}
struct JSet { const int8_t (*p[5])[2]; };
// 0  EM chime bars (the classic three-bar chime unit)
static const int8_t EM_S[][2] = {{7, 0}, {4, 2}, {0, 4}, {7, 7}, {12, 8}, E};
static const int8_t EM_H[][2] = {{12, 0}, {7, 1}, E};
static const int8_t EM_A[][2] = {{0, 0}, {4, 1}, {7, 2}, {12, 3}, {7, 5}, {12, 6}, E};
static const int8_t EM_B[][2] = {{0, 0}, {4, 1}, {7, 2}, {0, 3}, {4, 4}, {7, 5}, {0, 6}, {4, 7}, {7, 8}, {12, 10}, {7, 10}, {4, 10}, {12, 12}, E};
static const int8_t EM_O[][2] = {{12, 0}, {7, 3}, {4, 6}, {0, 9}, E};
// 1  lounge jazz (pool hall)
static const int8_t PJ_S[][2] = {{2, 0}, {5, 1}, {9, 2}, {12, 3}, {11, 5}, {7, 6}, {0, 8}, {4, 8}, {7, 8}, {11, 8}, E};
static const int8_t PJ_H[][2] = {{14, 0}, {11, 1}, {7, 3}, E};
static const int8_t PJ_A[][2] = {{0, 0}, {4, 1}, {7, 2}, {11, 3}, {14, 4}, {12, 6}, {14, 7}, {16, 8}, {11, 8}, {7, 8}, E};
static const int8_t PJ_B[][2] = {{2, 0}, {5, 1}, {9, 2}, {12, 3}, {14, 4}, {17, 5}, {21, 6}, {19, 8}, {16, 9}, {12, 10}, {0, 12}, {4, 12}, {7, 12}, {11, 12}, {14, 12}, E};
static const int8_t PJ_O[][2] = {{9, 0}, {8, 2}, {7, 4}, {6, 6}, {5, 8}, {2, 8}, {-3, 8}, E};
// 2  8-bit arcade
static const int8_t AR_S[][2] = {{0, 0}, {4, 1}, {7, 2}, {12, 3}, {7, 4}, {12, 5}, {16, 6}, {19, 7}, {24, 8}, E};
static const int8_t AR_H[][2] = {{12, 0}, {19, 1}, {24, 2}, E};
static const int8_t AR_A[][2] = {{0, 0}, {4, 1}, {7, 2}, {12, 3}, {4, 4}, {7, 5}, {12, 6}, {16, 7}, {7, 8}, {12, 9}, {16, 10}, {19, 11}, {24, 12}, E};
static const int8_t AR_B[][2] = {{0, 0}, {7, 1}, {12, 2}, {16, 3}, {19, 4}, {24, 5}, {19, 6}, {24, 7}, {28, 8}, {24, 9}, {28, 10}, {31, 11}, {36, 12}, {31, 13}, {36, 14}, E};
static const int8_t AR_O[][2] = {{7, 0}, {6, 2}, {5, 4}, {4, 6}, {3, 8}, {2, 10}, {1, 12}, {0, 14}, {-12, 16}, E};
// 3  clubhouse vibraphone (pentatonic)
static const int8_t GV_S[][2] = {{0, 0}, {4, 1}, {7, 2}, {9, 3}, {12, 5}, {16, 5}, E};
static const int8_t GV_H[][2] = {{9, 0}, {12, 1}, E};
static const int8_t GV_A[][2] = {{7, 0}, {9, 1}, {12, 2}, {16, 3}, {14, 5}, {16, 6}, E};
static const int8_t GV_B[][2] = {{0, 0}, {4, 1}, {7, 2}, {12, 3}, {16, 4}, {19, 5}, {21, 6}, {24, 8}, {19, 8}, {16, 8}, E};
static const int8_t GV_O[][2] = {{9, 0}, {7, 2}, {4, 4}, {2, 6}, {0, 8}, E};
// 4  bowling-alley bells
static const int8_t BW_S[][2] = {{0, 0}, {0, 1}, {7, 2}, {12, 4}, {16, 4}, E};
static const int8_t BW_H[][2] = {{12, 0}, {12, 1}, E};
static const int8_t BW_A[][2] = {{0, 0}, {4, 1}, {7, 2}, {12, 3}, {12, 5}, {16, 6}, E};
static const int8_t BW_B[][2] = {{0, 0}, {4, 1}, {7, 2}, {12, 3}, {16, 4}, {19, 5}, {24, 6}, {24, 7}, {24, 8}, {19, 10}, {24, 11}, E};
static const int8_t BW_O[][2] = {{12, 0}, {7, 2}, {4, 4}, {0, 6}, {-5, 9}, E};
// 5  slot-machine bells (video poker)
static const int8_t SL_S[][2] = {{12, 0}, {12, 1}, {12, 2}, {12, 3}, {7, 4}, {12, 5}, {16, 6}, {19, 8}, E};
static const int8_t SL_H[][2] = {{19, 0}, {19, 1}, {19, 2}, E};
static const int8_t SL_A[][2] = {{12, 0}, {16, 1}, {19, 2}, {12, 3}, {16, 4}, {19, 5}, {24, 6}, {24, 7}, {24, 8}, E};
static const int8_t SL_B[][2] = {{24, 0}, {19, 1}, {24, 2}, {19, 3}, {24, 4}, {19, 5}, {24, 6}, {19, 7}, {24, 8}, {19, 9}, {24, 10}, {19, 11}, {12, 13}, {16, 13}, {19, 13}, {24, 13}, E};
static const int8_t SL_O[][2] = {{7, 0}, {4, 2}, {0, 4}, {-5, 7}, E};
// 6  card-room cha-cha (A minor, brass call bell)
static const int8_t CR_S[][2] = {{9, 0}, {12, 2}, {16, 3}, {16, 4}, {21, 6}, {16, 7}, {21, 8}, E};
static const int8_t CR_H[][2] = {{21, 0}, {16, 1}, {21, 2}, E};
static const int8_t CR_A[][2] = {{9, 0}, {12, 1}, {16, 2}, {21, 3}, {19, 5}, {21, 6}, {24, 7}, {24, 8}, E};
static const int8_t CR_B[][2] = {{9, 0}, {12, 1}, {16, 2}, {21, 3}, {24, 4}, {28, 5}, {33, 6}, {28, 8}, {33, 9}, {33, 10}, {21, 12}, {24, 12}, {28, 12}, E};
static const int8_t CR_O[][2] = {{16, 0}, {15, 2}, {14, 4}, {13, 6}, {9, 8}, {-3, 8}, E};
// 7  jungle marimba and log drum (minor pentatonic)
static const int8_t JM_S[][2] = {{-12, 0}, {-12, 2}, {7, 2}, {10, 3}, {12, 4}, {7, 6}, {-12, 6}, {12, 8}, {15, 8}, E};
static const int8_t JM_H[][2] = {{10, 0}, {12, 1}, E};
static const int8_t JM_A[][2] = {{0, 0}, {3, 1}, {5, 2}, {7, 3}, {10, 4}, {12, 5}, {12, 7}, {7, 7}, {-12, 7}, E};
static const int8_t JM_B[][2] = {{-12, 0}, {-12, 1}, {-12, 3}, {0, 4}, {3, 5}, {7, 6}, {10, 7}, {12, 8}, {15, 9}, {19, 10}, {24, 12}, {-12, 12}, {12, 12}, E};
static const int8_t JM_O[][2] = {{7, 0}, {5, 2}, {3, 4}, {0, 6}, {-12, 9}, E};
// 8  arcane celesta (harmonic minor)
static const int8_t TC_S[][2] = {{0, 0}, {3, 1}, {7, 2}, {12, 3}, {15, 4}, {19, 5}, {23, 7}, {24, 8}, E};
static const int8_t TC_H[][2] = {{15, 0}, {19, 1}, {24, 2}, E};
static const int8_t TC_A[][2] = {{12, 0}, {15, 1}, {19, 2}, {24, 3}, {23, 4}, {24, 5}, {27, 7}, E};
static const int8_t TC_B[][2] = {{0, 0}, {3, 1}, {7, 2}, {11, 3}, {12, 4}, {15, 5}, {19, 6}, {23, 7}, {24, 8}, {27, 9}, {31, 10}, {36, 12}, {24, 12}, E};
static const int8_t TC_O[][2] = {{24, 0}, {20, 2}, {17, 4}, {14, 6}, {11, 8}, {0, 11}, E};
#undef E
static const JSet JSETS[9] = {
  {{EM_S, EM_H, EM_A, EM_B, EM_O}}, {{PJ_S, PJ_H, PJ_A, PJ_B, PJ_O}}, {{AR_S, AR_H, AR_A, AR_B, AR_O}},
  {{GV_S, GV_H, GV_A, GV_B, GV_O}}, {{BW_S, BW_H, BW_A, BW_B, BW_O}}, {{SL_S, SL_H, SL_A, SL_B, SL_O}},
  {{CR_S, CR_H, CR_A, CR_B, CR_O}}, {{JM_S, JM_H, JM_A, JM_B, JM_O}}, {{TC_S, TC_H, TC_A, TC_B, TC_O}},
};

static void setMode(float &a1, float &a2, float hz, float t60, int rate, float &w, float &r) {
  w = 2.0f * (float)M_PI * hz / rate;
  r = expf(-6.9f / (t60 * rate));
  a1 = 2.0f * r * cosf(w);
  a2 = r * r;
}

void Synth::setTable(const TableVoice &tv) {
  table = tv;
  float norm = 0;
  for (int k = 0; k < 4; k++) norm += tv.harm[k];
  if (norm < 1e-3f) norm = 1;
  for (int i = 0; i < 256; i++) {
    float ph = i * (2.0f * (float)M_PI / 256.0f), s = 0;
    for (int k = 0; k < 4; k++) if (tv.harm[k] > 0) s += sinf(ph * (k + 1)) * tv.harm[k];
    wave[i] = s / norm;
  }
  // the resonators the rolling grains strike: the cabinet body, and a steel lane / wire.
  // Their w field holds the drive gain, sin(omega), so an impulse rings at about its own size.
  const float gf[4][2] = {{tv.body[0][0] * 1.6f, 0.025f}, {tv.body[1][0] * 1.4f, 0.018f}, {1850, 0.030f}, {2950, 0.020f}};
  for (int k = 0; k < 4; k++) {
    Mode &m = k < 2 ? grainBody[k] : grainMetal[k - 2];
    float w, r;
    setMode(m.a1, m.a2, gf[k][0], gf[k][1], rate, w, r);
    m.y1 = m.y2 = 0;
    m.w = sinf(w);
  }
}

void Synth::init(int sr) {
  rate = sr;
  memset(v, 0, sizeof(v));
  qHead = qTail = 0;
  setTable(TV_PLYWOOD);
}

void Synth::post(uint8_t id, float amp, uint8_t param, uint16_t delayMs) {
  uint16_t h = qHead;
  uint16_t nh = (uint16_t)((h + 1) % SYNTH_QUEUE);
  if (nh == qTail) return;  // full: drop
  q[h].id = id; q[h].amp = amp; q[h].param = param; q[h].delayMs = delayMs;
  qHead = nh;
}

Synth::Voice *Synth::alloc() {
  Voice *best = nullptr;
  uint32_t oldest = 0;
  for (int i = 0; i < SYNTH_VOICES; i++) {
    if (!v[i].active) { memset(&v[i], 0, sizeof(Voice)); return &v[i]; }
    if (v[i].age >= oldest) { oldest = v[i].age; best = &v[i]; }
  }
  memset(best, 0, sizeof(Voice));
  return best;
}

// a struck set of modes; the contact is a short smooth swell of low-passed noise (a knock),
// shorter and brighter for harder hits
void Synth::addModes(Voice &vc, const float (*md)[3], int n, float amp, float contactMs, float lpHz) {
  float ms = contactMs * (1.25f - 0.5f * fminf(amp, 1.0f));
  int bs = (int)(ms * 0.001f * rate);
  if (bs < 1) bs = 1;
  vc.burst = vc.burstN = (uint16_t)bs;
  vc.burstAmp = 1.6f / sqrtf((float)bs);
  vc.drvA = lpHz > 0 ? expf(-2.0f * (float)M_PI * lpHz / rate) : 0.0f;
  if (lpHz > 0) vc.burstAmp *= 1.0f + 2.2f * vc.drvA;
  vc.drvZ = 0;
  for (int i = 0; i < n && vc.nm < 4; i++) {
    float f = md[i][0] * (1.0f + noise() * 0.02f);
    if (f > rate * 0.45f) continue;
    Mode &m = vc.m[vc.nm];
    setMode(m.a1, m.a2, f, md[i][1], rate, m.w, m.r);
    m.y1 = m.y2 = 0;
    vc.excite[vc.nm] = md[i][2] * amp * sinf(m.w);
    vc.nm++;
  }
}

Synth::Voice *Synth::hit(const float (*md)[3], int n, float amp, float contactMs, float lpHz, uint32_t dly, float glide) {
  Voice *vc = alloc();
  vc->active = true; vc->gain = 1; vc->delay = dly; vc->glide = glide;
  addModes(*vc, md, n, amp, contactMs, lpHz);
  return vc;
}

// the table's cabinet answering a hit (quiet, short; the hit itself carries the identity)
void Synth::body(float amp, uint32_t dly) {
  if (amp < 0.04f) return;
  float bd[3][3];
  for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) bd[i][k] = table.body[i][k];
  hit(bd, 3, amp * table.knock, 3.0f, table.knockHz, dly);
}

void Synth::note(float semi, float amp, uint32_t dly, float ringScale) {
  float hz = 261.63f * powf(2.0f, (semi + table.key) / 12.0f);
  if (hz > rate * 0.4f) return;
  if (chipNotes) {   // arcade chime: square-ish lead, quick decay
    Voice *c = chipv(1, hz, hz, 150.0f * ringScale, amp * 0.85f, dly, 0.25f, 0.55f, 0.012f, 6.0f);
    (void)c;
    return;
  }
  Voice *vc = alloc();
  vc->active = true; vc->gain = 1; vc->delay = dly;
  vc->toneAmp = amp;
  vc->toneDecay = expf(-1.0f / (table.ring * ringScale * rate));
  vc->toneInc = hz / rate;
  if (table.bellGain > 0 && hz * table.bellRatio < rate * 0.45f) {
    vc->bellAmp = amp * table.bellGain;
    vc->bellDecay = expf(-1.0f / (table.bellDecay * rate));
    vc->bellInc = hz * table.bellRatio / rate;
  }
}

Synth::Voice *Synth::chipv(uint8_t type, float hz0, float hz1, float durMs, float amp, uint32_t dly,
                           float duty, float lp, float vib, float vibHz) {
  Voice *vc = alloc();
  vc->active = true; vc->gain = 1; vc->delay = dly;
  vc->chip = type;
  uint32_t n = (uint32_t)(durMs * 0.001f * rate);
  if (n < 8) n = 8;
  vc->cLen = n;
  vc->cAtk = (uint32_t)(0.0015f * rate) + 1;
  float lo = hz0 < hz1 ? hz0 : hz1, hi = hz0 < hz1 ? hz1 : hz0;
  float cap = rate * 0.45f;
  if (hi > cap) hi = cap;
  vc->cInc = fminf(hz0, cap) / rate;
  vc->cIncLo = lo / rate; vc->cIncHi = hi / rate;
  vc->cIncMul = powf(fmaxf(hz1, 1.0f) / fmaxf(hz0, 1.0f), 1.0f / n);
  vc->cDuty = duty; vc->cLp = lp; vc->cY = 0;
  vc->cVol = amp;
  vc->cVolMul = powf(0.02f, 1.0f / n);   // ~-34 dB by the end: punchy arcade decay
  vc->cVib = vib; vc->cVibInc = vibHz / rate; vc->cVibPh = 0;
  vc->lfsr = 0x4A3Fu;
  return vc;
}

void Synth::chipArp(Voice *vc, const int8_t *semis, int n, float stepMs) {
  if (!vc || n <= 0) return;
  vc->arpN = (uint8_t)(n > 4 ? 4 : n);
  for (int i = 0; i < vc->arpN; i++) vc->arp[i] = semis[i];
  vc->arpBase = vc->cInc; vc->arpPos = 0; vc->arpT = 0;
  vc->arpStep = (uint32_t)(stepMs * 0.001f * rate) + 1;
}

void Synth::jingle(int which, float amp, uint32_t dly) {
  const int8_t (*p)[2] = JSETS[table.style % 9].p[which];
  int last = 0;
  for (int i = 0; p[i][0] != 127; i++) last = i;
  for (int i = 0; p[i][0] != 127; i++) {
    float a = amp * (i == last ? 1.15f : (p[i][1] == 0 ? 1.05f : 0.9f));
    note(p[i][0] + 12, a, dly + (uint32_t)p[i][1] * table.tempoMs * rate / 1000, i == last ? 1.6f : 1.0f);
  }
}

void Synth::start(const SndEvent &e) {
  float a = e.amp;
  if (a <= 0.001f) return;
  uint32_t d = (uint32_t)e.delayMs * rate / 1000;
  uint32_t ms = (uint32_t)rate / 1000;
  // VoidGunner: 90s arcade space SFX on chip voices (pulse / triangle / LFSR noise, swept).
  // These replace the pinball voices for every event the game uses.
  bool vg = true;
  Voice *cv;
  switch (e.id) {
    case S_POP:       // hull gun: soft, short blip (it fires constantly)
      chipv(1, 1500, 760, 34, 0.11f * a, d, 0.25f, 0.5f); break;
    case S_METAL:     // rail lance: descending "pyooo" laser
      chipv(1, 2600, 170, 170, 0.26f * a, d, 0.5f, 0.6f, 0.02f, 30);
      chipv(3, 9000, 4000, 30, 0.10f * a, d); break;
    case S_CUSHION:   // scatter: hissing spread
      chipv(3, 7000, 2200, 70, 0.14f * a, d, 0.5f, 0.5f);
      chipv(1, 1000, 420, 60, 0.10f * a, d, 0.125f, 0.5f); break;
    case S_LAUNCH:    // homing missile: rising fsshh + thump
      chipv(3, 900, 3600, 190, 0.16f * a, d, 0.5f, 0.45f);
      chipv(2, 140, 260, 160, 0.20f * a, d); break;
    case S_CLACK:     // small kill: crunchy pop
      chipv(3, 3200, 260, 230, 0.30f * a, d, 0.5f, 0.55f);
      chipv(1, 320, 60, 130, 0.16f * a, d, 0.5f, 0.4f); break;
    case S_NUDGE:     // big kill / ship lost: long rumbling blast
      chipv(3, 2000, 70, 780, 0.42f * a, d, 0.5f, 0.45f);
      chipv(2, 120, 32, 650, 0.40f * a, d); break;
    case S_KNOCKER:   // bomb: screen-clearing roar
      chipv(3, 1500, 40, 1200, 0.50f * a, d, 0.5f, 0.4f);
      chipv(2, 96, 28, 1100, 0.45f * a, d);
      chipv(1, 60, 30, 600, 0.18f * a, d, 0.5f, 0.3f); break;
    case S_DROP:      // boss clamp blown off: metallic crash
      chipv(4, 2400, 260, 340, 0.30f * a, d, 0.5f, 0.6f);
      chipv(1, 900, 90, 260, 0.20f * a, d, 0.5f, 0.5f); break;
    case S_KICKOUT:   // module ejected: falling bleep
      chipv(1, 1500, 380, 120, 0.18f * a, d, 0.25f, 0.6f); break;
    case S_RUBBER:    // shield absorbs: warbling shimmer
      chipv(2, 900, 1500, 220, 0.30f * a, d, 0.5f, 1.0f, 0.06f, 28);
      chipv(4, 6000, 3000, 80, 0.06f * a, d); break;
    case S_DRAIN:     // hull hit / failure: harsh buzz-down
      chipv(3, 2600, 380, 260, 0.30f * a, d, 0.5f, 0.6f);
      chipv(1, 420, 70, 320, 0.22f * a, d, 0.5f, 0.6f, 0.05f, 22); break;
    case S_TILT: {    // alarm: two-tone klaxon
      static const int8_t K[2] = {0, -5};
      cv = chipv(1, 880, 880, 420, 0.18f * a, d, 0.5f, 0.6f);
      chipArp(cv, K, 2, 105); break;
    }
    case S_ALARM: {
      static const int8_t K[2] = {0, -7};
      cv = chipv(1, 990, 990, 700, 0.18f * a, d, 0.5f, 0.6f);
      chipArp(cv, K, 2, 140); break;
    }
    case S_TARGET: {  // bomb pickup: rising arpeggio
      static const int8_t A[4] = {0, 4, 7, 12};
      cv = chipv(1, 660, 660, 200, 0.18f * a, d, 0.25f, 0.6f);
      chipArp(cv, A, 4, 45); break;
    }
    case S_UI_OK: {   // module mounted / repaired: power-up arpeggio
      static const int8_t A[4] = {0, 7, 12, 19};
      cv = chipv(1, 520, 520, 230, 0.20f * a, d, 0.25f, 0.6f);
      chipArp(cv, A, 4, 50); break;
    }
    case S_STEP:      // quest / xp progress: a pitched blip (param = semitones)
      { float hz = 261.63f * powf(2.0f, e.param / 12.0f); chipv(1, hz, hz * 1.02f, 110, 0.16f * a, d, 0.25f, 0.6f, 0.01f, 8); }
      break;
    case S_GATE:      // tether snaps / ring missed: zip-down
      chipv(4, 5000, 900, 60, 0.12f * a, d);
      chipv(1, 1300, 300, 80, 0.14f * a, d, 0.25f, 0.6f); break;
    case S_FLIP_UP:   // tractor locks on: rising wobble
      chipv(1, 280, 1300, 170, 0.18f * a, d, 0.5f, 0.6f, 0.04f, 24); break;
    case S_ARC:       // chain lightning: metallic crackle + zip
      chipv(4, 7000, 2500, 90, 0.16f * a, d, 0.5f, 0.8f);
      chipv(1, 2200, 900, 70, 0.10f * a, d, 0.125f, 0.7f, 0.08f, 60); break;
    case S_NOVA:      // radial blast: deep whump + hiss
      chipv(2, 180, 45, 420, 0.38f * a, d);
      chipv(3, 2500, 300, 360, 0.20f * a, d, 0.5f, 0.45f); break;
    case S_BEAM:      // beam: a buzzy hum, re-triggered while it fires
      chipv(1, 110, 105, 300, 0.09f * a, d, 0.3f, 0.35f, 0.03f, 18);
      chipv(1, 221, 218, 300, 0.05f * a, d, 0.5f, 0.4f); break;
    case S_LEVEL: {   // level up: bright rising major arpeggio
      static const int8_t A[4] = {0, 4, 7, 12};
      cv = chipv(1, 784, 784, 360, 0.20f * a, d, 0.25f, 0.6f);
      chipArp(cv, A, 4, 55);
      chipv(2, 392, 784, 300, 0.12f * a, d); break;
    }
    case S_SALVAGE:   // broken down for parts: ratchet clicks down
      chipv(4, 3000, 600, 160, 0.16f * a, d, 0.5f, 0.6f);
      chipv(1, 600, 1200, 120, 0.10f * a, d + 40 * ms, 0.125f, 0.6f); break;
    case S_RESCUE: {  // wingman joins: fanfare figure
      static const int8_t A[4] = {0, 7, 12, 16};
      cv = chipv(1, 523, 523, 520, 0.20f * a, d, 0.5f, 0.6f, 0.02f, 7);
      chipArp(cv, A, 4, 110); break;
    }
    case S_DATA: {    // data card: computer chirps
      static const int8_t A[4] = {12, 0, 19, 7};
      cv = chipv(1, 1046, 1046, 220, 0.14f * a, d, 0.125f, 0.7f);
      chipArp(cv, A, 4, 40); break;
    }
    case S_WARP:      // jump: long rising sweep through noise
      chipv(1, 140, 2800, 950, 0.22f * a, d, 0.5f, 0.55f, 0.03f, 14);
      chipv(3, 400, 7000, 1000, 0.18f * a, d, 0.5f, 0.5f);
      chipv(2, 70, 220, 900, 0.30f * a, d); break;
    default: vg = false; break;
  }
  if (vg) return;
  switch (e.id) {
    case S_WOOD: hit(MD_WOODKNOCK, N(MD_WOODKNOCK), a * 0.8f, 1.0f, 2600, d); body(a * 0.7f, d); break;
    case S_RUBBER: hit(MD_RUBTHUP, N(MD_RUBTHUP), a, 3.5f, 900, d, 0.985f); body(a * 0.5f, d); break;
    case S_METAL: hit(MD_TINK, N(MD_TINK), a * 0.75f, 0.25f, 0, d); body(a * 0.25f, d); break;
    case S_CLACK:
      if (table.style == 1) hit(MD_PHENOLIC, N(MD_PHENOLIC), a, 0.2f, 0, d);
      else hit(MD_STEELCLICK, N(MD_STEELCLICK), a * 0.8f, 0.2f, 0, d);
      break;
    case S_CUSHION: hit(MD_CUSHION, N(MD_CUSHION), a, 5.0f, 500, d); break;
    case S_FLIP_HIT: hit(MD_FLIPRUB, N(MD_FLIPRUB), a * 0.8f, 2.0f, 1600, d, 0.99f); body(a * 0.4f, d); break;
    case S_FLIP_UP:
      hit(MD_COIL, N(MD_COIL), a, 6.0f, 400, d);
      hit(MD_HUM, N(MD_HUM), a * 0.5f, 18.0f, 1200, d);
      hit(MD_CLACKUP, N(MD_CLACKUP), a * 0.7f, 0.4f, 0, d + 7 * ms);
      break;
    case S_FLIP_DN:
      hit(MD_COIL, N(MD_COIL), a * 0.35f, 5.0f, 400, d);
      hit(MD_CLACKDN, N(MD_CLACKDN), a * 0.5f, 0.4f, 0, d);
      break;
    case S_SLING:
      hit(MD_COIL, N(MD_COIL), a * 0.8f, 6.0f, 400, d);
      hit(MD_BAND, N(MD_BAND), a, 1.5f, 3000, d, 0.975f);
      hit(MD_SNAP, N(MD_SNAP), a * 0.6f, 0.2f, 0, d);
      break;
    case S_POP:
      hit(MD_POP, N(MD_POP), a, 7.0f, 500, d, 0.992f);
      hit(MD_HUM, N(MD_HUM), a * 0.35f, 12.0f, 1200, d);
      hit(MD_SKIRT, N(MD_SKIRT), a * 0.6f, 0.3f, 0, d + 12 * ms);
      break;
    case S_KICKOUT:
      hit(MD_COIL, N(MD_COIL), a * 0.9f, 6.0f, 400, d);
      hit(MD_SAUCER, N(MD_SAUCER), a * 0.6f, 0.4f, 0, d);
      break;
    case S_TARGET: hit(MD_PLASTIC, N(MD_PLASTIC), a, 0.6f, 3500, d); body(a * 0.5f, d); break;
    case S_DROP:
      hit(MD_DROPCLK, N(MD_DROPCLK), a, 0.5f, 0, d);
      hit(MD_DROPTHK, N(MD_DROPTHK), a * 0.6f, 4.0f, 600, d + 35 * ms);
      hit(MD_WIRE, N(MD_WIRE), a * 0.2f, 0.2f, 0, d + 70 * ms);
      break;
    case S_ROLLOVER: hit(MD_SWITCH, N(MD_SWITCH), a * 0.7f, 0.2f, 0, d); break;
    case S_SPIN: {
      // the flap whirring round, slowing down
      Voice *vc = hit(MD_FLAP, N(MD_FLAP), a * 0.6f, 0.2f, 0, d);
      vc->repLeft = (uint8_t)(e.param ? (e.param > 12 ? 12 : e.param) : 6);
      vc->repInt = vc->repT = 0.028f * rate; vc->repIntMul = 1.12f; vc->repAmpMul = 0.88f;
      break;
    }
    case S_GATE: {
      Voice *vc = hit(MD_WIRE, N(MD_WIRE), a * 0.6f, 0.2f, 0, d);
      vc->repLeft = 1; vc->repInt = vc->repT = 0.018f * rate; vc->repIntMul = 1; vc->repAmpMul = 0.6f;
      break;
    }
    case S_POCKET: {
      // a thunk as the ball drops in, then the ball itself bouncing in the cup: each bounce
      // sooner and softer (pool: it rolls away down the gully instead)
      hit(MD_CUPTHK, N(MD_CUPTHK), a, 3.0f, 1200, d);
      if (table.style == 1) {
        Voice *g = hit(MD_GULLY, N(MD_GULLY), a * 0.5f, 1.0f, 2500, d + 120 * ms);
        g->repLeft = 7; g->repInt = g->repT = 0.045f * rate; g->repIntMul = 1.05f; g->repAmpMul = 0.8f;
      } else {
        Voice *c = hit(MD_CUP, N(MD_CUP), a * 0.6f, 0.6f, 4500, d + 25 * ms);
        c->repLeft = 5; c->repInt = c->repT = 0.055f * rate; c->repIntMul = 0.72f; c->repAmpMul = 0.62f;
      }
      break;
    }
    case S_DRAIN: {
      // the ball drops off the bottom, knocks its way down the trough, and clacks into the
      // balls waiting there
      hit(MD_DUMP, N(MD_DUMP), a, 4.0f, 600, d);
      Voice *t = hit(MD_TROUGH, N(MD_TROUGH), a * 0.55f, 0.8f, 3000, d + 60 * ms);
      t->repLeft = 9; t->repInt = t->repT = 0.038f * rate; t->repIntMul = 1.07f; t->repAmpMul = 0.88f;
      hit(MD_STACK, N(MD_STACK), a * 0.6f, 0.3f, 0, d + 520 * ms);
      break;
    }
    case S_PLUNGER_PULL: {
      Voice *vc = hit(MD_CREAK, N(MD_CREAK), a * 0.5f, 0.5f, 0, d);
      vc->repLeft = 3; vc->repInt = vc->repT = 0.07f * rate; vc->repIntMul = 1; vc->repAmpMul = 0.8f;
      break;
    }
    case S_LAUNCH: {
      hit(MD_SPRING, N(MD_SPRING), a * 0.7f, 1.0f, 3500, d);
      hit(MD_THUMP, N(MD_THUMP), a * 0.7f, 5.0f, 500, d);
      Voice *r = hit(MD_LANETICK, N(MD_LANETICK), a * 0.35f, 0.4f, 5000, d + 30 * ms);
      r->repLeft = 5; r->repInt = r->repT = 0.03f * rate; r->repIntMul = 1.15f; r->repAmpMul = 0.7f;
      break;
    }
    case S_KNOCKER:
      hit(MD_KNOCKER, N(MD_KNOCKER), a, 6.0f, 300, d);
      hit(MD_CRACK, N(MD_CRACK), a * 0.8f, 1.0f, 0, d);
      break;
    case S_NUDGE: {
      hit(MD_CABINET, N(MD_CABINET), a, 10.0f, 250, d);
      Voice *l = hit(MD_LEGS, N(MD_LEGS), a * 0.4f, 0.3f, 0, d + 15 * ms);
      l->repLeft = 2; l->repInt = l->repT = 0.025f * rate; l->repIntMul = 1.2f; l->repAmpMul = 0.6f;
      break;
    }
    case S_TILT: hit(MD_BUZZ, N(MD_BUZZ), a * 0.5f, 30.0f, 0, d); break;
    case S_UI_MOVE: note(24, 0.16f * a, d, 0.08f); break;
    case S_UI_OK: note(12, 0.2f * a, d, 0.5f); note(19, 0.22f * a, d + 50 * ms, 0.8f); break;
    case S_JINGLE_START: jingle(0, 0.26f * a, d); break;
    case S_JINGLE_SHORT: jingle(1, 0.26f * a, d); break;
    case S_JINGLE_AWARD: jingle(2, 0.26f * a, d); break;
    case S_JINGLE_BIG: jingle(3, 0.28f * a, d); break;
    case S_JINGLE_OVER: jingle(4, 0.26f * a, d); break;
    case S_STEP: note((float)e.param, 0.2f * a, d, 0.45f); break;
    case S_ALARM:
      for (int k = 0; k < 4; k++) note(k & 1 ? 19.f : 24.f, 0.16f * a, d + (uint32_t)k * 110 * ms, 0.25f);
      break;
    case S_WARP:
      for (int k = 0; k < 8; k++) note(k * 3.f, 0.12f * a, d + (uint32_t)k * 28 * ms, 0.3f);
      hit(MD_KNOCKER, N(MD_KNOCKER), a * 0.4f, 6.0f, 300, d);
      break;
    default: break;
  }
}

void Synth::render(int16_t *out, int n) {
  while (qTail != qHead) {
    SndEvent e = q[qTail];
    qTail = (uint16_t)((qTail + 1) % SYNTH_QUEUE);
    start(e);
  }
  // rolling targets
  float cue = rollCue, oth = rollOther;
  uint8_t surf = rollSurf;
  float spd = fminf(cue / 1600.0f, 1.3f);
  float tAmp = cue > 30 ? powf(spd, 1.2f) * (surf == 0 ? 0.22f : 0.27f) : 0;
  float tAmp2 = oth > 20 ? powf(fminf(oth / 1600.0f, 1.3f), 1.2f) * 0.25f : 0;
  // deep rumble: noise through two low-passes, around 70-180 Hz (a table rumbling, not hiss)
  float fc = 70.0f + cue * 0.07f;
  float lp = 1.0f - expf(-2.0f * (float)M_PI * fc / rate);
  // grains: real little contacts as the ball rolls (playfield texture, lane seams, wire rungs)
  float grainRate = surf == 2 ? cue / 9.0f : (surf == 1 ? cue / 14.0f : cue / 30.0f);   // per second
  float pGrain = grainRate / rate;
  float rotInc = cue / (2.0f * (float)M_PI * 6.3f) / rate;
  float ra = rollAmp, ra2 = rollAmp2;
  float dA = (tAmp - ra) / n, dA2 = (tAmp2 - ra2) / n;

  for (int i = 0; i < n; i++) {
    float s = 0;
    for (int k = 0; k < SYNTH_VOICES; k++) {
      Voice &vc = v[k];
      if (!vc.active) continue;
      if (vc.delay) { vc.delay--; continue; }
      if (vc.repLeft) {   // re-strike on schedule
        vc.repT -= 1.0f;
        if (vc.repT <= 0) {
          vc.burst = vc.burstN; vc.burstAmp *= vc.repAmpMul;
          vc.repInt *= vc.repIntMul; vc.repT = vc.repInt;
          vc.repLeft--;
        }
      }
      float vs = 0, drive = 0;
      if (vc.burst) {
        float u = 1.0f - (float)vc.burst / vc.burstN;
        float env = 4.0f * u * (1.0f - u) + 0.15f;
        float x = noise() * vc.burstAmp * env;
        vc.drvZ = x + (vc.drvZ - x) * vc.drvA;
        drive = vc.drvZ;
        vc.burst--;
      }
      if (vc.glide != 1.0f && vc.glide > 0 && (vc.age & 15) == 0) {
        // a resonator swept past ~Nyquist (or toward DC) with stepped coefficients pumps energy in
        // and blows up: stop the glide at safe limits instead
        for (int m = 0; m < vc.nm; m++) {
          float w = vc.m[m].w * vc.glide;
          if (w > 2.2f || w < 0.004f) { vc.glide = 1.0f; break; }
          vc.m[m].w = w; vc.m[m].a1 = 2.0f * vc.m[m].r * cosf(w);
        }
      }
      for (int m = 0; m < vc.nm; m++) {
        Mode &md = vc.m[m];
        float y = md.a1 * md.y1 - md.a2 * md.y2 + drive * vc.excite[m];
        md.y2 = md.y1; md.y1 = y;
        vs += y;
      }
      if (vc.toneAmp > 0.0005f) {
        vc.tonePh += vc.toneInc;
        if (vc.tonePh >= 1) vc.tonePh -= 1;
        float env = vc.age < 60 ? vc.age / 60.0f : 1.0f;
        vs += wave[(int)(vc.tonePh * 256.0f) & 255] * vc.toneAmp * env;
        vc.toneAmp *= vc.toneDecay;
        if (vc.bellAmp > 0.0005f) {
          vc.bellPh += vc.bellInc;
          if (vc.bellPh >= 1) vc.bellPh -= 1;
          float bp = vc.bellPh < 0.5f ? 4.0f * vc.bellPh - 1.0f : 3.0f - 4.0f * vc.bellPh;
          vs += bp * vc.bellAmp * env;
          vc.bellAmp *= vc.bellDecay;
        }
      }
      if (vc.chip) {
        if (vc.arpN && ++vc.arpT >= vc.arpStep) {
          vc.arpT = 0; vc.arpPos = (uint8_t)((vc.arpPos + 1) % vc.arpN);
          vc.cInc = vc.arpBase * powf(2.0f, vc.arp[vc.arpPos] / 12.0f);
        }
        float inc = vc.cInc;
        if (vc.cVib > 0) { vc.cVibPh += vc.cVibInc; if (vc.cVibPh >= 1) vc.cVibPh -= 1; inc *= 1.0f + vc.cVib * (vc.cVibPh < 0.5f ? 4.0f * vc.cVibPh - 1.0f : 3.0f - 4.0f * vc.cVibPh); }
        float x;
        if (vc.chip >= 3) {
          vc.cPh += inc;
          if (vc.cPh >= 1.0f) {
            vc.cPh -= (float)(int)vc.cPh;
            uint16_t bit = (uint16_t)((vc.lfsr ^ (vc.lfsr >> 1)) & 1);
            vc.lfsr = (uint16_t)((vc.lfsr >> 1) | (bit << 14));
            if (vc.chip == 4) vc.lfsr = (uint16_t)((vc.lfsr & ~(1u << 6)) | (bit << 6));   // short loop = metallic
          }
          x = (vc.lfsr & 1) ? 1.0f : -1.0f;
        } else {
          vc.cPh += inc;
          if (vc.cPh >= 1.0f) vc.cPh -= 1.0f;
          x = vc.chip == 1 ? (vc.cPh < vc.cDuty ? 1.0f : -1.0f) : (vc.cPh < 0.5f ? 4.0f * vc.cPh - 1.0f : 3.0f - 4.0f * vc.cPh);
        }
        vc.cY += (x - vc.cY) * vc.cLp;
        float env = vc.age < vc.cAtk ? (float)vc.age / vc.cAtk : 1.0f;
        vs += vc.cY * vc.cVol * env;
        vc.cVol *= vc.cVolMul;
        if (!vc.arpN) { vc.cInc *= vc.cIncMul; if (vc.cInc < vc.cIncLo) vc.cInc = vc.cIncLo; if (vc.cInc > vc.cIncHi) vc.cInc = vc.cIncHi; }
        if (vc.cLen) vc.cLen--;
        if (vc.cLen == 0 || vc.cVol < 0.0004f) { vc.chip = 0; if (!vc.nm && vc.toneAmp <= 0.0005f) vc.active = false; }
      }
      if (!(vs > -64.0f && vs < 64.0f)) { vc.active = false; continue; }   // never let a NaN/Inf voice live
      s += vs * vc.gain;
      vc.age++;
      if ((vc.age & 255) == 0 && !vc.repLeft && !vc.burst) {
        float en = fabsf(vc.toneAmp);
        for (int m = 0; m < vc.nm; m++) en += fabsf(vc.m[m].y1) + fabsf(vc.m[m].y2);
        if (en < 0.0008f && !vc.chip) vc.active = false;
      }
    }
    // ---- rolling ----
    ra += dA; ra2 += dA2;
    if (ra > 0.0005f || ra2 > 0.0005f) {
      float x = noise();
      rl1 += (x - rl1) * lp;
      rl2 += (rl1 - rl2) * lp;
      rollPh += rotInc;
      if (rollPh >= 1) rollPh -= 1;
      float am = 1.0f + 0.3f * (rollPh < 0.5f ? 4.0f * rollPh - 1.0f : 3.0f - 4.0f * rollPh);
      s += rl2 * ra * (surf == 0 ? 1.3f : 0.5f) * am;
      rl3 += (x - rl3) * 0.01f;                      // object balls on felt: softer, lower
      s += rl3 * ra2 * 3.0f;
      float g = 0;
      if (surf == 0) {   // playfield: scattered little bumps in the wood
        if (ra > 0.002f && (noise() * 0.5f + 0.5f) < pGrain) g = (0.5f + 0.5f * fabsf(noise())) * ra;
      } else if (ra > 0.002f && pGrain > 0) {   // lane seams / wire rungs: evenly spaced, so it rattles with a pitch
        grainT -= 1.0f;
        if (grainT <= 0) { grainT = (1.0f + 0.12f * noise()) / pGrain; g = (0.6f + 0.3f * fabsf(noise())) * ra * 0.6f; }
      }
      Mode *gm = surf == 0 ? grainBody : grainMetal;
      for (int k = 0; k < 2; k++) {
        float y = gm[k].a1 * gm[k].y1 - gm[k].a2 * gm[k].y2 + g * gm[k].w * (k ? 0.6f : 1.4f);
        gm[k].y2 = gm[k].y1; gm[k].y1 = y;
        s += y;
      }
    }

    // DC block + soft clip (a poisoned state would silence the speaker until reboot: reset it)
    if (!(s > -1e4f && s < 1e4f)) s = 0;
    if (!(dcZ > -1e4f && dcZ < 1e4f)) dcZ = 0;
    float y = s - dcZ;
    dcZ += y * 0.0015f;
    y *= master * 2.0f;
    y = y / (1.0f + fabsf(y));
    if (muted) y = 0;
    int vi = (int)(y * 32000.0f);
    out[i] = (int16_t)(vi > 32767 ? 32767 : (vi < -32768 ? -32768 : vi));
  }
  rollAmp = tAmp; rollAmp2 = tAmp2;
}
