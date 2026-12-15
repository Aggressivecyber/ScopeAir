/* Dsomod v0.11.0's documented local instrument transport (scpi.c).
 * One local AF_UNIX connection per checked batch. No IP on the instrument.
 * The scope receives only canonical command headers and inert ASCII arguments.
 */
#include "../src/io.h"
#include "keys.h"
static int source_armed,io_pending;
static word io_end;
static word now_ms(void){return monotonic_ms();}
static int connect_scpi(void){
  static const uint8_t addr[]={1,0,0,'d','s','o','m','o','d','-','s','c','p','i'};
  int fd=sys3(281,1,1|02000000,0); /* socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0) */
  if(fd<0)return -1;
  if(sys3(283,fd,PTR(addr),sizeof(addr))){sys3(6,fd,0,0);return -1;}
  return fd;
}
static int send_scpi(int fd,const char *cmd,word n){
  register word r0 __asm__("r0")=(word)fd;
  register word r1 __asm__("r1")=PTR(cmd);
  register word r2 __asm__("r2")=n;
  register word r3 __asm__("r3")=0x4000; /* MSG_NOSIGNAL */
  register word r7 __asm__("r7")=289;
  __asm__ volatile("svc 0":"+r"(r0):"r"(r1),"r"(r2),"r"(r3),"r"(r7):"memory","cc");
  return (int)r0;
}
static int read_scpi(int fd,uint8_t*dst,word n){
  while(n){
    struct {int fd;short events,revents;} item={fd,1,0};
    int left=(int)(io_end-now_ms());
    if(left<=0||!panel_active())return 0;
    int poll=sys3(168,PTR(&item),1,left>300?300:(word)left);
    if(!poll||poll==-4)continue;
    if(poll!=1||!(item.revents&1))return 0;
    int r=sys3(3,fd,PTR(dst),n);
    if(r==-4)continue;
    if(r<=0||(word)r>n)return 0;
    dst+=r;n-=(word)r;
  }
  return 1;
}
static void put_word(uint8_t*p,word n){
  p[0]=(uint8_t)n;p[1]=(uint8_t)(n>>8);p[2]=(uint8_t)(n>>16);p[3]=(uint8_t)(n>>24);
}
/* ScopeAir extension. Query the record through the public :WAVeform command.
 * No depth change or explicit RUN/STOP. Reading may briefly pause the scope. The PC receives a
 * single answer even if phoenix divides a short acquisition among many packets. */
static int fast_read(int fd,const char *cmd,uint8_t *dst,word limit,word *used){
  word n=0;while(cmd[n])n++;
  if(!panel_active()||send_scpi(fd,cmd,n)!=(int)n)return 0;
  *used=0;
  for(;;){
    word k;
    if(!read_scpi(fd,(uint8_t*)&k,4))return 0;
    if(!k)return 1;
    if(k>limit-*used||!read_scpi(fd,dst+*used,k))return 0;
    *used+=k;
  }
}
/* Direct, read-only variant of Quick Fetch for large records. Bounded groups
 * reuse a single local connection per group. Ownership stays with the same
 * reader for the whole capture. No CFG writes, no retry on partial data. */
