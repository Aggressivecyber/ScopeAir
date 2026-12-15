/* ScopeAir ARM Linux EABI sender. No dynamic loader or device-specific hooks.
 * Reads the active true-colour framebuffer. Native mode uses the local dsomod API.
 * File writes go only to an explicitly named, preformatted
 * ScopeAir mailbox on FAT. No creation, truncation, disk access or automount. */
#include "../src/wire.h"
#include "capture_fast.h"
typedef uint32_t word;
#define PTR(p) ((word)(uintptr_t)(p))
static inline int sys3(word op,word a,word b,word c){
  register word r0 __asm__("r0")=a;
  register word r1 __asm__("r1")=b;
  register word r2 __asm__("r2")=c;
  register word r7 __asm__("r7")=op;
  __asm__ volatile("svc 0":"+r"(r0):"r"(r1),"r"(r2),"r"(r7):"memory","cc");
  return (int)r0;
}
static const uint8_t *map_readonly(int fd,word len){
  register word r0 __asm__("r0")=0;
  register word r1 __asm__("r1")=len;
  register word r2 __asm__("r2")=1; /* PROT_READ */
  register word r3 __asm__("r3")=1; /* MAP_SHARED */
  register word r4 __asm__("r4")=(word)fd;
  register word r5 __asm__("r5")=0;
  register word r7 __asm__("r7")=192;
  __asm__ volatile("svc 0":"+r"(r0):"r"(r1),"r"(r2),"r"(r3),"r"(r4),"r"(r5),"r"(r7):"memory","cc");
  return r0>=0xfffff001u?0:(const uint8_t*)(uintptr_t)r0;
}
static void say(const char *s){word n=0;while(s[n])++n;sys3(4,1,PTR(s),n);}
static void hex(word v){
  char out[10];for(int i=0;i<8;i++)out[i]="0123456789abcdef"[(v>>(28-i*4))&15];
  out[8]=' ';out[9]=0;say(out);
}
static int eq(const char*a,const char*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static int transfer(int fd,word op,uint8_t*p,word bytes){
  while(bytes){
    int n=sys3(op,fd,PTR(p),bytes);
    if(n==-4)continue;
    if(n<=0||(word)n>bytes)return 0;
    p+=n;bytes-=(word)n;
  }return 1;
}
static sa_frame frame __attribute__((aligned(4096)));
static uint16_t image[SA_W*SA_H] __attribute__((aligned(32)));
static int direct_out;
static word varinfo[64],fixinfo[32];
#include "../src/command.h"
#include "autoboot.h"
static int mailbox(const char *path){
  /* /.../SCOPEAIR.BIN only. No symlinks on the final component. ARM O_NOFOLLOW=0100000. */
  const char*base=path;
  if(*path!='/')return -1;
  for(const char*s=path;*s;s++)if(*s=='/')base=s+1;
  if(!eq(base,"SCOPEAIR.BIN")&&!eq(base,"scopeair.bin"))return -1;
  int fd=auto_mode?port_open(auto_dir,"SCOPEAIR.BIN",2):sys3(5,PTR(path),0100000|2,0);
  word statfs[32];uint8_t id[8];
  if(fd<0||sys3(100,fd,PTR(statfs),0)||statfs[0]!=0x4d44||
     sys3(19,fd,0,2)!=(int)sizeof(frame)||sys3(19,fd,0,0)||
     !transfer(fd,3,id,8)||!sa_magic(id))return -1;
  return fd;
}
static int commit(int fd){
  /* Write body first, header last. CRC rejects frames observed between these two phases. */
  if(direct_out){
    /* Synchronous aligned writes bypass the guest page cache. The RAM disk's
     * callback copies bytes before acknowledging completion. Only commit a
     * header after a successful payload. Retain the cached path if unsupported. */
    word aligned=(frame.bytes+511u)&~511u;
    for(word n=frame.bytes;n<aligned;n++)frame.body[n]=0;
    if(sys3(19,fd,SA_HEADER,0)!=SA_HEADER)return 0;
    int result=sys3(4,fd,PTR(frame.body),aligned);
    if(result==(int)aligned){
      return !sys3(19,fd,0,0)&&sys3(4,fd,PTR(&frame),SA_HEADER)==SA_HEADER;
    }
    if(result!=-22&&result!=-95)return 0;
    if(sys3(55,fd,4,0))return 0;
    direct_out=0;
  }
  return sys3(19,fd,SA_HEADER,0)==SA_HEADER&&transfer(fd,4,frame.body,frame.bytes)&&
    !sys3(148,fd,0,0)&&!sys3(19,fd,0,0)&&transfer(fd,4,(uint8_t*)&frame,SA_HEADER)&&
    !sys3(148,fd,0,0);
}
static int fbinfo(int fd){
  return !sys3(54,fd,0x4600,PTR(varinfo))&&!sys3(54,fd,0x4602,PTR(fixinfo));
}
static int supported(void){
  word *v=varinfo,*f=fixinfo;
  /* fb_var_screeninfo and fb_fix_screeninfo offsets for 32-bit Linux. */
  if(v[0]!=SA_W||v[1]!=SA_H||(v[6]!=16&&v[6]!=24&&v[6]!=32)||v[7]||
     v[2]<SA_W||v[2]>4096||v[3]<SA_H||v[3]>4096||
     v[4]>v[2]-SA_W||v[5]>v[3]-SA_H||
     f[6]!=0||f[8]!=2||f[11]<v[2]*(v[6]>>3)||f[11]>16384||
     f[5]<(v[5]+SA_H)*f[11]||f[5]>16u*1024*1024)return 0;
  word used=0;
  for(word i=8;i<=14;i+=3){
    word n=v[i+1],s=v[i];
    if(v[i+2]||n<(i==11?6u:5u)||n>8||s>v[6]-n)return 0;
    word m=((1u<<n)-1u)<<s;if(m&used)return 0;used|=m;
  }return 1;
}
static void capture(const uint8_t*mem,int invert_rb){
  const word*v=varinfo;
  word step=v[6]>>3, stride=fixinfo[11];
  word r=v[8]+v[9]-5,g=v[11]+v[12]-6,b=v[14]+v[15]-5;
  /* The DSO2D15's LCD wires red/blue in reverse of the reported Linux bit fields.
   * Verified on matching digital image. The viewer also offers a manual swap. */
  if(invert_rb){word temp=r;r=b;b=temp;}
  uint16_t *dst=image;
  for(word y=0;y<SA_H;y++){
    const uint8_t*p=mem+(v[5]+y)*stride+v[4]*step;
    if(step==4&&!(PTR(p)&3)&&g==10&&((r==3&&b==19)||(r==19&&b==3))){
      const word *in=(const word*)p;
      if(r==3){
        for(word x=0;x<SA_W;x++){
          word a=in[x];*dst++=(uint16_t)(((a&248u)<<8)|((a>>5)&2016u)|((a>>19)&31u));
        }
      }else{
        for(word x=0;x<SA_W;x++){
          word a=in[x];*dst++=(uint16_t)(((a>>8)&63488u)|((a>>5)&2016u)|((a>>3)&31u));
        }
      }
      continue;
    }
    if(step==2&&!(PTR(p)&3)&&g==5&&((r==0&&b==11)||(r==11&&b==0))){
      const word *in=(const word*)p;word *out=(word*)dst;
      if(r==0){
        for(word x=0;x<SA_W/2;x++){
          word a=in[x];out[x]=((a&0x001f001fu)<<11)|(a&0x07e007e0u)|((a&0xf800f800u)>>11);
        }
      }else for(word x=0;x<SA_W/2;x++)out[x]=in[x];
      dst+=SA_W;continue;
    }
    for(word x=0;x<SA_W;x++,p+=step){
      word a=p[0]|((word)p[1]<<8);
      if(step>=3)a|=(word)p[2]<<16;
      if(step==4)a|=(word)p[3]<<24;
      *dst++=(uint16_t)((((a>>r)&31)<<11)|(((a>>g)&63)<<5)|((a>>b)&31));
    }
  }
}
#include "local.h"
#include "watcher.h"
#include "fast.h"
#include "remote.h"
static int samples(const char *name){
  int fd=mailbox(name);
  if(fd<0){say("No ScopeAir FAT mailbox.\n");return 5;}
  /* External acquisition provider only: SADC + rate, mask, count (LE32) + signed interleaved bytes. */
  word h[4];
  if(!transfer(0,3,(uint8_t*)h,sizeof(h))||h[0]!=0x43444153u||!h[1]||!h[2]||h[2]>3||
     !h[3]||h[3]>SA_MAX/(h[2]==3?2u:1u))return 8;
  if(!transfer(0,3,(uint8_t*)image,h[3]*(h[2]==3?2:1)))return 8;
  return sa_samples(&frame,(const int8_t*)image,h[3],h[2],h[1],1)&&commit(fd)?0:9;
}
/* The safe-mode hotkey in dsomod takes effect while Linux is running and
 * restarts phoenix without the stock launcher. This passive waiter does not
 * open the display, USB, SCPI or any socket. No sleep subprocess per tick.
 * A normal uninstall removes the local flag and cancels this waiter. */
static int await_recovery(void){
  const word nap[2]={0,450000000};
  while(!sys3(33,PTR("/tmp/scopeair.bind/active"),0,0)){ /* access F_OK */
    if(!sys3(33,PTR("/tmp/dsomod-safeboot"),0,0))return 0;
    int n=sys3(162,PTR(nap),0,0);
    if(n&&n!=-4)return 1;
  }
  return 1;
}
__attribute__((used)) int run(int argc,char **argv){
  if(argc==2&&eq(argv[1],"--await-safe"))return await_recovery();
  if(argc==2&&eq(argv[1],"--auto-watch"))return watch_auto();
  int probe=argc==2&&eq(argv[1],"--probe");
  if(argc==3&&eq(argv[1],"--points"))return samples(argv[2]);
  auto_mode=argc==3&&eq(argv[1],"--auto-source");
  notices=auto_mode;
  if(argc==4&&eq(argv[3],"--notice")&&(eq(argv[1],"--native")||eq(argv[1],"--source")||eq(argv[1],"--view"))){
    notices=1;--argc;
  }
  source_armed=auto_mode||(argc==3&&eq(argv[1],"--source"));
  native_mode=source_armed||(argc==3&&eq(argv[1],"--native"));
  panel_mode=native_mode||(argc==3&&eq(argv[1],"--view"));
  if(panel_mode&&(!eq(argv[2],"/mnt/udisk/SCOPEAIR.BIN")||!panel_active()))return 15;
  if(auto_mode&&(!startup_ok()||(auto_dir=paired_port())<0))return 15;
  int remote=native_mode||(argc==3&&eq(argv[1],"--remote"));
  if(remote&&!native_mode&&sys3(55,3,1,0)<0){say("Missing local SCPI adapter.\n");return 11;}
  int loop=panel_mode||remote||(argc==3&&eq(argv[1],"--stream"));
  if(!probe&&!loop&&!(argc==3&&eq(argv[1],"--once"))){
    say("scopeair --probe | --once|--stream|--remote|--points /MOUNT/SCOPEAIR.BIN\n");return 1;
  }
  int fb=sys3(5,PTR("/dev/fb0"),0,0);
  if(fb<0||!fbinfo(fb)){say("No accessible fb0. No output written.\n");return 2;}
  say("fb0 hex width height bpp stride bytes: ");hex(varinfo[0]);hex(varinfo[1]);hex(varinfo[6]);hex(fixinfo[11]);hex(fixinfo[5]);say("\n");
  if(!supported()){say("Unsupported framebuffer format.\n");return 3;}
  word size=fixinfo[5];
  const uint8_t *mem=map_readonly(fb,size);
  if(!mem){say("Framebuffer not readable by mmap.\n");return 4;}
  if(probe){say("Geometry and mapping OK. Screen layers unverified.\n");return 0;}
  int fd=mailbox(argv[2]);
  if(fd<0){say("No ScopeAir FAT mailbox.\n");return 5;}
  if(panel_mode&&(sys3(55,fd,2,1)<0||sys3(55,fb,2,1)<0))return 12;
  if(panel_mode&&!sys3(55,fd,4,0200000))direct_out=1; /* F_SETFL O_DIRECT */
  int commands=remote?open_control(argv[2]):-1;
  if(auto_mode)sys3(6,auto_dir,0,0);
  if(remote&&commands<0){say("Control disabled. No compatible adapter or direct mailbox.\n");return 12;}
  sys3(97,0,0,panel_mode?4:10); /* Leave the main measurement process at higher priority. */
  const word delay[2]={0,panel_mode?12000000u:85000000u};
  const word burst_delay[2]={0,6500000};
  word last_cmd=0,last_screen=0,previous_write=0;
  for(word seq=1;;seq=(seq==0xffffffffu?1u:seq+1u)){
    if(!panel_active())return 0;
    if(native_mode){reap_notice();expire_record();prefetch_record();}
    if(remote&&!control_tick(commands,seq))return 13;
    if(!panel_active())return 0;
    if(io_pending){
      frame.seq=seq;stamp_status();if(!commit(fd))return 7;
      io_pending=0;last_cmd=now_ms();
      continue;
    }
    if(native_mode&&last_cmd&&now_ms()-last_cmd<750&&
            (now_ms()-last_screen<650||now_ms()-last_cmd<90)&&
            !page_pending&&parameter==SA_IO_KEY){
      /* Wait at most 6.5 ms between polls during a burst. No extra LCD read, CRC or FAT write. */
      if(sys3(162,PTR(burst_delay),0,0))return 10;
      seq--;continue;
    }
    if(page_pending){
      if(!send_page(fd,seq,session,ackid))return 7;
      page_pending=0;
      /* A page and its following screen are separate commits. */
      seq=seq==0xffffffffu?1u:seq+1u;
    }
    if(!fbinfo(fb)||!supported()||fixinfo[5]!=size)return 6;
    word start_ms=panel_mode?now_ms():0;
    int lcd=panel_mode?sa_capture_fast(image,mem,varinfo,fixinfo):0;
    if(!lcd)capture(mem,panel_mode);
    if(panel_mode){
      word captured=now_ms();
      if(lcd)sa_rows_fast(&frame,image,seq,lcd);
      else sa_rows(&frame,image,seq);
      /* Screen frames only: timings are diagnostic, never sample rates. */
      frame.sample_rate=(direct_out?0x80000000u:0u)|(varinfo[6]<<24)|((word)lcd<<16)|((captured-start_ms)&0xffffu);
      frame.points=(previous_write<<16)|((now_ms()-captured)&0xffffu);
    }else sa_picture(&frame,image,seq);
    if(native_mode)last_screen=now_ms();
    if(remote)stamp_status();
    else if(panel_mode)frame.check=sa_checksum(&frame);
    if(!panel_active())return 0;
    word io_start=panel_mode?now_ms():0;
    if(!commit(fd)){say("Write failed; stopped.\n");return 7;}
    if(panel_mode)previous_write=now_ms()-io_start;
    if(remote&&ackstate==SA_IO)return 14;
    if(!loop)break;
    if(sys3(162,PTR(delay),0,0))return 10;
  }
  say("Transfer complete.\n");return 0;
}
__asm__(".text\n.global _start\n.type _start,%function\n_start:\n"
    "ldr r0,[sp]\nadd r1,sp,#4\nbl run\nmov r7,#1\nsvc 0\n");
