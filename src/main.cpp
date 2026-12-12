// ============================================================
//  VOIDGUNNER — M5Stack Core2 · Basalt Softworks
//  core 0: 120 Hz simulation (game/)   core 1: strip renderer + DMA, audio task
// ============================================================
#include <M5Unified.h>
#include <Preferences.h>
#include <SPI.h>
#include <SD.h>
#include <stdio.h>
#include <esp_heap_caps.h>
#include "game/vg_app.h"
#include "engine/plat.h"
#include "engine/audio.h"

static volatile bool screenFlipped = false;
static VgApp app;
static VgRenderer renderer;
static GameSnap snap;
static SemaphoreHandle_t simLock;
static uint16_t *stripBuf[2];
static const int STRIP_H = 40;
static volatile int8_t pendingRotation = -1;
static Preferences prefs;

namespace plat {
uint32_t ms() { return millis(); }
void motor(uint8_t level) { M5.Power.setVibration(level); }
void *bigAlloc(size_t b) {
  void *p = heap_caps_malloc(b, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!p) p = malloc(b);
  if (p) memset(p, 0, b);
  return p;
}
bool loadImage(const char *, const uint8_t *jpg, uint32_t len, uint16_t *dst, int w, int h) {
  if (!dst) return false;
  M5Canvas c; c.setPsram(true); c.setColorDepth(16);
  if (!c.createSprite(w, h)) return false;
  c.drawJpg(jpg, len, 0, 0);
  const uint16_t *src = (const uint16_t *)c.getBuffer();
  for (int i = 0; i < w * h; i++) dst[i] = __builtin_bswap16(src[i]);
  c.deleteSprite();
  return true;
}
int loadBlob(const char *key, void *buf, size_t cap) {
  prefs.begin("voidgunner", true);
  size_t len = prefs.isKey(key) ? prefs.getBytesLength(key) : 0;
  size_t n = (len && len <= cap) ? prefs.getBytes(key, buf, cap) : 0;
  prefs.end();
  return (int)n;
}
void saveBlob(const char *key, const void *buf, size_t len) {
  prefs.begin("voidgunner", false);
  prefs.putBytes(key, buf, len);
  prefs.end();
}
// ---- SD card: /voidgunner. Shares the SPI bus with the LCD, so every call happens on the
// render core with no DMA in flight (setup, or VgApp::serviceStorage between frames).
static bool s_sd = false;
static void sdPath(char *out, size_t n, const char *name) { snprintf(out, n, "/voidgunner/%s", name); }
bool storageReady() { return s_sd; }
int fileRead(const char *name, void *buf, size_t cap) {
  if (!s_sd) return -1;
  M5.Display.waitDMA();
  char p[64]; sdPath(p, sizeof(p), name);
  File f = SD.open(p, FILE_READ);
  if (!f) return -1;
  int n = (int)f.read((uint8_t *)buf, cap);
  f.close();
  return n;
}
bool fileWrite(const char *name, const void *buf, size_t len) {
  if (!s_sd) return false;
  M5.Display.waitDMA();
  char p[64], t[64];
  sdPath(p, sizeof(p), name);
  snprintf(t, sizeof(t), "%s.tmp", p);
  File f = SD.open(t, FILE_WRITE);
  if (!f) return false;
  bool ok = f.write((const uint8_t *)buf, len) == len;
  f.close();
  if (!ok) { SD.remove(t); return false; }
  SD.remove(p);
  return SD.rename(t, p);
}
int forEachSkinFile(void (*cb)(const char *, int, void *), void *ctx, int maxFiles) {
  if (!s_sd) return 0;
  M5.Display.waitDMA();
  File dir = SD.open("/voidgunner/skins");
  if (!dir || !dir.isDirectory()) return 0;
  static char text[1024];
  int n = 0;
  for (File f = dir.openNextFile(); f && n < maxFiles; f = dir.openNextFile()) {
    const char *nm = f.name();
    size_t L = strlen(nm);
    if (!f.isDirectory() && L > 4 && strcasecmp(nm + L - 4, ".txt") == 0) {
      int r = (int)f.read((uint8_t *)text, sizeof(text) - 1);
      if (r > 0) { text[r] = 0; cb(text, r, ctx); n++; }
    }
    f.close();
  }
  dir.close();
  return n;
}
static void storageInit() {
  SPI.begin(GPIO_NUM_18, GPIO_NUM_38, GPIO_NUM_23, GPIO_NUM_4);   // Core2 pins, as Rally / MantisPlanet
  s_sd = SD.begin(GPIO_NUM_4, SPI, 25000000);
  if (s_sd && !SD.exists("/voidgunner")) s_sd = SD.mkdir("/voidgunner");
  if (s_sd && !SD.exists("/voidgunner/skins")) SD.mkdir("/voidgunner/skins");
}
void setVolume(uint8_t v) { M5.Speaker.setVolume(v); }
void setScreenFlip(bool f) { pendingRotation = f ? 3 : 1; screenFlipped = f; }
}  // namespace plat

