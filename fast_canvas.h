#pragma once
// Tampon d'image rapide : n'envoie a l'ecran que les zones qui ont change.
//
// La bibliotheque renvoie les 466x466 pixels a chaque image. Ici l'image est
// decoupee en cases de 32x16 ; une empreinte par case (1,8 Ko de RAM) dit si
// elle a bouge. Les coins hors du rond ne sont jamais envoyes, et une bande est
// renvoyee d'office a chaque image : tout l'ecran est ainsi rafraichi en
// permanence, meme si une case avait ete mal recue.
#include "Arduino_GFX_Library.h"
#pragma GCC push_options
#pragma GCC optimize("O2")

class FastCanvas : public Arduino_Canvas {
public:
  FastCanvas(int16_t w, int16_t h, Arduino_CO5300 *out) : Arduino_Canvas(w, h, out), tft(out) {}
  uint32_t sentPixels = 0;     // pixels de la derniere image envoyee
  uint32_t flushMs = 0;        // duree du dernier envoi

  // Remplissages deux pixels a la fois : tout le dessin en profite.
  void writeFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color) override {
    if (w < 0) { x += w + 1; w = -w; }
    if (y < 0 || y >= SIDE) return;
    if (x < 0) { w += x; x = 0; }
    if (x + w > SIDE) w = SIDE - x;
    if (w > 0 && getFramebuffer()) fill(getFramebuffer() + (int32_t)y * SIDE + x, w, color);
  }
  void writeFillRectPreclipped(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) override {
    uint16_t *row = getFramebuffer();
    if (!row) return;
    row += (int32_t)y * SIDE + x;
    for (; h > 0; h--, row += SIDE) fill(row, w, color);
  }

  void flush(bool force = false) override {
    uint16_t *fb = getFramebuffer();
    if (!fb) return;
    const uint32_t started = millis();
    sentPixels = 0;
    tft->startWrite();
    for (int band = 0; band < BANDS; band++) {
      const int top = band * CELL_H, rows = min(CELL_H, SIDE - top);
      uint32_t sum[COLS];
      for (int c = 0; c < COLS; c++) sum[c] = 0x9E3779B9u;
      for (int r = 0; r < rows; r++) hashRow(reinterpret_cast<const uint32_t *>(fb + (top + r) * SIDE), sum);
      const bool all = force || !ready || band == healing;
      int first = -1, last = -1;
      for (int c = 0; c <= COLS; c++) {
        bool dirty = false;
        if (c < COLS && visible(c, band)) { dirty = all || sum[c] != seen[band][c]; seen[band][c] = sum[c]; }
        // Un trou d'une seule case coute moins cher a envoyer qu'une nouvelle fenetre.
        if (dirty) { if (first < 0) first = c; last = c; }
        else if (first >= 0 && (c == COLS || c - last > 1)) { send(fb, first, last, top, rows); first = -1; }
      }
    }
    tft->endWrite();
    ready = true;
    healing = (healing + 1) % BANDS;
    flushMs = millis() - started;
  }

private:
  static constexpr int SIDE = 466, CELL_W = 32, CELL_H = 16, COLS = 15, BANDS = 30, CHUNK = 1024;
  Arduino_CO5300 *tft;
  static inline uint32_t seen[BANDS][COLS] = {};   // statiques : toujours en RAM interne, plus rapide
  static inline uint16_t line[CHUNK];               // lignes regroupees avant l'envoi
  bool ready = false;
  uint8_t healing = 0;

  static inline void fill(uint16_t *p, int w, uint16_t color) {
    if (w > 0 && (reinterpret_cast<uintptr_t>(p) & 2)) { *p++ = color; w--; }
    uint32_t *q = reinterpret_cast<uint32_t *>(p);
    const uint32_t pair = color | (uint32_t(color) << 16);
    for (; w >= 8; w -= 8, q += 4) { q[0] = pair; q[1] = pair; q[2] = pair; q[3] = pair; }
    for (; w >= 2; w -= 2) *q++ = pair;
    if (w > 0) *reinterpret_cast<uint16_t *>(q) = color;
  }
  static inline void hashRow(const uint32_t *w, uint32_t *sum) {
    for (int c = 0; c < COLS; c++) {
      uint32_t h = sum[c];
      const int words = c < COLS - 1 ? CELL_W / 2 : (SIDE - CELL_W * (COLS - 1)) / 2;
      for (int i = 0; i < words; i++) h = (((h << 7) | (h >> 25)) ^ *w++) * 0x85EBCA6Bu;
      sum[c] = h;
    }
  }
  // La case touche-t-elle le rond de l'ecran ?
  static bool visible(int c, int band) {
    const int x0 = c * CELL_W, y0 = band * CELL_H, x1 = min(SIDE, x0 + CELL_W) - 1, y1 = min(SIDE, y0 + CELL_H) - 1;
    const int dx = x1 < 233 ? 233 - x1 : x0 > 233 ? x0 - 233 : 0, dy = y1 < 233 ? 233 - y1 : y0 > 233 ? y0 - 233 : 0;
    return dx * dx + dy * dy <= 236 * 236;
  }
  void send(uint16_t *fb, int first, int last, int top, int rows) {
    const int x = first * CELL_W, w = min(SIDE, (last + 1) * CELL_W) - x;
    tft->writeAddrWindow(x, top, w, rows);
    int held = 0;
    for (int r = 0; r < rows; r++) {
      if (held + w > CHUNK) { tft->writePixels(line, held); held = 0; }
      memcpy(line + held, fb + (top + r) * SIDE + x, w * 2);
      held += w;
    }
    if (held) tft->writePixels(line, held);
    sentPixels += (uint32_t)w * rows;
  }
};
#pragma GCC pop_options
