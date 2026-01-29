#include "ui_gauge.h"
#include <math.h>
#include <algorithm>
#include <string.h>
#include <stdio.h>
#include <Arduino.h>
#include <LittleFS.h>
#include <FS.h>

static bool draw_png_gfx(M5GFX& g, const char* path, int x, int y) {
  File f = LittleFS.open(path, "r");
  if (!f) return false;
  g.drawPng(&f, x, y);
  f.close();
  return true;
}


static constexpr float kDegToRad = 0.01745329252f;

static inline void polarPoint(int cx, int cy, float deg, int r, int& x, int& y) {
  const float rad = deg * kDegToRad;
  x = cx + (int)lroundf(cosf(rad) * r);
  y = cy - (int)lroundf(sinf(rad) * r); // kijelző Y lefelé nő, ezért mínusz
}

// Gyűrű-szelet kitöltése (degStart..degEnd) a félkör 0..180° tartományában.
// 1°-os lépés: kevésbé "szögletes" ív, még mindig gyors.
static void fillRingSector(M5GFX& g, int cx, int cy, int rOuter, int rInner,
                           float degStart, float degEnd, uint16_t color) {
  if (degEnd <= degStart) return;
  // 0.5° lépés: kevésbé pixeles ív, még mindig elég gyors (delta frissítésnél nagyon kicsi a szegmens).
  const float step = 0.25f;
  for (float d = degStart; d < degEnd; d += step) {
    float d2 = std::min(d + step, degEnd);

    int xo1, yo1, xo2, yo2, xi1, yi1, xi2, yi2;
    polarPoint(cx, cy, d,  rOuter, xo1, yo1);
    polarPoint(cx, cy, d2, rOuter, xo2, yo2);
    polarPoint(cx, cy, d,  rInner, xi1, yi1);
    polarPoint(cx, cy, d2, rInner, xi2, yi2);

    g.fillTriangle(xo1, yo1, xo2, yo2, xi1, yi1, color);
    g.fillTriangle(xi1, yi1, xo2, yo2, xi2, yi2, color);
  }
}

// Külső/belső körvonal rajzolása (azonos színnel) – a "lépcsőzetesség" optikai javítására.
// Ezt főleg a frissen változó (delta) szegmensekre érdemes hívni, mert olcsó.
static void drawArcOutline(M5GFX& g, int cx, int cy, int r, float degStart, float degEnd, uint16_t color) {
  if (degEnd <= degStart) return;
  // finomabb lépés, de csak kontúr (gyors)
  const float step = 0.25f;
  int px, py;
  polarPoint(cx, cy, degStart, r, px, py);
  for (float d = degStart + step; d <= degEnd + 0.0001f; d += step) {
    int x, y;
    polarPoint(cx, cy, std::min(d, degEnd), r, x, y);
    g.drawLine(px, py, x, y, color);
    px = x; py = y;
  }
}

static void drawRingOutlines(M5GFX& g, int cx, int cy, int rOuter, int rInner,
                             float degStart, float degEnd, uint16_t color) {
  drawArcOutline(g, cx, cy, rOuter, degStart, degEnd, color);
  drawArcOutline(g, cx, cy, rInner, degStart, degEnd, color);
}

static const char* fmtTime_default(uint32_t sec, char* out, size_t n) {
  if (n < 6) { if (n) out[0] = 0; return out; }

  uint32_t h = sec / 3600u;
  uint32_t m = (sec % 3600u) / 60u;
  uint32_t s = sec % 60u;

  if (h > 0) {
    if (n < 9) { out[0] = 0; return out; }
    snprintf(out, n, "%02lu:%02lu:%02lu", (unsigned long)h, (unsigned long)m, (unsigned long)s);
  } else {
    snprintf(out, n, "%02lu:%02lu", (unsigned long)m, (unsigned long)s);
  }
  return out;
}

