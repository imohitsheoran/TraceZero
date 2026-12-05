#include "tz_jvm_class.h"
#include <stdio.h>
#include <stdlib.h>
int main(int argc,char **argv) {
 FILE *fp;long size;unsigned char *data;TzJvmClass cf;TzJvmStatus status;
 if(argc!=2){fprintf(stderr,"usage: %s class-file\n",argv[0]);return 2;}
 fp=fopen(argv[1],"rb");if(!fp){perror(argv[1]);return 2;}
 if(fseek(fp,0,SEEK_END)!=0||(size=ftell(fp))<=0||size>64L*1024L*1024L||fseek(fp,0,SEEK_SET)!=0){fclose(fp);return 2;}
 data=(unsigned char*)malloc((size_t)size);if(!data){fclose(fp);return 2;}
 if(fread(data,1,(size_t)size,fp)!=(size_t)size){free(data);fclose(fp);return 2;}fclose(fp);
 status=tz_jvm_parse_class(data,(size_t)size,&cf);
 if(status!=TZ_JVM_OK){fprintf(stderr,"%s at %zu\n",tz_jvm_status_name(status),cf.error_offset);free(data);return 1;}
 printf("minor=%u major=%u interfaces=%u fields=%u methods=%u cp=%u\n",
  (unsigned)cf.minor_version,(unsigned)cf.major_version,(unsigned)cf.interface_count,
  (unsigned)cf.fields_count,(unsigned)cf.methods_count,(unsigned)cf.constant_pool_count);
 tz_jvm_class_free(&cf);free(data);return 0;
}
