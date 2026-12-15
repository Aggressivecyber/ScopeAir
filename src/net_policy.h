#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include "../private/site.h"

// IPv4 on one explicitly configured, trusted personal LAN. No AP and no routing.
// Host and Origin checks are browser safeguards, NOT authentication on this LAN.
namespace lan {
constexpr uint8_t A=SCOPE_NET_A,B=SCOPE_NET_B,C=SCOPE_NET_C,router=SCOPE_GATEWAY,target=SCOPE_HOST;
static_assert((A==10||(A==172&&B>=16&&B<=31)||(A==192&&B==168))&&router&&router<255&&target!=router&&target<255,"Use an RFC1918 /24 and a distinct host, or .0 for DHCP only");
static inline bool onLink(unsigned a,unsigned b,unsigned c,unsigned d){
  return a==A&&b==B&&c==C&&d!=router&&d>0&&d<255;
}
static inline bool same(const char* a,const char*b){
  if(!a||!b)return false;
  for(;*a&&*b;a++,b++){
    int l=*a,r=*b;
    if(l>='A'&&l<='Z')l+=32;
    if(r>='A'&&r<='Z')r+=32;
    if(l!=r)return false;
  }
  return !*a&&!*b;
}
static inline bool allowed(const char*ip,const char*host,const char*origin,
                           const char*site,bool post){
  if(!ip||!*ip||!host||!*host||!origin||!site||strlen(host)>62)return false;
  char ip80[24];snprintf(ip80,sizeof(ip80),"%s:80",ip);
  if(!same(host,ip)&&!same(host,ip80)&&!same(host,SCOPE_NAME ".local")&&
     !same(host,SCOPE_NAME ".local:80")&&!same(host,SCOPE_NAME ".local.")&&
     !same(host,SCOPE_NAME ".local.:80"))return false;
  if(*origin){
    char here[88];snprintf(here,sizeof(here),"http://%s",host);
    size_t n=strlen(here);
    if(n>3&&!strcmp(here+n-3,":80"))here[n-3]=0;
    if(!same(here,origin))return false;
  }
  // Top-level bookmarks/links may open the console. Browsers must issue
  // mutations from this origin. Native clients have no Sec-Fetch headers.
  if(post&&*site&&(!same(site,"same-origin")||!*origin))return false;
  return true;
}
static inline int hexDigit(char ch){
  if(ch>='0'&&ch<='9')return ch-'0';
  if(ch>='a'&&ch<='f')return ch-'a'+10;
  if(ch>='A'&&ch<='F')return ch-'A'+10;
  return -1;
}
static inline bool unhex(const char*s,char*dst,size_t cap,size_t min){
  const size_t n=strlen(s);
  if(n%2||n/2>=cap||n/2<min)return false;
  for(size_t i=0;i<n;i+=2){
    int a=hexDigit(s[i]),b=hexDigit(s[i+1]);
    if(a<0||b<0)return false;
    int v=a*16+b;
    if(v<32||v==127)return false;
    dst[i/2]=(char)v;
  }
  dst[n/2]=0;return true;
}
static inline void wipe(void *p,size_t len){volatile uint8_t*b=(volatile uint8_t*)p;while(len--)*b++=0;}
struct Profile {char ssid[33],key[64];};
static inline bool decode(char*line,Profile&out){
  char *p=strchr(line,' ');
  if(!p||strchr(p+1,' '))return false;
  *p=0;
  return unhex(line,out.ssid,sizeof(out.ssid),1)&&unhex(p+1,out.key,sizeof(out.key),8);
}
static inline bool due(uint32_t now,uint32_t deadline){return int32_t(now-deadline)>=0;}
}
