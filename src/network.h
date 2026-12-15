#pragma once
#include "net_policy.h"
static bool automaticIP=true, mdnsReady=false;
static char localText[16]="";
static int signalDbm=0;
static uint32_t linkCount=0;
static bool blockedAddress=false;
static bool permitted(bool writing);
#ifdef SCOPEAIR_ESP
#include <Preferences.h>
#include <ESPmDNS.h>
#include <esp_netif.h>
#include <esp_netif_net_stack.h>
#include <lwip/etharp.h>
#include <lwip/priv/tcpip_priv.h>
#include <esp_wifi.h>

namespace lan {
// Use the DHCP address for conflict checks. All LwIP ARP access is on the
// tcpip core. Probe just our preferred address, never walk the subnet.
struct ArpCheck {
  struct tcpip_api_call_data call;
  struct netif *iface;
  bool transmit,occupied;
};
static err_t lookup(struct tcpip_api_call_data *call){
  auto *check=reinterpret_cast<ArpCheck*>(call);
  ip4_addr_t test;IP4_ADDR(&test,A,B,C,target);
  struct eth_addr *mac=nullptr;
  const ip4_addr_t *found=nullptr;
  if(!netif_is_up(check->iface)||!netif_is_link_up(check->iface))return ERR_IF;
  check->occupied=etharp_find_addr(check->iface,&test,&mac,&found)>=0;
  if(!check->occupied&&check->transmit)return etharp_query(check->iface,&test,nullptr);
  return ERR_OK;
}
static bool occupied(bool transmit){
  auto *h=esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
  if(!h)return true;
  ArpCheck check={};
  check.iface=static_cast<struct netif*>(esp_netif_get_netif_impl(h));
  check.transmit=transmit;
  return !check.iface||tcpip_api_call(lookup,&check.call)!=ERR_OK||check.occupied;
}
static IPAddress hostIP(){return IPAddress(A,B,C,target);}
static IPAddress gateway(){return IPAddress(A,B,C,router);}
static IPAddress mask(){return IPAddress(255,255,255,0);}
static bool onLink(IPAddress ip){return onLink(ip[0],ip[1],ip[2],ip[3]);}
static bool home(){
  return WiFi.status()==WL_CONNECTED&&onLink(WiFi.localIP())&&
    WiFi.gatewayIP()==gateway()&&WiFi.subnetMask()==mask();
}
static Profile current={};
static bool loaded=false,unsaved=false;
static bool fixed=false,connecting=false;
static uint32_t nextTry=0,started=0,probeAt=0,pollAt=0,mdnsAt=0;
static unsigned probes=0,attempts=0;
static volatile uint32_t linkLost=0;
static uint32_t observedLost=0;
static bool persist(){
  Preferences cfg;
  if(!cfg.begin("scopeair",false))return false;
  const bool ok=cfg.putBytes("station",&current,sizeof(current))==sizeof(current);
  cfg.end();return ok;
}
static void load(){
  Preferences cfg;
  if(!cfg.begin("scopeair",false))return;
  if(cfg.getBytesLength("station")==sizeof(current)&&
     cfg.getBytes("station",&current,sizeof(current))==sizeof(current)&&
     current.ssid[0]&&!current.ssid[32]&&!current.key[63]&&strlen(current.key)>=8)
    loaded=true;
  cfg.end();
  if(!loaded)wipe(&current,sizeof(current));
}
static void disconnectWeb(){
  if(online){
    online=false;
    web.stop();
    xSemaphoreTake(lockDisk,portMAX_DELAY);
    if(commandPending){commandPending=false;expired=true;}
    antiReplay=esp_random()|1u;
    xSemaphoreGive(lockDisk);
  }
  if(mdnsReady)MDNS.end();
  mdnsReady=false;localText[0]=0;signalDbm=0;
}
static void disconnectStation(){
  disconnectWeb();connecting=false;
  WiFi.disconnect(false,false);
  fixed=false;
}
static void connectStation(){
  disconnectWeb();
  probes=0;blockedAddress=false;automaticIP=true;
  started=millis();connecting=true;
  // Set DHCP explicitly even after a previous static connection.
  IPAddress zero((uint32_t)0);
  if(!WiFi.config(zero,zero,zero)){
    connecting=false;nextTry=millis()+5000;return;
  }
  ++attempts;
  WiFi.begin(current.ssid,current.key);
  WiFi.setTxPower(WIFI_POWER_5dBm);
  powerQuarterDbm=int(WiFi.getTxPower());
  Serial.printf("LAN JOIN attempt=%u\n",attempts);
}
static void info(){
  Serial.printf("LAN STATE version=0.8.0-lan device=%s stored=%u state=%s ip=%s link=%s mdns=%u rssi=%d conflict=%u attempts=%u\n",
      SCOPE_ID,unsigned(loaded&&!unsaved),online?"ready":(!loaded?"setup":(WiFi.status()==WL_CONNECTED&&!home()?"subnet":"connecting")),
      online?localText:"-",automaticIP?"dhcp":"static",unsigned(mdnsReady),signalDbm,unsigned(blockedAddress),attempts);
}
static void acceptLine(char *s){
  if(!strcmp(s,"SA8 INFO")){info();return;}
  if(!strcmp(s,"SA8 FORGET " SCOPE_ID)){
    Preferences cfg;bool done=false;
    if(cfg.begin("scopeair",false)){done=!cfg.isKey("station")||cfg.remove("station");cfg.end();}
    if(done){
      disconnectStation();loaded=unsaved=false;wipe(&current,sizeof(current));
      Serial.println("LAN FORGOTTEN");
    }else Serial.println("LAN STORE ERROR");
    return;
  }
  if(strncmp(s,"SA8 SET ",8))return;
  Profile p={};
  if(decode(s+8,p)){
    disconnectStation();wipe(&current,sizeof(current));current=p;
    loaded=unsaved=true;attempts=0;nextTry=millis()+400;
    Serial.println("LAN ACCEPTED");
  }else Serial.println("LAN INVALID");
  wipe(&p,sizeof(p));
}
// Serial provisioning is physical only, no access point, no Wi-Fi secret in
// the binary, response, browser, log or control volume. Never echo input.
static void pump(){
  static char line[216];
  static size_t used=0;
  static uint32_t last=0;
  static bool invalid=false;
  if((used||invalid)&&millis()-last>1800){wipe(line,sizeof(line));invalid=false;used=0;}
  for(int n=0;n<96&&Serial.available();++n){
    int ch=Serial.read();if(ch<0)break;
    last=millis();
    if(ch=='\n'){
      line[used]=0;
      if(!invalid&&used)acceptLine(line);
      wipe(line,sizeof(line));used=0;invalid=false;
    }else if(ch!='\r'){
      if(ch<32||ch>126||used>=sizeof(line)-1)invalid=true;
      else line[used++]=char(ch);
    }
  }
}
static void mdns(){
  if(mdnsReady||!due(millis(),mdnsAt))return;
  mdnsAt=millis()+15000;
  mdnsReady=MDNS.begin(SCOPE_NAME);
  if(mdnsReady){
    MDNS.setInstanceName("ScopeAir - DSO2D15");
    MDNS.addService("http","tcp",80);
  }else MDNS.end();
}
static void publish(){
  if(!home())return;
  if(unsaved){
    if(persist())unsaved=false;
    else Serial.println("LAN STORE ERROR");
  }
  IPAddress addr=WiFi.localIP();
  snprintf(localText,sizeof(localText),"%u.%u.%u.%u",addr[0],addr[1],addr[2],addr[3]);
  automaticIP=!fixed;connecting=false;signalDbm=WiFi.RSSI();
  observedLost=linkLost;
  web.begin();online=true;++linkCount;
  mdnsAt=millis();mdns();info();
}
static void begin(){
  load();
  WiFi.persistent(false);
  WiFi.onEvent([](WiFiEvent_t){++linkLost;},ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  WiFi.setHostname(SCOPE_NAME);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(false);
  WiFi.setMinSecurity(WIFI_AUTH_WPA2_PSK);
  WiFi.setSleep(false);
  WiFi.setTxPower(WIFI_POWER_5dBm);
  powerQuarterDbm=int(WiFi.getTxPower());
  nextTry=millis();pollAt=nextTry;
  info();
}
static void tick(){
  pump();
  uint32_t now=millis();
  if(!loaded||!due(now,pollAt))return;
  pollAt=now+(online?350:100);
  if(online){
    if(observedLost==linkLost&&home()&&WiFi.localIP().toString()==localText){
      signalDbm=WiFi.RSSI();mdns();return;
    }
    Serial.println("LAN LINK LOST");
    disconnectStation();nextTry=now+1100;return;
  }
  if(!connecting){if(due(now,nextTry))connectStation();return;}
  if(!home()){
    if(now-started>17000){
      info();disconnectStation();nextTry=now+(attempts<4?1500:7500);
    }
    return;
  }
  if(fixed){
    if(WiFi.localIP()==hostIP()){publish();return;}
    if(now-started>21500){disconnectStation();nextTry=now+1500;}
    return;
  }
  if(!target||WiFi.localIP()==hostIP()){publish();return;}
  if(probes&&!due(now,probeAt))return;
  if(occupied(probes<3)){blockedAddress=true;publish();return;}
  if(++probes<=3){probeAt=now+540;return;}
  if(!WiFi.config(hostIP(),gateway(),mask(),gateway())){
    disconnectStation();nextTry=now+4500;return;
  }
  fixed=true;
}
} // namespace lan
static bool permitted(bool writing){
  if(!online||!lan::onLink(web.client().remoteIP())||!lan::home()||
     web.client().localIP()!=WiFi.localIP()||lan::observedLost!=lan::linkLost)return false;
  String host=web.header("Host"),origin=web.header("Origin"),site=web.header("Sec-Fetch-Site");
  return lan::allowed(localText,host.c_str(),origin.c_str(),site.c_str(),writing);
}
#else
namespace lan {
static void begin(){online=true;web.begin();snprintf(localText,sizeof(localText),"127.0.0.1");}
static void tick(){}
}
static bool permitted(bool){return true;}
#endif
