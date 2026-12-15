/* Local DSO2D15 front-panel adapter. Public dsomod keypad mapping.
 * Linux input_event on this 32-bit ARM system is 16 bytes.
 * Inspect the device name only. No keyboard input is read or recorded.
 */
static int keypad_open(void){
  static char path[]="/dev/input/event0";
  for(int i=0;i<8;i++){
    path[16]=(char)('0'+i);
    int fd=sys3(5,PTR(path),02100002,0); /* nofollow, cloexec, rdwr */
    if(fd<0)continue;
    char name[64];name[0]=0;name[63]=0;
    int ret=sys3(54,fd,0x803f4506u,PTR(name)); /* EVIOCGNAME(63) */
    if(ret>0&&ret<=63){
      name[ret]=0;
      if(eq(name,"afg3050_kbd"))return fd;
    }
    sys3(6,fd,0,0);
  }
  return -1;
}
static int key_event(int fd,word key,word state){
  word ev[8]={0,0,1u|(key<<16),state,0,0,0,0};
  return sys3(4,fd,PTR(ev),sizeof(ev))==(int)sizeof(ev);
}
static int press_one(const uint8_t*p,word n){
  word k=sa_keycode(p,n);
  if(!k||!panel_active())return 0;
  int fd=keypad_open();if(fd<0)return 0;
  int down=panel_active()&&key_event(fd,k,1);
  const word dt[2]={0,k>=37?20000000u:60000000u};
  if(down)sys3(162,PTR(dt),0,0);
  /* Release even if the panel user pressed Stop during the down interval. */
  int up=key_event(fd,k,0);
  sys3(6,fd,0,0);
  if(!down||!up)return 0;
  const word gap[2]={0,k>=37?60000000u:120000000u};
  sys3(162,PTR(gap),0,0);
  return 1;
}
