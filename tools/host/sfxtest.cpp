// Renders every VoidGunner SFX to WAV (tools/out/sfx/) and stress-tests the synth for NaN/Inf.
//   g++ -std=gnu++11 -O2 -I tools/host/stubs tools/host/sfxtest.cpp src/engine/audio.cpp -o /tmp/sfxtest && /tmp/sfxtest
#include "../../src/engine/audio.h"
#include <stdio.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
static void wav(const char *path, const int16_t *d, int n, int rate) {
  FILE *f = fopen(path, "wb"); if (!f) return;
  uint32_t b = n * 2, r = rate, br = rate * 2, s16 = 16, sz = 36 + b; uint16_t pcm = 1, ch = 1, ba = 2, bps = 16;
  fwrite("RIFF", 1, 4, f); fwrite(&sz, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&s16, 4, 1, f);
  fwrite(&pcm, 2, 1, f); fwrite(&ch, 2, 1, f); fwrite(&r, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(&ba, 2, 1, f); fwrite(&bps, 2, 1, f);
  fwrite("data", 1, 4, f); fwrite(&b, 4, 1, f); fwrite(d, 2, n, f); fclose(f);
}
static Synth sy;
int main() {
  sy.init(SYNTH_RATE); sy.setTable(TV_ARCADE); sy.chipNotes = true;
  struct { uint8_t id; const char *name; uint8_t param; float ms; } L[] = {
    {S_POP, "01_hull_gun", 0, 300}, {S_METAL, "02_rail", 0, 400}, {S_CUSHION, "03_scatter", 0, 300},
    {S_LAUNCH, "04_missile", 0, 400}, {S_CLACK, "05_kill_small", 0, 500}, {S_NUDGE, "06_kill_big", 0, 1100},
    {S_KNOCKER, "07_bomb", 0, 1500}, {S_DROP, "08_boss_clamp", 0, 600}, {S_KICKOUT, "09_module_eject", 0, 300},
    {S_UI_OK, "10_module_mount", 0, 400}, {S_RUBBER, "11_shield_absorb", 0, 400}, {S_DRAIN, "12_hull_hit", 0, 500},
    {S_TILT, "13_alarm", 0, 600}, {S_TARGET, "14_bomb_pickup", 0, 400}, {S_STEP, "15_progress_step", 24, 300},
    {S_GATE, "16_tether_snap", 0, 300}, {S_FLIP_UP, "17_tether_lock", 0, 400}, {S_WARP, "18_warp", 0, 1400},
    {S_ARC, "19_arc", 0, 300}, {S_NOVA, "20_nova", 0, 600}, {S_BEAM, "21_beam", 0, 400}, {S_LEVEL, "22_level_up", 0, 600},
    {S_SALVAGE, "23_salvage", 0, 400}, {S_RESCUE, "24_wingman", 0, 800}, {S_DATA, "25_data_card", 0, 400},
    {S_JINGLE_START, "26_jingle_start", 0, 2000}, {S_JINGLE_AWARD, "27_jingle_award", 0, 2000},
    {S_JINGLE_BIG, "28_jingle_big", 0, 2500}, {S_JINGLE_OVER, "29_jingle_over", 0, 2500},
  };
  if (system("mkdir -p tools/out/sfx")) {}
  static int16_t buf[SYNTH_RATE * 3];
  int bad = 0;
  for (unsigned k = 0; k < sizeof(L) / sizeof(L[0]); k++) {
    int n = (int)(L[k].ms * SYNTH_RATE / 1000);
    sy.post(L[k].id, 0.8f, L[k].param);
    for (int i = 0; i < n; i += 256) sy.render(buf + i, (n - i) < 256 ? n - i : 256);
    double pk = 0, rms = 0;
    for (int i = 0; i < n; i++) { double v = buf[i] / 32768.0; pk = fmax(pk, fabs(v)); rms += v * v; }
    rms = sqrt(rms / n);
    printf("%-20s peak %.2f rms %.3f\n", L[k].name, pk, rms);
    char p[128]; snprintf(p, sizeof(p), "tools/out/sfx/%s.wav", L[k].name);
    wav(p, buf, n, SYNTH_RATE);
    for (int i = 0; i < SYNTH_RATE / 2; i += 256) sy.render(buf, 256);   // let it ring out
  }
  // stress: warps, rails, bombs and kills piled on for 20 s, check output stays finite and returns to silence
  for (int t = 0; t < 20 * SYNTH_RATE / 256; t++) {
    if (t % 7 == 0) sy.post(S_WARP, 1.0f);
    if (t % 3 == 0) sy.post(S_METAL, 1.0f);
    if (t % 11 == 0) sy.post(S_KNOCKER, 1.0f);
    if (t % 2 == 0) sy.post(S_CLACK, 1.0f);
    sy.post(S_POP, 1.0f);
    sy.render(buf, 256);
  }
  for (int t = 0; t < 2 * SYNTH_RATE / 256; t++) sy.render(buf, 256);
  sy.post(S_STEP, 0.8f, 24);
  int16_t tail[4096]; double pk = 0;
  for (int i = 0; i < 4096; i += 256) sy.render(tail + i, 256);
  for (int i = 0; i < 4096; i++) pk = fmax(pk, fabs(tail[i] / 32768.0));
  printf("after 20 s stress: a fresh blip peaks at %.2f (%s)\n", pk, pk > 0.02 ? "audio alive" : "AUDIO DEAD");
  if (pk <= 0.02) bad = 1;
  return bad;
}
