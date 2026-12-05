#include "tz_sha256.h"
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
static void hex(const uint8_t *x,char *o){static const char h[]="0123456789abcdef";size_t i;for(i=0;i<32;i++){o[2*i]=h[x[i]>>4];o[2*i+1]=h[x[i]&15u];}o[64]='\0';}
int main(void){uint8_t out[32];char text[65];tz_sha256((const uint8_t*)"",0,out);hex(out,text);assert(strcmp(text,"e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")==0);tz_sha256((const uint8_t*)"abc",3,out);hex(out,text);assert(strcmp(text,"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")==0);return 0;}
