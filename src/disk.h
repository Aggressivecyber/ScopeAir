#pragma once
#include <stdint.h>
#include "../private/site.h"
static_assert(sizeof(SCOPE_ID)==33,"ScopeAir id needs 32 ASCII digits");
#include <string.h>

namespace air {
constexpr uint32_t S=512, blocks=8192, partition=64, fat=partition+1,
                   fatsize=40, root=fat+2*fatsize, data=root+32, capacity=blocks*S,
                   nclusters=blocks-data, pixels=800*480, framesize=512+pixels*2,
                   streamsectors=framesize/S, ctrlStart=data+streamsectors, ctrlSectors=8, maxfile=1536*1024;
inline uint16_t u16(const uint8_t*p){ return p[0]|uint16_t(p[1])<<8; }
inline uint32_t u32(const uint8_t*p){ return u16(p)|(uint32_t(u16(p+2))<<16); }
inline void put16(uint8_t*p,uint16_t n){p[0]=n;p[1]=n>>8;}
inline void put32(uint8_t*p,uint32_t n){put16(p,n);put16(p+2,n>>16);}
inline bool inside(uint32_t lba,uint32_t offset,uint32_t size){
  return lba<blocks && offset<S && size<=capacity-lba*S-offset;
}
inline void format(uint8_t*d){
  memset(d,0,capacity);
  uint8_t *part=d+446;
  part[1]=1;part[2]=1;part[4]=0x06;part[5]=0xfe;part[6]=255;part[7]=255;
  put32(part+8,partition);put32(part+12,blocks-partition);put16(d+510,0xaa55);
  uint8_t *b=d+partition*S;
  memcpy(b,"\xeb\x3c\x90" "SCOPEAIR",11);
  put16(b+11,S);b[13]=1;put16(b+14,1);b[16]=2;put16(b+17,512);
  put16(b+19,blocks-partition);b[21]=0xf8;put16(b+22,fatsize);
  put16(b+24,32);put16(b+26,64);put32(b+28,partition);
  b[36]=0x80;b[38]=0x29;put32(b+39,0x53413301);
  memcpy(b+43,"SCOPEAIR   FAT16   ",19);put16(b+510,0xaa55);
  uint8_t *f=d+fat*S;put16(f,0xfff8);put16(f+2,0xffff);
  for(unsigned i=0;i<streamsectors;i++)
    put16(f+(2+i)*2,i+1==streamsectors?0xffff:3+i);
  for(unsigned i=0;i<ctrlSectors;i++){
    unsigned c=2+streamsectors+i;
    put16(f+c*2,i+1==ctrlSectors?0xffff:c+1);
  }
  constexpr uint16_t idCluster=2+streamsectors+ctrlSectors;
  put16(f+idCluster*2,0xffff);
  memcpy(f+fatsize*S,f,fatsize*S);
  uint8_t *e=d+root*S;
  memcpy(e,"SCOPEAIR   ",11);e[11]=8;
  e+=32;memcpy(e,"SCOPEAIRBIN",11);e[11]=0x22;
  put16(e+16,0x5d81);put16(e+24,0x5d81);put16(e+26,2);put32(e+28,framesize);
  memcpy(d+data*S,"SCOPEAIR",8);
  e+=32;memcpy(e,"AIRCTRL BIN",11);e[11]=0x23;
  put16(e+16,0x5d81);put16(e+24,0x5d81);put16(e+26,2+streamsectors);put32(e+28,ctrlSectors*S);
  memcpy(d+ctrlStart*S,"SACTRL01",8);
  // Do not move or resize the two existing mailboxes. This is an identity
  // hint for auto-start, not a secret, executable or network credential.
  e+=32;memcpy(e,"SCOPEID BIN",11);e[11]=0x23;
  put16(e+16,0x5d81);put16(e+24,0x5d81);put16(e+26,idCluster);put32(e+28,32);
  memcpy(d+(ctrlStart+ctrlSectors)*S,SCOPE_ID,32);
}
enum Kind { NONE, BMP, PNG, JPG, CSV, LIVE };
struct Entry {uint16_t first;uint32_t bytes;Kind kind;};
inline bool valid(uint16_t c){return c>2+streamsectors+ctrlSectors && c<nclusters+2;}
inline uint16_t next(const uint8_t*d,uint16_t c){return u16(d+fat*S+c*2);}
inline Entry latest(const uint8_t*d,bool csv){
  Entry best={0,0,NONE};uint32_t stamp=0;
  for(unsigned i=0;i<512;i++){
    const uint8_t*e=d+root*S+i*32;
    if(!e[0])break;
    if(e[0]==0xe5||(e[11]&0x18))continue;
    const char *ext=(const char*)e+8;
    Kind k=!memcmp(ext,"BMP",3)?BMP:!memcmp(ext,"PNG",3)?PNG:!memcmp(ext,"JPG",3)?JPG:!memcmp(ext,"CSV",3)?CSV:NONE;
    if(k==NONE||csv!=(k==CSV))continue;
    uint16_t c=u16(e+26);uint32_t n=u32(e+28),t=u32(e+22);
    if(!valid(c)||n==0||n>maxfile||t<stamp)continue;
    best={c,n,k};stamp=t;
  }return best;
}
inline bool copyFile(const uint8_t*d,Entry e,uint8_t*out){
  if(!e.bytes||e.bytes>maxfile)return false;
  uint16_t c=e.first; uint32_t rem=e.bytes;
  while(rem){
    if(!valid(c))return false;
    uint32_t n=rem>S?S:rem;
    memcpy(out,d+(data+c-2)*S,n);
    c=next(d,c);out+=n;rem-=n;
  }
  return c>=0xfff8;
}
inline bool isPicture(const uint8_t*b,const Entry&e){
  if(e.bytes<16)return false;
  if(e.kind==BMP)return e.bytes>=54 && b[0]=='B' && b[1]=='M' && u32(b+2)<=e.bytes && u32(b+10)<e.bytes;
  if(e.kind==PNG)return !memcmp(b,"\x89PNG\r\n\x1a\n",8);
  return e.kind==JPG && b[0]==255 && b[1]==216 && b[e.bytes-2]==255 && b[e.bytes-1]==217;
}
}
