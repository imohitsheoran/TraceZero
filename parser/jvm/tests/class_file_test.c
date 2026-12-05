#include "tz_jvm_class.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static const uint8_t hello[]={
 0xca,0xfe,0xba,0xbe,0,0,0,0x34,0,5,
 7,0,2, 1,0,1,'C', 7,0,4, 1,0,16,'j','a','v','a','/','l','a','n','g','/','O','b','j','e','c','t',
 0x00,0x21,0,1,0,3,0,0,0,0,0,0,0
};
int main(void){
 TzJvmClass c;uint8_t bad[sizeof(hello)];assert(tz_jvm_parse_class(hello,sizeof(hello),&c)==TZ_JVM_OK);
 assert(c.major_version==52u&&c.constant_pool_count==5u&&c.this_class==1u&&c.super_class==3u);
 assert(c.bytes_consumed==sizeof(hello));tz_jvm_class_free(&c);
 memcpy(bad,hello,sizeof(hello));bad[0]=0;assert(tz_jvm_parse_class(bad,sizeof(bad),&c)==TZ_JVM_E_MAGIC);
 assert(tz_jvm_parse_class(hello,sizeof(hello)-1u,&c)!=TZ_JVM_OK);
 puts("JVM class parser tests passed");return 0;
}
