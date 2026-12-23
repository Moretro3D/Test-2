#pragma once
#ifdef POKETAMA_LOCAL_PLAY
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_system.h>
#include <Preferences.h>
#include <atomic>
#include <cstring>
#include "pet.h"

namespace LocalLink {
inline bool open=false, ready=false;
inline std::atomic<bool> heard{false};
inline uint32_t lastSend=0,lastPeer=0;
inline bool seen=false;
inline constexpr uint8_t hello[]={0x50,0x54,0x4c,0x4b,1};
struct HelloPacket { uint8_t prefix[5]; char name[16]; };
inline HelloPacket announcement{{0x50,0x54,0x4c,0x4b,2},{}};
inline char scanName[16]{}, seenName[16]{};
inline void loadDeviceName() {
  const uint64_t chip=ESP.getEfuseMac();
  char name[16];
  snprintf(name,sizeof(name),"PT-%04lX%08lX",
           (unsigned long)((chip>>32)&0xffffu),(unsigned long)(chip&0xffffffffu));
  Preferences settings;
  if(settings.begin("pt-local",false)) {
    char saved[16]{};
    if(settings.getString("device",saved,sizeof(saved)) && strcmp(saved,name)==0)
      memcpy(name,saved,sizeof(name));
    else settings.putString("device",name);
    settings.end();
  }
  memcpy(announcement.name,name,sizeof(name));
}
inline constexpr uint8_t broadcast[]={255,255,255,255,255,255};
struct DuelPacket {
  uint32_t magic, id, target;
  uint16_t dex, move;
  uint8_t level, shiny, consent, reserved;
  uint64_t captureId;
  StoredPetProfile profile;
  uint8_t receipt;
};
static_assert(sizeof(DuelPacket)<=250,"ESP-NOW packet too large");
inline constexpr uint32_t duelMagic=0x354C4450;
inline bool peerReceived=false;
enum Move : uint8_t { Attack, Heal, Dodge, Miss };
inline portMUX_TYPE inboxLock=portMUX_INITIALIZER_UNLOCKED;
inline DuelPacket inbox{}, peerDuel{}, own{};
inline bool pending=false, duel=false, joined=false, lost=false;
inline uint8_t scanMac[6]{}, seenMac[6]{}, pinnedMac[6]{};
inline bool pinned=false;
inline bool selectSeenPeer() {
  if(!seen || millis()-lastPeer>=3500) return false;
  portENTER_CRITICAL(&inboxLock);
  std::memcpy(pinnedMac,seenMac,6);
  pinned=true; pending=false;
  portEXIT_CRITICAL(&inboxLock);
  return true;
}
inline uint16_t turn=1, myHp=0, theirHp=0;
inline uint8_t myHeals=2,theirHeals=2;
inline bool myDodge=false,theirDodge=false;
inline Move lastAction=Attack;
inline uint32_t actionAt=0, duelLast=0;
inline constexpr uint32_t exchangeCheckMs=2000, exchangePacketGapMs=1100;
inline bool exchangeChecking=false;
inline uint32_t exchangeCheckStart=0, exchangeCheckLast=0;
inline uint16_t maxHp(uint8_t level) { return 45+level*2; }
inline bool myTurn() { return joined && ((turn%2!=0)==(own.id<peerDuel.id)); }
inline bool canAttack(uint32_t now) {
  return myTurn() && !lost && myHp && theirHp && now-actionAt>=1050;
}
inline bool applyMove(bool mine,Move move,uint32_t now) {
  uint8_t level=mine?own.level:peerDuel.level;
  uint16_t &self=mine?myHp:theirHp, &hp=mine?theirHp:myHp;
  uint8_t &heals=mine?myHeals:theirHeals;
  bool &guard=mine?myDodge:theirDodge, &targetGuard=mine?theirDodge:myDodge;
  lastAction=move;
  if(move==Heal) {
    uint16_t cap=maxHp(level);
    if(!heals || self>=cap) return false;
    --heals;
    self=min(cap,uint16_t(self+(cap+3)/4));
  } else if(move==Dodge) {
    if(guard) return false;
    guard=true;
  } else if(targetGuard) {
    targetGuard=false;
    lastAction=Miss;
  } else {
    unsigned damage=12+level/4;
    hp=hp>damage?hp-damage:0;
  }
  ++turn;
  actionAt=now;
  return true;
}
inline void attack(uint32_t now,Move move=Attack) {
  if (own.reserved || !canAttack(now)) return;
  uint16_t seq=turn;
  if(applyMove(true,move,now)) own.move=(seq<<2)|move;
}
inline void setupDuel(uint16_t dex,uint8_t level,bool shiny,bool exchange=false) {
  uint32_t id=esp_random();
  own={duelMagic,id?id:1,0,dex,0,level,uint8_t(shiny),0,uint8_t(exchange)};
  peerDuel={};
  joined=lost=false;
  duel=true;
  turn=1;
  myHeals=theirHeals=2;
  myDodge=theirDodge=false;
  duelLast=0;
  exchangeChecking=false;
  peerReceived=false;
  myHp=maxHp(level);
}
inline void receive(const esp_now_recv_info_t *info,const uint8_t *data,int len) {
  if(!info || !info->src_addr) return;
  bool legacy=len==sizeof(hello) && std::memcmp(data,hello,sizeof(hello))==0;
  if(legacy || (len==sizeof(HelloPacket) && !memcmp(data,announcement.prefix,5))) {
    portENTER_CRITICAL(&inboxLock);
    std::memcpy(scanMac,info->src_addr,6);
    if(legacy) snprintf(scanName,sizeof(scanName),"PT-%02X%02X",
                        unsigned(info->src_addr[4]),unsigned(info->src_addr[5]));
    else {
      memcpy(scanName,data+5,sizeof(scanName)); scanName[15]=0;
      for(unsigned i=0;scanName[i];i++)
        if(scanName[i]<32 || scanName[i]>126) scanName[i]='?';
    }
    heard.store(true,std::memory_order_relaxed);
    portEXIT_CRITICAL(&inboxLock);
  }
  if (len==sizeof(DuelPacket)) {
    DuelPacket p;
    std::memcpy(&p,data,sizeof(p));
    if(p.magic!=duelMagic || !p.id || !p.dex || p.dex>386 || !p.level || p.level>100 || p.shiny>1 || p.consent>1 || p.reserved>1 || p.receipt>1) return;
    portENTER_CRITICAL(&inboxLock);
    if(!pinned || std::memcmp(pinnedMac,info->src_addr,6)==0) { inbox=p; pending=true; }
    portEXIT_CRITICAL(&inboxLock);
  }
}
inline void stop() {
  if(ready) esp_now_deinit();
  WiFi.mode(WIFI_OFF);
  open=ready=seen=false;
  duel=joined=lost=false;
}
inline void start() {
  open=true;
  seen=false;
  heard.store(false,std::memory_order_relaxed);
  portENTER_CRITICAL(&inboxLock);
  pending=false;
  pinned=false;
  portEXIT_CRITICAL(&inboxLock);
  WiFi.persistent(false);
  if(!WiFi.mode(WIFI_STA) ||
     esp_wifi_set_channel(6,WIFI_SECOND_CHAN_NONE)!=ESP_OK ||
     esp_now_init()!=ESP_OK) { WiFi.mode(WIFI_OFF); return; }
  esp_now_peer_info_t peer{};
  std::memcpy(peer.peer_addr,broadcast,sizeof(broadcast));
  peer.channel=6;
  peer.ifidx=WIFI_IF_STA;
  if(esp_now_add_peer(&peer)!=ESP_OK || esp_now_register_recv_cb(receive)!=ESP_OK) {
    esp_now_deinit();
    WiFi.mode(WIFI_OFF);
    return;
  }
  ready=true;
  lastSend=millis()-700;
}
inline bool tick(uint32_t now) {
  if(!ready) return false;
  if(now-lastSend>=700) {
    lastSend=now;
    if(duel) esp_now_send(broadcast,reinterpret_cast<const uint8_t*>(&own),sizeof(own));
    esp_now_send(broadcast,reinterpret_cast<const uint8_t*>(&announcement),sizeof(announcement));
  }
  if(duel) {
    DuelPacket p{};
    portENTER_CRITICAL(&inboxLock);
    if(pending) { p=inbox; pending=false; }
    portEXIT_CRITICAL(&inboxLock);
    bool changed=false;
    if(own.reserved && !joined && exchangeChecking &&
       now-exchangeCheckLast>exchangePacketGapMs) {
      exchangeChecking=false; changed=true;
    }
    if(!lost && p.id && p.reserved==own.reserved && p.id!=own.id && (!p.target || p.target==own.id) &&
       (!own.target || own.target==p.id)) {
      if(!own.target) { own.target=p.id; peerDuel=p; changed=true; }
      duelLast=now;
      if(joined && own.reserved && p.target==own.id && p.receipt && !peerReceived) {
        peerReceived=true; changed=true;
        if(own.receipt) actionAt=now;
      }
      if(!joined && own.consent && p.consent && p.target==own.id) {
        if(own.reserved) {
          if(!exchangeChecking) {
            exchangeChecking=true; exchangeCheckStart=now; changed=true;
          }
          exchangeCheckLast=now;
        }
        if(!own.reserved || now-exchangeCheckStart>=exchangeCheckMs) {
          joined=true; theirHp=maxHp(peerDuel.level); actionAt=now; changed=true;
        }
      }
      if(joined && !own.reserved && p.target==own.id && p.consent && (p.move>>2)==turn &&
         (p.move&3)<=Dodge && !myTurn() && myHp && theirHp) {
        if(applyMove(false,Move(p.move&3),now)) changed=true;
      }
    }
    if(!lost && own.target && now-duelLast>=4500) { lost=true; changed=true; }
    return changed;
  }
  bool wasSeen=seen;
  portENTER_CRITICAL(&inboxLock);
  bool got=heard.exchange(false,std::memory_order_relaxed);
  bool different=got && std::memcmp(seenMac,scanMac,6)!=0;
  if(got) { std::memcpy(seenMac,scanMac,6); std::memcpy(seenName,scanName,sizeof(seenName)); }
  portEXIT_CRITICAL(&inboxLock);
  if(got) {
    lastPeer=now;
    seen=true;
  } else if(seen && now-lastPeer>=3500) seen=false;
  return different || wasSeen!=seen;
}
}
#endif
