#ifndef SCOPEAIR_WIRE_H
#define SCOPEAIR_WIRE_H
#include <stdint.h>
#define SA_W 800u
#define SA_H 480u
#define SA_MAX (SA_W*SA_H*2u)
#define SA_HEADER 512u
#define SA_RAW 1u
#define SA_RLE 2u
#define SA_SAMPLES 3u
#define SA_RECORD 4u
#define SA_REPLY 5u
#define SA_ROWS 6u
#define SA_PAGE 524288u
#define SA_RECORD_MAX 8000128u
#define SA_PAGES 16u
/* Little-endian on both wire endpoints. 512-byte aligned mailbox in a preallocated file. */
typedef struct {
  uint8_t magic[8]; uint16_t version,kind,width,height;
  uint32_t seq,bytes,sample_rate,channel_mask,points;
  uint32_t session, ack, result, setting, choice, actual;
  uint32_t check;
  uint8_t pad[448];
  uint8_t body[SA_MAX];
} sa_frame;
typedef char sa_size_guard[(sizeof(sa_frame)==SA_HEADER+SA_MAX)?1:-1];
static inline uint32_t sa_crc(uint32_t s,const uint8_t *p,uint32_t n){
  static const uint32_t t[16]={0,0x1db71064,0x3b6e20c8,0x26d930ac,0x76dc4190,0x6b6b51f4,0x4db26158,0x5005713c,
  0xedb88320,0xf00f9344,0xd6d6a3e8,0xcb61b38c,0x9b64c2b0,0x86d3d2d4,0xa00ae278,0xbdbdf21c};
  while(n--){s^=*p++;s=(s>>4)^t[s&15];s=(s>>4)^t[s&15];}
  return s;
}
static inline uint32_t sa_checksum(const sa_frame*f){
  return ~sa_crc(sa_crc(~0u,(const uint8_t*)f,60),f->body,f->bytes);
}
static inline int sa_magic(const uint8_t*p){
  for(int i=0;i<8;i++)if(p[i]!=(uint8_t)"SCOPEAIR"[i])return 0;
  return 1;
}
static inline int sa_bounds(const sa_frame*f){
  if(!sa_magic(f->magic)||f->version!=1||!f->seq||!f->bytes||f->bytes>SA_MAX)return 0;
  if(f->kind==SA_REPLY){
    return !f->width&&!f->height&&f->session&&f->ack&&f->setting==15&&
      f->choice>0&&f->choice<=12&&(f->result==1||f->result==6)&&
      f->bytes>=12&&f->bytes<=SA_PAGE&&f->actual==f->bytes;
  }
  if(f->kind==SA_RECORD){
    /* sample_rate, channel_mask and points carry total bytes, byte offset and capture id ONLY for kind 4. */
    uint32_t total=f->sample_rate,offset=f->channel_mask;
    return f->session && f->ack && f->points && f->result==1 && (f->setting==4||f->setting==16) &&
      f->choice>0 && f->choice<=SA_PAGES && offset==(f->choice-1)*SA_PAGE &&
      total>=2128 && total<=SA_RECORD_MAX && total==f->actual && offset<total &&
      f->bytes==((total-offset)>SA_PAGE?SA_PAGE:(total-offset)) && !f->width && !f->height;
  }
  if(f->kind==SA_SAMPLES){
    uint32_t n=f->channel_mask==3?2:1;
    return f->channel_mask>=1&&f->channel_mask<=3&&f->sample_rate&&
      f->points<=SA_MAX/n&&f->bytes==n*f->points&&f->width==0&&f->height==0;
  }
  if(f->width!=SA_W||f->height!=SA_H)return 0;
  return (f->kind==SA_RAW&&f->bytes==SA_MAX)||((f->kind==SA_RLE||f->kind==SA_ROWS)&&f->bytes>=3);
}
static inline void sa_init(sa_frame*f,uint32_t seq){
  for(int i=0;i<8;i++)f->magic[i]="SCOPEAIR"[i];
  for(unsigned i=8;i<SA_HEADER;i++)((uint8_t*)f)[i]=0;
  f->version=1;f->seq=seq;
}
/* PackBits style groups of 1..128 RGB565 words. High bit marks a repeated word. */
static inline void sa_picture(sa_frame*f,const uint16_t*p,uint32_t seq){
  sa_init(f,seq);f->width=SA_W;f->height=SA_H;
  const uint32_t count=SA_W*SA_H;
  uint32_t i=0,k=0;
  while(i<count){
    uint32_t j=i+1;
    while(j<count&&j-i<128&&p[j]==p[i])++j;
    if(j-i>=3){
      if(k+3>SA_MAX)goto raw;
      f->body[k++]=(uint8_t)(128+j-i-1);
      f->body[k++]=(uint8_t)p[i];f->body[k++]=(uint8_t)(p[i]>>8);
    }else{
      j=i+1;
      while(j<count&&j-i<128){
        if(j+2<count&&p[j]==p[j+1]&&p[j]==p[j+2])break;
        ++j;
      }
      if(k+1+2*(j-i)>SA_MAX)goto raw;
      f->body[k++]=(uint8_t)(j-i-1);
      for(uint32_t x=i;x<j;x++){f->body[k++]=(uint8_t)p[x];f->body[k++]=(uint8_t)(p[x]>>8);}
    }
    i=j;
  }
  f->kind=SA_RLE;f->bytes=k;f->check=sa_checksum(f);return;
raw:
  f->kind=SA_RAW;f->bytes=SA_MAX;
  for(i=0;i<SA_MAX;i++)f->body[i]=((const uint8_t*)p)[i];
  f->check=sa_checksum(f);
}
/* Same-frame lossless 565 runs for a scope display. Every row refers only to
 * preceding output, so a dropped USB or Wi-Fi frame cannot affect the next one.
 * 0..63: 1..64 literal pixels. 64..126: 3..65 copies of a colour.
 * 127: u16 copies of a colour. 128..254: 1..127 from 800 pixels earlier.
 * 255: u16 from 800 pixels earlier. Scan forwards, including on overlap.
 * Header/CRC is stamped by the caller once, after adding the session and ack.
 */
