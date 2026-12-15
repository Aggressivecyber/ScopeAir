/* Native dsomod integration for DSO2D15, without a network stack on the scope.
 * No shell, PATH lookup, socket or arbitrary SCPI argument from USB.
 * The caller builds the two SCPI words entirely from constant local tables. */
static int native_mode,panel_mode;
static uint8_t *record;
static word rec_size,rec_id,rec_page,rec_deadline,rec_ready;
static int rec_pid,rec_pipe;
static int deep_lock=-1;
static void deep_close(int cancel);
static int fill_direct(word target,int initial,int prefetch);
static word rec_method;
static int finish_local(int,int);
static int panel_active(void){
  return !panel_mode||(exists(SA_RUN)&&(!auto_mode||auto_allowed()));
}
/* A depth write may acknowledge before the hardware has refilled acquisition
 * memory. Hold a first record request after such a write only. This guard
 * is not a substitute for a trigger or for observing a completed SINGLE. */
static word depth_set_at;
static word monotonic_ms(void){
  word t[2];
  if(sys3(263,1,PTR(t),0))return 0;
  return t[0]*1000u+(word)(((uint64_t)t[1]*0x431bde83u)>>50);
}
static void depth_change(void){depth_set_at=monotonic_ms();}
static int wait_after_depth(void){
  if(!depth_set_at)return 1;
  const word pause[2]={0,40000000};
  for(int i=0;i<151&&monotonic_ms()-depth_set_at<6000u;i++){
    if(!panel_active()||sys3(162,PTR(pause),0,0))return 0;
  }
  depth_set_at=0;
  return panel_active();
}
static word seconds(void){
  word t[2];
  return sys3(263,1,PTR(t),0)?0:t[0]; /* clock_gettime(CLOCK_MONOTONIC) */
}
static int wait_child(word pid,word *status,word flags){
  register word r0 __asm__("r0")=pid;
  register word r1 __asm__("r1")=PTR(status);
  register word r2 __asm__("r2")=flags;
  register word r3 __asm__("r3")=0;
  register word r7 __asm__("r7")=114; /* wait4 */
  __asm__ volatile("svc 0":"+r"(r0):"r"(r1),"r"(r2),"r"(r3),"r"(r7):"memory","cc");
  return (int)r0;
}
static int child_status(word pid,word *status){return wait_child(pid,status,0);}
/* A toast is best effort. Only after a valid, multi-page capture has started,
 * never for polling, screen frames or individual pages. Never wait on the UI. */
static int notices,notice_pid;
static void reap_notice(void){
  if(notice_pid>0){
    word status;
    int r=wait_child((word)notice_pid,&status,1); /* WNOHANG */
    if(r==notice_pid||r==-10)notice_pid=0;
  }
}
static void capture_notice(void){
  if(!notices||rec_size<=SA_PAGE||notice_pid>0||!panel_active())return;
  int pid=sys3(2,0,0,0);
  if(!pid){
    const char *args[]={"dsomod","toast","Remote capture - display may pause",0};
    const char *env[]={"PATH=/usr/bin:/bin",0};
    sys3(11,PTR("/usr/bin/dsomod"),PTR(args),PTR(env));
    sys3(1,127,0,0);__builtin_unreachable();
  }
  if(pid>0)notice_pid=pid;
}
static uint8_t *allocate_record(word size){
  register word r0 __asm__("r0")=0;
  register word r1 __asm__("r1")=size;
  register word r2 __asm__("r2")=3;
  register word r3 __asm__("r3")=0x22; /* MAP_PRIVATE | MAP_ANONYMOUS */
  register word r4 __asm__("r4")=~0u;
  register word r5 __asm__("r5")=0;
  register word r7 __asm__("r7")=192;
  __asm__ volatile("svc 0":"+r"(r0):"r"(r1),"r"(r2),"r"(r3),"r"(r4),"r"(r5),"r"(r7):"memory","cc");
  return r0>=0xfffff001u?0:(uint8_t*)(uintptr_t)r0;
}
static void release_record(void){
  /* Close a live pipe on abort so the producer drops its record lock. */
  if(rec_pid){(void)finish_local(rec_pid,rec_pipe);rec_pid=rec_pipe=0;}
  if(deep_lock>=0)deep_close(1);
  rec_ready=rec_method=0;
  if(record)sys3(91,PTR(record),rec_size,0);
  record=0;rec_size=rec_id=rec_page=rec_deadline=0;
}
static void expire_record(void){
  if(record&&(int)(seconds()-rec_deadline)>=0)release_record();
}
/* Keep at least 8 MiB for the scope after allocating a copy of the record.
 * Fail closed on a kernel without MemAvailable or an unfamiliar proc layout. */
