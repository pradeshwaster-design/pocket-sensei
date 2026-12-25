// =====================================================
// Pocket Sensei - FaceEngine drawing (vector faces)
// All coordinates are designed for a 128x64 canvas with
// safe margins so drift/bob never clip important features.
// =====================================================
#include "face.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>

// Offsets (anti-burn-in drift + bob) and state
static int gOX = 0, gOY = 0;
static int gGX = 0, gGY = 0;
static bool gBlink = false;
static uint32_t gNow = 0;

static inline int imin(int a, int b) { return a < b ? a : b; }
static inline int imax(int a, int b) { return a > b ? a : b; }
static inline int iclamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline int iround(float v) { return (int)(v >= 0 ? v + 0.5f : v - 0.5f); }
static inline void setC(uint8_t c) { oled.setDrawColor(c ? 1 : 0); }
static inline bool inside(int x, int y) { return x >= 0 && x <= 127 && y >= 0 && y <= 63; }
static inline bool rectOk(int x, int y, int w, int h) {
  return w > 0 && h > 0 && x >= 0 && y >= 0 && x + w <= 128 && y + h <= 64;
}

// ---------- primitives (offset + bounds guarded) ----------

static void pix(int x, int y, uint8_t c = 1) {
  x += gOX; y += gOY;
  if (!inside(x, y)) return;
  setC(c); oled.drawPixel(x, y); setC(1);
}

static void fbox(int x, int y, int w, int h, uint8_t c = 1) {
  x += gOX; y += gOY;
  if (!rectOk(x, y, w, h)) return;
  setC(c); oled.drawBox(x, y, w, h); setC(1);
}

static void rbox(int x, int y, int w, int h, int r, uint8_t c = 1) {
  x += gOX; y += gOY;
  if (!rectOk(x, y, w, h)) return;
  setC(c);
  if (r <= 0) oled.drawBox(x, y, w, h);
  else { r = iclamp(r, 1, imin(w, h) / 2); oled.drawRBox(x, y, w, h, r); }
  setC(1);
}

static void rframe(int x, int y, int w, int h, int r, uint8_t c = 1) {
  x += gOX; y += gOY;
  if (!rectOk(x, y, w, h)) return;
  setC(c);
  if (r <= 0) oled.drawFrame(x, y, w, h);
  else { r = iclamp(r, 1, imin(w, h) / 2); oled.drawRFrame(x, y, w, h, r); }
  setC(1);
}

static void disc(int x, int y, int r, uint8_t c = 1) {
  if (r < 0) return;
  x += gOX; y += gOY;
  if (x - r < 0 || x + r > 127 || y - r < 0 || y + r > 63) return;
  if (r == 0) { setC(c); oled.drawPixel(x, y); setC(1); return; }
  setC(c); oled.drawDisc(x, y, r); setC(1);
}

static void line(int x1, int y1, int x2, int y2, uint8_t c = 1) {
  x1 += gOX; x2 += gOX; y1 += gOY; y2 += gOY;
  if (!inside(x1, y1) || !inside(x2, y2)) return;
  setC(c); oled.drawLine(x1, y1, x2, y2); setC(1);
}

// rad 0 = 1 px, rad 1 = 3 px, rad 2 = 5 px
static void thickLine(int x1, int y1, int x2, int y2, int rad = 0, uint8_t c = 1) {
  for (int d = -rad; d <= rad; d++) {
    line(x1 + d, y1, x2 + d, y2, c);
    line(x1, y1 + d, x2, y2 + d, c);
  }
}

// Filled ellipse
static void fellipse(int x, int y, int rx, int ry, uint8_t c = 1) {
  if (rx <= 0 || ry <= 0) return;
  x += gOX; y += gOY;
  if (x - rx < 0 || x + rx > 127 || y - ry < 0 || y + ry > 63) return;
  setC(c);
  for (int dy = -ry; dy <= ry; dy++) {
    float t = (float)dy / (float)ry;
    int hw = (int)(rx * sqrtf(1.0f - t * t));
    oled.drawHLine(x - hw, y + dy, 2 * hw + 1);
  }
  setC(1);
}

// Arc, angles in degrees (0 = right, 90 = down); rad = half thickness in px
static void arc(int x, int y, int r, float a0, float a1, int rad = 0, uint8_t c = 1) {
  x += gOX; y += gOY;
  setC(c);
  int steps = imax(8, (int)(fabsf(a1 - a0) * r * 0.6f));
  for (int i = 0; i <= steps; i++) {
    float a = (a0 + (a1 - a0) * (float)i / (float)steps) * (float)PI / 180.0f;
    int px_ = x + iround((float)r * cosf(a));
    int py_ = y + iround((float)r * sinf(a));
    for (int dx = -rad; dx <= rad; dx++)
      for (int dy = -rad; dy <= rad; dy++)
        if (inside(px_ + dx, py_ + dy)) oled.drawPixel(px_ + dx, py_ + dy);
  }
  setC(1);
}

// Scanline filled triangle (clips to screen)
static void ftri(int x0, int y0, int x1, int y1, int x2, int y2, uint8_t c = 1) {
  x0 += gOX; x1 += gOX; x2 += gOX;
  y0 += gOY; y1 += gOY; y2 += gOY;
  int ey[3] = { y0, y1, y2 };
  int ex[3] = { x0, x1, x2 };
  int minY = imax(0, imin(y0, imin(y1, y2)));
  int maxY = imin(63, imax(y0, imax(y1, y2)));
  setC(c);
  for (int y = minY; y <= maxY; y++) {
    int xs[4]; int n = 0;
    for (int i = 0; i < 3; i++) {
      int j = (i + 1) % 3;
      int ya = ey[i], yb = ey[j];
      if (ya == yb) continue;
      if (y >= imin(ya, yb) && y <= imax(ya, yb)) {
        xs[n++] = ex[i] + (ex[j] - ex[i]) * (y - ya) / (yb - ya);
      }
    }
    if (n == 0) continue;
    int lo = xs[0], hi = xs[0];
    for (int k = 1; k < n; k++) { lo = imin(lo, xs[k]); hi = imax(hi, xs[k]); }
    lo = imax(0, lo); hi = imin(127, hi);
    if (lo <= hi) oled.drawHLine(lo, y, hi - lo + 1);
  }
  setC(1);
}

static int textWidth(const char* s, const uint8_t* font) {
  oled.setFont(font);
  return (int)oled.getStrWidth(s);
}

static void text(int x, int y, const char* s, const uint8_t* font, uint8_t c = 1) {
  if (!s) return;
  x += gOX; y += gOY;
  if (x < 0 || y < 1 || y > 63) return;
  setC(c); oled.setFont(font); oled.drawStr(x, y, s); setC(1);
}

// =====================================================
// Eye and mouth building blocks
// =====================================================
static const int ELX = 42;   // left eye center x
static const int ERX = 86;   // right eye center x
static const int EY = 26;   // eye center y

