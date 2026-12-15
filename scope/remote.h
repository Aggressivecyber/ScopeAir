/* Native mode calls the installed dsomod CLI. The older bench adapter
 * on fd 3 remains separate. Only table-selected settings can reach either. */
static int page_pending;
static union {sa_request req;sa_io io;uint8_t raw[SA_CTRL_SIZE];} inbox __attribute__((aligned(4096)));
static word session, ackid, ackstate, parameter, selected, measured;
static int pollio(int write_op){
  struct {int fd;short events,revents;} item={3,(short)(write_op?4:1),0};
  return sys3(168,PTR(&item),1,350)==1&&(item.revents&item.events);
}
static int emit(const char*s){
  int n=0;while(s[n])++n;
  return pollio(1)&&sys3(4,3,PTR(s),n)==n;
}
static int receive(char*dst,word limit){
  word i=0;
  while(i+1<limit){
    char ch;
    if(!pollio(0)||sys3(3,3,PTR(&ch),1)!=1)return 0;
    if(ch=='\n'){dst[i]=0;return i!=0;}
    if(ch=='\r')continue;
    if(ch<' '||ch>'~')return 0;
    dst[i++]=ch;
  }
  return 0;
}
static int identity(void){
  char id[130];
  if(native_mode){
    if(!local_text("*IDN?",0,id,sizeof(id)))return 0;
  }else if(!emit("*IDN?\n")||!receive(id,sizeof(id)))return 0;
  char *field[4]={id,0,0,0};word n=1;
  for(char*p=id;*p;p++)if(*p==','){
    if(n>=4)return 0;
    *p=0;field[n++]=p+1;
  }
  if(n!=4)return 0;
  for(n=0;n<4;n++){
    while(*field[n]==' ')++field[n];
    char *end=field[n];while(*end)++end;
    while(end>field[n]&&end[-1]==' ')*--end=0;
  }
  if(!eq(field[1],"DSO2D15"))return 0;
  if(native_mode)return eq(field[3],"3.0.1(250418.00)")||eq(field[3],"1.0.3.0.1(250418.00)");
  return eq(field[3],"3.0.1(250509.00)");
}
/* Decimal or scientific notation -> nanoSI. Reject overflow, sub-unit residues and suffixes. */
static word decode_value(const char*s){
  word value=0;int decimal=0,shift=9,count=0;
  while(*s==' ')++s;
  if(*s=='+')++s;
  while((*s>='0'&&*s<='9')||*s=='.'){
    if(*s=='.'){if(decimal)return 0;decimal=1;}
    else{
      if(value>400000000u)return 0;
      value=value*10+(word)(*s-'0');++count;
      if(decimal)--shift;
    }
    ++s;
  }
  if(!count||!value)return 0;
  if(*s=='e'||*s=='E'){
    ++s;while(*s==' ')++s;
    int negative=*s=='-';
    if(negative||*s=='+')++s;
    int exp=0;if(*s<'0'||*s>'9')return 0;
    while(*s>='0'&&*s<='9'){exp=10*exp+(*s++-'0');if(exp>15)return 0;}
    shift+=negative?-exp:exp;
  }
  while(*s==' ')++s;
  if(*s)return 0;
  while(shift<0){word v=(word)(((uint64_t)value*0xcccccccdu)>>35);if(v*10!=value)return 0;value=v;shift++;}
  while(shift>0){if(value>400000000u)return 0;value*=10;shift--;}
  return value;
}
/* Additional controls are discrete choices, never remote text. */
typedef struct {const char *key;const char *values[5];} sa_discrete;
static const sa_discrete discrete[]={
  {":RUNning",{"ON","OFF"}},
  {":CHANnel1:DISPlay",{"ON","OFF"}},
  {":CHANnel2:DISPlay",{"ON","OFF"}},
  {":CHANnel1:COUPling",{"DC","AC","GND"}},
  {":CHANnel2:COUPling",{"DC","AC","GND"}},
  {":TRIGger:SWEep",{"AUTO","NORMal","SINGle"}},
  {":TRIGger:EDGe:SOURce",{"CHANnel1","CHANnel2"}},
  {":TRIGger:EDGe:SLOPe",{"RISIng","FALLing","EITHer"}},
  {":ACQuire:POINts",{"4000","40000","400000","4000000","8000000"}},
  {":ACQuire:TYPE",{"NORMal","AVERage","PEAK","HRESolution"}},
};
static char uppercase(char a){return a>='a'&&a<='z'?(char)(a-'a'+'A'):a;}
static int same_reply(const char *s,const char *label){
  while(*s==' ')s++;
  while(*label&&uppercase(*s)==uppercase(*label)){s++;label++;}
  if(*label)return 0;
  while(*s==' ')s++;
  return !*s;
}
static int reply_matches(word key,word idx,const char *s){
  if(key<=7&&same_reply(s,idx==1?"1":"0"))return 1;
  if((key==10||key==14)&&same_reply(s,"NORM"))return idx==(key==10?2u:1u);
  if(key==10&&idx==3&&same_reply(s,"SING"))return 1;
  if(key==11&&(same_reply(s,idx==1?"CHAN1":"CHAN2")||same_reply(s,idx==1?"CH1":"CH2")))return 1;
  if(key==12&&same_reply(s,idx==1?"RISI":idx==2?"FALL":"EITH"))return 1;
  if(key==14&&((idx==2&&same_reply(s,"AVER"))||(idx==4&&same_reply(s,"HRES"))))return 1;
  return same_reply(s,discrete[key-5].values[idx-1]);
}
static void apply_request(const sa_request*c){
  static const char *const keys[]={":TIMebase:SCALe",":CHANnel1:SCALe",":CHANnel2:SCALe"};
  static const char *const timeval[]={"0.000001","0.000002","0.000005","0.00001","0.00002","0.00005","0.0001","0.0002","0.0005","0.001"};
  static const char *const divval[]={"0.01","0.02","0.05","0.1","0.2","0.5","1","2"};
  char cmd[55],result[56];word n=0;
  ackid=c->id;parameter=c->setting;selected=c->choice;ackstate=SA_IO;measured=0;
  /* Do not change any setting while stdout still carries a captured trace. */
  if(parameter!=4&&parameter!=SA_FAST_RECORD&&record){
    int incomplete=rec_pid!=0||deep_lock>=0;release_record();
    if(incomplete){ackstate=SA_RECORD_ERROR;return;}
  }
  if(parameter==SA_IO_KEY){
    ackstate=SA_IO_ERROR;
    if(native_mode&&sa_io_valid(&inbox.io,source_armed)){
      make_io(&inbox.io);
      if(frame.body[2]=='0')ackstate=SA_MATCH;
      measured=frame.bytes;
    }
    return;
  }
  if(parameter==4||parameter==SA_FAST_RECORD){
    ackstate=SA_RECORD_ERROR;
    if(native_mode&&choose_page(ackid,selected,parameter)){
      page_pending=1;ackstate=SA_MATCH;measured=rec_size;
    }
    return;
  }
  const char *key,*value;
  if(parameter>4){
    if(!native_mode||!sa_options(parameter,selected)||parameter-5>=sizeof(discrete)/sizeof(*discrete))return;
    key=discrete[parameter-5].key;value=discrete[parameter-5].values[selected-1];
  }else{
    key=keys[parameter-1];value=parameter==1?timeval[selected-1]:divval[selected-1];
  }
  while(*key)cmd[n++]=*key++;
  word stop=n;cmd[n++]=' ';
  while(*value)cmd[n++]=*value++;
  if(native_mode){
    char query[55];cmd[n]=0;
    for(word i=0;i<stop;i++)query[i]=cmd[i];
    query[stop]='?';query[stop+1]=0;
    if(!local_text(cmd,query,result,sizeof(result)))return;
  }else{
  cmd[n++]='\n';cmd[n]=0;
  if(!emit(cmd))return;
  cmd[stop]='?';cmd[stop+1]='\n';cmd[stop+2]=0;
  if(!emit(cmd)||!receive(result,sizeof(result)))return;
  }
  if(parameter>4){
    for(word idx=1;sa_options(parameter,idx);++idx){
      if(reply_matches(parameter,idx,result)){measured=idx;break;}
    }
    if(parameter==13)depth_change();
    ackstate=measured==selected?SA_MATCH:SA_WRONG;
    return;
  }
  measured=decode_value(result);
  ackstate=measured==sa_target(parameter,selected)?SA_MATCH:SA_WRONG;
}
static int read_command(int fd){
  word size=native_mode?SA_IO_SLOT:SA_CTRL_SIZE;
  return !sys3(19,fd,0,0)&&sys3(3,fd,PTR(&inbox),size)==(int)size&&sa_ctrl_magic(inbox.req.magic);
}
static int open_control(const char*path){
  char name[256];word i=0,j=0,st[32],tv[2];
  for(;path[i];++i){
    if(i>230)return -1;
    name[i]=path[i];if(path[i]=='/')j=i+1;
  }
  if(!j)return -1;
  const char*s="AIRCTRL.BIN";while(*s)name[j++]=*s++;
  name[j]=0;
  int fd=auto_mode?port_open(auto_dir,"AIRCTRL.BIN",0200000):sys3(5,PTR(name),0300000,0); /* ARM O_NOFOLLOW | O_DIRECT, read-only */
  if(fd<0||fd==3||sys3(100,fd,PTR(st),0)||st[0]!=0x4d44||
     sys3(19,fd,0,2)!=SA_CTRL_SIZE||!read_command(fd)||sys3(78,PTR(tv),0,0))return -1;
  if(native_mode&&sys3(55,fd,2,1)<0)return -1;
  if(!identity())return -1;
  session=(tv[0]<<12)^tv[1]^((word)sys3(20,0,0,0)<<16);
  if(!session)session=1;
  /* Exclude even a coincidental session collision with the pending slot. */
  if(session==inbox.req.session)session=session==0xffffffffu?1u:session+1u;
  return fd;
}
static int control_tick(int fd,word seq){
  if(!read_command(fd))return 0;
  if(sa_accept(&inbox.req,session,ackid,seq)){
    if(inbox.req.setting==SA_IO_KEY&&(!native_mode||!sa_io_valid(&inbox.io,source_armed)))return 1;
    apply_request(&inbox.req);
  }
  return 1;
}
static void stamp_status(void){
  if(native_mode && frame.kind!=SA_RECORD)frame.channel_mask=source_armed?SA_SOURCE_TAG:SA_CONTROL_TAG;
  frame.session=session;frame.ack=ackid;frame.result=ackstate;
  frame.setting=parameter;frame.choice=selected;frame.actual=measured;
  frame.check=sa_checksum(&frame);
}