static inline void sa_rows(sa_frame*f,const uint16_t*screen,uint32_t seq){
  const uint32_t count=SA_W*SA_H;
  uint32_t i=0,k=0;
  sa_init(f,seq);f->width=SA_W;f->height=SA_H;
  while(i<count){
    uint32_t n=0;
    if(i>=SA_W&&screen[i]==screen[i-SA_W]){
      uint32_t limit=count-i;if(limit>65535)limit=65535;
      while(n<limit&&screen[i+n]==screen[i+n-SA_W])++n;
    }
    if(n>=3){
      if(k+3>SA_MAX)goto raw;
      if(n<=127)f->body[k++]=(uint8_t)(127+n);
      else{
        f->body[k++]=255;
        f->body[k++]=(uint8_t)n;f->body[k++]=(uint8_t)(n>>8);
      }
    }else if(i+2<count&&screen[i]==screen[i+1]&&screen[i]==screen[i+2]){
      n=3;
      uint32_t limit=count-i;if(limit>65535)limit=65535;
      while(n<limit&&screen[i+n]==screen[i])++n;
      if(k+5>SA_MAX)goto raw;
      if(n<=65)f->body[k++]=(uint8_t)(61+n);
      else{
        f->body[k++]=127;
        f->body[k++]=(uint8_t)n;f->body[k++]=(uint8_t)(n>>8);
      }
      f->body[k++]=(uint8_t)screen[i];f->body[k++]=(uint8_t)(screen[i]>>8);
    }else{
      n=1;
      while(n<64&&i+n<count){
        uint32_t at=i+n;
        if(at+2<count){
          if(screen[at]==screen[at+1]&&screen[at]==screen[at+2])break;
          if(at>=SA_W&&screen[at]==screen[at-SA_W]&&screen[at+1]==screen[at-SA_W+1]&&
             screen[at+2]==screen[at-SA_W+2])break;
        }
        ++n;
      }
      if(k+1+2*n>SA_MAX)goto raw;
      f->body[k++]=(uint8_t)(n-1);
      for(uint32_t x=0;x<n;++x){
        f->body[k++]=(uint8_t)screen[i+x];f->body[k++]=(uint8_t)(screen[i+x]>>8);
      }
    }
    i+=n;
  }
  f->kind=SA_ROWS;f->bytes=k;return;
raw:
  f->kind=SA_RAW;f->bytes=SA_MAX;
  for(i=0;i<SA_MAX;i++)f->body[i]=((const uint8_t*)screen)[i];
}
static inline int sa_samples(sa_frame*f,const int8_t*p,uint32_t points,uint32_t mask,uint32_t rate,uint32_t seq){
  if(!p||!seq||!rate||!points||!mask||mask>3||points>SA_MAX/(mask==3?2u:1u))return 0;
  sa_init(f,seq);
  f->kind=SA_SAMPLES;f->sample_rate=rate;f->channel_mask=mask;f->points=points;
  f->bytes=points*(mask==3?2:1);
  for(uint32_t i=0;i<f->bytes;i++)f->body[i]=(uint8_t)p[i];
  f->check=sa_checksum(f);return 1;
}
#endif
