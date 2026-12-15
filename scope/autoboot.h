#include "scopeair_pair.h"
_Static_assert(sizeof(SCOPE_ID)==33,"Expected 32-byte local pairing ID");
/* Front-port auto start. The pairing ID identifies a paired board, not a
 * secret. Only use the already mounted FAT directory. No mount or USB reset.
 * Keep the recovery waiter independent of this code and of any USB I/O. */
#define SA_SLOT "/mnt/udisk/SCOPEAIR.BIN"
#define SA_DIR "/tmp/scopeair.active"
#define SA_RUN SA_DIR "/run"
#define SA_MANUAL "/tmp/scopeair.manual"
#define SA_BOUND "/tmp/scopeair.bind/active"
#define SA_NOFOLLOW 0100000
#define SA_CLOEXEC 02000000
static int auto_mode,auto_dir=-1;
static int exists(const char *p){return !sys3(33,PTR(p),0,0);}
static int auto_allowed(void){
  return exists(SA_BOUND)&&!exists(SA_MANUAL)&&!exists("/tmp/dsomod-safeboot")&&
    !exists("/tmp/dsomod-nomods")&&!exists("/tmp/dsomod-safe-mode")&&
    !exists("/tmp/kill_my_daemons")&&!exists("/dso/var/run")&&
    !exists("/tmp/dsomod-pkg.lock")&&!exists("/tmp/dsomod_restore.ready");
}
static int startup_ok(void){
  return auto_allowed()&&!exists("/tmp/dsomod_phoenix_stopped")&&
    !exists("/mnt/udisk/dsomod_safe")&&!exists("/mnt/udisk/dsomod_menu");
}
/* openat relative to one directory fd. A hot-swap between checking the tag
 * and opening either mailbox cannot redirect the sender to another disk. */
static int port_open(int dir,const char *base,int flags){
  return sys3(322,dir,PTR(base),SA_NOFOLLOW|flags);
}
static int port_check(int dir,const char *name,int bytes,const char *magic,int n){
  int fd=port_open(dir,name,SA_CLOEXEC);
  if(fd<0)return 0;
  uint8_t b[32];
  int ok=sys3(19,fd,0,2)==bytes&&!sys3(19,fd,0,0)&&transfer(fd,3,b,n);
  sys3(6,fd,0,0);
  if(!ok)return 0;
  for(int i=0;i<n;i++)if(b[i]!=(uint8_t)magic[i])return 0;
  return 1;
}
static int paired_port(void){
  if(!exists("/mnt/udisk/SCOPEID.BIN"))return -1;
  int d=sys3(5,PTR("/mnt/udisk"),SA_CLOEXEC|SA_NOFOLLOW|040000,0); /* ARM O_DIRECTORY */
  if(d<0)return -1;
  word fs[32];
  if(!sys3(100,d,PTR(fs),0)&&fs[0]==0x4d44&&
     port_check(d,"SCOPEID.BIN",32,SCOPE_ID,32)&&
     port_check(d,"SCOPEAIR.BIN",sizeof(frame),"SCOPEAIR",8)&&
     port_check(d,"AIRCTRL.BIN",SA_CTRL_SIZE,"SACTRL01",8))return d;
  sys3(6,d,0,0);return -1;
}
