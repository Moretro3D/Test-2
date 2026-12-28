#pragma once
#include <stdint.h>

namespace CaptureIdentity {
// Incremented after a verified write so the Box can invalidate its SD index.
extern uint32_t revision;
// Fixed little-endian record: version, dex, shiny, 64-bit ID, checksum.
constexpr unsigned Size = 16;
inline uint32_t checksum(const uint8_t *bytes) {
  uint32_t hash=2166136261u;
  for(unsigned i=0;i<12;i++) hash=(hash^bytes[i])*16777619u;
  return hash;
}
inline void encode(uint8_t (&bytes)[Size],uint64_t id,uint16_t dex,bool shiny, bool additional=false) {
  bytes[0]=additional?2:1; bytes[1]=uint8_t(dex); bytes[2]=uint8_t(dex>>8); bytes[3]=shiny;
  for(unsigned i=0;i<8;i++) bytes[4+i]=uint8_t(id>>(8*i));
  uint32_t sum=checksum(bytes);
  for(unsigned i=0;i<4;i++) bytes[12+i]=uint8_t(sum>>(8*i));
}
inline bool decode(const uint8_t (&bytes)[Size],uint64_t &id,uint16_t &dex,bool &shiny) {
  uint32_t sum=checksum(bytes);
  for(unsigned i=0;i<4;i++) if(bytes[12+i]!=uint8_t(sum>>(8*i))) return false;
  if((bytes[0]!=1 && bytes[0]!=2) || bytes[3]>1) return false;
  dex=uint16_t(bytes[1])|(uint16_t(bytes[2])<<8);
  shiny=bytes[3]!=0;
  id=0;
  for(unsigned i=0;i<8;i++) id|=uint64_t(bytes[4+i])<<(8*i);
  return id && dex>=1 && dex<=386;
}
}
