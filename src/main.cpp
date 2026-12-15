#include <Arduino.h>
#include <esp_system.h>
#include <USB.h>
#include <USBMSC.h>
#include <WiFi.h>
#include <WebServer.h>
#include "disk.h"
#include "wire.h"
#include "web.h"
#if defined(SCOPEAIR_ESP) && __has_include("../private/typeface.h")
#include "../private/typeface.h"
#define SCOPE_UI_TYPEFACE 1
#endif

using namespace air;
static USBMSC volume;
static WebServer web(80);
static uint8_t *disk,*scratch,*published,*recordPage;
static uint32_t recordBytes=0;
static SemaphoreHandle_t lockDisk;
static uint32_t reads=0,writes=0,writeTime=0,frameTime=0,publishedBytes=0;
static uint32_t publishedCount=0;
static bool usbStarted=false,online=false;
static void headers();
#include "remote.h"
static int32_t readDisk(uint32_t lba,uint32_t offset,void *dst,uint32_t size){
  if(!inside(lba,offset,size))return -1;
  xSemaphoreTake(lockDisk,portMAX_DELAY);
  memcpy(dst,disk+lba*S+offset,size); overlayCommand(lba*S+offset,dst,size); ++reads;
  xSemaphoreGive(lockDisk);return size;
}
static int32_t writeDisk(uint32_t lba,uint32_t offset,uint8_t *src,uint32_t size){
  if(!inside(lba,offset,size))return -1;
  xSemaphoreTake(lockDisk,portMAX_DELAY);
  uint32_t where=lba*S+offset;
  memcpy(disk+where,src,size);++writes;writeTime=millis();
  // The sender commits a complete header last, after syncing the payload.
  // Keep a separate copy so the next USB write can't tear the Wi-Fi response.
  if(where<=data*S && where+size>=data*S+SA_HEADER){
    auto f=(const sa_frame*)(disk+data*S);
    if(sa_bounds(f)&&(f->kind==SA_RECORD||f->kind==SA_REPLY)){
      if(f->kind==SA_REPLY)replyTime=millis();
      recordBytes=SA_HEADER+f->bytes;
      memcpy(recordPage,f,recordBytes);
      recordExpires=millis()+60000u;
    }else if(sa_bounds(f)){
      publishedBytes=SA_HEADER+f->bytes;
      memcpy(published,f,publishedBytes);
      frameTime=writeTime;
      ++publishedCount;
    }
  }
  xSemaphoreGive(lockDisk);return size;
}
static void headers(){
  web.sendHeader("Cache-Control","no-store");
  web.sendHeader("X-Scope-Device",SCOPE_ID);
  web.sendHeader("Referrer-Policy","no-referrer");
  web.sendHeader("Cross-Origin-Resource-Policy","same-origin");
  web.sendHeader("X-Content-Type-Options","nosniff");
  web.sendHeader("Content-Security-Policy","default-src 'self'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; img-src blob: 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'none'");
}
static uint8_t txBlock[1460];
static uint32_t sentFiles=0,sendFails=0,lastSent=0,lastDuration=0;
static uint32_t bootID=0,prevStage=0,prevBytes=0;
static int powerQuarterDbm=-1;
static bool gentleTx=false;
#include "network.h"
static bool needsPacing(int reason,uint32_t stage){
  return reason==ESP_RST_BROWNOUT||reason==ESP_RST_WDT||reason==ESP_RST_INT_WDT||
    reason==ESP_RST_TASK_WDT||reason==ESP_RST_PANIC||(reason!=ESP_RST_POWERON&&stage!=0);
}
struct Trace {uint32_t valid,stage,bytes;};
static RTC_NOINIT_ATTR volatile Trace trail;
static const char *resetName(){
  switch(esp_reset_reason()){
    case ESP_RST_POWERON:return "power_on";
    case ESP_RST_EXT:return "external";
    case ESP_RST_SW:return "software";
    case ESP_RST_PANIC:return "panic";
    case ESP_RST_INT_WDT:return "interrupt_wdt";
    case ESP_RST_TASK_WDT:return "task_wdt";
    case ESP_RST_WDT:return "wdt";
    case ESP_RST_BROWNOUT:return "brownout";
    default:return "other";
  }
}
// WebServer owns the only request task. The USB callbacks never access scratch.
static void sendBinary(const char *mime,uint32_t n,uint32_t stage){
  uint32_t at=0,t=millis();
  trail.bytes=0;trail.stage=stage;
  web.setContentLength(n);web.send(200,mime,"");
  auto peer=web.client();
  while(at<n&&peer.connected()){
    const size_t chunk=n-at<sizeof(txBlock)?n-at:sizeof(txBlock);
    memcpy(txBlock,scratch+at,chunk);
    const size_t done=peer.write(txBlock,chunk);
    if(done==0||done>chunk)break;
    at+=done;trail.bytes=at;
    // Let the USB task run, avoid a fixed two-millisecond stall for each packet.
    // Retain the hardware-tested pacing on the stock screenshot path.
    // After a fault, preserve it on ALL transfers until a clean boot.
    if(gentleTx||stage==1)delay(2);
    else if((at&16383u)<done)delay(1);
  }
  lastSent=at;lastDuration=millis()-t;
  if(at==n)++sentFiles;
  else{++sendFails;peer.stop();}
  trail.stage=0;
  Serial.printf("FRONT transfer stage=%u bytes=%u/%u ms=%u\n",stage,at,n,lastDuration);
}
// Only available while the storage host is absent. Never touches the virtual disk.
#include "io_wifi.h"
static void checkTransfer(){
  headers();
  xSemaphoreTake(lockDisk,portMAX_DELAY);bool idle=!reads&&!writes;xSemaphoreGive(lockDisk);
  if(!idle){web.send(409,"text/plain","USB host active");return;}
  const uint32_t n=800*480*3+54;
  for(uint32_t i=0;i<n;++i)scratch[i]=(uint8_t)i;
  sendBinary("application/octet-stream",n,3);
}
static void status(){
  char buf[980];
  xSemaphoreTake(lockDisk,portMAX_DELAY);
  auto f=(const sa_frame*)published;
  uint32_t kind=publishedBytes?f->kind:0, seq=kind?f->seq:0, check=kind?f->check:0;
  uint32_t commits=publishedCount;
  auto img=latest(disk,false);auto csv=latest(disk,true);
  uint32_t r=reads,w=writes,age=millis()-writeTime,fa=millis()-frameTime;
  xSemaphoreGive(lockDisk);
  snprintf(buf,sizeof(buf),"{\"version\":\"0.8.0-lan\",\"device\":\"%s\",\"ip\":\"%s\",\"link\":\"%s\",\"rssi\":%d,\"conflict\":%u,\"mdns\":%u,\"connections\":%u,\"usb\":%u,\"reads\":%u,\"writes\":%u,\"age\":%u,\"image\":%u,\"csv\":%u,\"kind\":%u,\"seq\":%u,\"check\":%u,\"frameAge\":%u,\"commits\":%u,\"clients\":%u,\"uptime\":%u,\"boot\":%u,\"reset\":\"%s\",\"prev_stage\":%u,\"prev_bytes\":%u,\"power_qdbm\":%d,\"gentle\":%u,\"sent\":%u,\"failed\":%u,\"last_bytes\":%u,\"last_ms\":%u}",
    SCOPE_ID,localText,automaticIP?"dhcp":"static",signalDbm,unsigned(blockedAddress),unsigned(mdnsReady),linkCount,unsigned(usbStarted),r,w,age,img.bytes,csv.bytes,kind,seq,check,fa,commits,0u,unsigned(millis()/1000),bootID,resetName(),prevStage,prevBytes,powerQuarterDbm,unsigned(gentleTx),sentFiles,sendFails,lastSent,lastDuration);
  headers();web.send(200,"application/json",buf);
}
static void fileReply(bool csv){
  xSemaphoreTake(lockDisk,portMAX_DELAY);
  auto e=latest(disk,csv);
  bool ok=millis()-writeTime>550&&copyFile(disk,e,scratch);
  xSemaphoreGive(lockDisk);
  headers();
  if(!ok||(!csv&&!isPicture(scratch,e))){web.send(409,"text/plain","No complete file");return;}
  if(csv)web.sendHeader("Content-Disposition","attachment; filename=scope.csv");
  const char *mime=csv?"text/csv":e.kind==BMP?"image/bmp":e.kind==JPG?"image/jpeg":"image/png";
  sendBinary(mime,e.bytes,1);
}
static void frameReply(){
  xSemaphoreTake(lockDisk,portMAX_DELAY);
  uint32_t n=publishedBytes;
  if(n)memcpy(scratch,published,n);
  xSemaphoreGive(lockDisk);
  headers();
  auto f=(const sa_frame*)scratch;
  if(!n||sa_checksum(f)!=f->check){web.send(409,"text/plain","Frame pending");return;}
  sendBinary("application/octet-stream",n,2);
}
// One browser turn obtains the screen and its synchronized control state in
// one response. An unchanged sequence sends no body. The image CRC is still
// mandatory. Never put a ticket in a URL or log. No lock during Wi-Fi writes.
static void watchReply(){
  char state[344],meta[732];
  const uint32_t last=numberArg(web.arg("frame").c_str());
  const uint32_t prior=numberArg(web.arg("boot").c_str());
  const bool hold=web.arg("hold")=="1";
  xSemaphoreTake(lockDisk,portMAX_DELAY);
  describeControl(state,sizeof(state));
  const bool capturing=capturePending();
  const auto *f=(const sa_frame*)published;
  uint32_t kind=publishedBytes?f->kind:0, seq=kind?f->seq:0, check=kind?f->check:0;
  uint32_t n=(!hold&&(prior!=bootID||seq!=last))?publishedBytes:0;
  if(n)memcpy(scratch,published,n);
  uint32_t r=reads,w=writes,fa=millis()-frameTime,commits=publishedCount;
  xSemaphoreGive(lockDisk);
  headers();
  const auto *copy=(const sa_frame*)scratch;
  if(n&&(!sa_bounds(copy)||copy->check!=sa_checksum(copy))){
    web.send(409,"text/plain","Image incomplete");return;
  }
  int count=snprintf(meta,sizeof(meta),
    "{\"boot\":%u,\"usb\":%u,\"reads\":%u,\"writes\":%u,\"frameAge\":%u,"
    "\"kind\":%u,\"seq\":%u,\"check\":%u,\"commits\":%u,\"gentle\":%u,\"capturing\":%u,\"control\":%s}",
    bootID,unsigned(usbStarted),r,w,fa,kind,seq,check,commits,unsigned(gentleTx),unsigned(capturing),state);
  if(count<=0||size_t(count)>=sizeof(meta)){web.send(500,"text/plain","View metadata");return;}
  web.sendHeader("X-Scope-View",meta);
  if(!n){web.send(200,"application/octet-stream","");return;}
  sendBinary("application/octet-stream",n,2);
}
static void replyRecord(){
  xSemaphoreTake(lockDisk,portMAX_DELAY);
  uint32_t n=((int32_t)(millis()-recordExpires)<0)?recordBytes:0;
  if(n)memcpy(scratch,recordPage,n);
  xSemaphoreGive(lockDisk);headers();
  auto f=(const sa_frame*)scratch;
  if(!n||f->kind!=SA_RECORD||!sa_bounds(f)||sa_checksum(f)!=f->check){
    web.send(409,"text/plain","Record not ready");return;
  }
  sendBinary("application/octet-stream",n,4);
}
static void route(const char *path,bool writing,void (*fn)()){
  web.on(path,writing?HTTP_POST:HTTP_GET,[writing,fn](){
    if(!permitted(writing)){web.send(403,"text/plain","Use the local ScopeAir address");return;}
    fn();
  });
}
void setup(){
  Serial.begin(115200);
  if(trail.valid==0x41495221u&&esp_reset_reason()!=ESP_RST_POWERON){
    prevStage=trail.stage;prevBytes=trail.bytes;
  }
  gentleTx=needsPacing(esp_reset_reason(),prevStage);
  trail.valid=0x41495221u;trail.stage=0;trail.bytes=0;bootID=esp_random();
  Serial.printf("FRONT reset=%s boot=%u prev=%u/%u\n",resetName(),bootID,prevStage,prevBytes);
  lockDisk=xSemaphoreCreateMutex();
  disk=(uint8_t*)ps_malloc(capacity);scratch=(uint8_t*)ps_malloc(maxfile);
  published=(uint8_t*)ps_malloc(framesize);
  recordPage=(uint8_t*)ps_malloc(SA_PAGE+SA_HEADER);
  if(!recordPage||!disk||!scratch||!published||!lockDisk){Serial.println("FRONT insufficient PSRAM");return;}
  air::format(disk);
  USB.productName("ScopeAir Front");USB.manufacturerName("ScopeAir");USB.usbPower(500);
  volume.vendorID("ScopeAir");volume.productID("Front RAM");volume.productRevision("0800");
  volume.onRead(readDisk);volume.onWrite(writeDisk);volume.mediaPresent(true);
  usbStarted=volume.begin(blocks,S)&&USB.begin();
  antiReplay=esp_random()|1u;
  static const char* fields[]={"X-Scope-Ticket","Host","Origin","Sec-Fetch-Site"};
  web.collectHeaders(fields,4);
  route("/control",false,capability);route("/control",true,requestChange);
  route("/transfer-test",false,checkTransfer);
  route("/",false,[](){headers();web.send_P(200,"text/html; charset=utf-8",frontPage);});
#ifdef SCOPE_UI_TYPEFACE
  route("/misans.woff2",false,[](){
    web.sendHeader("Cache-Control","private, max-age=31536000, immutable");
    web.sendHeader("Cross-Origin-Resource-Policy","same-origin");
    web.sendHeader("X-Scope-Device",SCOPE_ID);
    web.send_P(200,"font/woff2",(const char*)uiType,sizeof(uiType));
  });
  route("/MiSans-License.pdf",false,[](){
    web.sendHeader("Content-Disposition","inline; filename=MiSans-License.pdf");
    web.sendHeader("X-Scope-Device",SCOPE_ID);
    web.send_P(200,"application/pdf",(const char*)uiLicense,sizeof(uiLicense));
  });
#endif
  route("/status",false,status);
  route("/image",false,[](){fileReply(false);});
  route("/csv",false,[](){fileReply(true);});
  route("/frame",false,frameReply);route("/watch",false,watchReply);
  route("/record",false,replyRecord);
  route("/io",true,localIO);route("/answer",false,getAnswer);
  web.onNotFound([](){web.send(404,"text/plain","Not found");});
  lan::begin();
  Serial.printf("FRONT 0.8.0 usb=%d lan=%d free_psram=%u\n",usbStarted,online,ESP.getFreePsram());
}
void loop(){
  lan::tick();
  if(online)web.handleClient();
  delay(2);
}