// Closed eye: gentle downward curve (content / sleeping blink)
static void eyeClosed(int x, int y, int halfW = 9) {
  arc(x, y - 3, halfW, 40, 140, 1);
}

// Open rounded-rectangle eye with a dark highlight spot
static void eyeOpen(int x, int y, int w, int h, int r, int dx = 0, int dy = 0) {
  if (gBlink) { eyeClosed(x, y); return; }
  int ex = x + gGX + dx, ey = y + gGY + dy;
  rbox(ex - w / 2, ey - h / 2, w, h, r, 1);
  int hr = imax(2, w / 7);
  int hx = ex - w / 5, hy = ey - h / 4;
  disc(hx, hy, hr, 0);
  disc(hx - hr + 1, hy - hr + 1, 1, 0);  // widen shine slightly (stays inside eye)
}

// Round shiny disc eye (cute anime style) with two sparkle voids
static void eyeDisc(int x, int y, int r, int dx = 0, int dy = 0, int hl = 0) {
  if (gBlink) { eyeClosed(x, y); return; }
  int ex = x + gGX + dx, ey = y + gGY + dy;
  disc(ex, ey, r, 1);
  int hr = hl ? hl : imax(2, r / 4);
  disc(ex - r / 3, ey - r / 3, hr, 0);
  disc(ex + r / 4, ey + r / 4, imax(1, r / 6), 0);
}

// Happy arched eye  ^
static void eyeArc(int x, int y, int r = 10) {
  if (gBlink) { eyeClosed(x, y); return; }
  arc(x + gGX / 2, y + 2, r, 205, 335, 1);
}

// Heart eye (s = 7 full eye, 3 small floating heart)
static void heart(int x, int y, int s, uint8_t c = 1) {
  s = iclamp(s, 2, 12);
  float u = (float)s / 7.0f;
  int r = imax(2, iround(4.0f * u));
  disc(x - iround(3.0f * u), y - iround(2.0f * u), r, c);
  disc(x + iround(3.0f * u), y - iround(2.0f * u), r, c);
  ftri(x - iround(6.5f * u), y, x + iround(6.5f * u), y, x, y + iround(8.0f * u), c);
}

// Rotating spiral eye (dizzy)
static void spiralEye(int x, int y, uint32_t now) {
  if (gBlink) { eyeClosed(x, y); return; }
  x += gGX; y += gGY;
  int rot = (int)((now / 60) % 360);
  arc(x, y, 11, (float)rot, (float)rot + 190.0f, 1);
  arc(x, y, 7, (float)rot + 200.0f, (float)rot + 390.0f, 1);
  disc(x, y, 2, 1);
}

// Robot rectangular eye with moving pupil
static void eyeRobot(int x, int y) {
  if (gBlink) { eyeClosed(x, y); return; }
  rframe(x - 11, y - 12, 22, 24, 3, 1);
  int px_ = x - 5 + gGX, py_ = y - 5 + gGY;
  fbox(px_, py_, 10, 10, 1);
  fbox(px_ + 2, py_ + 2, 3, 3, 0);  // tiny cut = scan feel
}

// Wide scared eye: white ring with small pupil
static void eyeScared(int x, int y) {
  if (gBlink) { eyeClosed(x, y); return; }
  disc(x, y, 12, 1);
  disc(x, y, 9, 0);
  disc(x + gGX / 2, y + gGY / 2, 2, 1);
}

// ---- mouths ----

static void mouthFlat(int y = 48, int halfW = 5, int rad = 0) {
  thickLine(64 - halfW, y, 64 + halfW, y, rad);
}

// Smile: ∪ shape (top of arc at y, curves down to y + ~0.42*halfW)
static void mouthSmile(int halfW = 8, int y = 44, int rad = 0) {
  arc(64, y, halfW, 25, 155, rad);
}

// Frown: ∩ shape (bottom of arc at y, curves up to y - ~0.42*halfW)
static void mouthFrown(int halfW = 8, int y = 58, int rad = 0) {
  arc(64, y, halfW, 205, 335, rad);
}

static void mouthCat(int y = 44) {
  arc(58, y, 5, 20, 160, 1);
  arc(70, y, 5, 20, 160, 1);
}

// Open mouth: flat top at topY, rounded bottom bulging down ry px
static void mouthOpen(int topY, int rx, int ry, bool tongue = true) {
  if (rx <= 0 || ry <= 0) return;
  int x = 64 + gOX, ty = topY + gOY;
  if (x - rx < 0 || x + rx > 127 || ty < 0 || ty + ry > 63) return;
  setC(1);
  for (int dy = 0; dy <= ry; dy++) {
    float t = (float)dy / (float)ry;
    int hw = (dy == ry) ? 0 : (int)(rx * sqrtf(1.0f - t * t));
    oled.drawHLine(x - hw, ty + dy, 2 * hw + 1);
  }
  if (tongue && ry >= 5 && rx >= 8) {
    setC(0);
    int trx = rx / 2, tryy = imax(1, ry / 3);
    for (int dy = -tryy; dy <= tryy; dy++) {
      int yy = ty + ry - 1 + dy;
      if (yy <= ty || yy > ty + ry) continue;
      float t = (float)dy / (float)tryy;
      int hw = (int)(trx * sqrtf(1.0f - t * t));
      float tw = (float)(yy - ty) / (float)ry;
      int hwW = (yy - ty >= ry) ? 0 : (int)(rx * sqrtf(1.0f - tw * tw));
      hw = imin(hw, hwW);
      if (hw >= 0) oled.drawHLine(x - hw, yy, 2 * hw + 1);
    }
  }
  setC(1);
}

// O mouth / ring
static void mouthO(int y = 50, int r = 5, int th = 2) {
  disc(64, y, r, 1);
  if (r - th >= 0) disc(64, y, r - th, 0);
}

// Gritted teeth
static void mouthGrit(int y = 46, int w = 22, int h = 9) {
  rframe(64 - w / 2, y, w, h, 2, 1);
  line(64 - w / 2 + 1, y + h / 2, 64 + w / 2 - 1, y + h / 2, 1);
  for (int i = 1; i <= 3; i++) {
    int vx = 64 - w / 2 + (w * i) / 4;
    line(vx, y + 1, vx, y + h - 1, 1);
  }
}

// Wavy mouth (phase in radians)
static void mouthWavy(int y = 50, int halfW = 8, float amp = 2.0f, float phase = 0.0f) {
  int startX = 64 - halfW;
  int prevX = 0, prevY = 0;
  for (int x = startX; x <= 64 + halfW; x += 2) {
    float t = (float)(x - 64) / (float)halfW;
    int yy = y + iround(amp * sinf(t * 2.0f * (float)PI + phase));
    if (x > startX) thickLine(prevX, prevY, x, yy, 0);
    prevX = x; prevY = yy;
  }
}