static void readInput(RawInput &in) {
  M5.update();
  in = RawInput();
  int n = M5.Touch.getCount();
  for (int i = 0; i < n && in.n < 2; i++) {
    auto d = M5.Touch.getDetail(i);
    if (!d.isPressed()) continue;
    if (d.x < 0 || d.x >= SCR_W || d.y < 0 || d.y >= SCR_H) continue;
    in.t[in.n].x = (int16_t)d.x;
    in.t[in.n].y = (int16_t)d.y;
    in.t[in.n].down = true;
    in.n++;
  }
  in.btnA = M5.BtnA.isPressed();
  in.btnB = M5.BtnB.isPressed();
  in.btnC = M5.BtnC.isPressed();
}

static void simTask(void *) {
  const float dt = 1.0f / 120.0f;
  TickType_t last = xTaskGetTickCount();
  for (;;) {
    RawInput raw;
    readInput(raw);
    if (xSemaphoreTake(simLock, portMAX_DELAY)) {
      app.input(raw);
      app.step(dt);
      // haptics → motor
      uint8_t m = app.hap.update(millis());
      plat::motor(m);
      xSemaphoreGive(simLock);
    }
    vTaskDelayUntil(&last, pdMS_TO_TICKS(8));
  }
}

static void audioTask(void *) {
  static int16_t buf[2][256];
  int k = 0;
  for (;;) {
    while (M5.Speaker.isPlaying(0) > 1) vTaskDelay(1);
    app.synth.render(buf[k], 256);
    M5.Speaker.playRaw(buf[k], 256, SYNTH_RATE, false, 1, 0, false);
    k ^= 1;
  }
}

void setup() {
  auto cfg = M5.config();
  cfg.internal_imu = true;
  M5.begin(cfg);
  M5.Display.setRotation(1);
  M5.Display.setBrightness(128);
  M5.Display.fillScreen(TFT_BLACK);
  M5.Speaker.begin();
  M5.Speaker.setVolume(180);

  simLock = xSemaphoreCreateMutex();
  // strips live in internal DMA RAM: every blend is a read-modify-write, and the classic ESP32
  // can't DMA straight out of PSRAM (it bounces through a copy), which serialises push and render
  int nInternal = 0;
  for (int b = 0; b < 2; b++) {
    stripBuf[b] = (uint16_t *)heap_caps_malloc(SCR_W * STRIP_H * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (stripBuf[b]) nInternal++;
    else stripBuf[b] = (uint16_t *)plat::bigAlloc(SCR_W * STRIP_H * 2);
  }
  Serial.printf("strips in internal RAM: %d/2, internal free %u\n", nInternal, (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));

  plat::storageInit();   // no card is fine: saves fall back to flash, written only at game over
  app.init();
  // Arcade-leaning voice for space combat
  app.synth.setTable(TV_ARCADE);

  xTaskCreatePinnedToCore(simTask, "sim", 8192, nullptr, 5, nullptr, 0);
  xTaskCreatePinnedToCore(audioTask, "audio", 4096, nullptr, 3, nullptr, 1);

  if (xSemaphoreTake(simLock, portMAX_DELAY)) {
    app.snapshot(snap);
    xSemaphoreGive(simLock);
  }
}

void loop() {
  if (pendingRotation >= 0) {
    M5.Display.setRotation(pendingRotation);
    pendingRotation = -1;
  }

  // the snapshot is ~10 KB: keep it off the 8 KB Arduino loop stack
  static GameSnap local;
  if (xSemaphoreTake(simLock, pdMS_TO_TICKS(4))) {
    app.snapshot(local);
    xSemaphoreGive(simLock);
  } else {
    local = snap;
  }
  snap = local;

  // real frame time, so animation speed doesn't depend on the frame rate
  static uint32_t lastUs = 0;
  uint32_t nowUs = micros();
  float dt = lastUs ? (nowUs - lastUs) * 1e-6f : 1.0f / 30.0f;
  if (dt > 0.1f) dt = 0.1f;
  lastUs = nowUs;
  renderer.begin(snap, dt);
  uint32_t r0 = micros();

  int bufIdx = 0;
  for (int y = 0; y < SCR_H; y += STRIP_H) {
    int h = STRIP_H;
    if (y + h > SCR_H) h = SCR_H - y;
    Surface sf;
    sf.px = stripBuf[bufIdx];
    sf.y0 = y;
    sf.h = h;
    renderer.strip(sf, snap);   // every scene paints every pixel (backdrop / gradient), no clear needed
    // the renderer works in native RGB565; the panel wants byte-swapped, so swap the
    // strip in place and push it as swap565_t (same as the other Mantis builds)
    int n = SCR_W * h;
    for (int k = 0; k < n; k++) sf.px[k] = __builtin_bswap16(sf.px[k]);
    M5.Display.pushImageDMA(0, y, SCR_W, h, (const lgfx::swap565_t *)sf.px);
    bufIdx ^= 1;
  }
  // render cost only (DMA overlaps it); drives the adaptive detail level
  renderer.frameTime((micros() - r0) * 0.001f);

  // saves are queued by the sim; the card is only touched here, between frames
  if (app.storagePending()) {
    M5.Display.waitDMA();
    app.serviceStorage();
  }

  static uint32_t lastMs = 0;
  uint32_t now = millis();
  if (lastMs && now - lastMs < 16) delay(16 - (now - lastMs));
  lastMs = millis();
}
