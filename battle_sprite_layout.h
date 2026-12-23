#pragma once
#include <stdint.h>

// Taille de chaque Pokemon, en % de la taille de reference d'un ecran (100 = un
// Pokemon de 1 m et 13 kg). Genere par tools/make_sprite_sizes.py a partir du
// Pokedex : ne pas modifier a la main, utiliser MANUAL dans cet outil.
// <TAILLES>
static const uint8_t POKEMON_SIZE_PERCENT[386] = {
  86,98,120,87,108,119,79,101,115,70,96,105,73,91,103,61,112,121,71,96,
  61,114,115,131,71,105,85,105,78,95,114,80,99,119,80,115,88,109,72,99,
  100,128,82,96,112,65,108,103,104,63,103,70,115,103,126,91,113,98,137,94,
  109,118,101,128,134,97,116,124,86,107,117,109,115,91,109,124,121,141,116,130,
  74,113,99,120,138,124,131,102,104,64,119,71,70,114,198,111,122,74,124,78,
  109,64,129,72,105,121,119,110,71,105,112,128,108,104,128,81,114,86,111,108,
  113,114,117,114,105,118,115,128,96,184,155,63,69,114,103,103,107,77,105,85,
  110,135,138,164,123,170,110,135,139,133,81,97,120,131,81,104,127,82,106,133,
  101,123,95,125,110,123,86,117,149,85,121,64,62,56,59,87,61,114,91,97,
  124,71,78,103,117,110,57,70,89,96,60,89,117,81,119,106,117,78,131,76,
  86,112,135,83,121,118,115,192,85,114,78,131,92,123,107,81,123,102,110,71,
  108,79,102,104,99,164,124,92,130,140,87,131,104,136,114,103,117,73,97,99,
  116,112,135,132,130,111,127,136,172,146,87,78,111,123,73,110,123,78,100,116,
  86,114,85,101,71,93,111,94,113,71,105,113,78,120,124,63,98,104,127,80,
  102,120,82,98,73,117,117,113,124,77,104,79,90,103,117,111,139,62,111,95,
  114,83,90,90,113,137,89,119,95,127,76,76,92,89,68,79,116,108,144,133,
  207,96,136,97,111,108,100,90,103,136,100,122,74,109,113,147,125,134,76,100,
  93,121,100,122,103,117,92,116,92,160,64,107,75,104,101,125,139,77,127,91,
  97,129,101,120,128,88,135,137,112,97,101,112,142,107,128,143,131,135,135,142,
  160,186,156,184,58,125,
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