// Cheek blush: 3 diagonal slashes
static void blush(int x, int y, bool strong = false) {
  if (strong) {
    for (int i = 0; i < 3; i++) {
      int bx = x - 8 + i * 6;
      thickLine(bx, y + 4, bx + 3, y - 4, 1);
    }
  } else {
    for (int i = 0; i < 3; i++) {
      int bx = x - 6 + i * 4;
      thickLine(bx, y + 3, bx + 3, y - 3, 0);
    }
  }
}

// Sweat / tear drop
static void sweatDrop(int x, int y, int s = 3) {
  ftri(x, y - 2 * s, x - s, y, x + s, y, 1);
  disc(x, y, s, 1);
}

// Four point sparkle
static void sparkle(int x, int y, int s = 2) {
  thickLine(x - s, y, x + s, y, 0);
  thickLine(x, y - s, x, y + s, 0);
}

static void twinkle(int x, int y, uint32_t now, int phase) {
  int s = 2 + (int)((now / 260 + phase * 137) % 2);
  sparkle(x, y, s);
}

// =====================================================
// Animated extras
// =====================================================

// Floating hearts rising on both sides (LOVE)
static void floatHearts(uint32_t now) {
  for (int i = 0; i < 4; i++) {
    int p = (int)((now / 50 + i * 40) % 120);
    int y = 52 - p / 2;                 // rises from y=52 to y=-7 (clipped)
    if (y < 12 || y > 50) continue;
    int side = (i % 2 == 0) ? 15 : 113;
    int x = side + iround(4.0f * sinf((float)now / 380.0f + (float)i * 1.7f));
    heart(x, y, 3 + ((i == 1) ? 1 : 0), 1);
  }
}

// Tears streaming from an eye
static void tearStream(int x, int yTop, uint32_t now, int phase) {
  for (int k = 0; k < 2; k++) {
    int sx = x + (k == 0 ? -4 : 4);
    for (int j = 0; j < 3; j++) {
      int yy = yTop + ((int)(now / 80) + j * 5 + phase + k * 2) % 14;
      fbox(sx, yy, 2, 3, 1);
    }
  }
  int dy = yTop + 4 + ((int)(now / 90) + phase) % 14;
  disc(x - 8, dy, 2, 1);
  disc(x + 8, dy + 3, 2, 1);
}

// Classic anger vein mark (pulsing)
static void angerMark(int x, int y, uint32_t now) {
  int j = (int)((now / 100) % 2);
  thickLine(x - 5, y - 3 + j, x - 2, y, 0);
  thickLine(x + 5, y - 3 + j, x + 2, y, 0);
  thickLine(x - 5, y + 4 - j, x - 2, y + 1, 0);
  thickLine(x + 5, y + 4 - j, x + 2, y + 1, 0);
}

// Rising steam puff (FURIOUS)
static void steamPuff(int x, int y, uint32_t now, int i) {
  int p = ((int)(now / 90) + i * 9) % 26;
  int yy = y - p;
  int xx = x + ((i % 2) ? (p / 4) : -(p / 4)) + iround(2.0f * sinf((float)now / 160.0f + (float)i));
  int rr = 2 + ((p % 3 == 0) ? 1 : 0);
  disc(xx, yy, rr, 1);
  disc(xx - 3, yy + 1, imax(1, rr - 1), 1);
  disc(xx + 3, yy + 1, imax(1, rr - 1), 1);
}

// Flickering flame at a bottom corner (ENRAGED / LIVID)
static void flame(int x, int yBase, uint32_t now, int phase, bool big = false) {
  int f = (((int)(now / 70) + phase * 5) % 6 + 6) % 6;
  int tri = (f < 3) ? f : (6 - f);                  // 0..2..0 flicker
  int h = (big ? 13 : 8) + tri * 2;
  int sway = (((int)(now / 140) + phase) % 2) ? 1 : -1;
  ftri(x - 4, yBase, x + 4, yBase, x + sway, yBase - h, 1);
  ftri(x - 2, yBase - 1, x + 2, yBase - 1, x + sway, yBase - h + 4, 0);  // dark hollow core
}

// Flickering lightning bolt (ENRAGED / LIVID)
static void bolt(int x, int y, uint32_t now, int phase, bool flip = false) {
  if ((((int)(now / 90) + phase) % 3) == 0) return;  // drops out now and then
  int d = flip ? -1 : 1;
  thickLine(x + 3 * d, y, x - 2 * d, y + 8, 1, 1);
  thickLine(x - 2 * d, y + 8, x + 3 * d, y + 8, 1, 1);
  thickLine(x + 3 * d, y + 8, x - 3 * d, y + 18, 1, 1);
}

// Giant serrated maw: framed mouth with upper and lower fangs (LIVID)
static void mouthJagged(int yTop = 40, int yBot = 56, int halfW = 26, int teeth = 8, int toothLen = 7) {
  rframe(64 - halfW - 2, yTop - 2, 2 * halfW + 5, yBot - yTop + 6, 4, 1);
  for (int i = 0; i < teeth; i++) {
    int x0 = 64 - halfW + (2 * halfW * i) / teeth;
    int x1 = 64 - halfW + (2 * halfW * (i + 1)) / teeth;
    int xm = (x0 + x1) / 2;
    ftri(x0, yTop, x1, yTop, xm, yTop + toothLen, 1);
    ftri(x0, yBot, x1, yBot, xm, yBot - toothLen, 1);
  }
}

// Slow drifting hearts rising on both sides (BLISS)
static void floatHeartsSlow(uint32_t now) {
  for (int i = 0; i < 4; i++) {
    int p = (int)((now / 95 + (uint32_t)(i * 46)) % 150);
    int y = 54 - p / 2;
    if (y < 12 || y > 52) continue;
    int side = (i % 2 == 0) ? 14 : 114;
    int x = side + iround(3.0f * sinf((float)now / 520.0f + (float)i * 1.3f));
    heart(x, y, (i % 3 == 0) ? 4 : 3, 1);
  }
}

// Bright twinkling sparkle (white on black, unlike the dark cut sparkle)
static void sparkleBright(int x, int y, uint32_t now, int phase) {
  int ph = (int)((now / 220 + (uint32_t)(phase * 53)) % 4);
  int s = (ph == 0) ? 1 : (ph == 1) ? 3 : (ph == 2) ? 2 : 1;
  thickLine(x - s, y, x + s, y, 0, 1);
  thickLine(x, y - s, x, y + s, 0, 1);
  if (s >= 2) pix(x, y, 1);
}

// Stars orbiting above the head (KO)
static void koStars(uint32_t now) {
  for (int i = 0; i < 3; i++) {
    float a = (float)now / 350.0f + (float)i * 2.0944f;
    int x = 64 + iround(26.0f * cosf(a));
    int y = 10 + iround(4.0f * sinf(a));
    sparkle(x, y, (i == 0) ? 3 : 2);
  }
}