static int deep_read(int fd,const char *q,uint8_t *p,word limit,word *n){
  io_end=now_ms()+8000u;
  return fast_read(fd,q,p,limit,n);
}
static void deep_close(int cancel){
  if(deep_lock<0)return;
  if(cancel&&panel_active()){
    int fd=connect_scpi();
    if(fd>=0){
      uint8_t p[48];word n;
      (void)deep_read(fd,"#REC\n",p,sizeof(p),&n);
      sys3(6,fd,0,0);
    }
  }
  sys3(6,deep_lock,0,0);deep_lock=-1;
}
static int fill_direct(word target,int initial,int prefetch){
  if(!panel_active())return 0;
  if(initial){
    if(record||deep_lock>=0||!room(0))return 0;
    const char *name="/tmp/dsomod-wave.lock";
    int lk=sys3(5,PTR(name),02100102,0644);
    if(lk<0)return 0;
    if(sys3(143,lk,6,0)){sys3(6,lk,0,0);return 0;}
    deep_lock=lk;
  }
  int fd=-1,ok=0;
  word packet=0,empty=0,n=0;
  uint8_t *p=frame.body;
  if(deep_lock<0)return 0;
  while(rec_ready<target){
    if(!panel_active())goto done;
    if(fd<0){
      fd=connect_scpi();
      if(fd<0)goto done;
      if(!rec_ready&&!deep_read(fd,"#REC\n",p,48,&n))goto done;
    }
    if(!deep_read(fd,"PRIVate:WAVeform:DATA:ALL?\n",p,65536u,&n))goto done;
    if(!rec_ready&&n==11&&p[0]=='#'&&p[1]=='9'&&!digits9(p+2)&&empty++<16){
      if(!deep_read(fd,":RUNning?\n",p,48,&n))goto done;
      if(n>=3&&p[0]=='O'&&p[1]=='F'&&p[2]=='F')goto done;
      const word delay[2]={0,120000000};
      if(sys3(162,PTR(delay),0,0))goto done;
      continue;
    }
    if(n<=128||p[0]!='#'||p[1]!='9')goto done;
    word declared=digits9(p+2),total=digits9(p+11),pos=digits9(p+20);
    if(declared<=128||declared>n||n-declared>2)goto done;
    for(word j=declared;j<n;++j)if(p[j]&&p[j]!='\r'&&p[j]!='\n')goto done;
    if(!rec_ready){
      rec_size=record_length(p);
      if(!rec_size||!room(rec_size)||!(record=allocate_record(rec_size)))goto done;
      if(target>rec_size)target=rec_size;
      for(word j=0;j<128;j++)record[j]=p[j];
      rec_ready=128;
    }
    if(total!=rec_size-128||pos!=rec_ready-128||declared-128>rec_size-rec_ready)goto done;
    for(word j=31;j<88;j++)if(p[j]!=record[j])goto done;
    if(rec_ready==128)capture_notice();
    for(word j=128;j<declared;j++)record[rec_ready++]=p[j];
    /* Occasionally release the local connection, and prefetch only a few
     * packets before polling for the next page, stop or disconnect. */
    if(++packet%32u==0u){sys3(6,fd,0,0);fd=-1;}
    if(prefetch&&packet==3)break;
    if(packet>1024u)goto done;
  }
  ok=1;
done:
  if(fd>=0)sys3(6,fd,0,0);
  if(!ok||rec_ready==rec_size)deep_close(!ok);
  return ok;
}
static word read_capture(int fd,word *code,uint8_t*p,word limit){
  word n;
  word got=0,total=0;
  for(word packets=0;packets<48;packets++){
    uint8_t *tmp=frame.body+96000;
    if(!fast_read(fd,"PRIVate:WAVeform:DATA:ALL?\n",tmp,SA_PAGE-96000,&n)){*code=5;return 0;}
    /* On the very first read phoenix may take about a second to prepare the record.
     * Only poll the documented empty marker, never retry a setter or a partial record. */
    if(!got&&n>=11&&n<128&&tmp[0]=='#'&&tmp[1]=='9'&&digits9(tmp+2)==0&&packets<17){
      if(!fast_read(fd,":RUNning?\n",tmp,48,&n)){*code=5;return 0;}
      if(n>=3&&tmp[0]=='O'&&tmp[1]=='F'&&tmp[2]=='F'){*code=8;return 0;}
      const word delay[2]={0,120000000};
      if(sys3(162,PTR(delay),0,0)){*code=8;return 0;}
      continue;
    }
    if(n<128){*code=8;return 0;}
    word stated=digits9(tmp+2),available=digits9(tmp+11),pos=digits9(tmp+20);
    if(!got){
      word len=record_length(tmp);
      if(!len||len>limit){*code=9;return 0;}
      total=len-128;
      for(word j=0;j<128;j++)p[j]=tmp[j];
    }
    if(stated<=128||stated>n||available!=total||pos!=got||tmp[0]!='#'||tmp[1]!='9'||
       stated-128u>total-got||(n-stated)>2){*code=9;return 0;}
    for(word j=stated;j<n;j++)if(tmp[j]!='\n'&&tmp[j]!='\r'&&tmp[j]){*code=9;return 0;}
    /* Reject a mid-record change of acquisition parameters. */
    for(word j=31;j<88;j++)if(tmp[j]!=p[j]){*code=9;return 0;}
    for(word j=128;j<stated;j++)p[128+got++]=tmp[j];
    if(got==total){
      return 128u+total;
    }
  }
  *code=9;return 0;
}
static word fast_fetch(int fd,word *code,word count){
  uint8_t *p=frame.body+12;
  word n=0;
  if(!fast_read(fd,":ACQuire:POINts?\n",p,48,&n)){*code=5;return 0;}
  word depth=0;
  for(word j=0;j<n;j++){
    if(p[j]>='0'&&p[j]<='9'&&depth<=1000000)depth=depth*10u+(p[j]-'0');
    else if(p[j]!=' '&&p[j]&&p[j]!='\n'&&p[j]!='\r'){*code=7;return 0;}
  }
  if(!depth||depth>40000u){*code=7;return 0;}
  if(count>1&&depth!=4000u){*code=12;return 0;}
  /* Follow Quick Fetch's ownership protocol. Clear any abandoned record under the same lock. */
  if(!fast_read(fd,"#REC\n",p,48,&n)){*code=5;return 0;}
  if(count==1){
    word size=read_capture(fd,code,p,80128u);
    if(!size)return 0;
    put_word(frame.body+8,size);
    return 12+size;
  }
  /* Up to four independent complete captures. Not a continuous ADC stream.
   * Complete each record before its successor. Keep the reader lock throughout
   * and use one depth check and one preparation command per group. */
  word at=8,t0=now_ms();
  put_word(p,0x31535242u); /* BRS1 */
  put_word(p+4,count);
  for(word i=0;i<count;i++){
    uint8_t *dst=p+at+8;
    word size=read_capture(fd,code,dst,8128u);
    if(!size)return 0;
    if(i){
      if(size!=digits9(p+16+11)+128u){*code=9;return 0;}
      for(word j=31;j<88;j++)if(dst[j]!=p[16+j]){*code=9;return 0;}
    }
    put_word(p+at,now_ms()-t0);
    put_word(p+at+4,size);at+=size+8;
  }
  put_word(frame.body+8,at);
  return 12+at;
}
static word fast_record(int fd,word *code,word count){
  io_end=now_ms()+7000u;
  const char *name="/tmp/dsomod-wave.lock";
  int lk=sys3(5,PTR(name),02100102,0644);
  if(lk<0){*code=10;return 0;}
  if(sys3(143,lk,6,0)){sys3(6,lk,0,0);*code=10;return 0;}
  word size=fast_fetch(fd,code,count);
  if(!size&&(*code==8||*code==9)&&panel_active()){
    uint8_t buf[48];word n;
    (void)fast_read(fd,"#REC\n",buf,48,&n);
  }
  sys3(6,lk,0,0);
  return size;
}
/* No automatic retry. The remote instrument may already have handled a setter. */
static word instrument_batch(const sa_io*m,word *failed,word *code){
  if(depth_set_at&&m->req.choice==1){
    char single[257];
    int n=sa_line(m->lines,m->len,source_armed,1,single);
    if(n>0&&(eq(single,":AIR:WAVE?")||eq(single,":WAVeform:DATA:ALL?")||
                 eq(single,":WAVeform:DATA:DISP?")||
                 (n==13&&single[11]==' '&&(single[11]=0,eq(single,":AIR:BURST?"))))){
      if(!wait_after_depth()){*code=2;*failed=1;return 0;}
    }
  }
  int fd=connect_scpi();
  if(fd<0){*code=1;return 0;}
  word start=0,nout=8,index=0;
  io_end=now_ms()+7000u;
  put_word(frame.body,0x36304153u); /* SA06 */
  put_word(frame.body+4,m->req.choice);
  for(word end=0;end<=m->len;end++){
    if(end<m->len&&m->lines[end]!='\n')continue;
    *failed=++index;
    char cmd[257];
    int n=sa_line(m->lines+start,end-start,source_armed,m->req.choice==1,cmd);
    if(n<=0||n>255||!panel_active()||(int)(io_end-now_ms())<=0){*code=2;goto bad;}
    if(n>9&&cmd[0]==':'&&cmd[1]=='A'&&cmd[2]=='I'&&cmd[3]=='R'&&cmd[4]==':'&&
       cmd[5]=='K'&&cmd[6]=='E'&&cmd[7]=='Y'&&cmd[8]==' '){
      sys3(6,fd,0,0); /* Do not hold the instrument socket while emulating a detent. */
      if(!press_one((const uint8_t*)cmd+9,(word)n-9)){*code=11;return 0;}
      put_word(frame.body+8,0);
      return 12;
    }
    if(n>=10&&cmd[0]==':'&&cmd[1]=='A'&&cmd[2]=='I'&&cmd[3]=='R'&&
       cmd[4]==':'&&cmd[5]=='M'&&cmd[6]=='E'&&cmd[7]=='A'&&cmd[8]=='S'&&cmd[9]=='?'){
      /* Fixed local dsomod measurement requests: never accept an arbitrary mask. */
      const char *q=n==10?"#MEAS\n":n==16?"#MEAS 43f 43f\n":"#MEAS ffffffff ffffffff\n";
      word size;
      if(!fast_read(fd,q,frame.body+12,1371,&size)||!size){*code=5;goto bad;}
      const uint8_t *a=frame.body+12;
      int ok=(size==1&&(a[0]==0||a[0]==2))||
        (size>=1307&&a[0]==1&&a[1306]<=32&&size==1307u+2u*a[1306]);
      if(!ok){*code=13;goto bad;}
      sys3(6,fd,0,0);put_word(frame.body+8,size);return 12+size;
    }
    if(n==13&&cmd[11]==' '&&cmd[12]>='2'&&cmd[12]<='4'){
      cmd[11]=0;
      if(eq(cmd,":AIR:BURST?")){
        word size=fast_record(fd,code,(word)(cmd[12]-'0'));sys3(6,fd,0,0);return size;
      }
      cmd[11]=' ';
    }
    if(eq(cmd,":AIR:WAVE?")){
      word size=fast_record(fd,code,1);sys3(6,fd,0,0);return size;
    }
    int query=0;for(int j=0;j<n;j++)if(cmd[j]=='?')query=1;
    cmd[n++]='\n';
    if(send_scpi(fd,cmd,(word)n)!=n){*code=3;goto bad;}
    if(nout>SA_PAGE-4){*code=4;goto bad;}
    word base=nout;nout+=4;
    for(;;){
      word k=0;
      if(!read_scpi(fd,(uint8_t*)&k,4)){*code=5;goto bad;}
      if(!k)break;
      if(k>SA_PAGE-nout){*code=4;goto bad;}
      if(!read_scpi(fd,frame.body+nout,k)){*code=5;goto bad;}
      nout+=k;
    }
    if(!query&&n>16){
      const char*prefix=":ACQuire:POINts ";
      int j=0;while(prefix[j]&&cmd[j]==prefix[j])j++;
      if(!prefix[j])depth_change();
    }
    if(query&&nout==base+4){*code=6;goto bad;}
    put_word(frame.body+base,nout-base-4);start=end+1;
  }
  sys3(6,fd,0,0);
  return nout;
bad:
  sys3(6,fd,0,0);return 0;
}
static void make_io(const sa_io*m){
  word failed=0,code=0;
  sa_init(&frame,1);frame.kind=SA_REPLY;
  word t=now_ms();
  word n=instrument_batch(m,&failed,&code);
  frame.sample_rate=now_ms()-t;frame.points=m->integrity;
  frame.channel_mask=source_armed?SA_SOURCE_TAG:SA_CONTROL_TAG;
  if(!n){
    put_word(frame.body,0x21454153u); /* SAE! */
    put_word(frame.body+4,failed);put_word(frame.body+8,code);n=12;
  }
  frame.bytes=n;io_pending=1;
}