static const char* fmtTime_hhmm_from_minutes(uint32_t minutes, char* out, size_t n) {
  if (n < 6) { if (n) out[0] = 0; return out; }
  const uint32_t h = minutes / 60u;
  const uint32_t m = minutes % 60u;
  snprintf(out, n, "%02lu:%02lu", (unsigned long)h, (unsigned long)m);
  return out;
}

static void drawCenterIcon(M5GFX& g, UiGaugeState st, int cx, int cy, int size) {
  // FONTOS: a középső ikon Y-eltolása a layout-ban történik (c.iconCy),
  // hogy a törlő téglalap (wipe) és maga az ikon mindig ugyanott legyen.

  const int r = size / 2;
  g.setColor(TFT_WHITE);

  switch (st) {
    case UiGaugeState::RUNNING: {
      // pause: két téglalap
      int w = std::max(4, size / 5);
      g.fillRect(cx - w - w/2, cy - r, w, size, TFT_WHITE);
      g.fillRect(cx + w/2,     cy - r, w, size, TFT_WHITE);
    } break;

    case UiGaugeState::PAUSED: {
      // play: háromszög
      int x1 = cx - r/2;
      int y1 = cy - r;
      int x2 = cx - r/2;
      int y2 = cy + r;
      int x3 = cx + r;
      int y3 = cy;
      g.fillTriangle(x1, y1, x2, y2, x3, y3, TFT_WHITE);
    } break;

    case UiGaugeState::COOLDOWN: {
      // PNG homokóra (LittleFS) – natív 40x40 köré igazítva
      const int w = 40, h = 40;
      const int x = cx - w/2;
      const int y = cy - h/2;
      if (!draw_png_gfx(g, "/icons/sandclock.png", x, y)) {
        // fallback: egyszerű rajzolt homokóra
        g.drawTriangle(cx - r, cy - r, cx + r, cy - r, cx, cy, TFT_WHITE);
        g.drawTriangle(cx - r, cy + r, cx + r, cy + r, cx, cy, TFT_WHITE);
        g.drawLine(cx - r, cy - r, cx + r, cy - r, TFT_WHITE);
        g.drawLine(cx - r, cy + r, cx + r, cy + r, TFT_WHITE);
      }
    } break;

    case UiGaugeState::DONE: {
      // checkmark
      g.drawLine(cx - r,     cy,       cx - r/4,  cy + r, TFT_WHITE);
      g.drawLine(cx - r/4,   cy + r,   cx + r,    cy - r, TFT_WHITE);
      g.drawLine(cx - r,     cy + 1,   cx - r/4,  cy + r + 1, TFT_WHITE);
      g.drawLine(cx - r/4,   cy + r + 1, cx + r,  cy - r + 1, TFT_WHITE);
    } break;

    case UiGaugeState::READY:
    default: {
      // PNG fejhallgató (LittleFS) – natív 40x40 köré igazítva
      const int w = 40, h = 40;
      const int x = cx - w/2;
      const int y = cy - h/2;
      if (!draw_png_gfx(g, "/icons/headphone_64x64.png", x, y)) {
        // fallback: rajzolt fejhallgató (baseline)
        g.drawArc(cx, cy, r, r-3, 200, 340, TFT_WHITE);
        g.drawLine(cx - r, cy - r/4, cx - r, cy + r/2, TFT_WHITE);
        g.drawLine(cx + r, cy - r/4, cx + r, cy + r/2, TFT_WHITE);
        g.drawLine(cx - r, cy + r/2, cx - r/2, cy + r/2, TFT_WHITE);
        g.drawLine(cx + r, cy + r/2, cx + r/2, cy + r/2, TFT_WHITE);
      }
    } break;
  }
}

