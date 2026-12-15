#pragma once
// The WebServer loop owns scratch. Never wait for a reply while holding lockDisk.
static bool sendAnswer(uint32_t epoch,uint32_t id){
  xSemaphoreTake(lockDisk,portMAX_DELAY);
  const auto *r=(const sa_frame*)recordPage;
  uint32_t length=0;
  if(recordBytes&&millis()-replyTime<60000&&r->kind==SA_REPLY&&r->session==epoch&&
     r->ack==id&&r->session==pending.session&&r->ack==pending.id&&
     r->points==outbox.integrity&&pending.setting==SA_IO_KEY&&r->choice==pending.choice&&
     sa_bounds(r)&&r->bytes+SA_HEADER==recordBytes){
    length=recordBytes;memcpy(scratch,recordPage,length);
  }
  xSemaphoreGive(lockDisk);
  if(!length)return false;
  auto *copy=(const sa_frame*)scratch;
  if(sa_checksum(copy)!=copy->check)return false;
  xSemaphoreTake(lockDisk,portMAX_DELAY);
  refresh(activeState());
  bool canReuse=!commandPending&&pending.id==id&&copy->points==outbox.integrity&&!expired;
  uint32_t ticket=canReuse?antiReplay:0;
  xSemaphoreGive(lockDisk);
  char buf[18];snprintf(buf,sizeof(buf),"%u",ticket);web.sendHeader("X-Scope-Ticket",buf);
  sendBinary("application/octet-stream",length,5);
  return true;
}
static void pendingAck(uint32_t id){
  char buf[46];snprintf(buf,sizeof(buf),"{\"queued\":1,\"id\":%u}",id);
  web.send(202,"application/json",buf);
}
static void getAnswer(){
  headers();
  uint32_t epoch=numberArg(web.arg("session").c_str()),id=numberArg(web.arg("id").c_str());
  if(!id||!epoch){web.send(400,"text/plain","Missing request");return;}
  if(sendAnswer(epoch,id))return;
  xSemaphoreTake(lockDisk,portMAX_DELAY);
  refresh(activeState());
  bool waiting=commandPending&&pending.id==id&&pending.session==epoch;
  xSemaphoreGive(lockDisk);
  if(waiting)pendingAck(id);
  else web.send(409,"text/plain","Reply unavailable; do not resend automatically");
}
static void localIO(){
  headers();
  const auto text=web.arg("plain");
  const uint8_t *bytes=(const uint8_t*)text.c_str();
  const uint32_t n=text.length();
  uint32_t tick=numberArg(web.header("X-Scope-Ticket").c_str());
  uint32_t epoch=numberArg(web.arg("session").c_str()),seq=numberArg(web.arg("frame").c_str());
  if(!tick||!epoch||!seq||!n||n>SA_IO_TEXT){web.send(400,"text/plain","Invalid request");return;}
  uint32_t count=sa_count(bytes,n,true);
  if(!count){web.send(422,"text/plain","Unsupported command");return;}
  xSemaphoreTake(lockDisk,portMAX_DELAY);
  bool ok=enqueue(tick,epoch,seq,SA_IO_KEY,count,bytes,n);
  uint32_t id=pending.id;
  xSemaphoreGive(lockDisk);
  if(!ok){web.send(409,"text/plain","Busy, outdated or source mode disabled");return;}
  uint32_t start=millis();
  do{
    if(sendAnswer(epoch,id))return;
    delay(3);
  }while(millis()-start<1250);
  // Never resend the command on timeout; only the reply may be polled.
  pendingAck(id);
}
