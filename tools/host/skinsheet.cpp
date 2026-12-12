// Livery preview sheet: every built-in livery (or the .txt files given) on all three hulls.
//   g++ -std=gnu++11 -O2 -I. tools/host/skinsheet.cpp src/game/skins.cpp src/gen/skin_sprites.cpp -o tools/host/skinsheet
//   tools/host/skinsheet                      -> skinsheet.ppm (built-ins)
//   tools/host/skinsheet my_skin.txt ...      -> skinsheet.ppm (just those)
// Set SKIN_T=2.5 to sample animated liveries at another moment.
#include "../../src/game/skins.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

int main(int argc, char **argv) {
  float t = getenv("SKIN_T") ? (float)atof(getenv("SKIN_T")) : 1.3f;
  std::vector<int> ids;
  for (int i = 1; i < argc; i++) {
    FILE *f = fopen(argv[i], "rb"); if (!f) { fprintf(stderr, "can't open %s\n", argv[i]); continue; }
    static char text[4096]; int n = (int)fread(text, 1, sizeof(text) - 1, f); fclose(f); text[n] = 0;
    SkinDef d;
    if (skinParse(text, n, d) && skinAddMod(d)) ids.push_back(skinCount() - 1);
    else fprintf(stderr, "%s: no name = line, skipped\n", argv[i]);
  }
  if (argc < 2) for (int i = 0; i < skinBuiltinCount(); i++) ids.push_back(i);
  if (ids.empty()) return 1;
  const int S = 3, cols = 6;
  int cw = S * (SKIN_SPRITES[SKN_SHIP_S1].w + SKIN_SPRITES[SKN_SHIP_S2].w + SKIN_SPRITES[SKN_SHIP_S3].w) + 24, ch = S * 40 + 8;
  int W = cols * cw, H = ((int)ids.size() + cols - 1) / cols * ch;
  std::vector<unsigned char> img(W * H * 3);
  for (int i = 0; i < W * H; i++) { img[i * 3] = 14; img[i * 3 + 1] = 18; img[i * 3 + 2] = 26; }
  static uint16_t buf[64 * 64];
  for (size_t k = 0; k < ids.size(); k++) {
    int ox = (int)(k % cols) * cw + 4, oy = (int)(k / cols) * ch + 4;
    printf("%3d  %-22s %s\n", ids[k], skinGet(ids[k]).name, skinRarityName(skinGet(ids[k]).rarity));
    for (int s = SKN_SHIP_S1; s <= SKN_SHIP_S3; s++) {
      const SkinSprite &sp = SKIN_SPRITES[s];
      skinBake((uint8_t)s, skinGet(ids[k]), t, buf);
      int by = oy + S * (40 - sp.h) / 2;
      for (int y = 0; y < sp.h; y++) for (int x = 0; x < sp.w; x++) {
        uint16_t c = buf[y * sp.w + x]; if (!c) continue;
        for (int dy = 0; dy < S; dy++) for (int dx = 0; dx < S; dx++) {
          unsigned char *p = &img[((by + y * S + dy) * W + ox + x * S + dx) * 3];
          p[0] = (unsigned char)(((c >> 11) & 31) * 255 / 31); p[1] = (unsigned char)(((c >> 5) & 63) * 255 / 63); p[2] = (unsigned char)((c & 31) * 255 / 31);
        }
      }
      ox += S * sp.w + 8;
    }
  }
  FILE *f = fopen("skinsheet.ppm", "wb"); fprintf(f, "P6\n%d %d\n255\n", W, H); fwrite(img.data(), 1, img.size(), f); fclose(f);
  printf("wrote skinsheet.ppm (%dx%d)\n", W, H);
  return 0;
}