// ------------------------------------------------------------
// Flicker-mentes, alacsony terhelésű frissítés:
// - a félkör háttérgyűrűt csak egyszer rajzoljuk fel (képernyőváltás / layout változáskor)
// - frissítéskor csak a *változó* részeket rajzoljuk újra:
//    * ív: csak a delta szegmenst festjük át (baseRing / active)
//    * idő: csak a változó karakter cellát töröljük + újrarajzoljuk
//    * ikon: csak állapotváltáskor töröljük + újrarajzoljuk
// - a számsor háttértörlés NEM a teljes szélesség, csak a szám körüli "doboz" -> nem takarja ki a körívet
// ------------------------------------------------------------

struct GaugeCache {
  bool valid = false;

  // layout
  int W = 0, H = 0;
  int yTop = 0, yBottom = 0;
  int cx = 0, cy = 0;
  int rOuter = 0, rInner = 0;
  int thickness = 0;

  int iconCx = 0, iconCy = 0;
  int timeCy = 0;
  int iconSize = 0;

  // colors / state
  uint16_t bg = TFT_BLACK;
  uint16_t baseRing = 0;
  uint16_t active = 0;
  bool isCooldown = false;
  UiGaugeState st = UiGaugeState::READY;

  // arc state
  float degStart = 0.0f; // aktív ív: [degStart..180]
  uint32_t total_s = 1;

  // time state
  char timeStr[16] = {0};
  int  timeLen = 0;
  int  cellX[12] = {0};
  int  cellW[12] = {0};
  int  timeBandY = 0;
  int  timeBandH = 0;
  int  timeBoxX = 0;
  int  timeBoxW = 0;
};

static GaugeCache g_gauge;

void ui_gauge_invalidate() {
  // Force full recompute + redraw on next render
  g_gauge.valid = false;

  // Clear cached time band metrics to avoid partial artifacts
  g_gauge.timeStr[0] = 0;
  g_gauge.timeLen = 0;

  // Reset state-ish cached fields (layout will be recomputed when valid=false)
  g_gauge.total_s = 1;
  g_gauge.degStart = 0.0f;
  g_gauge.isCooldown = false;
  g_gauge.st = UiGaugeState::READY;
}

static void gauge_compute_layout(M5GFX& gfx, GaugeCache& c) {
  c.W = gfx.width();
  c.H = gfx.height();

  // Projekt layout (ui.cpp): TOPBAR_H=32, CLIENT_BAR_H=76
  const int top_reserved    = 32;
  const int bottom_reserved = 76;

  c.yTop    = top_reserved + 4;
  c.yBottom = c.H - bottom_reserved - 4;
  if (c.yBottom <= c.yTop) { c.yTop = 0; c.yBottom = c.H - 1; } // fallback

  c.cx = c.W / 2;
  c.cy = c.yBottom; // félkör átmérő vonala

  // Sugár: férjen el függőlegesen (yTop..cy) és vízszintesen (0..W)
  c.rOuter = std::min((c.W / 2) - 14, (c.cy - c.yTop) - 10);
  if (c.rOuter < 40) c.rOuter = 40;

  c.thickness = 18;
  c.rInner = std::max(8, c.rOuter - c.thickness);

  // Számsor (DejaVu40) kb. 40px magas, +6 px sáv
  const int approxTimeBandH = 46;
  // A felhasználói visszajelzés alapján a szám + ikon menjen még lejjebb,
  // közelebb a félkör alapvonalához, hogy ne takarják ki az ívet.
  c.timeCy = c.yBottom - 4;
  if (c.timeCy < c.yTop + approxTimeBandH / 2 + 4) c.timeCy = c.yTop + approxTimeBandH / 2 + 4;

  // Ikon kisebb + közelebb a számsorhoz (ne takarja az ívet)
  // The layout cache stores the state (c.st). Use it here.
  // READY (fejhallgató ikon) állapotban kicsit kisebb ikon kell, hogy biztosan elférjen a félkör és az idő között.
  // A READY (fejhallgató-csatlakoztatás) ikonnál is legyen kellően nagy és ne tűnjön "hiányosnak".
  c.iconSize = 28;
  c.iconCx = c.cx;
  // Ikon a számsor fölött, de lejjebb: kisebb gap, hogy ne érjen bele az ívbe.
  c.iconCy = c.timeCy - (approxTimeBandH / 2) - (c.iconSize / 2) - 4;
  if (c.iconCy < c.yTop + c.iconSize / 2 + 4) c.iconCy = c.yTop + c.iconSize / 2 + 4;
}