// Floating Zzz (SLEEPY / ASLEEP)
static void drawZzz(uint32_t now, int x, int y) {
  for (int i = 0; i < 3; i++) {
    float p = fmodf((float)(now % 2400) / 2400.0f + (float)i / 3.0f, 1.0f);
    int xx = x + i * 5 + iround(p * 8.0f);
    int yy = y - i * 7 - iround(p * 9.0f);
    if (yy < 9 || yy > 55) continue;
    text(xx, yy, (i == 0) ? "z" : "Z", u8g2_font_4x6_tf);
  }
}

// =====================================================
// Overlays: weather corner + calendar events
// =====================================================
static void cloud(int cx, int cy) {
  disc(cx, cy, 5, 1);
  disc(cx - 6, cy + 1, 4, 1);
  disc(cx + 6, cy + 1, 4, 1);
  fbox(cx - 8, cy + 2, 17, 4, 1);
}

static void drawWeatherOverlay(WeatherIcon icon, float temp) {
  if (icon == WI_NONE) return;
  int sx = gOX, sy = gOY;
  gOX = 0; gOY = 0;
  const int wx = 111, wy = 10;
  switch (icon) {
    case WI_CLEAR:
      disc(wx, wy, 5, 1);
      for (int i = 0; i < 8; i++) {
        float a = (float)i * (float)PI / 4.0f;
        line(wx + iround(7.0f * cosf(a)), wy + iround(7.0f * sinf(a)),
             wx + iround(10.0f * cosf(a)), wy + iround(10.0f * sinf(a)), 1);
      }
      break;
    case WI_CLOUDY:
      cloud(wx, wy);
      break;
    case WI_RAIN:
      cloud(wx, wy - 2);
      for (int i = 0; i < 3; i++)
        line(wx - 6 + i * 5, wy + 5, wx - 8 + i * 5, wy + 9, 1);
      break;
    case WI_SNOW:
      cloud(wx, wy - 2);
      for (int i = 0; i < 3; i++)
        sparkle(wx - 6 + i * 5, wy + 8, 1);
      break;
    case WI_STORM:
      cloud(wx, wy - 3);
      ftri(wx + 3, wy + 3, wx - 3, wy + 9, wx + 1, wy + 9, 1);
      ftri(wx + 1, wy + 8, wx + 5, wy + 8, wx - 2, wy + 14, 1);
      break;
    case WI_FOG:
      cloud(wx, wy - 3);
      line(wx - 9, wy + 5, wx + 8, wy + 5, 1);
      line(wx - 6, wy + 8, wx + 10, wy + 8, 1);
      line(wx - 9, wy + 11, wx + 4, wy + 11, 1);
      break;
    default:
      break;
  }
  char buf[12];
  snprintf(buf, sizeof(buf), "%.0fC", (double)temp);
  const uint8_t* font = u8g2_font_4x6_tf;
  int tw = textWidth(buf, font);
  text(126 - tw, 26, buf, font);
  gOX = sx; gOY = sy;
}

// Sleep combo armed: countdown text + growing progress bar at the
// bottom of the screen while the sleep hold is armed.
static void drawSleepArmOverlay(int tenthsLeft, float progress, uint32_t now) {
  int sx = gOX, sy = gOY;
  gOX = 0; gOY = 0;
  if (tenthsLeft < 0) tenthsLeft = 0;
  if (tenthsLeft > 999) tenthsLeft = 999;
  char buf[32];
  snprintf(buf, sizeof(buf), "Sleep in %d.%ds", tenthsLeft / 10, tenthsLeft % 10);
  const uint8_t* font = u8g2_font_5x8_tf;
  int w = textWidth(buf, font);
  text((128 - w) / 2, 57, buf, font);

  const int bx = 14, by = 60, bw = 100, bh = 4;
  setC(1);
  oled.drawFrame(bx, by, bw, bh);
  float p = progress;
  if (p < 0.0f) p = 0.0f;
  if (p > 1.0f) p = 1.0f;
  int fw = (int)((float)(bw - 2) * p);
  if (tenthsLeft <= 30 && fw > 0 && ((now / 160) % 2) == 0) {
    // pulse the filled bar in the last 3 seconds
    oled.drawBox(bx + 1, by + 1, bw - 2, bh - 2);
  } else if (fw > 0) {
    oled.drawBox(bx + 1, by + 1, fw, bh - 2);
  }
  gOX = sx; gOY = sy;
}

static void drawEventOverlay(EventType evt, uint32_t now) {
  if (evt == EVT_NONE) return;
  if (evt == EVT_CHRISTMAS) {
    // Santa hat (moves with the head)
    int ax = 70 + ((int)(sinf((float)now / 900.0f) * 1.6f));
    ftri(46, 9, 84, 9, ax, 4, 1);
    rbox(40, 8, 48, 4, 2, 1);
    disc(ax, 4, 2, 1);
    pix(ax - 10, 7, 0);
    pix(ax + 8, 6, 0);
    return;
  }
  int sx = gOX, sy = gOY;
  gOX = 0; gOY = 0;
  if (evt == EVT_NEWYEAR) {
    for (int i = 0; i < 2; i++) {
      int bx = (i == 0) ? 13 : 115;
      int by = 10;
      int ph = (int)((now / 110 + i * 4) % 6);
      for (int k = 0; k < 8; k++) {
        float a = (float)k * (float)PI / 4.0f;
        int r1 = 2 + ph / 2, r2 = r1 + 4;
        line(bx + iround((float)r1 * cosf(a)), by + iround((float)r1 * sinf(a)),
             bx + iround((float)r2 * cosf(a)), by + iround((float)r2 * sinf(a)), 1);
      }
    }
    const char* msg = "New Year!";
    int w = textWidth(msg, u8g2_font_4x6_tf);
    text((128 - w) / 2, 7, msg, u8g2_font_4x6_tf);
  } else if (evt == EVT_FRIDAY) {
    text(2, 8, "Fri-yay!", u8g2_font_4x6_tf);
  } else if (evt == EVT_MONDAY) {
    text(2, 8, "Ugh, Mon", u8g2_font_4x6_tf);
  }
  gOX = sx; gOY = sy;
}

