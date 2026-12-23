#pragma once
// Animation de demarrage : la Poke Ball roule dans la foret, s'agite, puis
// s'ouvre sur la page de marque. Dessine directement dans un framebuffer
// RGB565 466x466, sans dependance Arduino : le rendu se teste aussi sur PC.
#include <math.h>
#include <stdint.h>
#include <string.h>

namespace BootAnim {
constexpr int SIDE=466, CENTER=233;
constexpr int ZOOM=4, RADIUS=70;              // sprite 34x35 utile, agrandi x4
constexpr float SPRITE_CX=17.0f, SPRITE_CY=18.5f;
constexpr int SEAM=24;                        // premiere ligne de la coque basse
constexpr uint16_t KEY=0x0410;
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

enum Part : uint8_t { Whole, Top, Bottom };
// Le bouton central reste attache a la coque basse a l'ouverture.
inline bool inPart(int sx, int sy, Part part) {
  if(part==Whole) return true;
  bool bottom=sy>=SEAM || (sy>=19 && sx>=14 && sx<=18) || (sy>=21 && sx>=12 && sx<=20);
  return bottom==(part==Bottom);
}
inline void ball(uint16_t *fb, const uint16_t *sprite, int spriteW, int spriteH,
                 float cx, float cy, float angle, Part part) {
  const float c=cosf(angle)/ZOOM, s=sinf(angle)/ZOOM;
  const int reach=RADIUS+6;
  for(int y=int(cy)-reach;y<=int(cy)+reach;y++) {
    if(y<0 || y>=SIDE) continue;
    for(int x=int(cx)-reach;x<=int(cx)+reach;x++) {
      if(x<0 || x>=SIDE) continue;
      float dx=x-cx, dy=y-cy;
      int sx=int(floorf(dx*c+dy*s+SPRITE_CX)), sy=int(floorf(dy*c-dx*s+SPRITE_CY));
      if(sx<0 || sy<0 || sx>=spriteW || sy>=spriteH || !inPart(sx,sy,part)) continue;
      uint16_t color=sprite[sy*spriteW+sx];
      if(color!=KEY) fb[y*SIDE+x]=color;
    }
  }
}

// Page de marque visible dans un cercle qui grandit, borde d'un halo.
inline void reveal(uint16_t *fb, const uint16_t *page, int radius, int white) {
  const int outer=radius+12;
  for(int y=0;y<SIDE;y++) {
    int dy=y-CENTER, left=outer*outer-dy*dy;
    if(left<0) continue;
    int half=int(sqrtf(float(left)));
    int from=CENTER-half<0?0:CENTER-half, to=CENTER+half>=SIDE?SIDE-1:CENTER+half;
    for(int x=from;x<=to;x++) {
      int dx=x-CENTER, d2=dx*dx+dy*dy, at=y*SIDE+x;
      if(d2>(radius+6)*(radius+6)) fb[at]=0x369B;       // cyan
      else if(d2>radius*radius) fb[at]=0xFFFF;
      else fb[at]=white?mix(page[at],0xFFFF,white):page[at];
    }
  }
}

inline void frame(uint16_t *fb, const uint16_t *page, const uint16_t *scene, const uint16_t *sprite,
                  int spriteW, int spriteH, uint32_t ms) {
  if(ms>=TOTAL_MS) { memcpy(fb,page,size_t(SIDE)*SIDE*2); return; }
  memcpy(fb,scene,size_t(SIDE)*SIDE*2);
  const uint16_t blades[2]={0xBFE8,0x2C44};      // brins d'herbe souleves
  const int ground=CENTER+RADIUS;
  if(ms<ROLL_MS) {
    // Freinage avec un leger depassement ; l'angle suit exactement la distance.
    float t=float(ms)/ROLL_MS-1.0f;
    float x=-RADIUS-10+(CENTER+RADIUS+10)*(1.0f+2.1f*t*t*t+1.1f*t*t);
    disc(fb,int(x),ground+4,58,9,0x0000,15);
    float speed=clamp01(-t*1.6f-0.35f);
    for(int i=0;i<6;i++) {
      int size=int(speed*(10-i)+0.5f);
      int px=int(x)-52-i*17, py=ground-4-((i*9+int(ms/58)*7)%26);
      for(int yy=py;yy<py+size;yy++) for(int xx=px;xx<px+size;xx++)
        if(xx>=0 && xx<SIDE && yy>=0 && yy<SIDE) fb[yy*SIDE+xx]=blades[i&1];
    }
    ball(fb,sprite,spriteW,spriteH,x,CENTER,(x-CENTER)/RADIUS,Whole);
    return;
  }
  ms-=ROLL_MS;
  if(ms<SHAKE_MS+FLASH_MS) {
    float t=clamp01(float(ms)/SHAKE_MS);
    float angle=0.24f*sinf(t*12.566f)*(1.0f-t*0.35f);
    disc(fb,CENTER,ground+4,58,9,0x0000,15);
    ball(fb,sprite,spriteW,spriteH,CENTER+angle*RADIUS*0.5f,CENTER,angle,Whole);
    if(ms>=SHAKE_MS) {
      float glow=float(ms-SHAKE_MS)/FLASH_MS;
      disc(fb,CENTER,CENTER+16,int(14+34*glow),int(14+34*glow),0x369B);
      disc(fb,CENTER,CENTER+16,int(8+34*glow),int(8+34*glow),0xFFFF);
    }
    return;
  }
  ms-=SHAKE_MS+FLASH_MS;
  float t=float(ms)/OPEN_MS, ease=t*t*(3.0f-2.0f*t);
  reveal(fb,page,int(40+ease*205),int(32*clamp01(1.0f-t*1.7f)));
  float gap=ease*(CENTER+RADIUS+12);
  ball(fb,sprite,spriteW,spriteH,CENTER,CENTER-gap,-0.5f*ease,Top);
  ball(fb,sprite,spriteW,spriteH,CENTER,CENTER+gap,0.3f*ease,Bottom);
}
}  // namespace BootAnim
