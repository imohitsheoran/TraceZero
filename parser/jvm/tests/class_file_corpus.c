#include "tz_jvm_class.h"
#include <stdio.h>
#include <stdlib.h>

static int verify_file(const char *path) {
 FILE *fp=fopen(path,"rb");long size;unsigned char *data;TzJvmClass cf;TzJvmStatus status;
 if(!fp){fprintf(stderr,"open failed: %s\n",path);return 0;}
 if(fseek(fp,0,SEEK_END)!=0||(size=ftell(fp))<=0||size>64L*1024L*1024L||fseek(fp,0,SEEK_SET)!=0){fclose(fp);fprintf(stderr,"invalid size: %s\n",path);return 0;}
 data=(unsigned char*)malloc((size_t)size);if(!data){fclose(fp);return 0;}
 if(fread(data,1,(size_t)size,fp)!=(size_t)size){free(data);fclose(fp);fprintf(stderr,"read failed: %s\n",path);return 0;}
 fclose(fp);status=tz_jvm_parse_class(data,(size_t)size,&cf);
 if(status!=TZ_JVM_OK){fprintf(stderr,"parse failed: %s: %s at %zu method=%u stage=%u code_start=%zu code_pc=%u detail=%u\\n",path,tz_jvm_status_name(status),cf.error_offset,(unsigned)cf.error_member_index,(unsigned)cf.error_stage,cf.error_code_start,(unsigned)cf.error_code_pc,(unsigned)cf.error_detail);
  if(cf.error_stage==2u&&cf.error_code_start<(size_t)size) {
   size_t j,limit=(size_t)size-cf.error_code_start;if(limit>64u)limit=64u;
   fprintf(stderr,"code-bytes:");
   for(j=0;j<limit;j++)fprintf(stderr," %02x",(unsigned)data[cf.error_code_start+j]);
   fputc('\\n',stderr);
  }free(data);return 0;}
 if(cf.bytes_consumed!=(size_t)size){fprintf(stderr,"unconsumed bytes: %s\n",path);tz_jvm_class_free(&cf);free(data);return 0;}
 tz_jvm_class_free(&cf);free(data);return 1;
}
int main(int argc,char **argv) {
 int i;unsigned long checked=0;
 if(argc<2){fprintf(stderr,"usage: %s class-file...\n",argv[0]);return 2;}
 for(i=1;i<argc;i++){if(!verify_file(argv[i]))return 1;checked++;}
 printf("verified %lu JVM class files\n",checked);return 0;
}