// =====================================================
// Expression switch
// =====================================================
static void drawExpression(Expression e) {
  switch (e) {
    case EXPR_NEUTRAL:
      eyeOpen(ELX, EY, 20, 24, 7);
      eyeOpen(ERX, EY, 20, 24, 7);
      mouthFlat(48, 5, 0);
      break;

    case EXPR_SMILE:
      eyeOpen(ELX, EY, 20, 24, 7);
      eyeOpen(ERX, EY, 20, 24, 7);
      mouthSmile(9, 44, 1);
      break;

    case EXPR_HAPPY:
      eyeArc(ELX, EY, 10);
      eyeArc(ERX, EY, 10);
      mouthOpen(43, 11, 9, true);
      blush(20, 42); blush(108, 42);
      break;

    case EXPR_EXCITED:
      eyeDisc(ELX, EY, 12);
      eyeDisc(ERX, EY, 12);
      mouthOpen(41, 13, 11, true);
      twinkle(14, 14, gNow, 0);
      twinkle(112, 16, gNow, 1);
      blush(20, 42); blush(108, 42);
      break;

    case EXPR_LAUGH:
      if (gBlink) {
        eyeClosed(ELX, EY); eyeClosed(ERX, EY);
      } else {
        thickLine(34 + gGX, 18 + gGY, 48 + gGX, 26 + gGY, 1);
        thickLine(48 + gGX, 26 + gGY, 34 + gGX, 33 + gGY, 1);
        thickLine(94 + gGX, 18 + gGY, 80 + gGX, 26 + gGY, 1);
        thickLine(80 + gGX, 26 + gGY, 94 + gGX, 33 + gGY, 1);
      }
      mouthOpen(41, 14, 12, true);
      twinkle(16, 50, gNow, 2);
      twinkle(112, 50, gNow, 3);
      break;

    case EXPR_WINK:
      eyeOpen(ELX, EY, 20, 24, 7);
      eyeArc(ERX, EY, 10);
      mouthSmile(9, 44, 1);
      blush(108, 43);
      break;

    case EXPR_LOVE:
      if (gBlink) {
        eyeClosed(ELX, EY); eyeClosed(ERX, EY);
      } else {
        heart(ELX + gGX, EY + gGY, 7);
        heart(ERX + gGX, EY + gGY, 7);
      }
      mouthSmile(8, 44, 1);
      blush(20, 42, true); blush(108, 42, true);
      floatHearts(gNow);
      break;

    case EXPR_KISS:
      eyeArc(ELX, EY, 10);
      eyeOpen(ERX, EY, 20, 24, 7);
      mouthO(50, 4, 2);
      heart(75 + iround(2.0f * sinf((float)gNow / 300.0f)), 44, 3, 1);
      blush(20, 42);
      break;

    case EXPR_CUTE:
      eyeDisc(ELX, EY + 1, 12, 0, 0, 4);
      eyeDisc(ERX, EY + 1, 12, 0, 0, 4);
      mouthCat(44);
      blush(20, 42); blush(108, 42);
      break;

    case EXPR_SHY:
      eyeOpen(ELX, EY + 2, 18, 20, 7, -2, 1);
      eyeOpen(ERX, EY + 2, 18, 20, 7, -2, 1);
      mouthSmile(5, 46, 0);
      blush(20, 42, true); blush(108, 42, true);
      line(14, 50, 17, 46, 0); line(19, 50, 22, 46, 0); line(24, 50, 27, 46, 0);
      line(102, 50, 105, 46, 0); line(107, 50, 110, 46, 0); line(112, 50, 115, 46, 0);
      break;

    case EXPR_SAD:
      thickLine(ELX - 10, EY - 11, ELX + 9, EY - 16, 0);
      thickLine(ERX + 10, EY - 11, ERX - 9, EY - 16, 0);
      eyeOpen(ELX, EY + 2, 18, 20, 7);
      eyeOpen(ERX, EY + 2, 18, 20, 7);
      mouthFrown(8, 58, 1);
      sweatDrop(ELX - 6, EY + 15, 2);
      break;

    case EXPR_CRY:
      eyeArc(ELX, EY, 9);
      eyeArc(ERX, EY, 9);
      thickLine(ELX - 10, EY - 12, ELX + 9, EY - 16, 0);
      thickLine(ERX + 10, EY - 12, ERX - 9, EY - 16, 0);
      mouthOpen(45, 10, 7, false);
      tearStream(ELX, EY + 10, gNow, 0);
      tearStream(ERX, EY + 10, gNow, 7);
      break;

    case EXPR_ANGRY:
      thickLine(ELX - 11, EY - 15, ELX + 10, EY - 8, 1);
      thickLine(ERX + 11, EY - 15, ERX - 10, EY - 8, 1);
      eyeDisc(ELX, EY + 2, 9);
      eyeDisc(ERX, EY + 2, 9);
      mouthGrit(46, 22, 9);
      angerMark(18, 13, gNow);
      break;

    case EXPR_FURIOUS:
      thickLine(ELX - 12, EY - 17, ELX + 11, EY - 8, 1);
      thickLine(ERX + 12, EY - 17, ERX - 11, EY - 8, 1);
      eyeDisc(ELX, EY + 3, 8);
      eyeDisc(ERX, EY + 3, 8);
      mouthGrit(44, 28, 11);
      angerMark(18, 13, gNow);
      steamPuff(14, 24, gNow, 0);
      steamPuff(114, 24, gNow, 1);
      steamPuff(24, 20, gNow, 2);
      steamPuff(104, 20, gNow, 3);
      break;

    case EXPR_SURPRISED:
      thickLine(ELX - 8, EY - 16, ELX + 8, EY - 16, 0);
      thickLine(ERX - 8, EY - 16, ERX + 8, EY - 16, 0);
      eyeDisc(ELX, EY, 11);
      eyeDisc(ERX, EY, 11);
      mouthO(50, 5, 3);
      text(10, 22, "!", u8g2_font_10x20_tf);
      break;

    case EXPR_CURIOUS:
      eyeOpen(ELX, EY, 20, 24, 7);
      eyeDisc(ERX, EY - 1, 12);
      thickLine(ERX - 9, EY - 18, ERX + 9, EY - 16, 0);
      mouthO(50, 3, 2);
      text(10, 22, "?", u8g2_font_10x20_tf);
      break;

    case EXPR_SUSPICIOUS:
      eyeOpen(ELX, EY + 2, 22, 14, 6, 2, 0);
      eyeOpen(ERX, EY + 2, 22, 14, 6, 2, 0);
      thickLine(ERX - 10, EY - 11, ERX + 10, EY - 9, 1);
      thickLine(64 - 9, 49, 64 + 9, 48, 0);
      break;

    case EXPR_CONFUSED:
      eyeOpen(ELX, EY + 1, 18, 20, 7);
      eyeDisc(ERX, EY + 2, 8);
      thickLine(ELX - 9, EY - 13, ELX + 9, EY - 16, 0);
      thickLine(ERX - 8, EY - 15, ERX + 8, EY - 12, 0);
      mouthWavy(52, 8, 2.0f, 0.0f);
      text(10, 22, "?", u8g2_font_10x20_tf);
      break;

    case EXPR_THINKING:
      eyeOpen(ELX, EY - 2, 18, 20, 7, 3, -2);
      eyeOpen(ERX, EY - 2, 18, 20, 7, 3, -2);
      thickLine(60, 50, 70, 50, 0);
      for (int i = 0; i < 3; i++) {
        int ph = (int)((gNow / 350 + i) % 3);
        disc(12 + i * 8, 12 - i * 2 - (ph == i ? 1 : 0), 1 + i, 1);
      }
      break;

    case EXPR_BORED:
      eyeOpen(ELX, EY + 2, 22, 14, 6);
      eyeOpen(ERX, EY + 2, 22, 14, 6);
      thickLine(ELX - 11, EY - 5, ELX + 11, EY - 5, 0);
      thickLine(ERX - 11, EY - 5, ERX + 11, EY - 5, 0);
      thickLine(64 - 6, 50, 64 + 6, 50, 0);
      text(95, 54, "...", u8g2_font_4x6_tf);
      break;

    case EXPR_SLEEPY:
      eyeOpen(ELX, EY + 4, 20, 12, 6);
      eyeOpen(ERX, EY + 4, 20, 12, 6);
      thickLine(ELX - 10, EY - 2, ELX + 10, EY - 2, 0);
      thickLine(ERX - 10, EY - 2, ERX + 10, EY - 2, 0);
      mouthO(51, 3, 2);
      text(96, 18, "z", u8g2_font_4x6_tf);
      text(104, 11, "Z", u8g2_font_4x6_tf);
      break;

    case EXPR_ASLEEP:
      eyeClosed(ELX, EY + 2);
      eyeClosed(ERX, EY + 2);
      thickLine(58, 50, 70, 50, 0);
      drawZzz(gNow, 92, 30);
      break;

    case EXPR_WAKING:
      eyeOpen(ELX, EY, 18, 20, 7);
      if (!gBlink) eyeClosed(ERX, EY + 1);
      mouthO(50, 3, 2);
      line(38, 10, 34, 6, 1); line(36, 14, 30, 12, 1);
      line(90, 10, 94, 6, 1); line(92, 14, 98, 12, 1);
      break;

    case EXPR_DIZZY:
      spiralEye(ELX, EY, gNow);
      spiralEye(ERX, EY, gNow + 300);
      mouthWavy(51, 9, 2.5f, (float)gNow / 450.0f);
      break;

    case EXPR_KO:
      if (gBlink) {
        eyeClosed(ELX, EY); eyeClosed(ERX, EY);
      } else {
        thickLine(ELX - 8 + gGX, EY - 8 + gGY, ELX + 8 + gGX, EY + 8 + gGY, 1);
        thickLine(ELX + 8 + gGX, EY - 8 + gGY, ELX - 8 + gGX, EY + 8 + gGY, 1);
        thickLine(ERX - 8 + gGX, EY - 8 + gGY, ERX + 8 + gGX, EY + 8 + gGY, 1);
        thickLine(ERX + 8 + gGX, EY - 8 + gGY, ERX - 8 + gGX, EY + 8 + gGY, 1);
      }
      mouthWavy(50, 7, 1.5f, 0.0f);
      koStars(gNow);
      break;

    case EXPR_SICK:
      thickLine(ELX - 10, EY - 12, ELX + 9, EY - 16, 0);
      thickLine(ERX + 10, EY - 12, ERX - 9, EY - 16, 0);
      eyeArc(ELX, EY, 9);
      eyeArc(ERX, EY, 9);
      mouthWavy(50, 9, 2.5f, (float)gNow / 200.0f);
      sweatDrop(22, 16, 3);
      sweatDrop(106, 16, 3);
      break;

    case EXPR_COLD:
      thickLine(ELX - 10, EY - 13, ELX + 9, EY - 16, 0);
      thickLine(ERX + 10, EY - 13, ERX - 9, EY - 16, 0);
      eyeOpen(ELX, EY + 1, 20, 18, 7);
      eyeOpen(ERX, EY + 1, 20, 18, 7);
      for (int i = 0; i < 5; i++) {
        int zx = 54 + i * 4;
        thickLine(zx, (i % 2 == 0) ? 47 : 53, zx + 4, (i % 2 == 0) ? 53 : 47, 0);
      }
      line(28, 44, 24, 48, 0); line(30, 48, 26, 52, 0);
      line(100, 44, 104, 48, 0); line(98, 48, 102, 52, 0);
      break;

    case EXPR_HOT:
      if (gBlink) {
        eyeClosed(ELX, EY); eyeClosed(ERX, EY);
      } else {
        int drip = (int)((gNow / 250) % 4);
        fellipse(ELX + gGX, EY + 3 + gGY, 9, 11, 1);
        disc(ELX + gGX - 3, EY + gGY - 1, 3, 0);
        fellipse(ERX + gGX, EY + 3 + gGY, 9, 11, 1);
        disc(ERX + gGX - 3, EY + gGY - 1, 3, 0);
        fellipse(ELX + gGX, EY + 14 + drip / 2, 4, 3, 1);
        fellipse(ERX + gGX, EY + 14 + drip / 2, 4, 3, 1);
      }
      mouthOpen(46, 7, 5, false);
      fellipse(64, 53, 4, 3, 1);
      line(64, 52, 64, 54, 0);
      sweatDrop(22, 14, 3);
      sweatDrop(106, 14, 3);
      arc(36, 8, 4, 200, 340, 0);
      arc(92, 8, 4, 200, 340, 0);
      break;

    case EXPR_SCARED:
      thickLine(ELX - 8, EY - 18, ELX + 8, EY - 18, 0);
      thickLine(ERX - 8, EY - 18, ERX + 8, EY - 18, 0);
      eyeScared(ELX, EY);
      eyeScared(ERX, EY);
      mouthO(50, 6, 2);
      sweatDrop(20, 14, 3);
      sweatDrop(108, 14, 3);
      break;

    case EXPR_MISCHIEF:
      eyeOpen(ELX, EY + 1, 20, 17, 6, 2, 0);
      eyeOpen(ERX, EY + 1, 20, 17, 6, 2, 0);
      thickLine(ELX - 10, EY - 11, ELX + 10, EY - 9, 1);
      arc(68, 44, 8, 20, 110, 1);
      line(74, 48, 77, 46, 0);
      break;

    case EXPR_PROUD:
      eyeArc(ELX, EY, 10);
      eyeArc(ERX, EY, 10);
      mouthSmile(11, 44, 1);
      twinkle(14, 16, gNow, 0);
      twinkle(112, 16, gNow, 1);
      twinkle(18, 46, gNow, 2);
      twinkle(110, 46, gNow, 3);
      break;

    case EXPR_ZEN:
      eyeClosed(ELX, EY + 2);
      eyeClosed(ERX, EY + 2);
      mouthSmile(6, 45, 0);
      twinkle(18, 14, gNow, 0);
      break;

    case EXPR_ROBOT:
      eyeRobot(ELX, EY);
      eyeRobot(ERX, EY);
      thickLine(64, 8, 64, 14, 0);
      disc(64, 6, 2, 1);
      fbox(54, 47, 4, 4, 1);
      fbox(60, 47, 8, 4, 1);
      fbox(70, 47, 4, 4, 1);
      break;

    case EXPR_ENRAGED:
      // angrier than furious: heavier brows, bigger gritted teeth,
      // twin anger veins, steam, corner flames and a hard shake
      thickLine(ELX - 12, EY - 18, ELX + 11, EY - 7, 1);
      thickLine(ERX + 12, EY - 18, ERX - 11, EY - 7, 1);
      eyeDisc(ELX, EY + 3, 8);
      eyeDisc(ERX, EY + 3, 8);
      mouthGrit(43, 34, 13);
      angerMark(16, 14, gNow);
      angerMark(112, 14, gNow + 100);
      steamPuff(10, 24, gNow, 0);
      steamPuff(118, 24, gNow, 1);
      steamPuff(22, 18, gNow, 2);
      steamPuff(106, 18, gNow, 3);
      flame(12, 60, gNow, 0);
      flame(116, 60, gNow, 1);
      flame(27, 62, gNow, 2);
      flame(101, 62, gNow, 3);
      break;

    case EXPR_LIVID:
      // maximum rage: blazing ring eyes under massive brows, a giant
      // serrated maw, forehead vein, lightning, big flames, heavy shake
      // plus a periodic inverted-screen flash (applied in renderFace)
      thickLine(ELX - 13, EY - 20, ELX + 12, EY - 6, 2);
      thickLine(ERX + 13, EY - 20, ERX - 12, EY - 6, 2);
      eyeScared(ELX, EY + 4);
      eyeScared(ERX, EY + 4);
      mouthJagged();
      angerMark(64, 12, gNow);
      bolt(12, 9, gNow, 0, false);
      bolt(116, 10, gNow, 1, true);
      steamPuff(10, 26, gNow, 0);
      steamPuff(118, 26, gNow, 1);
      steamPuff(24, 20, gNow, 2);
      steamPuff(104, 20, gNow, 3);
      steamPuff(36, 10, gNow, 4);
      steamPuff(92, 10, gNow, 5);
      flame(11, 60, gNow, 0, true);
      flame(117, 60, gNow, 1, true);
      flame(26, 62, gNow, 2, true);
      flame(102, 62, gNow, 3, true);
      break;

    case EXPR_BLISS:
      // deep calm: closed content eyes with lashes, strong blush,
      // gentle smile, slow drifting hearts and soft twinkles
      eyeClosed(ELX, EY + 1, 10);
      eyeClosed(ERX, EY + 1, 10);
      line(ELX - 12, EY + 4, ELX - 15, EY + 2, 1);
      line(ERX + 12, EY + 4, ERX + 15, EY + 2, 1);
      mouthSmile(8, 44, 1);
      blush(20, 42, true);
      blush(108, 42, true);
      floatHeartsSlow(gNow);
      sparkleBright(14, 14, gNow, 0);
      sparkleBright(112, 16, gNow, 1);
      break;

    case EXPR_EUPHORIC:
      // peak joy: delighted ^ ^ eyes, wide open smile, strong blush,
      // rising hearts on both sides and bright sparkles
      eyeArc(ELX, EY, 11);
      eyeArc(ERX, EY, 11);
      mouthOpen(41, 15, 13, true);
      blush(20, 42, true);
      blush(108, 42, true);
      floatHearts(gNow);
      sparkleBright(14, 12, gNow, 0);
      sparkleBright(114, 14, gNow, 1);
      sparkleBright(18, 52, gNow, 2);
      sparkleBright(110, 52, gNow, 3);
      break;

    default:
      eyeOpen(ELX, EY, 20, 24, 7);
      eyeOpen(ERX, EY, 20, 24, 7);
      mouthFlat(48, 5, 0);
      break;
  }
}

