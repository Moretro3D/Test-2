#pragma once
// Animation de demarrage : la Poke Ball roule dans la foret, s'agite, puis
// s'ouvre sur la page de marque. Dessine directement dans un framebuffer
// RGB565 466x466, sans dependance Arduino : le rendu se teste aussi sur PC.
#include <math.h>
#include <stdint.h>
#include <string.h>

namespace BootAnim {
constexpr int SIDE=466, CENTER=233;
constexpr int GRID=2, RADIUS=72;              // pixels de 2x2, comme la foret
constexpr int CELLS=RADIUS/GRID;              // rayon de la balle en pixels de grille
constexpr uint32_t ROLL_MS=1050, SHAKE_MS=520, FLASH_MS=180, OPEN_MS=800;
constexpr uint32_t TOTAL_MS=ROLL_MS+SHAKE_MS+FLASH_MS+OPEN_MS;

inline uint16_t mix(uint16_t a, uint16_t b, int t) {  // t : 0 = a, 32 = b
  int r=((a>>11)*(32-t)+(b>>11)*t)>>5;
  int g=(((a>>5)&63)*(32-t)+((b>>5)&63)*t)>>5;
  int bl=((a&31)*(32-t)+(b&31)*t)>>5;
  return uint16_t(r<<11|g<<5|bl);
}
inline float clamp01(float v) { return v<0?0:v>1?1:v; }

inline void disc(uint16_t *fb, int cx, int cy, int rx, int ry, uint16_t color, int opacity=32) {
  if(rx<=0 || ry<=0) return;
  for(int dy=-ry;dy<=ry;dy++) {
    int y=cy+dy;
    if(y<0 || y>=SIDE) continue;
    int half=int(rx*sqrtf(1.0f-float(dy*dy)/float(ry*ry)));
    int from=cx-half<0?0:cx-half, to=cx+half>=SIDE?SIDE-1:cx+half;
    for(int x=from;x<=to;x++) fb[y*SIDE+x]=mix(fb[y*SIDE+x],color,opacity);
  }
}

inline void overlay(uint16_t *fb, const uint16_t *pixels, const uint8_t *alpha,
                    int w, int h, int left, int top) {
  for(int y=0;y<h;y++) for(int x=0;x<w;x++) {
    int at=(top+y)*SIDE+left+x, from=y*w+x;
    if(alpha[from]) fb[at]=mix(fb[at],pixels[from],alpha[from]);
  }
}

inline uint16_t rgb(int r, int g, int b) { return uint16_t((r>>3)<<11|(g>>2)<<5|b>>3); }
inline void cell(uint16_t *fb, int x, int y, uint16_t color, int opacity=32) {
  for(int j=0;j<GRID;j++) for(int i=0;i<GRID;i++) {
    const int xx=x+i, yy=y+j;
    if(xx<0 || yy<0 || xx>=SIDE || yy>=SIDE) continue;
    uint16_t &p=fb[yy*SIDE+xx]; p=opacity>=32?color:mix(p,color,opacity);
  }
}
// Ombre au sol en deux tons, sur la meme grille que la balle.
inline void shadow(uint16_t *fb, float cx, int cy, int rx, int opacity) {
  const int ox=int(cx)/GRID*GRID, a=rx/GRID, b=a/5;
  for(int y=-b;y<=b;y++) for(int x=-a;x<=a;x++) {
    const float d=float(x*x)/float(a*a)+float(y*y)/float(b*b);
    if(d<=1.0f) cell(fb,ox+x*GRID,cy+y*GRID,rgb(4,16,24),d<0.55f?opacity:opacity/2);
  }
}

// Image indexee posee sur la grille ; l'indice 0 est transparent.
inline void sprite(uint16_t *fb, const uint8_t *pixels, const uint16_t *colors, int w, int h, int left, int top) {
  for(int y=0;y<h;y++) for(int x=0;x<w;x++)
    if(const uint8_t c=pixels[y*w+x]) cell(fb,(left+x)*GRID,(top+y)*GRID,colors[c]);
}

enum Part : uint8_t { Whole, Top, Bottom };
// Poke Ball calculee pixel par pixel : la forme tourne avec l'angle, mais la
// lumiere reste en haut a gauche et la grille ne bouge jamais. Aucun pixel
// deforme, quel que soit l'angle. glow (0..1) allume le bouton.
inline void ball(uint16_t *fb, float cx, float cy, float angle, Part part, float glow=0) {
  static const uint16_t red[7]={rgb(88,8,32),rgb(136,12,36),rgb(184,20,40),rgb(220,36,44),rgb(240,64,56),rgb(252,104,84),rgb(255,152,124)};
  static const uint16_t white[7]={rgb(84,92,132),rgb(124,136,172),rgb(168,180,208),rgb(204,212,232),rgb(228,236,246),rgb(244,248,252),rgb(255,255,255)};
  static const uint16_t dark[7]={rgb(12,12,24),rgb(16,18,32),rgb(24,26,42),rgb(34,38,56),rgb(48,54,76),rgb(68,76,102),rgb(100,110,140)};
  const float c=cosf(angle), s=sinf(angle), R=CELLS;
  const int ox=int(floorf(cx/GRID+0.5f))*GRID, oy=int(floorf(cy/GRID+0.5f))*GRID;
  for(int j=-CELLS;j<CELLS;j++) for(int i=-CELLS;i<CELLS;i++) {
    const float x=i+0.5f, y=j+0.5f, d2=x*x+y*y;
    if(d2>(R-0.2f)*(R-0.2f)) continue;
    const float d=sqrtf(d2), u=x*c+y*s, v=y*c-x*s;       // u, v : repere de la balle
    const float hub=sqrtf(u*u+v*v);
    const bool button=hub<10.6f, low=button || v>=-2.6f; // le bouton reste avec la coque basse
    if(part==Top && low) continue;
    if(part==Bottom && !low) continue;
    // Eclairage d'une sphere, plus un leger reflet du sol en bas a droite.
    const float nx=x/R, ny=y/R, nz=sqrtf(1.0f-d2/(R*R));
    float light=-0.46f*nx-0.58f*ny+0.67f*nz;
    const float bounce=0.62f*nx+0.70f*ny;
    if(bounce>0.66f && d<R-2.4f) light+=(bounce-0.66f)*1.5f;
    if(v>=2.6f && !button) light+=0.24f;                 // la coque blanche renvoie plus de lumiere
    int tone=light<0.02f?0:light<0.22f?1:light<0.44f?2:light<0.70f?3:light<0.88f?4:5;
    uint16_t color;
    if(button) {
      if(hub>8.0f) color=dark[tone<3?0:tone-2];                         // couronne noire
      else if(hub>6.9f) color=y+x<0?rgb(236,242,250):rgb(120,130,164);  // anneau metal
      else if(hub>5.8f) color=y+x<0?rgb(136,146,178):rgb(212,220,236);  // creux de l'anneau
      else {
        color=x+y<-3.2f?white[6]:x+y<2.2f?white[5]:white[3];
        if(glow>0) color=mix(color,hub<3.4f?rgb(255,250,210):rgb(255,72,72),int(32*glow));
      }
    } else if(v>-2.6f && v<2.6f) {
      color=dark[tone<2?0:tone-1];
      if(v<-1.5f && tone>=3) color=dark[tone];                          // arete eclairee
    } else {
      const uint16_t *ramp=v<0?red:white;
      if((v<0 && v>-3.7f) || (v>0 && v<3.7f)) tone=tone>1?tone-1:0;     // creux le long de la bande
      color=ramp[tone];
      // Reflets fixes a l'ecran : une grande tache, un petit eclat.
      const float hx=(x+13.5f)*0.77f+(y+17.0f)*-0.64f, hy=(x+13.5f)*0.64f+(y+17.0f)*0.77f;
      const float h=hx*hx/42.0f+hy*hy/13.0f;
      if(h<0.42f) color=rgb(255,255,255);
      else if(h<1.0f) color=v<0?mix(red[6],0xFFFF,14):white[6];
      const float ex=x+22.5f, ey=y+7.5f;
      if(ex*ex+ey*ey<2.7f) color=v<0?mix(red[6],0xFFFF,18):white[6];
    }
    if(d>R-1.55f) color=v<-2.6f?rgb(52,4,24):v<2.6f?rgb(8,8,18):rgb(44,48,84);  // contour teinte
    cell(fb,ox+i*GRID,oy+j*GRID,color);
  }
}

// Page de marque visible dans un cercle qui grandit, borde d'un halo.
inline void reveal(uint16_t *fb, const uint16_t *page, int radius, int white) {
  const int outer=radius+12;
  for(int y=0;y<SIDE;y++) {
    int dy=(y&~1)-CENTER, left=outer*outer-dy*dy;
    if(left<0) continue;
    int half=int(sqrtf(float(left)));
    int from=CENTER-half<0?0:CENTER-half, to=CENTER+half>=SIDE?SIDE-1:CENTER+half;
    for(int x=from;x<=to;x++) {
      int dx=(x&~1)-CENTER, d2=dx*dx+dy*dy, at=y*SIDE+x;
      if(d2>(radius+6)*(radius+6)) fb[at]=0x369B;       // cyan
      else if(d2>radius*radius) fb[at]=0xFFFF;
      else fb[at]=white?mix(page[at],0xFFFF,white):page[at];
    }
  }
}

inline void frame(uint16_t *fb, const uint16_t *page, const uint16_t *scene, uint32_t ms) {
  if(ms>=TOTAL_MS) { memcpy(fb,page,size_t(SIDE)*SIDE*2); return; }
  memcpy(fb,scene,size_t(SIDE)*SIDE*2);
  const uint16_t blades[2]={0xBFE8,0x2C44};      // brins d'herbe souleves
  const int ground=CENTER+RADIUS;
  if(ms<ROLL_MS) {
    // Freinage avec un leger depassement ; l'angle suit exactement la distance.
    float t=float(ms)/ROLL_MS-1.0f;
    float x=-RADIUS-10+(CENTER+RADIUS+10)*(1.0f+2.1f*t*t*t+1.1f*t*t);
    shadow(fb,x,ground+4,60,17);
    float speed=clamp01(-t*1.6f-0.35f);
    for(int i=0;i<6;i++) {
      int size=int(speed*(10-i)+0.5f)&~1;
      int px=(int(x)-52-i*17)&~1, py=(ground-4-((i*9+int(ms/58)*7)%26))&~1;
      for(int yy=py;yy<py+size;yy++) for(int xx=px;xx<px+size;xx++)
        if(xx>=0 && xx<SIDE && yy>=0 && yy<SIDE) fb[yy*SIDE+xx]=blades[i&1];
    }
    ball(fb,x,CENTER,(x-CENTER)/RADIUS,Whole);
    return;
  }
  ms-=ROLL_MS;
  if(ms<SHAKE_MS+FLASH_MS) {
    float t=clamp01(float(ms)/SHAKE_MS);
    float angle=0.24f*sinf(t*12.566f)*(1.0f-t*0.35f);
    shadow(fb,CENTER,ground+4,60,17);
    // Le bouton clignote pendant la secousse, puis reste allume avant l'eclair.
    const float pulse=ms>=SHAKE_MS?1.0f:clamp01(0.5f-0.62f*cosf(t*12.566f));
    ball(fb,CENTER+angle*RADIUS*0.5f,CENTER,angle,Whole,pulse);
    if(ms>=SHAKE_MS) {
      float glow=float(ms-SHAKE_MS)/FLASH_MS;
      disc(fb,CENTER,CENTER,int(14+34*glow),int(14+34*glow),0x369B);
      disc(fb,CENTER,CENTER,int(8+34*glow),int(8+34*glow),0xFFFF);
    }
    return;
  }
  ms-=SHAKE_MS+FLASH_MS;
  float t=float(ms)/OPEN_MS, ease=t*t*(3.0f-2.0f*t);
  reveal(fb,page,int(40+ease*205),int(32*clamp01(1.0f-t*1.7f)));
  float gap=ease*(CENTER+RADIUS+12);
  ball(fb,CENTER,CENTER-gap,-0.5f*ease,Top);
  ball(fb,CENTER,CENTER+gap,0.3f*ease,Bottom,1.0f-ease);
}
}  // namespace BootAnim
