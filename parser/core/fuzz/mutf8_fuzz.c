#include "tz_mutf8.h"
#include <stddef.h>
#include <stdint.h>
int LLVMFuzzerTestOneInput(const uint8_t *data,size_t size){char out[4096];size_t n=0u;(void)tz_mutf8_decode(data,size,out,sizeof out,&n);return 0;}