// =====================================================
// Public API
// =====================================================

void renderFace(const FaceContext& c) {
  gOX = iclamp(c.ox, -2, 2);
  gOY = iclamp(c.oy + c.bob, -2, 2);
  gGX = iclamp(c.gazeX, -5, 5);
  gGY = iclamp(c.gazeY, -3, 3);
  gNow = c.now;
  gBlink = c.blink > 50;

  if (c.expr == EXPR_COLD) gOX += ((c.now / 55) % 2) ? 1 : -1;
  if (c.expr == EXPR_FURIOUS) gOX += ((c.now / 70) % 2) ? 1 : -1;
  if (c.expr == EXPR_ENRAGED) {
    // strong 2-axis shake
    gOX += ((c.now / 45) % 2) ? 1 : -1;
    gOY += ((c.now / 70) % 2) ? 1 : -1;
  }
  if (c.expr == EXPR_LIVID) {
    // heavy 2-axis shake, faster and wider than enraged
    gOX += ((c.now / 30) % 2) ? 2 : -2;
    gOY += ((c.now / 50) % 2) ? 1 : -1;
  }
  if (c.expr == EXPR_SCARED) {
    gOX += ((c.now / 45) % 2) ? 1 : -1;
    gOY += ((c.now / 60) % 2) ? 1 : -1;
  }

  oled.clearBuffer();
  drawExpression(c.expr);
  drawEventOverlay(c.event, c.now);
  if (c.hasWeather) drawWeatherOverlay(c.weatherIcon, c.temp);
  if (c.sleepArm) drawSleepArmOverlay(c.sleepTenthsLeft, c.sleepProgress, c.now);
  // LIVID: "seeing red" pulse - invert the whole framebuffer briefly
  if (c.expr == EXPR_LIVID && ((c.now / 120) % 5) == 0) {
    uint8_t* buf = oled.getBufferPtr();
    uint16_t sz = (uint16_t)oled.getBufferTileWidth() * (uint16_t)oled.getBufferTileHeight() * 8U;
    for (uint16_t i = 0; i < sz; i++) buf[i] = (uint8_t)~buf[i];
  }
  oled.sendBuffer();
}

