#pragma once
#include <stdint.h>

// Taille de chaque Pokemon, en % de la taille de reference d'un ecran (100 = un
// Pokemon de 1 m et 13 kg). Genere par tools/make_sprite_sizes.py a partir du
// Pokedex : ne pas modifier a la main, utiliser MANUAL dans cet outil.
// <TAILLES>
static const uint8_t POKEMON_SIZE_PERCENT[386] = {
  92,98,120,93,108,119,86,101,115,84,101,105,87,97,103,75,112,121,84,98,
  74,114,115,131,87,105,90,105,87,96,114,88,99,119,86,115,94,109,80,99,
  104,128,91,100,112,76,108,103,104,71,104,80,115,104,126,95,113,100,137,99,
  109,118,101,128,134,98,116,124,93,109,117,109,115,98,109,124,121,141,116,130,
  87,113,101,120,138,124,131,102,104,76,119,82,79,114,198,111,122,83,124,85,
  109,75,129,81,105,121,119,110,82,105,112,128,108,104,128,91,114,91,111,108,
  113,114,117,114,105,118,115,128,98,184,155,75,80,114,103,103,107,87,105,92,
  110,135,138,164,123,170,110,135,139,133,92,100,120,131,88,104,127,88,106,133,
  107,123,97,125,110,123,94,117,149,91,121,78,75,68,72,96,72,114,97,100,
  124,81,88,103,117,110,70,81,96,99,73,93,117,91,119,106,117,89,131,86,
  96,112,135,90,121,118,115,192,91,114,88,131,95,123,107,87,123,102,110,80,
  108,87,108,104,100,164,124,98,130,140,90,131,106,136,114,105,117,83,100,101,
  116,112,135,132,130,111,127,136,172,146,95,87,111,123,85,110,123,87,101,116,
  92,114,92,105,84,99,111,98,113,81,105,113,87,120,124,76,100,111,127,90,
  103,120,94,105,83,117,118,113,124,85,107,88,94,103,117,111,139,73,111,101,
  114,90,95,94,113,137,94,119,99,127,87,87,95,93,83,87,116,109,144,133,
  207,98,136,98,112,108,102,93,103,136,105,122,89,109,113,147,125,134,89,100,
  98,121,106,122,103,117,96,116,99,160,77,107,84,104,102,125,139,89,127,96,
  100,129,101,120,128,92,135,137,112,103,102,112,142,107,128,143,131,135,135,142,
  160,186,156,184,71,125,
};
// </TAILLES>

static inline uint8_t pokemonSpriteScale(int16_t dex) {
  return dex>=1 && dex<=386 ? POKEMON_SIZE_PERCENT[dex-1] : 100;
}

// Zoom en 1/256 : applique la taille de l'espece a la reference de l'ecran, puis
// reduit si la silhouette visible depasse la place disponible.
static inline int pokemonZoom(int16_t dex, int visibleW, int visibleH, int reference, int maxW, int maxH) {
  int longest=visibleW>visibleH?visibleW:visibleH;
  if(longest<1) return 256;
  int zoom=reference*pokemonSpriteScale(dex)*256/100/longest;
  if(visibleW*zoom>maxW*256) zoom=maxW*256/visibleW;
  if(visibleH*zoom>maxH*256) zoom=maxH*256/visibleH;
  return zoom<64?64:zoom;
}

// Agrandissement a zoom libre. Les pixels restent nets ; seuls ceux a cheval sur
// deux couleurs sont melanges, donc plus de colonnes de largeurs inegales.
// `part` est la zone lue dans l'image, (x0,y0) sa position a l'ecran.
struct SpritePart { int x, y, w, h; };
static inline void drawSpriteZoom(uint16_t *fb, int fbW, int fbH, const uint8_t *frame, int stride,
                                  SpritePart part, const uint16_t *pal, int x0, int y0, int zoom,
                                  bool silhouette, uint16_t ink) {
  if(!fb || zoom<1) return;
  const int drawW=(part.w*zoom+255)/256, drawH=(part.h*zoom+255)/256;
  // Memes calculs pour toutes les lignes : une seule division par colonne.
  static int16_t column[512];
  static uint8_t spill[512];
  const int first=x0<0?-x0:0;
  int last=x0+drawW>fbW?fbW-x0:drawW;
  if(last-first>512) last=first+512;
  for(int dx=first;dx<last;dx++) {
    const int c=dx*256/zoom, edge=(c+1)*zoom;
    const int over=(dx+1)*256>edge?((dx+1)*256-edge)/8:0;
    column[dx-first]=int16_t(c);
    spill[dx-first]=uint8_t(over>32?32:over);
  }
  for(int dy=0;dy<drawH;dy++) {
    const int y=y0+dy;
    if(y<0 || y>=fbH) continue;
    // Texel de depart et part (sur 32) du pixel qui deborde sur le suivant.
    const int r0=dy*256/zoom, edgeY=(r0+1)*zoom;
    int spillY=(dy+1)*256>edgeY?((dy+1)*256-edgeY)/8:0;
    if(spillY>32) spillY=32;
    for(int dx=first;dx<last;dx++) {
      const int c0=column[dx-first], spillX=spill[dx-first];
      uint16_t &out=fb[y*fbW+x0+dx];
      auto texel=[&](int c,int r) -> int {
        if(c>=part.w || r>=part.h) return -1;
        uint8_t index=frame[(part.y+r)*stride+part.x+c];
        return index==0xFF?-1:silhouette?ink:pal[index];
      };
      if(!spillX && !spillY) {
        int color=texel(c0,r0);
        if(color>=0) out=uint16_t(color);
        continue;
      }
      const int weights[4]={(32-spillX)*(32-spillY),spillX*(32-spillY),(32-spillX)*spillY,spillX*spillY};
      int red=0,green=0,blue=0,cover=0;
      for(int i=0;i<4;i++) {
        if(!weights[i]) continue;
        int color=texel(c0+(i&1),r0+(i>>1));
        if(color<0) continue;
        cover+=weights[i];
        red+=(color>>11)*weights[i]; green+=((color>>5)&63)*weights[i]; blue+=(color&31)*weights[i];
      }
      if(!cover) continue;
      const int rest=1024-cover;
      red+=(out>>11)*rest; green+=((out>>5)&63)*rest; blue+=(out&31)*rest;
      out=uint16_t(((red+512)>>10)<<11|((green+512)>>10)<<5|((blue+512)>>10));
    }
  }
}