static int room(word bytes){
  int fd=sys3(5,PTR("/proc/meminfo"),0,0);
  if(fd<0)return 0;
  char b[512];int n=sys3(3,fd,PTR(b),sizeof(b));sys3(6,fd,0,0);
  for(int i=0;i+16<n;i++){
    if(i&&b[i-1]!='\n')continue;
    const char *key="MemAvailable:";int j=i;
    while(*key&&b[j]==*key){j++;key++;}
    if(*key)continue;
    while(j<n&&b[j]==' ')++j;
    word kb=0;
    while(j<n&&b[j]>='0'&&b[j]<='9'){
      if(kb>1000000u)return 0;
      kb=kb*10u+(word)(b[j++]-'0');
    }
    while(j<n&&b[j]==' ')++j;
    return j+1<n&&b[j]=='k'&&b[j+1]=='B'&&kb>=8192u+((bytes+1023u)>>10);
  }
  return 0;
}
static int start_local(const char *first,const char *second,int wave,int *readfd){
  int fds[2];
  if(!panel_active()||sys3(359,PTR(fds),02000000,0))return -1; /* pipe2 O_CLOEXEC */
  int pid=sys3(2,0,0,0);
  if(!pid){
    const char *args[]={"dsomod",wave?"wave":"scpi",wave?"-":first,second,0};
    const char *env[]={"PATH=/usr/bin:/bin",0};
    int ok=sys3(63,fds[1],1,0);
    sys3(6,fds[0],0,0);sys3(6,fds[1],0,0);
    if(ok==1)sys3(11,PTR("/usr/bin/dsomod"),PTR(args),PTR(env));
    sys3(1,127,0,0);__builtin_unreachable();
  }
  sys3(6,fds[1],0,0);
  if(pid<0){sys3(6,fds[0],0,0);return -1;}
  *readfd=fds[0];return pid;
}
static int finish_local(int pid,int fd){
  sys3(6,fd,0,0);
  word rc=~0u;int res;
  do{res=child_status((word)pid,&rc);}while(res==-4);
  return res==pid&&!rc;
}
static int local_text(const char *first,const char *second,char *dst,word cap){
  int fd,pid=start_local(first,second,0,&fd);
  if(pid<0)return 0;
  word used=0;int n=-1;
  while(used<cap-1){
    n=sys3(3,fd,PTR(dst+used),cap-1-used);
    if(n==-4)continue;
    if(n<=0)break;
    used+=(word)n;
  }
  if(!finish_local(pid,fd)||n||!panel_active())return 0;
  while(used&&(dst[used-1]=='\n'||dst[used-1]=='\r'))--used;
  for(word i=0;i<used;i++)if(dst[i]<' '||dst[i]>'~')return 0;
  dst[used]=0;return used!=0;
}
static word digits9(const uint8_t*p){
  word n=0;
  for(int i=0;i<9;i++){
    if(p[i]<'0'||p[i]>'9')return ~0u;
    n=10*n+(p[i]-'0');
  }
  return n;
}
static word record_length(const uint8_t *h){
  word bytes=digits9(h+11),first=digits9(h+2);
  if(h[0]!='#'||h[1]!='9'||bytes<2000||bytes>SA_RECORD_MAX-128u||
     first<128||first>bytes+128u||digits9(h+20)!=0||
     (h[75]!='1'&&h[75]!='0')||(h[76]!='1'&&h[76]!='0')||
     (h[75]=='0'&&h[76]=='0')||h[77]!='0'||h[78]!='0')return 0;
  return bytes+128u;
}
/* Consume a single Quick Fetch producer. At most one page is in flight over
 * USB. Keep draining the child while the PC receives earlier pages, so a Wi-Fi
 * delay cannot hold the acquisition stopped. The last page only leaves after
 * clean EOF, a successful exit and an exact byte count. */
