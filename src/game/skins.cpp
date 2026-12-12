// VoidGunner liveries: palette building, procedural patterns, the built-in collection, mod skins.
#include "skins.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

#define H SG_HULL
#define P SG_PAINT
#define T SG_TRIM
#define G SG_GLOW
#define C RA_COMMON
#define R RA_RARE
#define E RA_EPIC
#define L RA_LEGEND
// name, rarity, pattern, mask, scale, anim, hull, paint, trim, glow, pat, pat2
static const SkinDef BUILTIN[] = {
  // ---- commons: clean colourways
  {"STANDARD", C, PT_NONE, 0, 4, AN_NONE, 0xEEF4F2, 0x0F8C8C, 0x1E5A5A, 0x8CF03C, 0, 0},
  {"ARCTIC", C, PT_NONE, 0, 4, AN_NONE, 0xF4FAFF, 0x9CD6F0, 0x6A8CA8, 0x9EF6FF, 0, 0},
  {"VERDANT", C, PT_NONE, 0, 4, AN_NONE, 0xE2EEE0, 0x2FA35A, 0x1F5E3A, 0xA6FF4A, 0, 0},
  {"COBALT", C, PT_NONE, 0, 4, AN_NONE, 0xE6EAF0, 0x1F5FD6, 0x132F6E, 0x4FE0FF, 0, 0},
  {"SOLAR", C, PT_NONE, 0, 4, AN_NONE, 0xFFF2DA, 0xF09A1E, 0x8A4410, 0xFFE04A, 0, 0},
  {"OBSIDIAN", C, PT_NONE, 0, 4, AN_NONE, 0x4A4E54, 0x1C1E22, 0x2E3238, 0x8CF03C, 0, 0},
  {"SANDSTORM", C, PT_NONE, 0, 4, AN_NONE, 0xE4D6B4, 0xB8935A, 0x6E5030, 0xFFB040, 0, 0},
  {"CRIMSON", C, PT_NONE, 0, 4, AN_NONE, 0xF2EEEE, 0xC8262C, 0x641418, 0xFF9A30, 0, 0},
  {"BONE", C, PT_NONE, 0, 4, AN_NONE, 0xF0E8D6, 0xD8CCB0, 0x8C8270, 0xFFC860, 0, 0},
  {"GUNMETAL", C, PT_NONE, 0, 4, AN_NONE, 0xA8B0B8, 0x4C5660, 0x22282E, 0x6FE8FF, 0, 0},
  {"SEAFOAM", C, PT_NONE, 0, 4, AN_NONE, 0xF2FAF6, 0x5ED6B4, 0x2E8870, 0x9AFFE0, 0, 0},
  {"TANGERINE", C, PT_NONE, 0, 4, AN_NONE, 0xFAF4EC, 0xFF7A1A, 0x7A3A10, 0xFFE070, 0, 0},
  {"MIDNIGHT", C, PT_NONE, 0, 4, AN_NONE, 0x5A6478, 0x18203C, 0x0C1020, 0x58D8FF, 0, 0},
  {"OLIVE DRAB", C, PT_NONE, 0, 4, AN_NONE, 0xA8AC88, 0x5E6838, 0x34381E, 0xFFC040, 0, 0},
  {"SKYLINE", C, PT_NONE, 0, 4, AN_NONE, 0xFFFFFF, 0x6CB8FF, 0x2E60A0, 0xE8FFFF, 0, 0},
  {"RUST", C, PT_NONE, 0, 4, AN_NONE, 0xC89A80, 0xA0461E, 0x502010, 0xFF8A30, 0, 0},
  {"LEMON", C, PT_NONE, 0, 4, AN_NONE, 0xFBFBF0, 0xF2DC28, 0x7A7010, 0xB8FF40, 0, 0},
  {"GRAPHITE", C, PT_NONE, 0, 4, AN_NONE, 0x70747A, 0x34383E, 0x1A1C20, 0xF0F4FF, 0, 0},
  {"TEAL ROYALE", C, PT_NONE, 0, 4, AN_NONE, 0xF4F4EC, 0x0C6E78, 0xC8A040, 0xFFD860, 0, 0},
  {"EMBER", C, PT_NONE, 0, 4, AN_NONE, 0x5A5050, 0xE0501E, 0x2A1A18, 0xFFA040, 0, 0},
  {"FROST", C, PT_NONE, 0, 4, AN_NONE, 0xDCEAF6, 0xFFFFFF, 0xA8B8CC, 0xC8F4FF, 0, 0},
  {"JADE", C, PT_NONE, 0, 4, AN_NONE, 0xDCEEE4, 0x3CB48C, 0x1E6A50, 0x9CFFD8, 0, 0},
  {"COPPER", C, PT_NONE, 0, 4, AN_NONE, 0xD8A07A, 0xA8643A, 0x5A321C, 0xFFC070, 0, 0},
  {"STEEL", C, PT_NONE, 0, 4, AN_NONE, 0xD0D6DC, 0x4878A0, 0x223C58, 0x7ADCFF, 0, 0},
  {"SAFFRON", C, PT_NONE, 0, 4, AN_NONE, 0xFFF4DC, 0xF4B41E, 0x7A4A14, 0xFFE878, 0, 0},
  {"PINE", C, PT_NONE, 0, 4, AN_NONE, 0xCED8CC, 0x2E6448, 0x163428, 0x9CEB5A, 0, 0},
  {"CORAL", C, PT_NONE, 0, 4, AN_NONE, 0xFFF0EA, 0xFF7A5A, 0x8A3A2A, 0xFFD090, 0, 0},
  {"MINT", C, PT_NONE, 0, 4, AN_NONE, 0xF4FFF8, 0x8CF0C0, 0x3C9070, 0xD8FFB0, 0, 0},
  {"SLATE", C, PT_NONE, 0, 4, AN_NONE, 0x9AA4AE, 0x5A6672, 0x2C343C, 0x9EEBFF, 0, 0},
  {"GOLDLEAF", C, PT_NONE, 0, 4, AN_NONE, 0xFFF6DC, 0xD8A82A, 0x7A5A14, 0xFFF0A0, 0, 0},
  {"SILVER", C, PT_NONE, 0, 4, AN_NONE, 0xE8ECF0, 0xB8C0CA, 0x70787F, 0xE8FCFF, 0, 0},
  {"NAVY", C, PT_NONE, 0, 4, AN_NONE, 0xC8D0DC, 0x1C2E5A, 0x0E162E, 0x5CC8FF, 0, 0},
  {"AMBER", C, PT_NONE, 0, 4, AN_NONE, 0xF8EEDC, 0xFFB020, 0x8A5208, 0xFFE860, 0, 0},
  {"MOSS", C, PT_NONE, 0, 4, AN_NONE, 0xC4CCB0, 0x6A8A3A, 0x36481C, 0xC8FF5A, 0, 0},
  {"AZURE", C, PT_NONE, 0, 4, AN_NONE, 0xF0F8FF, 0x2EA0F0, 0x145080, 0xA0F0FF, 0, 0},
  {"CHARCOAL", C, PT_NONE, 0, 4, AN_NONE, 0x3C3E42, 0x5A5E64, 0x222428, 0xFFB848, 0, 0},
  // ---- rares: patterns
  {"HAZARD", R, PT_STRIPES, P | H, 3, AN_NONE, 0x2A2A2A, 0xF2D21E, 0x1A1A1A, 0xFFE040, 0x141414, 0},
  {"RACING BLUE", R, PT_RACING, H, 4, AN_NONE, 0xF6F8FA, 0x1E5ADC, 0x102E70, 0x6FE0FF, 0x1E5ADC, 0},
  {"RACING RED", R, PT_RACING, H, 4, AN_NONE, 0xF6F4F4, 0xD8282E, 0x6A1418, 0xFFB040, 0xD8282E, 0},
  {"CHECKER FLAG", R, PT_CHECKER, H, 3, AN_NONE, 0xF4F4F4, 0x202020, 0x101010, 0xFFFFFF, 0x1A1A1A, 0},
  {"SPLIT DECISION", R, PT_SPLIT, P | H, 4, AN_NONE, 0xE8F0F0, 0x0F8C8C, 0x1E5A5A, 0x8CF03C, 0xF07A1A, 0},
  {"ARCTIC CAMO", R, PT_CAMO, H | P, 5, AN_NONE, 0xE8EEF4, 0xB8C4D0, 0x6A7888, 0x9EF6FF, 0x8C9AAA, 0xD8E2EC},
  {"WOODLAND", R, PT_CAMO, H | P, 5, AN_NONE, 0x7A8660, 0x4E5A34, 0x2E3420, 0xB8FF50, 0x2E2A1C, 0x9AA070},
  {"DESERT CAMO", R, PT_CAMO, H | P, 5, AN_NONE, 0xD8C49A, 0xB09060, 0x6A5034, 0xFFB848, 0x8E6E44, 0xE8D8B0},
  {"URBAN DIGI", R, PT_DIGI, H | P, 4, AN_NONE, 0xB8BCC0, 0x70767C, 0x3A3E44, 0xF0F4FF, 0x4A4E54, 0xD8DCE0},
  {"NAVY DIGI", R, PT_DIGI, H | P, 4, AN_NONE, 0x8EA0B8, 0x3A5070, 0x1C2A40, 0x7ADCFF, 0x22324A, 0xB8C8DC},
  {"CARBON", R, PT_CARBON, H | P, 2, AN_NONE, 0x2C2E32, 0x1A1C20, 0x0E1012, 0x6FE8FF, 0x44484E, 0},
  {"SQUADRON", R, PT_CHEVRON, H, 3, AN_NONE, 0xF2F2EC, 0x1E3C6E, 0x0E1C38, 0xFFD050, 0x1E3C6E, 0},
  {"TWILIGHT", R, PT_FADE, H | P, 4, AN_NONE, 0xE8E4F4, 0x2A3C8A, 0x141E46, 0xFFB860, 0xFF9A40, 0},
  {"SUNSET", R, PT_FADE, H | P, 4, AN_NONE, 0xFFF0DC, 0xF07A2A, 0x6A2A14, 0xFFE070, 0x3A2A6A, 0},
  {"OCEAN", R, PT_FADE, H | P, 4, AN_NONE, 0xF0FAFF, 0x1E7AC8, 0x0E3C64, 0x7AF0FF, 0x0E2A4A, 0},
  {"TIGER", R, PT_TIGER, H | P, 4, AN_NONE, 0xF0A030, 0xE07818, 0x2A1A10, 0xFFE060, 0x1A1410, 0},
  {"WHITE TIGER", R, PT_TIGER, H | P, 4, AN_NONE, 0xF4F4F4, 0xD8DCE0, 0x3A3E44, 0x9EF6FF, 0x202428, 0},
  {"ZEBRA", R, PT_ZEBRA, H | P, 3, AN_NONE, 0xF4F4F4, 0xE8E8E8, 0x202020, 0xFFFFFF, 0x141414, 0},
  {"LEOPARD", R, PT_SPOTS, H | P, 3, AN_NONE, 0xE8C890, 0xD0A060, 0x5A3A1C, 0xFFD070, 0x3A2410, 0xA07040},
  {"KOI", R, PT_SPLATTER, H | P, 4, AN_NONE, 0xFAFAF6, 0xF06A1E, 0x8A2E10, 0xFFE8A0, 0xF06A1E, 0},
  {"ORCA", R, PT_SPLIT, H, 4, AN_NONE, 0xF6F6F6, 0x141618, 0x0A0C0E, 0xE8FCFF, 0x141618, 0},
  {"DAZZLE", R, PT_DAZZLE, H | P, 3, AN_NONE, 0xF0F0F0, 0x404850, 0x1C2024, 0x7ADCFF, 0x1A1E24, 0},
  {"HEX ARMOR", R, PT_PLATES, H | P, 4, AN_NONE, 0x8A9298, 0x4A5862, 0x22282E, 0x7AF0FF, 0x2E363E, 0},
  {"CIRCUIT", R, PT_CIRCUIT, H | P, 4, AN_NONE, 0x1E2622, 0x14281E, 0x0A120E, 0x8CF03C, 0x6AE040, 0},
  {"SCALEBACK", R, PT_SCALES, H | P, 4, AN_NONE, 0x5A8A4A, 0x2E6A2E, 0x163A18, 0xB8FF40, 0x1E4A1E, 0},
  {"BLUEPRINT", R, PT_GRID, H | P, 4, AN_NONE, 0x2A5AA0, 0x1E4688, 0x102A54, 0xE8F8FF, 0xC8E4FF, 0},
  {"POLKA", R, PT_SPOTS, H, 4, AN_NONE, 0xFAF4EC, 0xE83A3A, 0x7A1A1A, 0xFFD070, 0xE83A3A, 0xE83A3A},
  {"STORMCLOUD", R, PT_CAMO, H | P, 6, AN_NONE, 0xB4BCC8, 0x5A6478, 0x2C3444, 0xBFF4FF, 0x7A8496, 0xD4DCE6},
  {"MINEFIELD", R, PT_CHECKER, P, 2, AN_NONE, 0x3A3E30, 0x5A5E3A, 0x1E2018, 0xFFE040, 0xF2D21E, 0},
  {"TOXIC", R, PT_STRIPES, P | T, 3, AN_NONE, 0x2A2E24, 0x6AE020, 0x1A1E14, 0xC8FF40, 0x141812, 0},
  // ---- epics: bold patterns, a few that move
  {"HOT ROD", E, PT_FLAMES, H | P, 4, AN_NONE, 0x1A1A1E, 0x101014, 0x2A2A30, 0xFFB040, 0xFF5A10, 0xFFE040},
  {"LAVA FLOW", E, PT_FLAMES, H | P, 4, AN_SCROLL, 0x2A1E1A, 0x3A2018, 0x140C0A, 0xFF8A20, 0xE0400C, 0xFFC030},
  {"THUNDERHEAD", E, PT_CIRCUIT, H | P, 3, AN_BREATHE, 0x2A3040, 0x1C2232, 0x0E121C, 0x9EF6FF, 0x7AE8FF, 0},
  {"STARFIELD", E, PT_STARS, H | P, 1, AN_TWINKLE, 0x141A30, 0x0C1024, 0x060812, 0xE8F8FF, 0xFFFFFF, 0},
  {"GALAXY", E, PT_STARS, H | P, 1, AN_TWINKLE, 0x1A1E3C, 0x2A2A6A, 0x0E0E24, 0xA0E8FF, 0xF0F0FF, 0},
  {"DRAGONSCALE", E, PT_SCALES, H | P, 3, AN_NONE, 0xC83A20, 0x8A2414, 0xD8A82A, 0xFFC040, 0x4A1208, 0},
  {"GOLD TIGER", E, PT_TIGER, H | P, 4, AN_NONE, 0xFFE08A, 0xE8B030, 0x2A1E10, 0xFFF0A0, 0x3A2A10, 0},
  {"GHOST", E, PT_FADE, H | P, 4, AN_BREATHE, 0xE8F4FF, 0xC8E0F4, 0x9AB4CC, 0xE8FCFF, 0x7AA0C8, 0},
  {"AURORA", E, PT_FADE, H | P, 4, AN_PULSE, 0x1A2A3A, 0x1EA078, 0x0E3A3A, 0x8CF0FF, 0x2A7AE0, 0xB8FFE0},
  {"TOXIC GLOW", E, PT_STRIPES, P | H, 3, AN_BREATHE, 0x1A1E16, 0x5AE020, 0x0E120A, 0xC8FF40, 0x0E140A, 0},
  {"CYBERGRID", E, PT_GRID, H | P, 3, AN_PULSE, 0x0E1418, 0x0A2A34, 0x06121A, 0x5AF0FF, 0x2AD8F0, 0xE8FFFF},
  {"GLACIER", E, PT_PLATES, H | P, 3, AN_NONE, 0xE8F6FF, 0x9ED8F4, 0x5A8CB0, 0xC8FCFF, 0x7AB8DC, 0},
  {"ROYAL GUARD", E, PT_CHEVRON, H | P, 3, AN_NONE, 0xFFFFF4, 0x1E2A6A, 0xD8A82A, 0xFFE070, 0xD8A82A, 0},
  {"BLACK ICE", E, PT_PLATES, H | P, 3, AN_BREATHE, 0x1A1E24, 0x2A3A4A, 0x0E1218, 0x9EF6FF, 0x5A8AB0, 0},
  {"SOLAR FLARE", E, PT_FLAMES, H | P, 4, AN_SCROLL, 0xFFF0C8, 0xFF8A20, 0x8A3A10, 0xFFE070, 0xFFE040, 0xFFFFFF},
  {"NIGHTHAWK", E, PT_DAZZLE, H | P, 3, AN_NONE, 0x2A2E34, 0x1A1E22, 0x3A4048, 0xFFB040, 0x101214, 0},
  // ---- legendaries: animated
  {"PRISM", L, PT_NONE, 0, 4, AN_PRISM, 0xF4F4F4, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0, 0},
  {"SUPERNOVA", L, PT_NONE, H | P, 4, AN_PULSE, 0xFFF6DC, 0xFFB020, 0x7A4A14, 0xFFFFFF, 0, 0xFFFFFF},
  {"VOID SERAPH", L, PT_CHEVRON, H, 3, AN_PULSE, 0xFFFFF4, 0xE8D8A0, 0xD8A82A, 0xFFF0A0, 0xD8A82A, 0xFFFFFF},
  {"QUANTUM", L, PT_STRIPES, H | P, 3, AN_SCROLL, 0x101828, 0x1E3A8A, 0x0A1028, 0x9EF6FF, 0x2AD8F0, 0},
  {"PLASMA", L, PT_CAMO, H | P, 4, AN_SCROLL, 0x1A1430, 0x2A5AE0, 0x0E0A20, 0xA0F0FF, 0x5AF0FF, 0x1A2A8A},
  {"HOLOGRAM", L, PT_GRID, H | P, 2, AN_PULSE, 0x9EE8F4, 0x4AC8E8, 0x1A6A8A, 0xE8FFFF, 0xE8FFFF, 0xFFFFFF},
  {"SOLAR CORONA", L, PT_FADE, H | P, 4, AN_BREATHE, 0xFFF0C8, 0xFF9A20, 0x8A4A10, 0xFFFFFF, 0xFFE060, 0},
  {"RAINBOW TIGER", L, PT_TIGER, H | P, 4, AN_PRISM, 0xF4F4F4, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0x141414, 0},
  {"ECLIPSE", L, PT_FADE, H | P, 4, AN_PULSE, 0x101010, 0x1A1A1A, 0x2A2A2A, 0xFFE8A0, 0xFFC040, 0xFFFFFF},
};
#undef H
#undef P
#undef T
#undef G
#undef C
#undef R
#undef E
#undef L