static inline float clampf(float v, float lo, float hi) {
  return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static float gauge_degStart_for(uint32_t remaining_s, uint32_t total_s) {
  if (total_s == 0) total_s = 1;
  if (remaining_s > total_s) remaining_s = total_s;

  float frac = (float)remaining_s / (float)total_s; // 1.0 -> teljes
  frac = clampf(frac, 0.0f, 1.0f);
  float activeDeg = 180.0f * frac;     // 0..180
  float degStart = 180.0f - activeDeg; // 0..180
  return clampf(degStart, 0.0f, 180.0f);
}

static void gauge_prepare_time_cells(M5GFX& gfx, GaugeCache& c, const char* s) {
  // Font: DejaVu (anti-aliased)
  gfx.setFont(&fonts::DejaVu40);
  gfx.setTextSize(1);

  int len = (int)strlen(s);
  if (len > 11) len = 11;
  c.timeLen = len;

  int w[12] = {0};
  int totalW = 0;
  for (int i = 0; i < len; ++i) {
    char ch[2] = { s[i], 0 };
    w[i] = gfx.textWidth(ch);
    if (w[i] < 1) w[i] = gfx.textWidth("0");
    totalW += w[i];
  }

  // A teljes doboz csak a szám körül törlődjön (ne takarja ki a körívet)
  const int padX = 4;
  c.timeBoxW = totalW + padX * 2;
  c.timeBoxX = c.cx - c.timeBoxW / 2;

  int x = c.timeBoxX + padX;
  for (int i = 0; i < len; ++i) {
    c.cellX[i] = x;
    c.cellW[i] = w[i];
    x += w[i];
  }

  int fh = gfx.fontHeight();
  if (fh < 24) fh = 24;

  // A felhasználói kérés szerint a szám menjen le "az ív alapvonaláig":
  // a számsor dobozának alja legyen közel a félkör alapvonalához (cy),
  // így a szám vizuálisan a talpvonalon ül.
  c.timeBandH = fh + 2;
  c.timeBandY = c.cy - c.timeBandH + 5;  // shift down to sit closer to the arc base // alja pontosan a talpvonalon (cy)

  // Clamp: ne lógjon a top sávba
  if (c.timeBandY < c.yTop) c.timeBandY = c.yTop;
  // és ne lógjon az alsó sávba
  if (c.timeBandY + c.timeBandH > c.yBottom) c.timeBandY = c.yBottom - c.timeBandH;
  if (c.timeBandY < c.yTop) c.timeBandY = c.yTop;

  c.timeCy = c.timeBandY + (c.timeBandH / 2);

  // Ikon: READY (fejhallgató) állapotban az ív belsejébe, a szám fölé illesztjük,
  // úgy, hogy ne fusson bele az ív gyűrűjébe és ne ütközzön a számsor dobozába.
  if (c.st == UiGaugeState::READY) {
    const int minCy = (c.cy - c.rInner) + (c.iconSize / 2) + 3;           // az ív belső pereme alatt
    const int maxCy = c.timeBandY - (c.iconSize / 2) - 12;               // a számsor felett (nagyobb rés a háttér miatt)
    int target = minCy;                                                  // "szorosan" az ív alá
    if (target > maxCy) target = maxCy;
    if (target < minCy) target = minCy;
    c.iconCy = target;
  } else {
    // Egyéb állapotok: a megszokott pozíció, a számsor felett.
    // Nagyobb távolság a számsor hátterétől, hogy ne takarja ki a középső ikont.
    c.iconCy = c.timeBandY - (c.iconSize / 2) - 22;
    if (c.iconCy < c.yTop + c.iconSize / 2 + 4) c.iconCy = c.yTop + c.iconSize / 2 + 4;
  }

  // --- Center icon final offset + clamping ---
  // A középső ikont optikailag kicsit lejjebb tesszük, hogy biztosan ne
  // vágjon bele a felső ívbe, és a törlő téglalap (wipe) ugyanott legyen,
  // ahol maga az ikon is.
  static constexpr int ICON_Y_OFFSET = 14; // px
  c.iconCy += ICON_Y_OFFSET;

  const int minCy = (c.cy - c.rInner) + (c.iconSize / 2) + 3; // az ív belső pereme alatt
  const int maxCy = c.timeBandY - (c.iconSize / 2) - 6;       // a számsor felett (kis rés)
  if (c.iconCy < minCy) c.iconCy = minCy;
  if (c.iconCy > maxCy) c.iconCy = maxCy;
}

static void gauge_draw_time_full(M5GFX& gfx, GaugeCache& c, const char* s) {
  gfx.setFont(&fonts::DejaVu40);
  gfx.setTextSize(1);
  gfx.setTextDatum(textdatum_t::middle_center);

  // Saját törlés + transzparens szöveg: nem "üt át" a körívre
  gfx.fillRect(c.timeBoxX, c.timeBandY, c.timeBoxW, c.timeBandH, c.bg);
  gfx.setTextColor(c.active);
  gfx.drawString(s, c.cx, c.timeCy);

  gfx.setTextDatum(textdatum_t::top_left);
  strncpy(c.timeStr, s, sizeof(c.timeStr) - 1);
  c.timeStr[sizeof(c.timeStr) - 1] = 0;
}

// Forward decl: gauge_draw_time_delta() may re-draw the center icon so it stays above the time box.
static void gauge_draw_icon(M5GFX& gfx, GaugeCache& c);

static void gauge_draw_time_delta(M5GFX& gfx, GaugeCache& c, const char* s) {
  gfx.setFont(&fonts::DejaVu40);
  gfx.setTextSize(1);
  gfx.setTextDatum(textdatum_t::middle_center);
  gfx.setTextColor(c.active);

  const int len = c.timeLen;
  for (int i = 0; i < len; ++i) {
    if (c.timeStr[i] == s[i]) continue;

    // cell törlés + új char (csak a szám körül)
    gfx.fillRect(c.cellX[i], c.timeBandY, c.cellW[i], c.timeBandH, c.bg);
    char ch[2] = { s[i], 0 };
    gfx.drawString(ch, c.cellX[i] + c.cellW[i] / 2, c.timeCy);
  }

  // If the refreshed time band overlaps the center icon, redraw it on top.
  if ((int)(c.iconCy + c.iconSize / 2 + 1) >= c.timeBandY) {
    gauge_draw_icon(gfx, c);
  }

  gfx.setTextDatum(textdatum_t::top_left);
  strncpy(c.timeStr, s, sizeof(c.timeStr) - 1);
  c.timeStr[sizeof(c.timeStr) - 1] = 0;
}

static void gauge_draw_endcap_clipped(M5GFX& gfx, const GaugeCache& c, float deg, uint16_t color) {
  // A félkör gyűrű csak a talpvonal (cy) felett létezik (0..180°).
  // A sima fillCircle() a cap alsó felét "kilógatná" a talpvonal alá.
  // Ezért clip-eljük a rajzot a cy feletti területre -> a cap nem megy a talpvonal alá.
  if (deg < 0.0f) deg = 0.0f;
  if (deg > 180.0f) deg = 180.0f;

  int xo, yo, xi, yi;
  polarPoint(c.cx, c.cy, deg, c.rOuter, xo, yo);
  polarPoint(c.cx, c.cy, deg, c.rInner, xi, yi);
  const int mx = (xo + xi) / 2;
  int my = (yo + yi) / 2;
  const int rad = std::max(2, c.thickness / 2);

  // A talpvonalon (cy) levő cap félbevágná a kör alakot. Emeljük fel úgy,
  // hogy a kör alja épp a talpvonalon legyen -> vizuálisan lekerekített vég.
  if (my > (c.cy - rad)) my = (c.cy - rad);

  // Clip: a középső sávon belül, de csak a cy-ig (talpvonal)
  gfx.setClipRect(0, c.yTop, c.W, (c.cy - c.yTop) + 1);
  gfx.fillCircle(mx, my, rad, color);
  gfx.clearClipRect();
}

static inline bool gauge_arc_nonempty(float degStart) {
  return degStart < 179.95f; // 180° körül üres
}

static void gauge_draw_caps(M5GFX& gfx, const GaugeCache& c, float degStart, uint16_t color) {
  // Az aktív ív két vége: degStart (jobb oldal) és 180° (bal oldal).
  // Mindkettőt lekerekítjük, de clip-elve, hogy ne lógjon a talpvonal (cy) alá.
  if (!gauge_arc_nonempty(degStart)) return;
  gauge_draw_endcap_clipped(gfx, c, degStart, color);
  gauge_draw_endcap_clipped(gfx, c, 180.0f, color);
}

static void gauge_draw_icon(M5GFX& gfx, GaugeCache& c) {
  // ikon terület törlése: KÖR alakban (kevésbé "harap" bele az ívbe, mint a téglalap)
  const int pad = 2;
  gfx.fillRect(c.iconCx - (c.iconSize/2) - pad, c.iconCy - (c.iconSize/2) - pad, c.iconSize + 2*pad + 1, c.iconSize + 2*pad + 1, c.bg);

  drawCenterIcon(gfx, c.st, c.iconCx, c.iconCy, c.iconSize);
}

static void gauge_full_redraw(M5GFX& gfx, GaugeCache& c, float degStart, const char* timeText) {
  // teljes középső sáv törlése CSAK képernyőváltás/állapotváltás esetén
  gfx.fillRect(0, c.yTop, c.W, (c.yBottom - c.yTop) + 1, c.bg);

  // háttér gyűrű + aktív gyűrű
  fillRingSector(gfx, c.cx, c.cy, c.rOuter, c.rInner, 0.0f, 180.0f, c.baseRing);
  // kontúr (optikai simítás)
  drawRingOutlines(gfx, c.cx, c.cy, c.rOuter, c.rInner, 0.0f, 180.0f, c.baseRing);
  if (degStart < 180.0f) {
    fillRingSector(gfx, c.cx, c.cy, c.rOuter, c.rInner, degStart, 180.0f, c.active);
    drawRingOutlines(gfx, c.cx, c.cy, c.rOuter, c.rInner, degStart, 180.0f, c.active);
    gauge_draw_caps(gfx, c, degStart, c.active);
  }

  // ikon + idő
  gauge_prepare_time_cells(gfx, c, timeText);
  // FONTOS: a szám sávjának háttere (fillRect) ne takarja ki az ikont,
  // ezért előbb a teljes időszöveget rajzoljuk, és csak utána az ikont.
  gauge_draw_time_full(gfx, c, timeText);
  gauge_draw_icon(gfx, c);

  c.degStart = degStart;
  c.valid = true;
}

void ui_gauge_render(M5GFX& gfx,
                     UiGaugeState state,
                     uint32_t remaining_s,
                     uint32_t total_s,
                     UiGaugeLayout* out_layout,
                     const char* override_time_text,
                     uint16_t override_active_color) {
  // ---- számoljuk a layoutot minden híváskor (olcsó), de csak változáskor rajzolunk "sokat"
  GaugeCache cur;
  gauge_compute_layout(gfx, cur);

  // állapot/szín
  cur.bg = TFT_BLACK;
  cur.baseRing = gfx.color565(45, 45, 45);
  cur.isCooldown = (state == UiGaugeState::COOLDOWN);
  const uint16_t defaultActive = cur.isCooldown ? gfx.color565(255, 140, 0) : gfx.color565(0, 210, 0);
  cur.active = (override_active_color != 0) ? override_active_color : defaultActive;
  cur.st = state;
  cur.total_s = (total_s == 0) ? 1 : total_s;

  // idő szöveg + arc frissítés quantize
  char buf[16];
  const char* timeText = nullptr;
  uint32_t remForArc = remaining_s;
  uint32_t totForArc = cur.total_s;

  if (override_time_text) {
    timeText = override_time_text;
  } else if (cur.isCooldown) {
    // 3 órás visszaszámláló: csak HH:MM, perc alapú frissítés
    uint32_t mins = (remaining_s + 59u) / 60u; // ceil -> kijelzett HH:MM-hez igazítva
    uint32_t totMins = (cur.total_s + 59u) / 60u;
    totForArc = totMins * 60u;
    if (totForArc == 0) totForArc = 1;
    // A cache-ben is ez legyen a total, különben a delta/full döntés ugrál.
    cur.total_s = totForArc;

    // COOLDOWN kijelzés mindig HH:MM (nem HH:MM:SS)
    timeText = fmtTime_hhmm_from_minutes(mins, buf, sizeof(buf));
    remForArc = mins * 60u;
  } else {
    // RUNNING/READY stb: a korábbi, bevált formátum
    timeText = fmtTime_default(remaining_s, buf, sizeof(buf));
  }

  // aktív ív kezdőszög
  const float degStart = gauge_degStart_for(remForArc, totForArc);

  // Font/karakter-cellák és a végleges (clampelt) time/icon pozíciók meghatározása.
  // FONTOS: ezt a 'cur' cache-en is lefuttatjuk, különben a need_full összehasonlítás
  // minden ticknél eltérést lát (mert a g_gauge-ben már clampelt értékek vannak), és
  // teljes újrarajzolást csinálna -> villogás.
  gauge_prepare_time_cells(gfx, cur, timeText);

  // ---- cache döntés
  bool need_full = false;
  if (!g_gauge.valid) {
    need_full = true;
  } else {
    // layout változott?
    if (cur.W != g_gauge.W || cur.H != g_gauge.H ||
        cur.yTop != g_gauge.yTop || cur.yBottom != g_gauge.yBottom ||
        cur.cx != g_gauge.cx || cur.cy != g_gauge.cy ||
        cur.rOuter != g_gauge.rOuter || cur.rInner != g_gauge.rInner ||
        cur.iconCx != g_gauge.iconCx || cur.iconCy != g_gauge.iconCy ||
        cur.timeCy != g_gauge.timeCy || cur.iconSize != g_gauge.iconSize) {
      need_full = true;
    }

    // total / cooldown váltás → más szín + más arány → teljes redraw
    if (cur.total_s != g_gauge.total_s) need_full = true;
    if (cur.isCooldown != g_gauge.isCooldown) need_full = true;

    // időszöveg hossza változott → egyszerűbb teljes redraw
    if ((int)strlen(timeText) != g_gauge.timeLen) need_full = true;
  }

  const bool state_changed = (!g_gauge.valid) ? true : (g_gauge.st != state);

  // ---- ha tényleg semmi nem változott, ne nyissunk SPI write-ot (cooldownnál 59/60x ezt kapjuk)
  if (!need_full && !state_changed) {
    const float oldDeg = g_gauge.degStart;
    if (fabsf(degStart - oldDeg) <= 0.0005f && strcmp(g_gauge.timeStr, timeText) == 0) {
      if (out_layout) {
        out_layout->icon_w = g_gauge.iconSize;
        out_layout->icon_h = g_gauge.iconSize;
        out_layout->icon_x = g_gauge.iconCx - g_gauge.iconSize / 2;
        out_layout->icon_y = g_gauge.iconCy - g_gauge.iconSize / 2;
      }
      return;
    }
  }

  // ---- rajzolás (egy SPI tranzakcióban)
  gfx.startWrite();

  // frissítsük a cache layout/state mezőit (még rajzolás előtt)
  g_gauge.W = cur.W; g_gauge.H = cur.H;
  g_gauge.yTop = cur.yTop; g_gauge.yBottom = cur.yBottom;
  g_gauge.cx = cur.cx; g_gauge.cy = cur.cy;
  g_gauge.rOuter = cur.rOuter; g_gauge.rInner = cur.rInner;
  g_gauge.thickness = cur.thickness;
  g_gauge.iconCx = cur.iconCx; g_gauge.iconCy = cur.iconCy;
  g_gauge.timeCy = cur.timeCy;
  g_gauge.iconSize = cur.iconSize;
  g_gauge.bg = cur.bg;
  g_gauge.baseRing = cur.baseRing;
  g_gauge.active = cur.active;
  g_gauge.isCooldown = cur.isCooldown;
  g_gauge.total_s = cur.total_s;

  if (need_full) {
    g_gauge.st = state;
    gauge_full_redraw(gfx, g_gauge, degStart, timeText);
  } else {
    // 1) ív delta
    const float oldDeg = g_gauge.degStart;
    if (fabsf(degStart - oldDeg) > 0.0005f) {
      // Régi jobb oldali cap "aláfestése" az aktuális alapszínnel, hogy ne maradjon ott
      // a lekerekítés nyoma (különösen 0° közelében).
      if (gauge_arc_nonempty(oldDeg)) {
        const uint16_t underRight = (degStart > oldDeg) ? g_gauge.baseRing : g_gauge.active;
        gauge_draw_endcap_clipped(gfx, g_gauge, oldDeg, underRight);
      }

      if (degStart > oldDeg) {
        // zsugorodás: az eltűnő részt baseRing-kel "töröljük"
        fillRingSector(gfx, g_gauge.cx, g_gauge.cy, g_gauge.rOuter, g_gauge.rInner, oldDeg, degStart, g_gauge.baseRing);
        drawRingOutlines(gfx, g_gauge.cx, g_gauge.cy, g_gauge.rOuter, g_gauge.rInner, oldDeg, degStart, g_gauge.baseRing);
      } else {
        // növekedés (ritka)
        fillRingSector(gfx, g_gauge.cx, g_gauge.cy, g_gauge.rOuter, g_gauge.rInner, degStart, oldDeg, g_gauge.active);
        drawRingOutlines(gfx, g_gauge.cx, g_gauge.cy, g_gauge.rOuter, g_gauge.rInner, degStart, oldDeg, g_gauge.active);
      }
      g_gauge.degStart = degStart;

      // Új cap-ek (mindkét vég): 100%-nál is lekerekített, és clip-elt (nem lóg a talpvonal alá)
      if (gauge_arc_nonempty(degStart)) {
        gauge_draw_caps(gfx, g_gauge, degStart, g_gauge.active);
      }
    }

    // 2) ikon (pause/play) – csak ha változott
    if (state_changed) {
      g_gauge.st = state;
      gauge_draw_icon(gfx, g_gauge);
    }

    // 3) idő – csak a változó karakter cellák
    if (g_gauge.timeLen <= 0 || g_gauge.timeStr[0] == 0) {
      gauge_prepare_time_cells(gfx, g_gauge, timeText);
      gauge_draw_time_full(gfx, g_gauge, timeText);
    } else {
      gauge_draw_time_delta(gfx, g_gauge, timeText);
    }
  }

  gfx.endWrite();

  // Touch hitbox visszaadása
  if (out_layout) {
    out_layout->icon_w = g_gauge.iconSize;
    out_layout->icon_h = g_gauge.iconSize;
    out_layout->icon_x = g_gauge.iconCx - g_gauge.iconSize / 2;
    out_layout->icon_y = g_gauge.iconCy - g_gauge.iconSize / 2;
  }
}