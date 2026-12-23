#pragma once
#include "battle_sprite_layout.h"

// Pose chaque Pokemon sur sa plateforme de combat : pieds au milieu du sol,
// ombre de contact, vol au-dessus de son ombre, nageurs a demi immerges.
struct BattleStage {
  int cx, cy;        // milieu du dessus de la plateforme
  int maxW, maxH;    // place libre autour, sans toucher les barres de vie
  bool terrain;      // sols naturels : un sol d'eau peut immerger un nageur
};
static const BattleStage STAGE_ENEMY       = {356,162,147,121,true};
static const BattleStage STAGE_PLAYER      = {126,288,182,150,true};
static const BattleStage STAGE_LOCAL_ENEMY = {355,194,147,121,false};
static const BattleStage STAGE_LOCAL_PLAYER= {117,291,182,150,false};

enum BattlePose : uint8_t { PoseStand, PoseHover, PoseSwim };
static inline BattlePose battlePose(int16_t dex) {
  // Especes dont l'image PMD ne touche pas le sol.
  static const int16_t hover[]={
    12,15,41,42,49,81,82,92,93,109,110,142,144,145,146,151,165,166,169,176,187,188,189,
    193,200,201,207,226,227,250,251,267,269,278,279,284,291,292,313,314,329,330,333,337,338,
    344,351,353,354,355,358,362,374,375,380,381,385,386};
  static const int16_t swim[]={
    72,73,87,116,117,118,119,129,130,131,170,171,211,223,230,318,319,320,321,339,340,349,350,
    366,367,368,369,370,382};
  for(int16_t d:hover) if(d==dex) return PoseHover;
  for(int16_t d:swim) if(d==dex) return PoseSwim;
  return PoseStand;
}

// Ellipse douce melangee au sol. `ring` ne garde que le contour (rides d'eau).
static inline void stageEllipse(uint16_t *fb, int fbW, int fbH, int cx, int cy, int rx, int ry,
                                uint16_t color, int strength, bool ring, bool frontOnly=false) {
  if(rx<2 || ry<2) return;
  for(int dy=frontOnly?0:-ry;dy<=ry;dy++) for(int dx=-rx;dx<=rx;dx++) {
    const int x=cx+dx, y=cy+dy;
    if(x<0 || y<0 || x>=fbW || y>=fbH) continue;
    // 1024 = bord de l'ellipse.
    const int d=dx*dx*1024/(rx*rx)+dy*dy*1024/(ry*ry);
    if(d>1024 || (ring && d<620)) continue;
    const int t=ring?strength:d>640?strength*(1024-d)/384:strength;
    uint16_t &out=fb[y*fbW+x];
    const int r=((out>>11)*(32-t)+(color>>11)*t)>>5;
    const int g=(((out>>5)&63)*(32-t)+((color>>5)&63)*t)>>5;
    const int b=((out&31)*(32-t)+(color&31)*t)>>5;
    out=uint16_t(r<<11|g<<5|b);
  }
}

static inline void drawOnStage(uint16_t *fb, int fbW, int fbH, const uint8_t *frame, int stride,
                               SpritePart part, const uint16_t *pal, int16_t dex, int reference,
                               const BattleStage &stage, bool water, bool silhouette, uint16_t ink,
                               const uint8_t *current=nullptr, int frameH=0) {
  // `frame` et `part` (premiere image) fixent taille et position ; `current` est
  // l'image animee a montrer, dessinee entiere pour garder son mouvement.
  auto draw=[&](int x, int y, int h, int zoom) {
    if(!current) { drawSpriteSmooth(fb,fbW,fbH,frame,stride,{part.x,part.y,part.w,h},pal,x,y,zoom,silhouette,ink); return; }
    const int rows=h<part.h?part.y+h:frameH;
    drawSpriteSmooth(fb,fbW,fbH,current,stride,{0,0,stride,rows},pal,x-part.x*zoom/256,y-part.y*zoom/256,zoom,silhouette,ink);
  };
  if(!fb || part.w<1 || part.h<1) return;
  const int zoom=pokemonZoom(dex,part.w,part.h,reference,stage.maxW,stage.maxH,current!=nullptr);
  const int drawW=part.w*zoom/256, drawH=part.h*zoom/256;
  BattlePose pose=battlePose(dex);
  if(pose==PoseSwim && !(water && stage.terrain)) pose=PoseStand;

  // Appui reel : largeur et centre des dernieres lignes de l'image.
  int left=part.w, right=-1;
  const int rows=part.h/8+1;
  for(int r=part.h-rows;r<part.h;r++) for(int c=0;c<part.w;c++)
    if(frame[(part.y+r)*stride+part.x+c]!=0xFF) { if(c<left) left=c; if(c>right) right=c; }
  const int footW=(right-left+1)*zoom/256;
  const int footX=(left+right+1)*zoom/512;
  // Les pieds commandent, sans faire sortir une grande queue de la place libre.
  int x0=stage.cx-(pose==PoseHover?drawW/2:(footX*3+drawW/2)/4);
  const int slack=(stage.maxW-drawW)/2+8;
  if(x0<stage.cx-drawW/2-slack) x0=stage.cx-drawW/2-slack;
  if(x0>stage.cx-drawW/2+slack) x0=stage.cx-drawW/2+slack;

  if(pose==PoseHover) {
    const int rx=drawW*30/100+4;
    stageEllipse(fb,fbW,fbH,stage.cx,stage.cy+4,rx,rx/4+2,0x0000,11,false);
    draw(x0,stage.cy-8-drawH/12-drawH,part.h,zoom);
    return;
  }
  const int centerX=x0+footX;
  if(pose==PoseSwim) {
    const int above=part.h-part.h/8-1;       // bas du corps sous l'eau
    const int line=stage.cy+6+drawW/20, wide=drawW*46/100+6;
    stageEllipse(fb,fbW,fbH,x0+drawW/2,line-2,wide,wide/5+3,0x0210,12,false);
    draw(x0,line-above*zoom/256,above,zoom);
    stageEllipse(fb,fbW,fbH,x0+drawW/2,line-2,wide,wide/5+3,0xDFFF,20,true,true);
    return;
  }
  // Plus l'appui est large, plus l'avant des pieds avance sur le sol.
  const int ground=stage.cy+4+(footW>110?110:footW)/9;
  const int rx=footW*58/100+5>78?78:footW*58/100+5;
  stageEllipse(fb,fbW,fbH,centerX,ground-2,rx,rx/6+3,0x0000,14,false);
  draw(x0,ground-drawH,part.h,zoom);
}
