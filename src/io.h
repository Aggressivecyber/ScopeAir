#ifndef SCOPEAIR_IO_H
#define SCOPEAIR_IO_H
#include "command.h"
#define SA_IO_SLOT 512u
#define SA_IO_TEXT (SA_IO_SLOT-40u)
#define SA_IO_CALLS 12u
#define SA_IO_KEY 15u
#define SA_IO_ERROR 6u
#define SA_CONTROL_TAG 0x53410600u
#define SA_SOURCE_TAG (SA_CONTROL_TAG|1u)
typedef struct {
  sa_request req;
  uint32_t len, integrity;
  uint8_t lines[SA_IO_TEXT];
} sa_io;
typedef char check_sa_slot[(sizeof(sa_io)==512)?1:-1];
typedef struct {const char *name;uint8_t flags;} sa_verb;
static const sa_verb sa_words[]={
#include "verbs.inc"
{":AIR:WAVE?",6},{":AIR:KEY",10},{":AIR:MEAS?",34},{":AIR:BURST?",18},
};
static inline uint8_t sa_upper(uint8_t ch){return ch>='a'&&ch<='z'?ch-32:ch;}
static inline int sa_separator(unsigned c){return !c||c==':'||c=='?';}
/* Compare each keyword as the complete long form or the exact SCPI short form.
 * Digits are mandatory even when preceded by optional lowercase letters. */
static inline int sa_head(const char*name,const uint8_t*x,uint32_t len){
  uint32_t i=0;
  if(name[0]==':'&&len&&x[0]!=':')name++;
  while(*name){
    if(sa_separator((unsigned char)*name)){
      if(i==len||x[i++]!=(uint8_t)*name++)return 0;
      continue;
    }
    const char *end=name;
    while(!sa_separator((unsigned char)*end))end++;
    uint32_t j=i;
    while(j<len&&!sa_separator(x[j]))j++;
    if(j==i)return 0;
    int longform=(uint32_t)(end-name)==j-i;
    for(;name<end;name++){
      if(!longform&&*name>='a'&&*name<='z')continue;
      if(i==j||sa_upper(x[i++])!=sa_upper((uint8_t)*name))return 0;
    }
    if(i!=j)return 0;
  }
  return i==len;
}
static inline int sa_argchar(uint8_t ch){
  return (ch>='A'&&ch<='Z')||(ch>='a'&&ch<='z')||(ch>='0'&&ch<='9')||
    ch=='.'||ch=='+'||ch=='-'||ch==' '||ch==','||ch=='_'||ch=='/'||ch=='%';
}
/* One physical detent or one acquisition key. No arbitrary event codes, soft
 * keys, hold-down, confirmation, file, service or generator menu keys. */
static inline uint32_t sa_keycode(const uint8_t*p,uint32_t n){
  static const struct {const char *name;uint8_t k;} allowed[]={
    {"TRIGGER",8},{"ACQUIRE",10},{"DISPLAY",11},{"HORIZONTAL",12},
    {"DECODE",13},{"CH1",15},{"CH2",16},{"MATH",17},{"MEASURE",18},
    {"AUTO",19},{"SINGLE",20},{"RUN",21},{"FORCE",22},{"CURSOR",24},
    {"CH1POS.PUSH",29},{"CH2POS.PUSH",30},{"HPOS.PUSH",31},{"LEVEL.PUSH",32},
    {"CH1SCALE.PUSH",34},{"CH2SCALE.PUSH",35},{"TBASE.PUSH",36},
    {"CH1POS+",37},{"CH1POS-",38},{"CH2POS+",39},{"CH2POS-",40},
    {"HPOS+",41},{"HPOS-",42},{"LEVEL+",43},{"LEVEL-",44},
    {"CH1SCALE+",47},{"CH1SCALE-",48},{"CH2SCALE+",49},{"CH2SCALE-",50},{"TBASE+",51},{"TBASE-",52}
  };
  for(uint32_t i=0;i<sizeof(allowed)/sizeof(*allowed);i++){
    const char *name=allowed[i].name;uint32_t j=0;
    while(j<n&&name[j]&&sa_upper(p[j])==(uint8_t)name[j])j++;
    if(j==n&&!name[j])return allowed[i].k;
  }
  return 0;
}
/* Decode once on the S3, again on the scope. The same canonical header is
 * used for execution. There is no way to select an executable or file here. */
static inline int sa_line(const uint8_t*p,uint32_t n,int source,int single,char *out){
  if(!n||n>255||p[0]==' '||p[n-1]==' ')return 0;
  uint32_t len=0;
  while(len<n&&p[len]!=' ')len++;
  const sa_verb *entry=0;
  for(uint32_t k=0;k<sizeof(sa_words)/sizeof(*sa_words);k++){
    if(sa_head(sa_words[k].name,p,len)){entry=sa_words+k;break;}
  }
  if(!entry||((entry->flags&1)&&!source)||((entry->flags&2)&&!single))return 0;
  if((entry->flags&4)&&n!=len)return 0;
  if((entry->flags&16)&&(n!=len+2||p[len+1]<'2'||p[len+1]>'4'))return 0;
  if((entry->flags&32)&&n!=len){
    /* BASIC and ALL are explicit requests to include new measurement items.
     * A no-argument query never requests a change to the item masks. */
    if(n!=len+4&&n!=len+6)return 0;
    const char *name=n==len+4?" ALL":" BASIC";
    for(uint32_t k=0;k<n-len;k++)if(sa_upper(p[len+k])!=(uint8_t)name[k])return 0;
  }
  if((entry->flags&8)&&(len+1>=n||!sa_keycode(p+len+1,n-len-1)))return 0;
  uint32_t m=0;
  for(const char*q=entry->name;*q;q++){
    if(m>=255)return 0;
    if(out)out[m]=*q;
    m++;
  }
  if(n-len>255-m)return 0;
  for(uint32_t j=len;j<n;j++){
    if(!sa_argchar(p[j]))return 0;
    if(out)out[m]=(char)p[j];
    ++m;
  }
  if(out)out[m]=0;
  return (int)m;
}
static inline uint32_t sa_count(const uint8_t*p,uint32_t n,int source){
  if(!p||!n||n>SA_IO_TEXT||p[n-1]=='\n')return 0;
  uint32_t i=0,begin=0,count=0;
  for(;i<=n;i++){
    if(i!=n&&p[i]!='\n')continue;
    if(++count>SA_IO_CALLS||!sa_line(p+begin,i-begin,source,i==n&&count==1,0))return 0;
    begin=i+1;
  }
  return count;
}
static inline uint32_t sa_integrity(const sa_io*m){
  if(!m->len||m->len>SA_IO_TEXT)return 0;
  return ~sa_crc(sa_crc(~0u,(const uint8_t*)m,36),m->lines,m->len);
}
static inline int sa_io_valid(const sa_io*m,int source){
  return m->req.setting==SA_IO_KEY&&m->len&&m->len<=SA_IO_TEXT&&
    m->req.choice&&m->req.choice<=SA_IO_CALLS&&m->integrity==sa_integrity(m)&&
    sa_count(m->lines,m->len,source)==m->req.choice;
}
#endif
