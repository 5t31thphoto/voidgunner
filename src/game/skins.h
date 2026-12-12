#pragma once
// VoidGunner liveries: palette-indexed hulls + procedural patterns.
// A skin = four base colours (hull, paint, trim, glow) expanded into a 16-slot palette, plus an
// optional pattern laid over chosen slot groups, plus an optional animation. Built-in skins live
// in skins.cpp; more can be dropped on the SD card as text files (/voidgunner/skins/*.txt, see
// sd_card/voidgunner/skins/README.txt). Pure C++11, no platform calls.
#include <stdint.h>
#include "../gen/skin_sprites.h"

enum SkinRarity : uint8_t { RA_COMMON = 0, RA_RARE, RA_EPIC, RA_LEGEND, RA_MOD };
enum SkinPattern : uint8_t {
  PT_NONE = 0, PT_STRIPES, PT_TIGER, PT_ZEBRA, PT_CAMO, PT_DIGI, PT_CHECKER, PT_SPLIT, PT_RACING,
  PT_CHEVRON, PT_FADE, PT_FLAMES, PT_SPOTS, PT_PLATES, PT_CARBON, PT_CIRCUIT, PT_STARS, PT_SCALES,
  PT_DAZZLE, PT_GRID, PT_SPLATTER, PT_COUNT
};
enum SkinAnim : uint8_t { AN_NONE = 0, AN_PRISM, AN_PULSE, AN_TWINKLE, AN_BREATHE, AN_SCROLL, AN_COUNT };
enum SkinGroup : uint8_t { SG_HULL = 1, SG_PAINT = 2, SG_TRIM = 4, SG_GLOW = 8 };

struct SkinDef {
  char name[22];
  uint8_t rarity, pattern, mask, scale, anim;
  uint32_t hull, paint, trim, glow;   // 0xRRGGBB
  uint32_t pat, pat2;                 // pattern colours (pat2: third camo tone / flame core / pulse)
};

#define VG_MAX_MOD_SKINS 24

int skinBuiltinCount();
int skinCount();                       // built-in + modded (modded are always unlocked)
const SkinDef &skinGet(int id);        // out of range -> the standard skin
bool skinParse(const char *text, int len, SkinDef &out);   // a mod file -> skin (false if unusable)
bool skinAddMod(const SkinDef &d);
void skinPalette(const SkinDef &d, float t, uint16_t pal[16]);
void skinBake(uint8_t sprite, const SkinDef &d, float t, uint16_t *dst);   // dst: w*h RGB565, 0 = transparent
uint16_t skinGlow565(const SkinDef &d, float t);
void skinGlowRGB(const SkinDef &d, float t, float &r, float &g, float &b);
uint16_t skinRarityColor(uint8_t rarity);
const char *skinRarityName(uint8_t rarity);
const char *skinPatternName(uint8_t p);
const char *skinAnimName(uint8_t a);
