#ifndef SCOPEAIR_CAPTURE_FAST_H
#define SCOPEAIR_CAPTURE_FAST_H

#include "../src/wire.h"

/* Panel-only, after supported() and the mapping-size check. The caller keeps
 * the ordinary capture + sa_rows path for every layout we decline. */
enum { SA_LCD_NATIVE = 1, SA_LCD_SWAP = 2 };

#ifndef SA_FB_LDM
#define SA_FB_LDM 0
#endif

/* Read exactly one visible row. The default preserves separate aligned word
 * reads from the mapping. STM only targets the 32-byte aligned RAM image.
 * Opt in to LDM only for a framebuffer known to allow multiple-register loads. */
static inline void sa_lcd_row(uint32_t *out, const volatile uint32_t *in){
  const volatile uint32_t *end=in+SA_W/2u;
#if defined(__arm__) && !defined(__thumb__)
  __asm__ volatile(
#if SA_FB_LDM
    "1: ldmia %[src]!,{r3-r8,r10,r12}\n"
#else
    "1: ldr r3,[%[src]]\n"
    "   ldr r4,[%[src],#4]\n"
    "   ldr r5,[%[src],#8]\n"
    "   ldr r6,[%[src],#12]\n"
    "   ldr r7,[%[src],#16]\n"
    "   ldr r8,[%[src],#20]\n"
    "   ldr r10,[%[src],#24]\n"
    "   ldr r12,[%[src],#28]\n"
    "   add %[src],%[src],#32\n"
#endif
    "   stmia %[dst]!,{r3-r8,r10,r12}\n"
    "   cmp %[src],%[end]\n"
    "   blo 1b\n"
    : [src] "+&r"(in), [dst] "+&r"(out)
    : [end] "r"(end)
    : "r3","r4","r5","r6","r7","r8","r10","r12","memory","cc");
#else
  do {
    uint32_t a=in[0],b=in[1],c=in[2],d=in[3];
    uint32_t e=in[4],f=in[5],g=in[6],h=in[7];
    out[0]=a;out[1]=b;out[2]=c;out[3]=d;
    out[4]=e;out[5]=f;out[6]=g;out[7]=h;
    in+=8;out+=8;
  } while(in!=end);
#endif
}

static inline int sa_capture_fast(uint16_t *image, const uint8_t *mem,
                                  const uint32_t *v, const uint32_t *f){
  const uint32_t stride=f[11];
  if(!image || !mem || v[0]!=SA_W || v[1]!=SA_H || v[6]!=16 || v[7] ||
     v[2]<SA_W || v[2]>4096 || v[3]<SA_H || v[3]>4096 ||
     v[4]>v[2]-SA_W || v[5]>v[3]-SA_H ||
     f[6]!=0 || f[8]!=2 || stride<v[2]*2 || stride>16384 ||
     f[5]<(v[5]+SA_H)*stride || f[5]>16u*1024*1024 ||
     v[9]!=5 || v[10] || v[11]!=5 || v[12]!=6 || v[13] ||
     v[15]!=5 || v[16] || v[18] || v[20] ||
     !((v[8]==11 && v[14]==0) || (v[8]==0 && v[14]==11)))return 0;
  const uint8_t *first=mem+v[5]*stride+v[4]*2;
  if(((uintptr_t)image | (uintptr_t)first | stride | (SA_W*2u)) & 31u)return 0;
  for(uint32_t y=0;y<SA_H;y++)
    sa_lcd_row((uint32_t*)(image+y*SA_W),(const volatile uint32_t*)(first+y*stride));
  /* Match capture(mem,1): this LCD inverts the reported R and B channels. */
  return v[8]==11 ? SA_LCD_SWAP : SA_LCD_NATIVE;
}

static inline uint16_t sa_lcd_colour(uint16_t x, int mode){
  if(mode==SA_LCD_NATIVE)return x;
  return (uint16_t)(((x&31u)<<11)|(x&2016u)|(x>>11));
}

/* The first three pixels already match the row above. Only compare words
 * inside the cached image, never in the display mapping. Both rows have the
 * same alignment. A scalar tail locates the exact first mismatch. */
