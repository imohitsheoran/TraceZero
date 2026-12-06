#ifndef TZ_JVM_CLASS_H
#define TZ_JVM_CLASS_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define TZ_JVM_MAX_CP 65535u
#define TZ_JVM_MAX_MEMBERS 10000u
#define TZ_JVM_MAX_ATTRIBUTES 65535u
typedef enum { TZ_JVM_OK=0, TZ_JVM_E_ARGUMENT, TZ_JVM_E_BOUNDS, TZ_JVM_E_MAGIC, TZ_JVM_E_VERSION, TZ_JVM_E_CONSTANT_TAG, TZ_JVM_E_CONSTANT_REF, TZ_JVM_E_STRUCTURE, TZ_JVM_E_LIMIT } TzJvmStatus;
typedef struct {
 uint8_t tag; uint16_t a,b; uint32_t u4; uint64_t u8;
 const uint8_t *bytes; uint16_t length;
} TzJvmCpEntry;
typedef struct { uint16_t name_index; uint32_t length; size_t data_offset; } TzJvmAttribute;
typedef struct { uint16_t max_stack,max_locals; uint32_t code_length; const uint8_t *code; uint16_t exception_count; size_t exception_table_offset; uint16_t nested_attribute_count; size_t nested_attributes_offset; } TzJvmCodeView;
typedef struct { uint16_t access_flags,name_index,descriptor_index,attribute_count; TzJvmAttribute *attributes; } TzJvmMember;
typedef struct {
 uint16_t minor_version,major_version,constant_pool_count;
 uint16_t access_flags,this_class,super_class,interface_count;
 uint16_t fields_count,methods_count,attributes_count;
 TzJvmCpEntry *constant_pool;
 uint16_t *interfaces;
 TzJvmMember *fields,*methods;
 TzJvmAttribute *attributes;
 const uint8_t *source; size_t source_length;
 size_t bytes_consumed;
 TzJvmStatus status;
 size_t error_offset; uint16_t error_member_index; uint8_t error_stage; size_t error_code_start; uint32_t error_code_pc; uint32_t error_detail;
} TzJvmClass;
TzJvmStatus tz_jvm_parse_class(const uint8_t *data,size_t length,TzJvmClass *out);
size_t tz_jvm_inspect_json(const uint8_t *data,size_t length,char *output,size_t capacity);
int tz_jvm_validate_descriptor(const uint8_t *descriptor,size_t length,int is_method);
int tz_jvm_cp_utf8_decode(const TzJvmClass *cf,uint16_t index,char *out,size_t capacity,size_t *out_length,int *is_hex);
TzJvmStatus tz_jvm_decode_code_attribute(const TzJvmClass *cf,const TzJvmAttribute *attribute,TzJvmCodeView *out);
TzJvmStatus tz_jvm_validate_bytecode(const TzJvmClass *cf,const TzJvmCodeView *view);
int tz_jvm_validate_attribute(const TzJvmClass *cf,const TzJvmAttribute *attribute);
int tz_jvm_validate_annotation_attribute(const TzJvmClass *cf,const TzJvmAttribute *attribute);
int tz_jvm_validate_stack_map_table(const TzJvmClass *cf,const TzJvmAttribute *attribute,const TzJvmCodeView *code);
void tz_jvm_class_free(TzJvmClass *cf);
const char *tz_jvm_status_name(TzJvmStatus status);
#ifdef __cplusplus
}
#endif
#endif
