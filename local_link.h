#pragma once
#ifdef POKETAMA_TEST_MENU
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <atomic>
#include <cstring>

namespace LocalLink {
inline bool open=false, ready=false;
inline std::atomic<bool> heard{false};
inline uint32_t lastSend=0,lastPeer=0;
inline bool seen=false;
inline constexpr uint8_t hello[]={0x50,0x54,0x4c,0x4b,1};
inline constexpr uint8_t broadcast[]={255,255,255,255,255,255};
inline void receive(const esp_now_recv_info_t *,const uint8_t *data,int len) {
  if(len==sizeof(hello) && std::memcmp(data,hello,sizeof(hello))==0)
    heard.store(true,std::memory_order_relaxed);
}
inline void stop() {
  if(ready) esp_now_deinit();
  WiFi.mode(WIFI_OFF);
  open=ready=seen=false;
}
inline void start() {
  open=true;
  seen=false;
  heard.store(false,std::memory_order_relaxed);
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
    esp_now_send(broadcast,hello,sizeof(hello));
  }
  bool wasSeen=seen;
  if(heard.exchange(false,std::memory_order_relaxed)) {
    lastPeer=now;
    seen=true;
  } else if(seen && now-lastPeer>=3500) seen=false;
  return wasSeen!=seen;
}
}
#endif
