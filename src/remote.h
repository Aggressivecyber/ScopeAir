#pragma once
#include "io.h"
// The USB thread calls readDisk(). Only inject the command sector into the read-only
// AIRCTRL.BIN payload. Never mutate the FAT or an existing user file.
static sa_io outbox={};
static sa_request& pending=outbox.req;
static uint32_t replyTime=0;
static const sa_frame *activeState(){
  const auto *f=(const sa_frame*)published;
  const auto *r=(const sa_frame*)recordPage;
  if(publishedBytes&&recordBytes&&r->kind==SA_REPLY&&r->session==f->session&&
     (int32_t)(r->seq-f->seq)>0&&millis()-replyTime<2200)return r;
  return f;
}
static uint32_t postedAt=0, antiReplay=0, nextCommand=0;
static uint32_t recordExpires=0;
static bool commandPending=false, expired=false;
static void overlayCommand(uint32_t offset,void*bytes,uint32_t size){
  const uint32_t start=ctrlStart*S;
  if(offset>=start+sizeof(outbox)||offset+size<=start)return;
  uint32_t first=(offset>start?offset:start);
  uint32_t end=(offset+size<start+uint32_t(sizeof(outbox))?offset+size:start+uint32_t(sizeof(outbox)));
  uint8_t *dst=(uint8_t*)bytes+(first-offset);
  const auto *f=activeState();
  static const uint8_t empty[SA_IO_SLOT]={'S','A','C','T','R','L','0','1'};
  bool show=publishedBytes&&commandPending&&millis()-postedAt<2500&&
      f->session==pending.session&&f->ack<pending.id;
  memcpy(dst,(show?(const uint8_t*)&outbox:empty)+(first-start),end-first);
}
// Caller holds lockDisk. Only trust control state after checking the frame CRC.
static bool live(const sa_frame *f){
  return publishedBytes&&millis()-(f->kind==SA_REPLY?replyTime:frameTime)<2200&&f->session&&
    f->kind!=SA_SAMPLES&&f->result!=SA_IO&&sa_bounds(f)&&f->check==sa_checksum(f);
}
static void refresh(const sa_frame*f){
  if(!commandPending)return;
  if(publishedBytes&&f->session==pending.session&&f->ack==pending.id&&
      f->choice==pending.choice&&f->setting==pending.setting&&f->check==sa_checksum(f)){
    commandPending=false;expired=false;
  }else if(millis()-postedAt>=((pending.setting==4||pending.setting==SA_FAST_RECORD)?(pending.choice==1?360000u:90000u):(pending.setting==SA_IO_KEY?16500u:8500u))||!publishedBytes||f->session!=pending.session){
    commandPending=false;expired=true;
  }
}
// This describes a pending waveform transaction, not the instrument's RUN bit.
// No extra instrument queries while streaming. Call under lock after refresh.
static bool capturePending(){
  if(!commandPending)return false;
  if(pending.setting==4||pending.setting==SA_FAST_RECORD)return true;
  if(pending.setting!=SA_IO_KEY||pending.choice!=1||!outbox.len||outbox.len>SA_IO_TEXT)return false;
  const uint8_t *p=outbox.lines;
  uint32_t n=0;while(n<outbox.len&&p[n]!=' ')n++;
  return sa_head(":AIR:WAVE?",p,n)||sa_head(":AIR:BURST?",p,n)||
    sa_head(":WAVeform:DATA:DISP?",p,n)||sa_head(":WAVeform:DATA:ALL?",p,n);
}
// Caller holds lockDisk, so the status and current screen come from one point in time.
static void describeControl(char *response,size_t capacity){
  auto f=activeState();
  refresh(f);
  bool ok=live(f);
  snprintf(response,capacity,
    "{\"enabled\":%u,\"session\":%u,\"frame\":%u,\"ticket\":%u,\"pending\":%u,"
    "\"ack\":%u,\"result\":%u,\"setting\":%u,\"choice\":%u,\"actual\":%u,\"io\":%u,\"source\":%u}",
    unsigned(ok),ok?f->session:0,ok?f->seq:0,ok?antiReplay:0,
    commandPending?pending.id:0,ok?f->ack:0,expired?SA_ACK_TIMEOUT:ok?f->result:0,
    ok?f->setting:0,ok?f->choice:0,ok?f->actual:0,
    unsigned(ok&&(f->channel_mask&0xfffffffeu)==SA_CONTROL_TAG),unsigned(ok&&f->channel_mask==SA_SOURCE_TAG));
  if(capacity)response[capacity-1]=0;
}
static void capability(){
  char response[400];headers();
  xSemaphoreTake(lockDisk,portMAX_DELAY);
  describeControl(response,sizeof(response));
  xSemaphoreGive(lockDisk);web.send(200,"application/json",response);
}
static bool enqueue(uint32_t ticket,uint32_t session,uint32_t srcFrame,uint32_t key,uint32_t value,const uint8_t*lines=nullptr,uint32_t bytes=0){
  auto f=activeState();
  refresh(f);
  if(commandPending||!ticket||ticket!=antiReplay||!live(f)||session!=f->session||
      !srcFrame||srcFrame>f->seq||f->seq-srcFrame>8||!sa_options(key,value))return false;
  if(key==SA_IO_KEY&&(!lines||!bytes||bytes>SA_IO_TEXT||(f->channel_mask&0xfffffffeu)!=SA_CONTROL_TAG||
        value!=sa_count(lines,bytes,f->channel_mask==SA_SOURCE_TAG)))return false;
  if((key==4||key==SA_FAST_RECORD) && value>1){
    const auto *last=(const sa_frame*)recordPage;
    if(!recordBytes || last->kind!=SA_RECORD || last->setting!=key || last->session!=session ||
      (int32_t)(millis()-recordExpires)>=0 || value!=last->choice+1 ||
      (value-1)*SA_PAGE>=last->actual || !sa_bounds(last) || sa_checksum(last)!=last->check)return false;
  }
  if(nextCommand<f->ack)nextCommand=f->ack;
  if(nextCommand==0xffffffffu)return false;
  memset(&outbox,0,sizeof(outbox));
  memcpy(pending.magic,"SACTRL01",8);
  pending.session=session;pending.id=++nextCommand;pending.based_on=f->seq;
  pending.setting=key;pending.choice=value;pending.check=sa_ctrl_crc(&pending);
  if(key==SA_IO_KEY){
    outbox.len=bytes;memcpy(outbox.lines,lines,bytes);
    outbox.integrity=sa_integrity(&outbox);
  }
  postedAt=millis();commandPending=true;expired=false;
  uint32_t old=antiReplay;
  do{antiReplay=esp_random();if(antiReplay==old)antiReplay^=0x55ab3281u;}while(!antiReplay);
  return true;
}
static uint32_t numberArg(const char*s){
  if(!s||!*s)return 0;
  uint32_t n=0;
  for(;*s;++s){
    if(*s<'0'||*s>'9'||n>429496729u||(n==429496729u&&*s>'5'))return 0;
    n=n*10+uint32_t(*s-'0');
  }
  return n;
}
static void requestChange(){
  headers();
  const auto ticket=numberArg(web.header("X-Scope-Ticket").c_str());
  const auto epoch=numberArg(web.arg("session").c_str());
  const auto seq=numberArg(web.arg("frame").c_str());
  const auto target=numberArg(web.arg("setting").c_str());
  const auto choice=numberArg(web.arg("choice").c_str());
  xSemaphoreTake(lockDisk,portMAX_DELAY);
  bool ok=enqueue(ticket,epoch,seq,target,choice);
  xSemaphoreGive(lockDisk);
  if(ok){
    char response[56];
    snprintf(response,sizeof(response),"{\"queued\":1,\"id\":%u}",pending.id);
    web.send(202,"application/json",response);
  }
  else web.send(409,"application/json","{\"queued\":0}");
}