static inline uint32_t sa_lcd_repeat(const uint16_t *p, uint32_t limit){
  uint32_t n=3;
  const uint16_t *prev=p-SA_W;
  if(((uintptr_t)(p+n)&2u) && n<limit){
    if(p[n]!=prev[n])return n;
    ++n;
  }
#if defined(__arm__) && !defined(__thumb__)
  /* These multiple loads touch only the aligned scratch image in regular
   * process RAM. A mismatch leaves the group for the exact scalar tail. */
  uint32_t groups=(limit-n)/8;
  if(groups){
    const uint16_t *a=p+n,*b=prev+n;
    uint32_t left=groups;
    __asm__ volatile(
      "1: ldmia %[a]!,{r3-r6}\n"
      "   ldmia %[b]!,{r7,r8,r10,r12}\n"
      "   cmp r3,r7\n"
      "   cmpeq r4,r8\n"
      "   cmpeq r5,r10\n"
      "   cmpeq r6,r12\n"
      "   bne 2f\n"
      "   subs %[left],%[left],#1\n"
      "   bne 1b\n"
      "2:\n"
      : [a] "+&r"(a), [b] "+&r"(b), [left] "+&r"(left)
      :
      : "r3","r4","r5","r6","r7","r8","r10","r12","memory","cc");
    n+=(groups-left)*8;
  }
#else
  while(n+8<=limit){
    const uint32_t *a=(const uint32_t*)(p+n), *b=(const uint32_t*)(prev+n);
    if(a[0]!=b[0] || a[1]!=b[1] || a[2]!=b[2] || a[3]!=b[3])break;
    n+=8;
  }
#endif
  while(n<limit && p[n]==prev[n])++n;
  return n;
}

/* Prove that raw is inevitable on noise, before converting all literals.
 * Every encoded run of length n >= 3 has at least floor((n-1)/2) matching
 * odd positions, whether it repeats a colour or the previous row. Thus each
 * match can account for at most four nonliteral pixels. Under 512 matches
 * leaves >381952 literals: even their tags alone push the size past SA_MAX. */
static inline int sa_lcd_needs_raw(const uint16_t *p){
  uint32_t matches=0;
  for(uint32_t i=1;i<SA_W*SA_H;i+=2){
    if(p[i]==p[i-1] || (i>=SA_W && p[i]==p[i-SA_W])){
      if(++matches==512)return 0;
    }
  }
  return 1;
}

/* Match sa_rows tags and lengths exactly. Swapping R and B is a bijection,
 * so comparisons can use the untouched pixels and only emitted colours need
 * conversion. As in sa_rows, the caller adds session metadata and checksum. */
static inline void sa_rows_fast(sa_frame *f, const uint16_t *screen, uint32_t seq, int mode){
  const uint32_t count=SA_W*SA_H;
  uint32_t i=0,k=0;
  sa_init(f,seq);f->width=SA_W;f->height=SA_H;
  if(sa_lcd_needs_raw(screen))goto raw;
  while(i<count){
    const uint16_t *p=screen+i;
    uint32_t n,limit=count-i;
    if(limit>65535)limit=65535;
    if(i>=SA_W && limit>=3 && p[0]==(p-SA_W)[0] && p[1]==(p-SA_W)[1] && p[2]==(p-SA_W)[2]){
      n=sa_lcd_repeat(p,limit);
      if(k+3>SA_MAX)goto raw;
      if(n<=127)f->body[k++]=(uint8_t)(127+n);
      else{
        f->body[k++]=255;
        f->body[k++]=(uint8_t)n;f->body[k++]=(uint8_t)(n>>8);
      }
    }else if(limit>=3 && p[0]==p[1] && p[0]==p[2]){
      n=3;
      while(n<limit && p[n]==p[0])++n;
      if(k+5>SA_MAX)goto raw;
      if(n<=65)f->body[k++]=(uint8_t)(61+n);
      else{
        f->body[k++]=127;
        f->body[k++]=(uint8_t)n;f->body[k++]=(uint8_t)(n>>8);
      }
      uint16_t c=sa_lcd_colour(p[0],mode);
      f->body[k++]=(uint8_t)c;f->body[k++]=(uint8_t)(c>>8);
    }else{
      n=1;
      while(n<64 && n<limit){
        const uint16_t *q=p+n;
        if(n+2<limit){
          if(q[0]==q[1] && q[0]==q[2])break;
          if(i+n>=SA_W && q[0]==(q-SA_W)[0] && q[1]==(q-SA_W)[1] && q[2]==(q-SA_W)[2])break;
        }
        ++n;
      }
      if(k+1+2*n>SA_MAX)goto raw;
      f->body[k++]=(uint8_t)(n-1);
      for(uint32_t x=0;x<n;++x){
        uint16_t c=sa_lcd_colour(p[x],mode);
        f->body[k++]=(uint8_t)c;f->body[k++]=(uint8_t)(c>>8);
      }
    }
    i+=n;
  }
  f->kind=SA_ROWS;f->bytes=k;return;
raw:
  f->kind=SA_RAW;f->bytes=SA_MAX;
  for(i=0;i<count/2;i++){
    uint32_t a=((const uint32_t*)screen)[i];
    if(mode==SA_LCD_SWAP)
      a=((a&0x001f001fu)<<11)|(a&0x07e007e0u)|((a&0xf800f800u)>>11);
    ((uint32_t*)f->body)[i]=a;
  }
}
#endif
