#pragma once
#include <SD_MMC.h>
#include "sdmon.h"

// Decors lus sur la microSD (tools/pack_scene_art.py) puis gardes en PSRAM : une
// image par famille, relue seulement quand on en change.
enum SceneKind : uint8_t { SceneBiome, SceneHabitat, SceneBox, SceneThumbs, SceneGym, SceneFoe, SceneOwn, SceneMap, SceneHome, SceneRegion, SceneKinds };
struct SceneArt {
  const uint16_t *pal=nullptr;
  const uint8_t *data=nullptr;
  uint32_t size=0;
  uint16_t colors=0;
  explicit operator bool() const { return data!=nullptr; }
};

// Renvoie une image vide si la carte est absente ou pas a jour : chaque ecran a
// un dessin de secours. Nouvel essai au plus toutes les trois secondes.
inline SceneArt sceneArt(SceneKind kind, uint8_t index, bool release=false) {
  static const char *const names[SceneKinds]={"biome","habitat","box","thumbs","gym","foe","own","map","home","region"};
  struct Slot { int16_t index=-1; uint8_t *blob=nullptr; uint32_t failedAt=0; SceneArt art; };
  static Slot slots[SceneKinds];
  Slot &slot=slots[kind];
  if(release) { if(slot.blob) free(slot.blob); slot=Slot(); return slot.art; }
  if(slot.index==index && (slot.blob || millis()-slot.failedAt<3000UL)) return slot.art;
  if(slot.blob) free(slot.blob);
  slot.blob=nullptr; slot.art=SceneArt(); slot.index=index; slot.failedAt=millis();
  if(!sdReady) return slot.art;
  char path[44];
  snprintf(path,sizeof(path),"/backgrounds/scene_%s_%u.art",names[kind],unsigned(index));
  File f=SD_MMC.open(path,FILE_READ);
  uint8_t head[10];
  if(!f || f.read(head,sizeof(head))!=sizeof(head) || memcmp(head,"PTC1",4)) return slot.art;
  const uint16_t colors=head[4]|(head[5]<<8);
  const uint32_t size=head[6]|(uint32_t(head[7])<<8)|(uint32_t(head[8])<<16)|(uint32_t(head[9])<<24);
  if(!colors || colors>256 || !size || size>200000UL || f.size()!=sizeof(head)+colors*2UL+size) return slot.art;
  const uint32_t bytes=colors*2UL+size;
  uint8_t *blob=static_cast<uint8_t*>(ps_malloc(bytes));
  if(!blob) return slot.art;
  if(f.read(blob,bytes)!=bytes) { free(blob); return slot.art; }
  slot.blob=blob;
  slot.art.pal=reinterpret_cast<const uint16_t*>(blob);
  slot.art.data=blob+colors*2UL;
  slot.art.size=size; slot.art.colors=colors;
  return slot.art;
}
inline void sceneArtFree(SceneKind kind) { sceneArt(kind,0,true); }
