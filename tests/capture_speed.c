/* Freestanding ARM comparison harness. No startup code or system calls are run.
 * Include the production translation unit so the reference capture, decoding
 * geometry and checked buffers are exactly the routines used on this target. */
#include "../scope/sender.c"
#include "../scope/capture_fast.h"

/* A second tentative declaration aligns older senders for this comparison. */
static uint16_t image[SA_W*SA_H] __attribute__((aligned(32)));
#define TEST_ENTRY __attribute__((used,noinline,noclone))

TEST_ENTRY int old_load(const uint8_t *fb){
  capture(fb,1);
  return 1;
}
TEST_ENTRY int fast_load(const uint8_t *fb){
  return sa_capture_fast(image,fb,varinfo,fixinfo);
}
TEST_ENTRY int misaligned_load(const uint8_t *fb){
  return sa_capture_fast(image+1,fb,varinfo,fixinfo);
}
TEST_ENTRY void old_encode(void){
  sa_rows(&frame,image,17);
}
TEST_ENTRY void fast_encode(int mode){
  sa_rows_fast(&frame,image,17,mode);
}
TEST_ENTRY void finish_packet(void){
  frame.check=sa_checksum(&frame);
}
