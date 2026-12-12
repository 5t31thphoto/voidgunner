#pragma once
// Services the engine needs from the platform (M5 Core2 or the PC harness).
#include <stddef.h>
#include <stdint.h>

namespace plat {
uint32_t ms();
void motor(uint8_t level);                 // vibration motor 0..255
void *bigAlloc(size_t bytes);              // PSRAM on device
// decode an embedded JPEG into native RGB565 (host: loads tools/host/assets/<name>.rgb565)
bool loadImage(const char *name, const uint8_t *jpg, uint32_t len, uint16_t *dst, int w, int h);
// flash (NVS) blobs: only the no-SD fallback uses these, and only at game over / hangar exit
int loadBlob(const char *key, void *buf, size_t cap);          // bytes read, 0 if missing / too big
void saveBlob(const char *key, const void *buf, size_t len);
// files in the save folder: /voidgunner on the SD card (host: ./sd/voidgunner or $VG_SD).
// Device: call from the render core only, between frames (the card shares the LCD's SPI bus).
bool storageReady();
int fileRead(const char *name, void *buf, size_t cap);          // bytes read, -1 if missing
bool fileWrite(const char *name, const void *buf, size_t len);   // writes name.tmp, then swaps it in
// every <save>/skins/*.txt (up to `maxFiles`), each handed over as text
int forEachSkinFile(void (*cb)(const char *text, int len, void *ctx), void *ctx, int maxFiles);
void setVolume(uint8_t v);
void setScreenFlip(bool flip);
}  // namespace plat
