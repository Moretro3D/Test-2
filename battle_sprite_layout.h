#pragma once
#include <stdint.h>

// Taille de chaque Pokemon, en % de la taille de reference d'un ecran (100 = un
// Pokemon de 1 m et 13 kg). Genere par tools/make_sprite_sizes.py a partir du
// Pokedex : ne pas modifier a la main, utiliser MANUAL dans cet outil.
// <TAILLES>
static const uint8_t POKEMON_SIZE_PERCENT[386] = {
  86,98,130,86,110,127,78,102,123,69,96,108,71,91,105,60,115,127,69,95,
  59,118,119,146,70,106,84,107,76,95,120,79,99,126,79,120,87,111,71,99,
  99,135,81,96,115,63,110,105,107,63,103,69,117,103,135,90,115,98,150,93,
  110,123,102,134,141,97,123,133,85,106,122,111,122,90,114,135,123,152,120,139,
  73,117,99,125,148,130,141,103,107,63,128,69,69,119,238,113,130,72,130,77,
  114,63,140,71,108,127,125,115,69,106,117,139,111,106,139,80,117,86,115,109,
  118,119,123,119,107,123,121,136,96,218,174,62,67,115,103,104,108,76,107,84,
  114,144,155,210,150,220,111,148,155,144,79,96,122,142,79,104,136,81,108,146,
  101,130,94,132,110,129,85,120,160,84,124,62,61,56,58,86,61,117,90,97,
  130,70,77,103,120,113,57,69,88,95,58,89,121,80,126,107,118,76,142,74,
  85,116,141,82,128,121,119,235,84,119,77,142,91,130,108,80,134,101,111,70,
  111,78,101,105,99,182,132,91,136,152,86,137,104,143,118,102,123,72,96,99,
  121,118,148,146,143,111,135,150,201,167,86,77,112,130,71,111,132,76,100,123,
  85,117,83,100,69,92,113,94,116,70,108,119,76,122,130,61,97,103,131,79,
  102,127,80,97,72,121,117,118,136,76,103,78,89,106,124,115,155,62,116,94,
  117,82,89,89,117,153,88,123,94,134,74,74,92,89,66,77,124,108,155,145,
  255,96,149,97,111,111,99,90,104,147,100,129,73,111,117,161,132,142,74,100,
  92,124,99,131,104,123,92,122,91,188,64,109,73,104,100,130,151,76,132,90,
  96,140,102,125,137,87,141,143,114,96,101,117,151,108,137,159,143,148,148,163,
  189,218,183,218,58,134,
};
// Plus grand cote de la vue de face : les autres vues gardent le meme zoom.
static const uint8_t POKEMON_FRONT_SIDE[386] = {
  21,22,25,22,22,27,18,22,26,19,21,24,19,21,24,17,22,24,22,20,
  17,26,26,30,25,29,19,25,21,19,25,23,24,32,20,26,20,26,18,23,
  25,29,20,26,27,18,24,21,23,22,31,20,25,24,28,24,27,23,30,23,
  27,31,21,30,31,20,25,31,18,25,28,23,23,26,24,24,24,32,22,26,
  19,25,21,23,29,25,25,22,23,20,25,28,24,25,47,25,25,18,28,16,
  19,23,27,21,24,29,25,26,23,32,23,29,24,25,30,21,28,19,24,21,
  21,24,26,26,27,27,25,27,22,55,43,20,19,28,25,24,21,20,23,18,
  24,30,28,63,45,79,24,31,32,28,27,21,30,29,17,19,25,20,24,30,
  32,24,19,26,35,31,23,29,32,22,27,22,19,16,18,23,18,24,23,22,
  22,22,23,25,24,24,22,22,24,25,19,24,23,23,24,26,26,22,27,23,
  18,23,28,19,24,22,29,45,23,24,17,29,22,27,26,19,28,20,24,17,
  23,19,20,26,24,56,31,21,30,25,17,31,22,30,24,24,25,20,28,23,
  25,26,31,31,31,22,25,28,54,59,23,21,26,25,22,26,29,18,21,24,
  21,25,22,27,21,23,31,22,28,19,24,26,21,30,32,16,20,30,31,20,
  21,23,23,31,20,26,31,24,25,17,31,23,21,24,27,24,29,22,23,25,
  25,23,24,18,24,32,23,26,23,26,21,21,24,22,28,20,24,25,29,27,
  60,19,26,21,25,24,26,17,24,32,29,31,29,26,26,29,21,27,22,24,
  25,31,25,24,22,24,24,24,22,43,17,23,18,22,25,32,31,19,30,21,
  22,28,18,24,27,23,32,25,26,20,23,24,52,21,31,35,32,31,31,42,
  51,63,40,63,22,32,
};
// </TAILLES>