void renderNight(uint32_t now, const char* clockText, int ox, int oy) {
  gOX = 0; gOY = 0; gGX = 0; gGY = 0; gBlink = false; gNow = now;
  oled.clearBuffer();

  // Crescent moon with tiny drift
  int mx = 103 + iclamp(ox, -1, 1);
  int my = 20 + iclamp(oy, -1, 1);
  disc(mx, my, 11, 1);
  disc(mx + 6, my - 3, 9, 0);
  // little cut star next to moon? keep clean

  // Twinkling stars
  static const uint8_t stars[8][2] = {
    { 10, 10 }, { 26, 18 }, { 44, 8 }, { 58, 20 },
    { 14, 30 }, { 34, 32 }, { 72, 10 }, { 84, 26 }
  };
  for (int i = 0; i < 8; i++) {
    int ph = (int)((now / 280 + i * 3) % 6);
    int x = stars[i][0], y = stars[i][1];
    if (ph < 2) {
      int s = (ph == 0) ? 2 : 1;
      line(x - s, y, x + s, y, 1);
      line(x, y - s, x, y + s, 1);
    } else {
      pix(x, y, 1);
    }
  }

  // Floating Zzz
  for (int i = 0; i < 2; i++) {
    float p = fmodf((float)(now % 2400) / 2400.0f + (float)i * 0.5f, 1.0f);
    int zx = 42 + i * 6 + iround(p * 6.0f);
    int zy = 35 - i * 6 - iround(p * 6.0f);
    text(zx, zy, (i == 0) ? "z" : "Z", u8g2_font_4x6_tf);
  }

  // Clock
  if (clockText && clockText[0]) {
    const uint8_t* font = u8g2_font_10x20_tf;
    int w = textWidth(clockText, font);
    text((128 - w) / 2, 59, clockText, font);
  }
  oled.sendBuffer();
}

