#include <cassert>
#include <cstdio>
#include "../src/net_policy.h"

int main(){
  using namespace lan;
  unsigned peer=router==22?44:22;
  assert(onLink(A,B,C,peer)&&!onLink(A,B,C,router)&&!onLink(A,B,C,0)&&!onLink(A,B,C,255));
  assert(!onLink(A,B,C^1,peer)&&!onLink(100,65,12,peer));
  const char *ip="10.23.42.11";
  assert(allowed(ip,ip,"","",true));
  assert(allowed(ip,ip,"http://10.23.42.11","same-origin",true));
  assert(allowed(ip,"10.23.42.11:80","http://10.23.42.11","same-origin",true));
  assert(allowed(ip,SCOPE_NAME ".local","http://" SCOPE_NAME ".local","same-origin",true));
  assert(allowed(ip,SCOPE_NAME ".local:80","","none",false));
  assert(!allowed(ip,"docs.example.org","","",true));
  assert(!allowed(ip,"10.23.42.12","http://10.23.42.12","same-origin",true));
  assert(!allowed(ip,ip,"null","",true));
  assert(!allowed(ip,ip,"http://10.23.42.11.example.org","",true));
  assert(!allowed(ip,ip,"http://10.23.42.11","cross-site",true));
  assert(!allowed(ip,ip,"","same-site",true));
  assert(!allowed(ip,"","","",false));
  assert(!allowed(ip,"[::1]","","",false));
  assert(!allowed(ip,ip,"http://" SCOPE_NAME ".local","same-site",true));
  assert(lan::due(5,0xfffffff0u)&&!lan::due(0xfffffff0u,5));
  Profile p={};
  char a[]="74455374 7465737431323334";
  assert(decode(a,p)&&!strcmp(p.ssid,"tESt")&&!strcmp(p.key,"test1234"));
  wipe(&p,sizeof(p));assert(!p.key[0]&&!p.ssid[0]);
  char b[]="61 74657374",c[]="61 7465737400323334",d[]="3z 7465737431323334",e[]=" 7465737431323334";
  assert(!decode(b,p)&&!decode(c,p)&&!decode(d,p)&&!decode(e,p));
  char v[16]={};
  assert(!unhex("3",v,16,0)&&!unhex("af",v,1,0)&&!unhex("0A",v,2,0));
  puts("PASS LAN subnet, Host/Origin browser policy, serial bounds and timer wrap");
}