static inline uint8_t pokemonSpriteScale(int16_t dex) {
  return dex>=1 && dex<=386 ? POKEMON_SIZE_PERCENT[dex-1] : 100;
}

// Zoom en 1/256 : applique la taille de l'espece a la reference de l'ecran, puis
// reduit si la silhouette visible depasse la place disponible.
static inline int pokemonZoom(int16_t dex, int visibleW, int visibleH, int reference, int maxW, int maxH,
                              bool otherView=false) {
  int longest=visibleW>visibleH?visibleW:visibleH;
  if(otherView && dex>=1 && dex<=386) longest=POKEMON_FRONT_SIDE[dex-1];
  if(longest<1) return 256;
  int zoom=reference*pokemonSpriteScale(dex)*256/100/longest;
  if(visibleW*zoom>maxW*256) zoom=maxW*256/visibleW;
  if(visibleH*zoom>maxH*256) zoom=maxH*256/visibleH;
  return zoom<64?64:zoom;
}

// Zoom entier (x2, x3...) borne entre `low` et `high` : hors combat, tous les
// pixels gardent presque la meme taille et les proportions d'origine du dessin.
static inline int pokemonPixelZoom(int16_t dex, int visibleW, int visibleH, int reference,
                                   int maxW, int maxH, int low, int high) {
  const int longest=visibleW>visibleH?visibleW:visibleH;
  if(longest<1) return low*256;
  int factor=(reference*pokemonSpriteScale(dex)/longest+50)/100;
  if(factor<low) factor=low;
  if(factor>high) factor=high;
  while(factor>1 && (visibleW*factor>maxW || visibleH*factor>maxH)) factor--;
  return factor*256;
}

// Taille unique hors combat : fiche, accueil, fenetre de la Boite, Pokedex et
// mini-jeu montrent toujours un Pokemon exactement a la meme taille. Pixels x3
// pour tous : en x2 ils paraissent flous sur l'ecran. Seuls les geants qui ne
// tiennent pas dans la fiche restent en x2.
static inline int pokemonCardZoom(int16_t dex, int visibleW, int visibleH) {
  return pokemonPixelZoom(dex,visibleW,visibleH,80,196,132,3,3);
}

// Agrandissement au plus proche voisin : aucune couleur n'est melangee.
// `part` est la zone lue dans l'image, (x0,y0) sa position a l'ecran.
struct SpritePart { int x, y, w, h; };
static inline void drawSpriteZoom(uint16_t *fb, int fbW, int fbH, const uint8_t *frame, int stride,
                                  SpritePart part, const uint16_t *pal, int x0, int y0, int zoom,
                                  bool silhouette, uint16_t ink) {
  if(!fb || zoom<1) return;
  const int drawW=part.w*zoom/256, drawH=part.h*zoom/256;
  // Une seule division par colonne, partagee par toutes les lignes.
  static int16_t column[512];
  const int first=x0<0?-x0:0;
  int last=x0+drawW>fbW?fbW-x0:drawW;
  if(last-first>512) last=first+512;
  for(int dx=first;dx<last;dx++) column[dx-first]=int16_t(part.x+dx*256/zoom);
  for(int dy=0;dy<drawH;dy++) {
    const int y=y0+dy;
    if(y<0 || y>=fbH) continue;
    const uint8_t *row=frame+(part.y+dy*256/zoom)*stride;
    uint16_t *out=fb+y*fbW+x0;
    for(int dx=first;dx<last;dx++) {
      const uint8_t index=row[column[dx-first]];
      if(index!=0xFF) out[dx]=silhouette?ink:pal[index];
    }
  }
}

// Combat : zoom libre, seuls les pixels a cheval sur deux couleurs sont melanges.
static inline void drawSpriteSmooth(uint16_t *fb, int fbW, int fbH, const uint8_t *frame, int stride,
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
