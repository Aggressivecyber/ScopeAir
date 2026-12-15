#ifndef SA_CONTROL_H
#define SA_CONTROL_H
#include "wire.h"
#define SA_CTRL_SIZE 4096u
#define SA_FAST_RECORD 16u
#define SA_STALE 5u
#define SA_MATCH 1u
#define SA_WRONG 2u
#define SA_IO 3u
#define SA_ACK_TIMEOUT 4u
#define SA_RECORD_ERROR 5u
typedef struct {
  uint8_t magic[8];
  uint32_t session, id, based_on, setting, choice, check;
} sa_request;
typedef char check_cmd_size[(sizeof(sa_request)==32)?1:-1];
static inline int sa_options(uint32_t setting,uint32_t choice){
  static const uint8_t extras[]={2,2,2,3,3,3,2,3,5,4};
  if(setting==15)return choice>=1&&choice<=12;
  if(setting>=5&&setting<5+sizeof(extras))return choice>0&&choice<=extras[setting-5];
  return choice>=1&&((setting==1&&choice<=10)||((setting==2||setting==3)&&choice<=8)||((setting==4||setting==SA_FAST_RECORD)&&choice<=SA_PAGES));
}
static inline uint32_t sa_target(uint32_t setting,uint32_t choice){
  static const uint32_t nanos[]={1000,2000,5000,10000,20000,50000,100000,200000,500000,1000000};
  static const uint32_t nv[]={10000000,20000000,50000000,100000000,200000000,500000000,1000000000,2000000000};
  if(!sa_options(setting,choice)||setting>3)return 0;
  return setting==1?nanos[choice-1]:nv[choice-1];
}
static inline int sa_ctrl_magic(const uint8_t*m){
  for(int i=0;i<8;++i)if(m[i]!=(uint8_t)"SACTRL01"[i])return 0;
  return 1;
}
static inline uint32_t sa_ctrl_crc(const sa_request*c){
  return ~sa_crc(~0u,(const uint8_t*)c,28);
}
static inline int sa_accept(const sa_request*c,uint32_t session,uint32_t last,uint32_t seq){
  return sa_ctrl_magic(c->magic)&&session&&session==c->session&&c->id>last&&
    c->based_on&&seq>c->based_on&&seq-c->based_on<=12&&
    sa_options(c->setting,c->choice)&&sa_ctrl_crc(c)==c->check;
}
#endif