static const int NBUILT = (int)(sizeof(BUILTIN) / sizeof(BUILTIN[0]));
static SkinDef s_mods[VG_MAX_MOD_SKINS];
static int s_nMods = 0;

int skinBuiltinCount() { return NBUILT; }
int skinCount() { return NBUILT + s_nMods; }
const SkinDef &skinGet(int id) {
  if (id >= 0 && id < NBUILT) return BUILTIN[id];
  if (id >= NBUILT && id < NBUILT + s_nMods) return s_mods[id - NBUILT];
  return BUILTIN[0];
}
bool skinAddMod(const SkinDef &d) {
  if (s_nMods >= VG_MAX_MOD_SKINS) return false;
  s_mods[s_nMods++] = d;
  return true;
}

// ---------------------------------------------------------------- colour helpers
struct Rgb { float r, g, b; };
static Rgb rgb(uint32_t c) { Rgb o = {((c >> 16) & 255) / 255.f, ((c >> 8) & 255) / 255.f, (c & 255) / 255.f}; return o; }
static Rgb scale(Rgb c, float k) { Rgb o = {c.r * k, c.g * k, c.b * k}; return o; }
static Rgb mix(Rgb a, Rgb b, float t) { Rgb o = {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; return o; }
static uint16_t to565(Rgb c) {
  int r = (int)(c.r * 31.f + 0.5f), g = (int)(c.g * 63.f + 0.5f), b = (int)(c.b * 31.f + 0.5f);
  r = r < 0 ? 0 : (r > 31 ? 31 : r); g = g < 0 ? 0 : (g > 63 ? 63 : g); b = b < 0 ? 0 : (b > 31 ? 31 : b);
  uint16_t v = (uint16_t)((r << 11) | (g << 5) | b);
  return v ? v : 1;   // 0 means transparent
}
static Rgb hsv(float h, float s, float v) {
  h = fmodf(h, 360.f); if (h < 0) h += 360.f;
  float c = v * s, x = c * (1 - fabsf(fmodf(h / 60.f, 2.f) - 1)), m = v - c;
  Rgb o;
  if (h < 60) { o.r = c; o.g = x; o.b = 0; } else if (h < 120) { o.r = x; o.g = c; o.b = 0; } else if (h < 180) { o.r = 0; o.g = c; o.b = x; }
  else if (h < 240) { o.r = 0; o.g = x; o.b = c; } else if (h < 300) { o.r = x; o.g = 0; o.b = c; } else { o.r = c; o.g = 0; o.b = x; }
  o.r += m; o.g += m; o.b += m;
  return o;
}

// slot -> group and its shade inside the group
static const uint8_t SLOT_GROUP[16] = {0, 0, SG_HULL, SG_HULL, SG_HULL, SG_HULL, SG_PAINT, SG_PAINT, SG_PAINT,
                                       SG_TRIM, SG_TRIM, SG_TRIM, SG_GLOW, SG_GLOW, SG_GLOW, SG_GLOW};
static const float SLOT_SHADE[16] = {0, 0.2f, 1.f, 0.8f, 0.6f, 0.4f, 1.f, 0.72f, 0.48f, 1.f, 0.72f, 0.48f, 1.f, 0.75f, 0.5f, 1.f};

static void baseColours(const SkinDef &d, float t, Rgb &hull, Rgb &paint, Rgb &trim, Rgb &glow) {
  hull = rgb(d.hull); paint = rgb(d.paint); trim = rgb(d.trim); glow = rgb(d.glow);
  if (d.anim == AN_PRISM) {
    // the cycle skips the magenta band (that colour means "hostile"), glow stays lime..cyan
    float h = fmodf(t * 60.f, 290.f);
    if (h > 265.f) h += 75.f;
    paint = hsv(h, 0.75f, 0.95f); trim = hsv(h > 300.f ? h - 300.f : h + 30.f, 0.7f, 0.65f);
    glow = hsv(80.f + fmodf(t * 40.f, 110.f), 0.5f, 1.f);
  }
  if (d.anim == AN_BREATHE) glow = scale(glow, 0.7f + 0.3f * sinf(t * 3.f));
}

void skinPalette(const SkinDef &d, float t, uint16_t pal[16]) {
  Rgb hull, paint, trim, glow;
  baseColours(d, t, hull, paint, trim, glow);
  pal[0] = 0;
  Rgb ol = scale(mix(paint, hull, 0.3f), 0.18f);
  pal[1] = to565(ol);
  for (int k = 2; k <= 5; k++) pal[k] = to565(scale(hull, SLOT_SHADE[k]));
  for (int k = 6; k <= 8; k++) pal[k] = to565(scale(paint, SLOT_SHADE[k]));
  for (int k = 9; k <= 11; k++) pal[k] = to565(scale(trim, SLOT_SHADE[k]));
  for (int k = 12; k <= 14; k++) pal[k] = to565(scale(glow, SLOT_SHADE[k]));
  pal[15] = to565(mix(glow, Rgb{1, 1, 1}, 0.65f));
}

void skinGlowRGB(const SkinDef &d, float t, float &r, float &g, float &b) {
  Rgb hull, paint, trim, glow;
  baseColours(d, t, hull, paint, trim, glow);
  r = glow.r; g = glow.g; b = glow.b;
}
uint16_t skinGlow565(const SkinDef &d, float t) { float r, g, b; skinGlowRGB(d, t, r, g, b); return to565(Rgb{r, g, b}); }

// ---------------------------------------------------------------- patterns
static uint32_t hsh(int x, int y, uint32_t s) {
  uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + s * 2246822519u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return h ^ (h >> 16);
}
static float h01(int x, int y, uint32_t s) { return (hsh(x, y, s) & 0xFFFF) / 65535.f; }
static float vnoise(float x, float y, uint32_t s) {
  int xi = (int)floorf(x), yi = (int)floorf(y);
  float fx = x - xi, fy = y - yi;
  fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
  float a = h01(xi, yi, s), b = h01(xi + 1, yi, s), c = h01(xi, yi + 1, s), e = h01(xi + 1, yi + 1, s);
  return (a + (b - a) * fx) + ((c + (e - c) * fx) - (a + (b - a) * fx)) * fy;
}

// returns 0 = base, 1 = pattern colour, 2 = second pattern colour; *blend gets a soft weight
static int pattern(const SkinDef &d, int x, int y, int w, int h, float t, float &blend) {
  float s = d.scale ? (float)d.scale : 4.f;
  float fy = (float)y;
  if (d.anim == AN_SCROLL) fy += t * 9.f;
  float u = (float)x / w, v = (float)y / h;
  int cx = w / 2;
  blend = 1.f;
  switch (d.pattern) {
    case PT_STRIPES: return (((int)floorf((x + fy) / s)) & 1) ? 1 : 0;
    case PT_TIGER: return sinf(x * 1.1f / (s * 0.5f) * 0.55f + sinf(fy * 0.45f) * 1.8f + fy * 0.12f) > 0.45f ? 1 : 0;
    case PT_ZEBRA: return sinf(x * 0.8f / (s * 0.25f) * 0.25f + sinf(fy * 0.3f) * 2.5f) > 0.f ? 1 : 0;
    case PT_CAMO: {
      float n = vnoise(x / s, fy / s, 7) * 0.7f + vnoise(x / (s * 0.5f), fy / (s * 0.5f), 11) * 0.3f;
      return n < 0.4f ? 0 : (n < 0.6f ? 1 : 2);
    }
    case PT_DIGI: {
      float n = vnoise((x / 2) * 2 / s, ((int)fy / 2) * 2 / s, 13);
      return n < 0.4f ? 0 : (n < 0.62f ? 1 : 2);
    }
    case PT_CHECKER: return ((((int)floorf(x / s)) + ((int)floorf(fy / s))) & 1) ? 1 : 0;
    case PT_SPLIT: return x < cx ? 1 : 0;
    case PT_RACING: { int d0 = abs(x - cx); return (d0 <= 1 || (d0 >= 3 && d0 <= 3 + (int)(s / 4))) ? 1 : 0; }
    case PT_CHEVRON: return ((((int)floorf((fy + abs(x - cx)) / s))) & 1) ? 1 : 0;
    case PT_FADE: {
      float k = (v - 0.15f) / 0.7f; k = k < 0 ? 0 : (k > 1 ? 1 : k);
      blend = k; return 1;
    }
    case PT_FLAMES: {
      float k = v + (vnoise(x / 3.f, fy / 3.f, 21) - 0.5f) * 0.45f + (fabsf(u - 0.5f)) * 0.25f;
      return k > 0.88f ? 2 : (k > 0.62f ? 1 : 0);
    }
    case PT_SPOTS: {
      float cs = s * 2.f;
      int gx = (int)floorf(x / cs), gy = (int)floorf(fy / cs);
      float px = (gx + 0.25f + h01(gx, gy, 3) * 0.5f) * cs, py = (gy + 0.25f + h01(gx, gy, 5) * 0.5f) * cs;
      float dd = sqrtf((x - px) * (x - px) + (fy - py) * (fy - py)), r = cs * 0.38f;
      return dd < r * 0.5f ? 2 : (dd < r ? 1 : 0);
    }
    case PT_PLATES: {
      int row = (int)floorf(fy / s);
      int xo = x + ((row & 1) ? (int)(s / 2) : 0);
      return (((int)fy % (int)s) == 0 || (xo % (int)(s * 1.5f)) == 0) ? 1 : 0;
    }
    case PT_CARBON: return ((((x + (int)fy) >> 1) & 1) ^ (((x - (int)fy) >> 1) & 1)) ? 1 : 0;
    case PT_CIRCUIT: {
      int si = (int)s; if (si < 2) si = 2;
      int gx = x / si, gy = (int)fy / si;
      uint32_t hh = hsh(gx, gy, 17);
      bool hline = ((int)fy % si == 0) && (hh & 1), vline = (x % si == 0) && (hh & 2);
      bool pad = (x % si == 0) && ((int)fy % si == 0) && (hh & 4);
      return (hline || vline || pad) ? 1 : 0;
    }
    case PT_STARS: {
      bool st = h01(x, y, 29) < 0.07f;
      if (st && d.anim == AN_TWINKLE) st = h01(x, y, 31 + (uint32_t)(t * 4.f)) > 0.35f;
      return st ? 1 : 0;
    }
    case PT_SCALES: {
      int row = (int)floorf(fy / s);
      float xo = x + ((row & 1) ? s * 0.5f : 0.f);
      float lx = fmodf(xo, s) - s * 0.5f, ly = fmodf(fy, s);
      float dd = sqrtf(lx * lx + ly * ly);
      return (dd > s * 0.55f && dd < s * 0.85f) ? 1 : 0;
    }
    case PT_DAZZLE: {
      float a = (u < 0.5f) ^ (v < 0.45f) ? 0.7f : -0.9f;
      return (((int)floorf((x * cosf(a) + fy * sinf(a)) / s)) & 1) ? 1 : 0;
    }
    case PT_GRID: { int si = (int)s; if (si < 2) si = 2; return (x % si == 0 || (int)fy % si == 0) ? 1 : 0; }
    case PT_SPLATTER: return vnoise(x / s, fy / s, 41) > 0.62f ? 1 : 0;
    default: return 0;
  }
}

void skinBake(uint8_t sprite, const SkinDef &d, float t, uint16_t *dst) {
  if (sprite >= SKN_COUNT) return;
  const SkinSprite &sp = SKIN_SPRITES[sprite];
  uint16_t pal[16];
  skinPalette(d, t, pal);
  Rgb pat = rgb(d.pat), pat2 = rgb(d.pat2 ? d.pat2 : d.pat);
  if (d.anim == AN_BREATHE) { float k = 0.8f + 0.2f * sinf(t * 3.f); pat = scale(pat, k); }
  int stride = (sp.w + 1) / 2;
  float pulse = fmodf(t * 0.7f, 1.4f) - 0.2f;
  for (int y = 0; y < sp.h; y++)
    for (int x = 0; x < sp.w; x++) {
      uint8_t b = sp.px[y * stride + x / 2];
      int k = (x & 1) ? (b & 15) : (b >> 4);
      uint16_t c = pal[k];
      if (k >= 2) {
        uint8_t grp = SLOT_GROUP[k];
        if (d.pattern && (d.mask & grp)) {
          float bl;
          int code = pattern(d, x, y, sp.w, sp.h, t, bl);
          if (code) {
            Rgb base;
            int r5 = (c >> 11) & 31, g6 = (c >> 5) & 63, b5 = c & 31;
            base.r = r5 / 31.f; base.g = g6 / 63.f; base.b = b5 / 31.f;
            Rgb pc = scale(code == 2 ? pat2 : pat, SLOT_SHADE[k] * (grp == SG_HULL ? 1.f : 0.95f));
            c = to565(mix(base, pc, bl));
          }
        }
        if (d.anim == AN_PULSE && (d.mask & grp)) {
          float dv = fabsf((float)y / sp.h - pulse);
          if (dv < 0.12f) {
            Rgb base; base.r = ((c >> 11) & 31) / 31.f; base.g = ((c >> 5) & 63) / 63.f; base.b = (c & 31) / 31.f;
            c = to565(mix(base, pat2, (1.f - dv / 0.12f) * 0.8f));
          }
        }
      }
      dst[y * sp.w + x] = c;
    }
  // rim light: dark pixels on the silhouette edge pick up the glow colour, so every livery
  // (even the black ones) reads against deep space and says "this one is you"
  Rgb glowc; { float r, g, b; skinGlowRGB(d, t, r, g, b); glowc.r = r; glowc.g = g; glowc.b = b; }
  Rgb rim = mix(glowc, Rgb{1, 1, 1}, 0.35f);
  for (int y = 0; y < sp.h; y++)
    for (int x = 0; x < sp.w; x++) {
      uint16_t c = dst[y * sp.w + x];
      if (!c) continue;
      bool edge = x == 0 || y == 0 || x == sp.w - 1 || y == sp.h - 1 || !dst[y * sp.w + x - 1] || !dst[y * sp.w + x + 1] ||
                  !dst[(y - 1) * sp.w + x] || !dst[(y + 1) * sp.w + x];
      if (!edge) continue;
      Rgb base; base.r = ((c >> 11) & 31) / 31.f; base.g = ((c >> 5) & 63) / 63.f; base.b = (c & 31) / 31.f;
      float lum = base.r * 0.3f + base.g * 0.55f + base.b * 0.15f;
      if (lum < 0.42f) dst[y * sp.w + x] = to565(mix(base, rim, 0.55f - lum * 0.6f));
    }
}

uint16_t skinRarityColor(uint8_t r) {
  static const uint32_t K[5] = {0xB8C4C8, 0x4FB8FF, 0xC88CFF, 0xFFC840, 0x8CF03C};
  return to565(rgb(K[r < 5 ? r : 0]));
}
const char *skinRarityName(uint8_t r) {
  static const char *N[5] = {"COMMON", "RARE", "EPIC", "LEGENDARY", "CUSTOM"};
  return N[r < 5 ? r : 0];
}
static const char *PAT_NAMES[PT_COUNT] = {"none", "stripes", "tiger", "zebra", "camo", "digi", "checker", "split", "racing",
                                          "chevron", "fade", "flames", "spots", "plates", "carbon", "circuit", "stars",
                                          "scales", "dazzle", "grid", "splatter"};
static const char *ANIM_NAMES[AN_COUNT] = {"none", "prism", "pulse", "twinkle", "breathe", "scroll"};
const char *skinPatternName(uint8_t p) { return p < PT_COUNT ? PAT_NAMES[p] : "none"; }
const char *skinAnimName(uint8_t a) { return a < AN_COUNT ? ANIM_NAMES[a] : "none"; }

// ---------------------------------------------------------------- mod skins (text files)
// name = TIGER SHARK
// hull = #E8EEF4        paint = #3A5070      trim = #1C2A40      glow = #7ADCFF
// pattern = tiger       pattern_color = #101820   pattern_color2 = #A0B8D0
// pattern_on = hull, paint   pattern_scale = 4     anim = none
static bool parseColour(const char *v, uint32_t &out) {
  while (*v == ' ' || *v == '#') v++;
  char *end = nullptr;
  unsigned long c = strtoul(v, &end, 16);
  if (end == v) return false;
  out = (uint32_t)c & 0xFFFFFF;
  return true;
}
static bool ieq(const char *a, const char *b) {
  while (*a && *b) { if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false; a++; b++; }
  return *a == 0 && *b == 0;
}

bool skinParse(const char *text, int len, SkinDef &o) {
  o = BUILTIN[0];
  o.name[0] = 0; o.rarity = RA_MOD; o.pattern = PT_NONE; o.mask = SG_HULL | SG_PAINT; o.anim = AN_NONE; o.pat = 0x101010; o.pat2 = 0;
  int i = 0;
  char line[96];
  while (i < len) {
    int n = 0;
    while (i < len && text[i] != '\n' && text[i] != '\r') { if (n < 95) line[n++] = text[i]; i++; }
    while (i < len && (text[i] == '\n' || text[i] == '\r')) i++;
    line[n] = 0;
    char *hashc = strchr(line, ';'); if (hashc) *hashc = 0;           // ; comments
    if (line[0] == '#' && strchr(line, '=') == nullptr) continue;       // # comment lines
    char *eq = strchr(line, '=');
    if (!eq) continue;
    *eq = 0;
    char *k = line, *v = eq + 1;
    while (*k == ' ' || *k == '\t') k++;
    char *ke = k + strlen(k); while (ke > k && (ke[-1] == ' ' || ke[-1] == '\t')) *--ke = 0;
    while (*v == ' ' || *v == '\t') v++;
    char *ve = v + strlen(v); while (ve > v && (ve[-1] == ' ' || ve[-1] == '\t')) *--ve = 0;
    if (ieq(k, "name")) {
      int m = 0;
      for (; v[m] && m < (int)sizeof(o.name) - 1; m++) o.name[m] = (char)toupper((unsigned char)v[m]);
      o.name[m] = 0;
    } else if (ieq(k, "hull")) parseColour(v, o.hull);
    else if (ieq(k, "paint")) parseColour(v, o.paint);
    else if (ieq(k, "trim")) parseColour(v, o.trim);
    else if (ieq(k, "glow")) parseColour(v, o.glow);
    else if (ieq(k, "pattern_color")) parseColour(v, o.pat);
    else if (ieq(k, "pattern_color2")) parseColour(v, o.pat2);
    else if (ieq(k, "pattern_scale")) { int s = atoi(v); o.scale = (uint8_t)(s < 1 ? 1 : (s > 16 ? 16 : s)); }
    else if (ieq(k, "pattern")) { for (int p = 0; p < PT_COUNT; p++) if (ieq(v, PAT_NAMES[p])) o.pattern = (uint8_t)p; }
    else if (ieq(k, "anim")) { for (int a = 0; a < AN_COUNT; a++) if (ieq(v, ANIM_NAMES[a])) o.anim = (uint8_t)a; }
    else if (ieq(k, "pattern_on")) {
      o.mask = 0;
      if (strstr(v, "hull")) o.mask |= SG_HULL;
      if (strstr(v, "paint")) o.mask |= SG_PAINT;
      if (strstr(v, "trim")) o.mask |= SG_TRIM;
      if (strstr(v, "glow")) o.mask |= SG_GLOW;
    }
  }
  return o.name[0] != 0;
}
