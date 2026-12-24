#pragma once
// Decompression « deflate » brute, sans allocation ni dependance. Toutes les
// ecritures et lectures sont bornees ; renvoie false si les donnees sont abimees.
#include <stdint.h>
#include <string.h>
namespace MiniInflate {
struct In { const uint8_t *p; uint32_t size, pos; uint32_t bits; uint8_t count; bool bad; };
struct Codes { uint16_t count[16], symbol[288]; };
static inline uint32_t take(In &s, int need) {
  while (s.count < need) {
    if (s.pos >= s.size) { s.bad = true; return 0; }
    s.bits |= uint32_t(s.p[s.pos++]) << s.count; s.count += 8;
  }
  const uint32_t v = need ? s.bits & ((1UL << need) - 1) : 0;
  s.bits >>= need; s.count -= need;
  return v;
}
static inline void build(Codes &h, const uint8_t *len, int n) {
  uint16_t at[16]; memset(h.count, 0, sizeof(h.count));
  for (int i = 0; i < n; i++) h.count[len[i]]++;
  at[1] = 0;
  for (int i = 1; i < 15; i++) at[i + 1] = at[i] + h.count[i];
  for (int i = 0; i < n; i++) if (len[i]) h.symbol[at[len[i]]++] = i;
  h.count[0] = 0;
}
static inline int decode(In &s, const Codes &h) {
  int code = 0, first = 0, index = 0;
  for (int l = 1; l <= 15; l++) {
    code |= take(s, 1); if (s.bad) return -1;
    const int c = h.count[l];
    if (code - c < first) return h.symbol[index + (code - first)];
    index += c; first = (first + c) << 1; code <<= 1;
  }
  s.bad = true; return -1;
}
static bool inflate(const uint8_t *src, uint32_t size, uint8_t *out, uint32_t outSize) {
  static const uint16_t LB[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
  static const uint8_t LE[29] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
  static const uint16_t DB[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
  static const uint8_t ORDER[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
  static Codes lit, dist;  // hors de la pile : la tache d'affichage en a peu
  In s = { src, size, 0, 0, 0, false };
  uint32_t n = 0; bool last = false;
  while (!last) {
    last = take(s, 1); const int type = take(s, 2);
    uint8_t len[320] = {0};
    if (s.bad || type == 0 || type == 3) return false;  // notre outil n'en produit pas
    if (type == 1) {
      for (int i = 0; i < 288; i++) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
      build(lit, len, 288); memset(len, 5, 30); build(dist, len, 30);
    } else {
      const int nl = take(s, 5) + 257, nd = take(s, 5) + 1, nc = take(s, 4) + 4;
      if (s.bad || nl > 286 || nd > 30) return false;
      for (int i = 0; i < nc; i++) len[ORDER[i]] = take(s, 3);
      build(lit, len, 19); memset(len, 0, sizeof(len));
      for (int i = 0; i < nl + nd;) {
        const int sym = decode(s, lit);
        if (sym < 0) return false;
        if (sym < 16) { len[i++] = sym; continue; }
        uint8_t v = 0; int r;
        if (sym == 16) { if (!i) return false; v = len[i - 1]; r = 3 + take(s, 2); }
        else r = sym == 17 ? 3 + take(s, 3) : 11 + take(s, 7);
        if (i + r > nl + nd) return false;
        while (r--) len[i++] = v;
      }
      build(lit, len, nl); build(dist, len + nl, nd);
    }
    for (;;) {
      int sym = decode(s, lit);
      if (sym < 0) return false;
      if (sym < 256) { if (n >= outSize) return false; out[n++] = sym; continue; }
      if (sym == 256) break;
      sym -= 257; if (sym >= 29) return false;
      uint32_t l = LB[sym] + take(s, LE[sym]);
      const int d = decode(s, dist); if (d < 0 || d >= 30) return false;
      const uint32_t back = DB[d] + take(s, d < 4 ? 0 : (d >> 1) - 1);
      if (s.bad || back > n || n + l > outSize) return false;
      while (l--) { out[n] = out[n - back]; n++; }
    }
  }
  return n == outSize;
}
}