static int fill_record(word target,int wait){
  if(!record||target>rec_size)return 0;
  while(rec_pid&&rec_ready<target){
    if(!panel_active())return 0;
    if(!wait){
      struct {int fd;short events,revents;} item={rec_pipe,1,0};
      int ready=sys3(168,PTR(&item),1,0);
      if(!ready||ready==-4)return 1; /* no input yet */
      if(ready!=1||!(item.revents&1))return 0;
    }
    word need=target-rec_ready;
    if(need>65536u)need=65536u;
    int k=sys3(3,rec_pipe,PTR(record+rec_ready),need);
    if(k==-4)continue;
    if(k<=0||(word)k>need)return 0;
    rec_ready+=(word)k;
  }
  if(rec_ready==rec_size&&(rec_pid||deep_lock>=0)){
    uint8_t extra;
    int n;
    do{n=sys3(3,rec_pipe,PTR(&extra),1);}while(n==-4);
    int clean=finish_local(rec_pid,rec_pipe);
    rec_pid=rec_pipe=0;
    if(n||!clean||!panel_active())return 0;
  }
  return rec_ready>=target;
}
static void prefetch_record(void){
  if(deep_lock>=0){
    if(!fill_direct(rec_size,0,1))release_record();
    return;
  }
  if(!rec_pid||!record)return;
  word target=rec_ready+131072u;
  if(!fill_record(target>rec_size?rec_size:target,0))release_record();
}
static int fetch_record(word id){
  release_record();
  if(!room(0))return 0;
  int fd,pid=start_local(0,0,1,&fd);
  if(pid<0)return 0;
  rec_pid=pid;rec_pipe=fd;
  uint8_t head[128];
  if(transfer(fd,3,head,sizeof(head)))rec_size=record_length(head);
  if(rec_size&&room(rec_size)&&panel_active())record=allocate_record(rec_size);
  if(!record){release_record();return 0;}
  for(word i=0;i<128;i++)record[i]=head[i];
  rec_ready=128;rec_id=id;capture_notice();return 1;
}
static int choose_page(word id,word page,word method){
  expire_record();
  if(page==1){
    release_record();
    if(!wait_after_depth())return 0;
    if(method==SA_FAST_RECORD){
      if(!fill_direct(SA_PAGE,1,0)){release_record();return 0;}
      rec_id=id;
    }else if(!fetch_record(id))return 0;
    rec_method=method;
  }
  if(!record||method!=rec_method||page!=rec_page+1||(page-1)*SA_PAGE>=rec_size)return 0;
  word target=page*SA_PAGE;
  if(target>rec_size)target=rec_size;
  if(rec_ready<target&&!(method==SA_FAST_RECORD?fill_direct(target,0,0):fill_record(target,1))){
    release_record();return 0;
  }
  rec_page=page;rec_deadline=seconds()+60;return 1;
}
static int send_page(int fd,word seq,word session_id,word reply_id){
  word off=(rec_page-1)*SA_PAGE,bytes=rec_size-off;
  if(bytes>SA_PAGE)bytes=SA_PAGE;
  if(!record||off+bytes>rec_ready||(off+bytes==rec_size&&rec_pid))return 0;
  sa_init(&frame,seq);frame.kind=SA_RECORD;
  frame.sample_rate=rec_size;frame.channel_mask=off;frame.points=rec_id;
  frame.session=session_id;frame.ack=reply_id;frame.result=SA_MATCH;
  frame.setting=rec_method;frame.choice=rec_page;frame.actual=rec_size;frame.bytes=bytes;
  for(word i=0;i<bytes;i++)frame.body[i]=record[off+i];
  frame.check=sa_checksum(&frame);
  int ok=panel_active()&&commit(fd);
  if(!ok||bytes+off==rec_size)release_record();
  return ok;
}
