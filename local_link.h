#pragma once
#ifdef POKETAMA_LOCAL_PLAY
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_system.h>
#include <esp_heap_caps.h>
#include <Preferences.h>
#include <BLEDevice.h>
#include <BLEAdvertising.h>
#include <BLEServer.h>
#include <BLEClient.h>
#include <BLEScan.h>
#include <atomic>
#include <cstring>
#include "pet.h"
#include "battle.h"

namespace LocalLink {
inline bool open=false, ready=false;
inline std::atomic<bool> heard{false};
inline uint32_t lastSend=0,lastPeer=0;
inline bool seen=false;
inline constexpr uint8_t hello[]={0x50,0x54,0x4c,0x4b,1};
struct HelloPacket { uint8_t prefix[5]; char name[16]; };
inline HelloPacket announcement{{0x50,0x54,0x4c,0x4b,2},{}};
inline char scanName[16]{}, seenName[16]{};
inline bool bleStarted=false;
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
  char deviceName[16];
};
static_assert(sizeof(DuelPacket)<=250,"ESP-NOW packet too large");
// Version 8 : combat selon l'espece, les stats et les types. Les versions plus
// anciennes sont ignorees plutot que melangees : les calculs doivent etre identiques.
inline constexpr uint32_t duelMagic=0x384C4450;
// Echange : Ready = Pokemon recu et microSD testee, rien n'est encore ecrit ;
// Stored = Pokemon recu enregistre ; Done = Pokemon envoye retire. Un appareil
// ne retire le sien qu'apres la preuve que l'autre l'a enregistre : une coupure
// ne peut donc jamais faire perdre un Pokemon.
// En combat, Ready signifie seulement "j'ai vu la fin du combat".
enum Stage : uint8_t { Idle, Ready, Stored, Done };
inline uint8_t peerStage=Idle;
inline bool urgent=false;           // envoie l'etat des le prochain tick
inline uint32_t commitAt=0, saveRetryAt=0;
inline uint8_t saveTries=0;
inline std::atomic<uint16_t> bleGapMs{350};
enum Move : uint8_t { Attack, Heal, Dodge, Miss };
inline portMUX_TYPE inboxLock=portMUX_INITIALIZER_UNLOCKED;
inline DuelPacket inbox{}, peerDuel{}, own{};
inline bool pending=false, duel=false, joined=false, lost=false;
inline uint8_t scanMac[6]{}, seenMac[6]{}, pinnedMac[6]{};
inline bool pinned=false;
enum class Transport : uint8_t { None, EspNow, Ble };
inline std::atomic<Transport> transport{Transport::None};
inline std::atomic<bool> bleExchangeEnabled{false}, bleWorkerRunning{false};
inline constexpr char bleServiceId[]="7e62d102-969b-4bb3-9039-b43bc6730031";
inline constexpr char bleChannelId[]="7e62d102-969b-4bb3-9039-b43bc6730032";
inline BLECharacteristic *bleChannel=nullptr;
inline BLEServer *bleServer=nullptr;
inline BLEAdvertisedDevice bleCandidate;
inline char blePeerName[16]{};
inline uint32_t bleSeenAt=0, scanStartedAt=0;
inline bool haveBlePeer=false, espReady=false;
inline DuelPacket bleOutgoing{};
inline bool validPacket(const DuelPacket &p) {
  return p.magic==duelMagic && p.id && p.dex && p.dex<=386 && p.level && p.level<=100 &&
    p.shiny<=1 && p.consent<=1 && p.reserved<=1 && p.receipt<=Done;
}
inline void ingestBle(const String &value) {
  if(value.length()!=sizeof(DuelPacket) || !bleExchangeEnabled.load()) return;
  DuelPacket p{};
  memcpy(&p,value.c_str(),sizeof(p));
  if(!validPacket(p)) return;
  portENTER_CRITICAL(&inboxLock);
  if(bleExchangeEnabled.load() && !memcmp(p.deviceName,blePeerName,sizeof(p.deviceName))) {
    inbox=p; pending=true;
  }
  portEXIT_CRITICAL(&inboxLock);
}
class LocalBleWrites : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *c) override { ingestBle(c->getValue()); }
};
inline LocalBleWrites bleWrites;
// Le Bluetooth ne tourne que dans le mode local : prepare a la premiere
// ouverture, il cesse d'emettre et d'ecouter des qu'on en sort.
inline void startBleBeacon() {
  if(bleStarted || !announcement.name[0]) return;
  if(bleChannel) { bleStarted=BLEDevice::getAdvertising()->start(); return; }
  static bool attempted=false;
  if(attempted) return;
  // Memoire interne trop juste : ESP-NOW suffit, on reessaiera plus tard.
  if(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)<110000 ||
     heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)<32000) return;
  attempted=true;
  BLEDevice::init(announcement.name);
  BLEDevice::setMTU(185);
  bleServer=BLEDevice::createServer();
  if(!bleServer) return;
  auto *service=bleServer->createService(bleServiceId);
  if(!service) return;
  bleChannel=service->createCharacteristic(bleChannelId,BLECharacteristic::PROPERTY_READ|BLECharacteristic::PROPERTY_WRITE);
  if(!bleChannel) return;
  bleChannel->setCallbacks(&bleWrites);
  service->start();
  auto *adv=BLEDevice::getAdvertising();
  if(!adv) return;
  adv->addServiceUUID(bleServiceId);
  adv->setScanResponse(true);
  bleStarted=adv->start();
}
inline void scanBleComplete(BLEScanResults) {}
inline void pollBleScan(uint32_t now) {
  if(!bleStarted || transport.load()!=Transport::None) return;
  auto *scan=BLEDevice::getScan();
  if(scan->isScanning()) return;
  auto *results=scan->getResults();
  int best=-128;
  for(int i=0;results && i<results->getCount();++i) {
    auto peer=results->getDevice(i);
    auto name=peer.getName();
    if(!name.startsWith("PT-") || name.length()!=15 || name==announcement.name ||
       !peer.isAdvertisingService(BLEUUID(bleServiceId)) || peer.getRSSI()<=best) continue;
    best=peer.getRSSI();
    bleCandidate=peer;
    name.toCharArray(blePeerName,sizeof(blePeerName));
    haveBlePeer=true; bleSeenAt=now;
  }
  scan->clearResults();
  if(haveBlePeer && now-bleSeenAt>=3500) haveBlePeer=false;
  if(now-scanStartedAt>=1600) {
    scanStartedAt=now;
    scan->setActiveScan(true);
    scan->setInterval(160);
    scan->setWindow(60);
    scan->start(1,scanBleComplete,false);
  }
}
inline void bleClientTask(void *) {
  BLEClient *client=BLEDevice::createClient();
  BLERemoteCharacteristic *remote=nullptr;
  if(client && bleExchangeEnabled.load() &&
     client->connect(bleCandidate.getAddress(),bleCandidate.getAddressType(),3500)) {
    client->setMTU(185);
    auto *service=client->getService(bleServiceId);
    if(service) remote=service->getCharacteristic(bleChannelId);
  }
  while(remote && client->isConnected() && bleExchangeEnabled.load()) {
    DuelPacket p{};
    portENTER_CRITICAL(&inboxLock);
    p=bleOutgoing;
    portEXIT_CRITICAL(&inboxLock);
    if(p.id) remote->writeValue(reinterpret_cast<uint8_t*>(&p),sizeof(p),true);
    if(bleExchangeEnabled.load()) ingestBle(remote->readValue());
    vTaskDelay(pdMS_TO_TICKS(bleGapMs.load()));
  }
  if(client) {
    if(client->isConnected()) client->disconnect();
    delete client;
  }
  bleWorkerRunning=false;
  vTaskDelete(nullptr);
}
inline bool selectSeenPeer(bool forceBle=false) {
  if((forceBle || !seen || millis()-lastPeer>=3500) && haveBlePeer && millis()-bleSeenAt<3500) {
    if(bleWorkerRunning.load()) return false;
    BLEDevice::getScan()->stop();
    transport=Transport::Ble;
    portENTER_CRITICAL(&inboxLock);
    pending=false; bleOutgoing={};
    bleExchangeEnabled=true;
    portEXIT_CRITICAL(&inboxLock);
    if(strcmp(announcement.name,blePeerName)<0) {
      bleWorkerRunning=true;
      if(xTaskCreate(bleClientTask,"pt-ble",6144,nullptr,1,nullptr)!=pdPASS) {
        bleWorkerRunning=false; bleExchangeEnabled=false; transport=Transport::None;
        return false;
      }
    }
    return true;
  }
  if(forceBle || !seen || millis()-lastPeer>=3500) return false;
  transport=Transport::EspNow;
  if(bleStarted) BLEDevice::getScan()->stop();
  portENTER_CRITICAL(&inboxLock);
  std::memcpy(pinnedMac,seenMac,6);
  pinned=true; pending=false;
  portEXIT_CRITICAL(&inboxLock);
  return true;
}
inline const char *selectedPeerName() {
  return transport.load()==Transport::Ble?blePeerName:seenName;
}
inline uint16_t turn=1, myHp=0, theirHp=0;
inline uint8_t myHeals=2,theirHeals=2;
inline bool myDodge=false,theirDodge=false;
inline bool myCounter=false,theirCounter=false;
inline uint8_t myDodgeRun=0,theirDodgeRun=0;
inline Move lastAction=Attack;
inline bool lastMine=false,lastCritical=false;
inline uint8_t lastTypePct=100;
inline uint16_t lastDamage=0;
inline uint32_t actionAt=0, duelLast=0;
inline constexpr uint32_t exchangeCheckMs=2000, exchangePacketGapMs=1100;
inline bool exchangeChecking=false;
inline uint32_t exchangeCheckStart=0, exchangeCheckLast=0;
inline uint16_t maxHp(const DuelPacket &p) { return duelMaxHp(p.dex,p.level); }
// Tirage commun aux deux appareils : il ne depend que des deux combats et du tour.
inline uint32_t duelSeed() {
  uint32_t low=min(own.id,peerDuel.id), high=max(own.id,peerDuel.id);
  return low*2654435761u ^ (high+turn*0x9E3779B9u);
}
// Le plus rapide commence ; a vitesse egale, le plus petit identifiant.
inline bool iStart() {
  uint16_t mine=duelSpeed(own.dex,own.level), theirs=duelSpeed(peerDuel.dex,peerDuel.level);
  return mine==theirs?own.id<peerDuel.id:mine>theirs;
}
inline bool duelOver() { return joined && !own.reserved && (!myHp || !theirHp); }
inline bool committing() {
  return duel && own.reserved && joined && !lost && own.receipt!=Idle && own.receipt!=Done;
}
// Les etapes sensibles partent vite : une coupure a tres peu de temps pour tomber
// entre les deux enregistrements.
inline uint32_t sendGapMs() {
  if(!duel || !joined || lost) return 700;
  if(own.reserved) return own.receipt==Done && peerStage==Done?700:120;
  return peerStage!=Idle && own.receipt!=Idle?700:250;
}
// Faux pendant les courts instants ou partir laisserait l'autre sans reponse.
inline bool canLeave(uint32_t now) {
  if(!duel || !joined || lost) return true;
  if(own.reserved) {
    if(own.receipt==Idle) return true;
    if(own.receipt==Done) return peerStage==Done || now-actionAt>=5000;
    return now-commitAt>=30000;
  }
  return !duelOver() || theirHp || peerStage!=Idle || now-actionAt>=3000;
}
inline bool myTurn() { return joined && ((turn%2!=0)==iStart()); }
inline bool canAttack(uint32_t now) {
  return myTurn() && !lost && myHp && theirHp && now-actionAt>=1050;
}
inline bool applyMove(bool mine,Move move,uint32_t now) {
  const DuelPacket &from=mine?own:peerDuel, &to=mine?peerDuel:own;
  bool &counter=mine?myCounter:theirCounter, &targetCounter=mine?theirCounter:myCounter;
  uint8_t &dodgeRun=mine?myDodgeRun:theirDodgeRun, &targetRun=mine?theirDodgeRun:myDodgeRun;
  uint16_t &self=mine?myHp:theirHp, &hp=mine?theirHp:myHp;
  uint8_t &heals=mine?myHeals:theirHeals;
  bool &guard=mine?myDodge:theirDodge, &targetGuard=mine?theirDodge:myDodge;
  if(move==Heal) {
    uint16_t cap=maxHp(from);
    if(!heals || self>=cap) return false;
    --heals;
    self=min(cap,uint16_t(self+(cap+3)/4));
  } else if(move==Dodge) {
    if(guard) return false;
    guard=true;
    if(dodgeRun<3) ++dodgeRun;
  } else {
    // L'esquive reussit 8 fois sur 10, de moins en moins si on ne fait que ca ;
    // reussie, elle prepare une contre-attaque.
    const uint32_t seed=duelSeed();
    const uint8_t chance=targetRun<=1?80:targetRun==2?60:35;
    bool dodged=targetGuard && ((seed^(seed>>13))*0x5BD1E995u>>16)%100<chance;
    targetGuard=false;
    dodgeRun=0;
    if(dodged) {
      targetCounter=true;
      move=Miss;
    } else {
      bool critical=false;
      uint16_t damage=duelDamage(from.dex,from.level,to.dex,to.level,seed,counter,critical,lastTypePct);
      lastCritical=critical;
      lastDamage=damage>hp?hp:damage;
      hp-=lastDamage;
    }
    counter=false;
  }
  lastAction=move;
  lastMine=mine;
  ++turn;
  actionAt=now;
  return true;
}
inline void attack(uint32_t now,Move move=Attack) {
  if (own.reserved || !canAttack(now)) return;
  uint16_t seq=turn;
  if(applyMove(true,move,now)) { own.move=(seq<<2)|move; urgent=true; }
}
enum class ExchangeStep : uint8_t { None, Progress, Completed, Failed };
// Avance l'echange d'une etape. check/store/retire agissent sur la microSD ;
// store et retire peuvent etre relances sans effet double.
template<class Check,class Store,class Retire>
inline ExchangeStep stepExchange(uint32_t now,Check check,Store store,Retire retire) {
  if(!duel || !own.reserved || !joined || lost || own.receipt==Done || now-saveRetryAt>0x7fffffffu)
    return ExchangeStep::None;
  bool ok;
  uint8_t next;
  if(own.receipt==Idle) {
    if(peerDuel.profile.version!=1 || !peerDuel.captureId) return ExchangeStep::None;
    ok=check(); next=Ready;
  } else {
    if(peerStage<own.receipt) return ExchangeStep::None;
    ok=own.receipt==Ready?store():retire();
    next=own.receipt+1;
  }
  if(!ok) {
    saveRetryAt=now+400;
    return ++saveTries>=5?ExchangeStep::Failed:ExchangeStep::None;
  }
  saveTries=0;
  if(next==Ready) commitAt=now;
  if(next==Done) actionAt=now;
  own.receipt=next;
  urgent=true;
  return next==Done?ExchangeStep::Completed:ExchangeStep::Progress;
}
inline void setupDuel(uint16_t dex,uint8_t level,bool shiny,bool exchange=false) {
  uint32_t id=esp_random();
  own={duelMagic,id?id:1,0,dex,0,level,uint8_t(shiny),0,uint8_t(exchange)};
  memcpy(own.deviceName,announcement.name,sizeof(own.deviceName));
  peerDuel={};
  joined=lost=false;
  duel=true;
  turn=1;
  myHeals=theirHeals=2;
  myDodge=theirDodge=myCounter=theirCounter=false;
  myDodgeRun=theirDodgeRun=0;
  lastDamage=0;
  duelLast=0;
  exchangeChecking=false;
  peerStage=Idle; urgent=true;
  saveTries=0; saveRetryAt=commitAt=millis();
  myHp=maxHp(own);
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
    if(!validPacket(p) || transport.load()==Transport::Ble) return;
    portENTER_CRITICAL(&inboxLock);
    if(!pinned || std::memcmp(pinnedMac,info->src_addr,6)==0) { inbox=p; pending=true; }
    portEXIT_CRITICAL(&inboxLock);
  }
}
inline void stop() {
  bleExchangeEnabled=false;
  if(bleChannel) {
    uint8_t empty=0;
    bleChannel->setValue(&empty,1);
  }
  transport=Transport::None;
  if(bleStarted) {
    if(BLEDevice::getScan()->isScanning()) BLEDevice::getScan()->stop();
    BLEDevice::getAdvertising()->stop();
    bleStarted=false;
  }
  if(espReady) esp_now_deinit();
  espReady=false;
  WiFi.mode(WIFI_OFF);
  open=ready=seen=false;
  duel=joined=lost=false;
}
inline void start() {
  open=true;
  seen=false;
  haveBlePeer=false;
  scanStartedAt=millis()-1600;
  startBleBeacon();
  ready=bleStarted;
  lastSend=millis()-700;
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
  ready=espReady=true;
  lastSend=millis()-700;
}
inline bool tick(uint32_t now) {
  if(!ready) return false;
  bool wasBle=haveBlePeer;
  char oldBleName[16];
  memcpy(oldBleName,blePeerName,sizeof(oldBleName));
  pollBleScan(now);
  const uint32_t gap=sendGapMs();
  bleGapMs=gap<350?80:350;
  if(urgent || now-lastSend>=gap) {
    urgent=false;
    lastSend=now;
    if(transport.load()==Transport::Ble && duel) {
      portENTER_CRITICAL(&inboxLock);
      bleOutgoing=own;
      if(!own.consent || (own.reserved && !joined)) {
        bleOutgoing.profile={};
        bleOutgoing.profile.version=0;
      }
      DuelPacket advertise=bleOutgoing;
      portEXIT_CRITICAL(&inboxLock);
      bleChannel->setValue(reinterpret_cast<uint8_t*>(&advertise),sizeof(advertise));
    } else if(espReady) {
      if(duel) esp_now_send(broadcast,reinterpret_cast<const uint8_t*>(&own),sizeof(own));
      if(!joined) esp_now_send(broadcast,reinterpret_cast<const uint8_t*>(&announcement),sizeof(announcement));
    }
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
      if(p.target==own.id && p.consent && p.captureId==peerDuel.captureId)
        peerDuel.profile=p.profile;
      if(p.target==own.id && p.receipt>peerStage) { peerStage=p.receipt; changed=true; }
      if(!joined && own.consent && p.consent && p.target==own.id) {
        if(own.reserved) {
          if(!exchangeChecking) {
            exchangeChecking=true; exchangeCheckStart=now; changed=true;
          }
          exchangeCheckLast=now;
        }
        if(!own.reserved || now-exchangeCheckStart>=exchangeCheckMs) {
          joined=true; theirHp=maxHp(peerDuel); actionAt=now; changed=true;
        }
      }
      if(joined && !own.reserved && p.target==own.id && p.consent && (p.move>>2)==turn &&
         (p.move&3)<=Dodge && !myTurn() && myHp && theirHp) {
        if(applyMove(false,Move(p.move&3),now)) changed=true;
      }
    }
    // Le resultat affiche reste affiche, meme si l'autre joueur est parti.
    if(duelOver() && own.receipt==Idle) { own.receipt=Ready; urgent=true; }
    bool finished=duelOver() || (own.reserved && own.receipt==Done);
    if(!lost && !finished && own.target && now-duelLast>=(committing()?30000u:4500u)) { lost=true; changed=true; }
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
  return different || wasSeen!=seen || wasBle!=haveBlePeer ||
         (haveBlePeer && memcmp(oldBleName,blePeerName,sizeof(oldBleName))!=0);
}
}
#endif