// =====================================================
// Animated boot splash
// =====================================================
void renderBootSplash(uint32_t now, int percent, const char* status) {
  gOX = 0; gOY = 0; gGX = 0; gGY = 0; gBlink = false; gNow = now;
  if (percent < 0) percent = 0;
  if (percent > 100) percent = 100;
  oled.clearBuffer();

  // --- title with twinkling corner stars ---
  const char* title = "POCKET SENSEI";
  const uint8_t* titleFont = u8g2_font_6x12_tf;
  int tw = textWidth(title, titleFont);
  text((128 - tw) / 2, 12, title, titleFont);
  int tph = (int)((now / 160) % 4);
  int ts = (tph == 0) ? 1 : (tph == 1) ? 3 : (tph == 2) ? 2 : 1;
  int lx = 10, rx = 117, cy = 8;
  if (ts >= 2) {
    oled.drawHLine(lx - ts, cy, 2 * ts + 1);
    oled.drawVLine(lx, cy - ts, 2 * ts + 1);
    oled.drawHLine(rx - ts, cy, 2 * ts + 1);
    oled.drawVLine(rx, cy - ts, 2 * ts + 1);
  } else {
    oled.drawPixel(lx, cy);
    oled.drawPixel(rx, cy);
  }

  // --- greeting with two little bouncing hearts ---
  const char* hi = "Hello friend!";
  const uint8_t* hiFont = u8g2_font_5x8_tf;
  int hw = textWidth(hi, hiFont);
  text((128 - hw) / 2, 23, hi, hiFont);
  heart(19, 19 + (int)((now / 220) % 2), 3, 1);
  heart(109, 19 + (int)(((now + 220) / 220) % 2), 3, 1);

  // --- bouncy mini face: round eyes that blink and glance, small smile ---
  int fy = 35 + iround(1.1f * sinf((float)now / 300.0f));
  bool blink = ((now + 400) % 1700) < 110;
  int look = iround(2.0f * sinf((float)now / 700.0f));
  if (blink) {
    arc(47, fy - 1, 5, 40, 140, 1);
    arc(81, fy - 1, 5, 40, 140, 1);
  } else {
    disc(47 + look, fy, 5, 1);
    disc(45 + look, fy - 2, 1, 0);
    disc(81 + look, fy, 5, 1);
    disc(79 + look, fy - 2, 1, 0);
  }
  arc(64, fy + 1, 6, 25, 155, 1);

  // --- status text with animated trailing dots + percentage ---
  char line[48];
  const char* st = (status && status[0]) ? status : "Starting";
  int nd = (int)((now / 280) % 4);
  snprintf(line, sizeof(line), "%s%.*s %d%%", st, nd, "...", percent);
  const uint8_t* stFont = u8g2_font_5x8_tf;
  int sw = textWidth(line, stFont);
  text((128 - sw) / 2, 52, line, stFont);

  // --- progress bar (rounded frame + growing fill) ---
  const int bx = 12, by = 55, bw = 104, bh = 8;
  setC(1);
  oled.drawRFrame(bx, by, bw, bh, 3);
  int fw = ((bw - 4) * percent) / 100;
  if (fw > 0) oled.drawBox(bx + 2, by + 2, fw, bh - 4);

  gOX = 0; gOY = 0;
  oled.sendBuffer();
}

// =====================================================
// Names
// =====================================================
static const char* kExprNames[EXPR_COUNT] = {
  "neutral", "smile", "happy", "excited", "laugh", "wink", "love", "kiss", "cute", "shy",
  "sad", "cry", "angry", "furious", "surprised", "curious", "suspicious", "confused",
  "thinking", "bored", "sleepy", "asleep", "waking", "dizzy", "ko", "sick", "cold",
  "hot", "scared", "mischief", "proud", "zen", "robot",
  "enraged", "livid", "bliss", "euphoric"
};

const char* expressionName(Expression e) {
  return (e < EXPR_COUNT) ? kExprNames[e] : "neutral";
}

bool expressionFromName(const char* name, Expression& out) {
  if (!name) return false;
  char buf[24];
  int n = 0;
  for (const char* p = name; *p && n < 23; p++) {
    if (*p == ' ' || *p == '-' || *p == '_') continue;
    buf[n++] = (char)tolower((unsigned char)*p);
  }
  buf[n] = 0;
  if (n == 0) return false;

  bool digits = true;
  for (int i = 0; i < n; i++)
    if (!isdigit((unsigned char)buf[i])) { digits = false; break; }
  if (digits) {
    int v = atoi(buf);
    if (v >= 0 && v < EXPR_COUNT) { out = (Expression)v; return true; }
    return false;
  }
  for (int i = 0; i < EXPR_COUNT; i++) {
    if (strcmp(buf, kExprNames[i]) == 0) { out = (Expression)i; return true; }
  }
  if (strcmp(buf, "heart") == 0 || strcmp(buf, "hearteyes") == 0 || strcmp(buf, "inlove") == 0) { out = EXPR_LOVE; return true; }
  if (strcmp(buf, "knockedout") == 0 || strcmp(buf, "dead") == 0 || strcmp(buf, "xeyes") == 0) { out = EXPR_KO; return true; }
  if (strcmp(buf, "sideeye") == 0) { out = EXPR_SUSPICIOUS; return true; }
  if (strcmp(buf, "queasy") == 0 || strcmp(buf, "sweat") == 0) { out = EXPR_SICK; return true; }
  if (strcmp(buf, "mad") == 0) { out = EXPR_ANGRY; return true; }
  if (strcmp(buf, "rage") == 0 || strcmp(buf, "fuming") == 0) { out = EXPR_ENRAGED; return true; }
  if (strcmp(buf, "seething") == 0 || strcmp(buf, "berserk") == 0) { out = EXPR_LIVID; return true; }
  if (strcmp(buf, "blissful") == 0 || strcmp(buf, "content") == 0) { out = EXPR_BLISS; return true; }
  if (strcmp(buf, "euphoria") == 0 || strcmp(buf, "ecstatic") == 0 || strcmp(buf, "overjoyed") == 0) { out = EXPR_EUPHORIC; return true; }
  if (strcmp(buf, "naughty") == 0) { out = EXPR_MISCHIEF; return true; }
  if (strcmp(buf, "sleeping") == 0) { out = EXPR_ASLEEP; return true; }
  return false;
}
