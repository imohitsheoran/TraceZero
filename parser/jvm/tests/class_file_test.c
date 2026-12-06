#include "tz_jvm_class.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const uint8_t hello[]={
 0xca,0xfe,0xba,0xbe,0,0,0,0x34,0,5,
 7,0,2, 1,0,1,'C', 7,0,4, 1,0,16,'j','a','v','a','/','l','a','n','g','/','O','b','j','e','c','t',
 0x00,0x21,0,1,0,3,0,0,0,0,0,0,0,0
};
int main(int argc,char **argv){
 TzJvmClass c;uint8_t bad[sizeof(hello)];assert(tz_jvm_parse_class(hello,sizeof(hello),&c)==TZ_JVM_OK);
 {
  char json[512];size_t written=tz_jvm_inspect_json(hello,sizeof(hello),json,sizeof(json)-1u);
  assert(written>0u);json[written]='\0';
  assert(strstr(json,"\"class_name\":\"C\"")!=NULL);
  assert(strstr(json,"\"major_version\":52")!=NULL);
  assert(strstr(json,"\"status\":\"parsed\"")!=NULL);\n  assert(strstr(json,"\"class_attributes\":[]")!=NULL);\n  assert(strstr(json,"\"fields\":[]")!=NULL);\n  assert(strstr(json,"\"interfaces\":[]")!=NULL);\n  assert(strstr(json,"\"methods\":[]")!=NULL);
  assert(tz_jvm_inspect_json(hello,sizeof(hello),json,8u)==0u);
 }
 {
  static const uint8_t method_type_class[]={
   0xca,0xfe,0xba,0xbe,0,0,0,50,0,5,
   7,0,2,1,0,16,'j','a','v','a','/','l','a','n','g','/','O','b','j','e','c','t',
   16,0,4,1,0,3,'(',')','V',
   0,0x21,0,1,0,0,0,0,0,0,0,0,0,0
  };
  TzJvmClass versioned;
  assert(tz_jvm_parse_class(method_type_class,sizeof(method_type_class),&versioned)==TZ_JVM_E_CONSTANT_REF);
  { uint8_t supported[sizeof(method_type_class)];memcpy(supported,method_type_class,sizeof(supported));
    supported[7]=51;
    assert(tz_jvm_parse_class(supported,sizeof(supported),&versioned)==TZ_JVM_OK);
    tz_jvm_class_free(&versioned);
    supported[38]='V';supported[39]=')';
    assert(tz_jvm_parse_class(supported,sizeof(supported),&versioned)==TZ_JVM_E_CONSTANT_REF);
  }
 }
 assert(c.major_version==52u&&c.constant_pool_count==5u&&c.this_class==1u&&c.super_class==3u);
 assert(c.bytes_consumed==sizeof(hello));tz_jvm_class_free(&c);
 memcpy(bad,hello,sizeof(hello));bad[0]=0;assert(tz_jvm_parse_class(bad,sizeof(bad),&c)==TZ_JVM_E_MAGIC);
 /* CONSTANT_Utf8_info uses Modified UTF-8; raw NUL is invalid. */
 memcpy(bad,hello,sizeof(hello));bad[16]=0;assert(tz_jvm_parse_class(bad,sizeof(bad),&c)==TZ_JVM_E_CONSTANT_REF);
 /* CONSTANT_Class names must be valid internal names or array descriptors. */
 memcpy(bad,hello,sizeof(hello));bad[28]='/';assert(tz_jvm_parse_class(bad,sizeof(bad),&c)==TZ_JVM_E_CONSTANT_REF);
 memcpy(bad,hello,sizeof(hello));bad[23]='/';assert(tz_jvm_parse_class(bad,sizeof(bad),&c)==TZ_JVM_E_CONSTANT_REF);
 memcpy(bad,hello,sizeof(hello));bad[38]='/';assert(tz_jvm_parse_class(bad,sizeof(bad),&c)==TZ_JVM_E_CONSTANT_REF);
 memcpy(bad,hello,sizeof(hello));bad[28]='.';assert(tz_jvm_parse_class(bad,sizeof(bad),&c)==TZ_JVM_E_CONSTANT_REF);
 memcpy(bad,hello,sizeof(hello));bad[11]=0;bad[12]=5;
 assert(tz_jvm_parse_class(bad,sizeof(bad),&c)!=TZ_JVM_OK);
 memcpy(bad,hello,sizeof(hello));bad[11]=0;bad[12]=1;
 assert(tz_jvm_parse_class(bad,sizeof(bad),&c)!=TZ_JVM_OK);
 assert(tz_jvm_parse_class(hello,sizeof(hello)-1u,&c)!=TZ_JVM_OK);
 memcpy(bad,hello,sizeof(hello));bad[5]=1;
 assert(tz_jvm_parse_class(bad,sizeof(bad),&c)==TZ_JVM_E_VERSION);
 memcpy(bad,hello,sizeof(hello));bad[6]=0;bad[7]=45;bad[5]=3;
 assert(tz_jvm_parse_class(bad,sizeof(bad),&c)==TZ_JVM_OK);tz_jvm_class_free(&c);
 bad[5]=4;assert(tz_jvm_parse_class(bad,sizeof(bad),&c)==TZ_JVM_E_VERSION);
 memcpy(bad,hello,sizeof(hello));bad[6]=0;bad[7]=56;bad[4]=0xff;bad[5]=0xff;
 assert(tz_jvm_parse_class(bad,sizeof(bad),&c)==TZ_JVM_OK);tz_jvm_class_free(&c);
 {
  static const uint8_t code_attr[]={0,1,0,1,0,0,0,1,0xb1,0,0,0,0};
  static const uint8_t code_name[]={'C','o','d','e'};
  TzJvmCpEntry cp[2];TzJvmClass fake;TzJvmAttribute attr;TzJvmCodeView view;
  memset(&cp,0,sizeof(cp));memset(&fake,0,sizeof(fake));memset(&attr,0,sizeof(attr));
  cp[1].tag=1;cp[1].length=4;cp[1].bytes=code_name;
  fake.constant_pool=cp;fake.constant_pool_count=2;fake.source=code_attr;fake.source_length=sizeof(code_attr);
  attr.name_index=1;attr.length=sizeof(code_attr);attr.data_offset=0;
  { char decoded[8];size_t decoded_len=0u;int is_hex=0;assert(tz_jvm_cp_utf8_decode(&fake,1u,decoded,sizeof(decoded),&decoded_len,&is_hex)==1);assert(decoded_len==4u&&!is_hex&&memcmp(decoded,"Code",4u)==0); }
  assert(tz_jvm_decode_code_attribute(&fake,&attr,&view)==TZ_JVM_OK);
  assert(view.max_stack==1u&&view.max_locals==1u&&view.code_length==1u&&view.code[0]==0xb1u);
  assert(tz_jvm_validate_bytecode(&fake,&view)==TZ_JVM_OK);
  {
   uint8_t local_ok[]={0x1a,0x57,0xb1};
   uint8_t local_bad[]={0x1b,0x57,0xb1};
   uint8_t wide_bad[]={0xc4,0x15,0x00,0x01,0x57,0xb1};
   TzJvmCodeView local_view=view;
   local_view.code=local_ok;local_view.code_length=sizeof(local_ok);
   assert(tz_jvm_validate_bytecode(&fake,&local_view)==TZ_JVM_OK);
   local_view.code=local_bad;local_view.code_length=sizeof(local_bad);
   assert(tz_jvm_validate_bytecode(&fake,&local_view)==TZ_JVM_E_STRUCTURE);
   local_view.code=wide_bad;local_view.code_length=sizeof(wide_bad);
   assert(tz_jvm_validate_bytecode(&fake,&local_view)==TZ_JVM_E_STRUCTURE);
  }
  { uint8_t bad_code[]={0xa7,0x00,0x02,0xb1}; TzJvmCodeView bad_view=view; bad_view.code=bad_code; bad_view.code_length=sizeof(bad_code); assert(tz_jvm_validate_bytecode(&fake,&bad_view)==TZ_JVM_E_STRUCTURE); }
  {
   uint8_t switch_code[]={0x03,0xaa,0,0,0,0,0,19,0,0,0,0,0,0,0,0,0,0,0,19,0xb1};
   uint8_t lookup_switch[]={0x03,0xab,0,0,0,0,0,19,0,0,0,1,0,0,0,0,0,0,0,19,0xb1};
   TzJvmCodeView switch_view=view;switch_view.code=switch_code;switch_view.code_length=sizeof(switch_code);
   assert(tz_jvm_validate_bytecode(&fake,&switch_view)==TZ_JVM_OK);
   switch_view.code=lookup_switch;switch_view.code_length=sizeof(lookup_switch);
   assert(tz_jvm_validate_bytecode(&fake,&switch_view)==TZ_JVM_OK);
   lookup_switch[19]=1;
   assert(tz_jvm_validate_bytecode(&fake,&switch_view)==TZ_JVM_E_STRUCTURE);
   lookup_switch[19]=19;
   switch_view.code=switch_code;switch_view.code_length=sizeof(switch_code);
   switch_code[2]=1;assert(tz_jvm_validate_bytecode(&fake,&switch_view)==TZ_JVM_E_STRUCTURE);
   {
    uint8_t multi_switch[]={0x03,0xaa,0,0,0,0,0,23,0,0,0,0,0,0,0,1,0,0,0,23,0,0,0,23,0xb1};
    switch_view.code=multi_switch;switch_view.code_length=sizeof(multi_switch);
    assert(tz_jvm_validate_bytecode(&fake,&switch_view)==TZ_JVM_OK);
   }
  }
  {
   uint8_t exception_table[]={0,0,0,2,0,2,0,0};
   uint8_t bad_exception_table[]={0,1,0,2,0,2,0,0};
   uint8_t protected_code[]={0x10,0x01,0xb1};
   TzJvmCodeView ex_view=view;
   fake.source=exception_table;fake.source_length=sizeof(exception_table);
   ex_view.code=protected_code;ex_view.code_length=sizeof(protected_code);
   ex_view.exception_count=1u;ex_view.exception_table_offset=0u;
   assert(tz_jvm_validate_bytecode(&fake,&ex_view)==TZ_JVM_OK);
   fake.source=bad_exception_table;fake.source_length=sizeof(bad_exception_table);
   assert(tz_jvm_validate_bytecode(&fake,&ex_view)==TZ_JVM_E_STRUCTURE);
   fake.source=code_attr;fake.source_length=sizeof(code_attr);
  }
  {
   uint8_t good[]={0,1,0};
   uint8_t reserved[]={0,1,128};
   uint8_t bad_offset[]={0,1,64,0,1};
   uint8_t object_frame[]={0,1,64,7,0,1};
   uint8_t mid_instruction_frame[]={0,1,1};
   uint8_t new_instruction[]={0xbb,0,1,0xb1};
   uint8_t uninitialized_operand[]={0,1,8,0,1};
   TzJvmCpEntry sm_cp[2];TzJvmClass sm_cf;TzJvmAttribute sm_attr;
   TzJvmCodeView sm_code=view;
   memset(sm_cp,0,sizeof(sm_cp));memset(&sm_cf,0,sizeof(sm_cf));memset(&sm_attr,0,sizeof(sm_attr));
   sm_cp[1].tag=7;
   sm_cf.constant_pool=sm_cp;sm_cf.constant_pool_count=2;
   sm_cf.source=good;sm_cf.source_length=sizeof(good);
   sm_attr.data_offset=0;sm_attr.length=sizeof(good);
   assert(tz_jvm_validate_stack_map_table(&sm_cf,&sm_attr,&sm_code)==1);
   { static const uint8_t operand_code[]={0x10,0x01,0xb1};
     sm_code.code=operand_code;sm_code.code_length=sizeof(operand_code);
     sm_cf.source=mid_instruction_frame;sm_cf.source_length=sizeof(mid_instruction_frame);sm_attr.length=sizeof(mid_instruction_frame);
     assert(tz_jvm_validate_stack_map_table(&sm_cf,&sm_attr,&sm_code)==0);
   }
   sm_code.code=new_instruction;sm_code.code_length=sizeof(new_instruction);
   sm_cf.source=uninitialized_operand;sm_cf.source_length=sizeof(uninitialized_operand);sm_attr.length=sizeof(uninitialized_operand);
   assert(tz_jvm_validate_stack_map_table(&sm_cf,&sm_attr,&sm_code)==0);
   sm_code=view;
   sm_cf.source=reserved;sm_cf.source_length=sizeof(reserved);sm_attr.length=sizeof(reserved);
   assert(tz_jvm_validate_stack_map_table(&sm_cf,&sm_attr,&sm_code)==0);
   sm_cf.source=bad_offset;sm_cf.source_length=sizeof(bad_offset);sm_attr.length=sizeof(bad_offset);
   assert(tz_jvm_validate_stack_map_table(&sm_cf,&sm_attr,&sm_code)==0);
   sm_cf.source=object_frame;sm_cf.source_length=sizeof(object_frame);sm_attr.length=sizeof(object_frame);
   assert(tz_jvm_validate_stack_map_table(&sm_cf,&sm_attr,&sm_code)==1);
  }
  attr.length--;
  assert(tz_jvm_decode_code_attribute(&fake,&attr,&view)==TZ_JVM_E_STRUCTURE);
 }
 {
  static const uint8_t ann_desc[]="LAnn;",ann_member[]="value";
  static const uint8_t ann_name[]="RuntimeVisibleAnnotations";
  static const uint8_t type_name[]="RuntimeVisibleTypeAnnotations";
  static const uint8_t default_name[]="AnnotationDefault";
  static const uint8_t parameter_name[]="RuntimeVisibleParameterAnnotations";
  uint8_t good[]={0,1,0,1,0,1,0,2,'I',0,3};
  uint8_t bad_tag[]={0,1,0,1,0,1,0,2,'X',0,3};
  uint8_t duplicate_element[]={0,1,0,1,0,2,0,2,'I',0,3,0,2,'I',0,3};
  uint8_t type_good[]={0,1,0x13,0,0,1,0,1,0,2,'I',0,3};
  uint8_t default_good[]={'I',0,3};
  uint8_t parameter_good[]={1,0,1,0,1,0,1,0,2,'I',0,3};
  uint8_t nested_array_good[]={0,1,0,1,0,1,0,2,'[',0,1,'I',0,3};
  TzJvmCpEntry cp[5];TzJvmClass cf;TzJvmAttribute a;
  memset(cp,0,sizeof(cp));memset(&cf,0,sizeof(cf));memset(&a,0,sizeof(a));
  cp[1].tag=1;cp[1].bytes=ann_desc;cp[1].length=5;
  cp[2].tag=1;cp[2].bytes=ann_member;cp[2].length=5;
  cp[3].tag=3;
  cp[4].tag=1;cp[4].bytes=ann_name;cp[4].length=(uint16_t)(sizeof(ann_name)-1u);
  cf.constant_pool=cp;cf.constant_pool_count=5;cf.source=good;cf.source_length=sizeof(good);
  a.name_index=4;a.length=sizeof(good);
  assert(tz_jvm_validate_annotation_attribute(&cf,&a)==1);
  cf.source=duplicate_element;cf.source_length=sizeof(duplicate_element);a.length=sizeof(duplicate_element);
  assert(tz_jvm_validate_annotation_attribute(&cf,&a)==0);
  cf.source=bad_tag;cf.source_length=sizeof(bad_tag);a.length=sizeof(bad_tag);
  assert(tz_jvm_validate_annotation_attribute(&cf,&a)==0);
  cp[4].bytes=type_name;cp[4].length=(uint16_t)(sizeof(type_name)-1u);
  cf.source=type_good;cf.source_length=sizeof(type_good);a.length=sizeof(type_good);
  assert(tz_jvm_validate_annotation_attribute(&cf,&a)==1);
  cp[4].bytes=default_name;cp[4].length=(uint16_t)(sizeof(default_name)-1u);
  cf.source=default_good;cf.source_length=sizeof(default_good);a.length=sizeof(default_good);
  assert(tz_jvm_validate_annotation_attribute(&cf,&a)==1);
  cp[4].bytes=parameter_name;cp[4].length=(uint16_t)(sizeof(parameter_name)-1u);
  cf.source=parameter_good;cf.source_length=sizeof(parameter_good);a.length=sizeof(parameter_good);
  assert(tz_jvm_validate_annotation_attribute(&cf,&a)==1);
  cp[4].bytes=ann_name;cp[4].length=(uint16_t)(sizeof(ann_name)-1u);
  cf.source=nested_array_good;cf.source_length=sizeof(nested_array_good);a.length=sizeof(nested_array_good);
  assert(tz_jvm_validate_annotation_attribute(&cf,&a)==1);
 }
 {
  static const uint8_t component_name[]="component",int_desc[]="I",void_desc[]="V";
  static const uint8_t record_name[]="Record",module_attr_name[]="Module",module_name[]="module-info";
  uint8_t record_good[]={0,1,0,1,0,2,0,0};
  uint8_t module_good[]={0,5,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
  TzJvmCpEntry cp[7];TzJvmClass cf;TzJvmAttribute a;
  memset(cp,0,sizeof(cp));memset(&cf,0,sizeof(cf));memset(&a,0,sizeof(a));
  cp[1].tag=1;cp[1].bytes=component_name;cp[1].length=(uint16_t)(sizeof(component_name)-1u);
  cp[2].tag=1;cp[2].bytes=int_desc;cp[2].length=1;
  cp[3].tag=1;cp[3].bytes=record_name;cp[3].length=(uint16_t)(sizeof(record_name)-1u);
  cp[4].tag=1;cp[4].bytes=module_attr_name;cp[4].length=(uint16_t)(sizeof(module_attr_name)-1u);
  cp[5].tag=19;cp[5].a=6;
  cp[6].tag=1;cp[6].bytes=module_name;cp[6].length=(uint16_t)(sizeof(module_name)-1u);
  cf.constant_pool=cp;cf.constant_pool_count=7;cf.major_version=61;cf.source=record_good;cf.source_length=sizeof(record_good);
  a.name_index=3;a.length=sizeof(record_good);
  assert(tz_jvm_validate_attribute(&cf,&a)==1);
  cp[2].bytes=void_desc;cp[2].length=1;
  assert(tz_jvm_validate_attribute(&cf,&a)==0);
  cp[2].bytes=int_desc;
  cf.source=module_good;cf.source_length=sizeof(module_good);a.name_index=4;a.length=sizeof(module_good);
  assert(tz_jvm_validate_attribute(&cf,&a)==1);
  module_good[3]=1u; /* ACC_MODULE has no low-bit flags. */
  assert(tz_jvm_validate_attribute(&cf,&a)==0);
  module_good[3]=0u;
  module_good[1]=0;
  assert(tz_jvm_validate_attribute(&cf,&a)==0);
 }
 {
  static const uint8_t parameters_name[]="MethodParameters";
  uint8_t valid_parameters[]={1,0,0,0,0},invalid_parameters[]={1,0,0,0,1};
  TzJvmCpEntry cp[2];TzJvmClass cf;TzJvmAttribute a;
  memset(cp,0,sizeof(cp));memset(&cf,0,sizeof(cf));memset(&a,0,sizeof(a));
  cp[1].tag=1;cp[1].bytes=parameters_name;cp[1].length=(uint16_t)(sizeof(parameters_name)-1u);
  cf.constant_pool=cp;cf.constant_pool_count=2;cf.major_version=52;
  cf.source=valid_parameters;cf.source_length=sizeof(valid_parameters);
  a.name_index=1;a.length=sizeof(valid_parameters);
  assert(tz_jvm_validate_attribute(&cf,&a)==1);
  cf.source=invalid_parameters;cf.source_length=sizeof(invalid_parameters);a.length=sizeof(invalid_parameters);
  assert(tz_jvm_validate_attribute(&cf,&a)==0);
 }
 {
  static const uint8_t resolution_name[]="ModuleResolution";
  uint8_t resolution_good[]={0,1},resolution_bad[]={0,16};
  TzJvmCpEntry cp[2];TzJvmClass cf;TzJvmAttribute a;
  memset(cp,0,sizeof(cp));memset(&cf,0,sizeof(cf));memset(&a,0,sizeof(a));
  cp[1].tag=1;cp[1].bytes=resolution_name;cp[1].length=(uint16_t)(sizeof(resolution_name)-1u);
  cf.constant_pool=cp;cf.constant_pool_count=2;cf.major_version=53;
  cf.source=resolution_good;cf.source_length=sizeof(resolution_good);
  a.name_index=1;a.length=sizeof(resolution_good);
  assert(tz_jvm_validate_attribute(&cf,&a)==1);
  cf.source=resolution_bad;cf.source_length=sizeof(resolution_bad);a.length=sizeof(resolution_bad);
  assert(tz_jvm_validate_attribute(&cf,&a)==0);
 }
 {
  static const uint8_t bootstrap_name[]="BootstrapMethods";
  uint8_t bootstrap_good[]={0,1,0,1,0,0};
  uint8_t bootstrap_bad[]={0,1,0,0,0,1};
  TzJvmCpEntry cp[3];TzJvmClass cf;TzJvmAttribute a;
  memset(cp,0,sizeof(cp));memset(&cf,0,sizeof(cf));memset(&a,0,sizeof(a));
  cp[1].tag=15;cp[1].a=6;cp[1].b=2;
  cp[2].tag=1;cp[2].bytes=bootstrap_name;cp[2].length=(uint16_t)(sizeof(bootstrap_name)-1u);
  cf.constant_pool=cp;cf.constant_pool_count=3;cf.major_version=51;
  cf.source=bootstrap_good;cf.source_length=sizeof(bootstrap_good);
  a.name_index=2;a.length=sizeof(bootstrap_good);
  assert(tz_jvm_validate_attribute(&cf,&a)==1);
  cf.source=bootstrap_bad;cf.source_length=sizeof(bootstrap_bad);a.length=sizeof(bootstrap_bad);
  assert(tz_jvm_validate_attribute(&cf,&a)==0);
  {
   uint8_t bad_argument[]={0,1,0,1,0,1,0,2};
   cf.source=bad_argument;cf.source_length=sizeof(bad_argument);a.length=sizeof(bad_argument);
   assert(tz_jvm_validate_attribute(&cf,&a)==0); /* Utf8 is not loadable bootstrap data. */
  }
 }
 {
  TzJvmCpEntry cp[7];TzJvmClass fake;TzJvmCodeView invoke_view;
  static const uint8_t owner[]="Owner",method[]="m",descriptor[]="()V";
  uint8_t invokevirtual_ok[]={0xb6,0,6,0x57,0xb1};
  uint8_t invokeinterface_ok[]={0xb9,0,6,1,0,0x57,0xb1};
  uint8_t invoke_view_code[]={0xb8,0,6,0x57,0xb1};
  uint8_t reserved_opcode[]={0xca};
  uint8_t invalid_wide[]={0xc4,0x00,0xb1};
  uint8_t branch_into_operand[]={0xa7,0,1,0xb1};
  uint8_t truncated_branch[]={0xa7,0};
  memset(cp,0,sizeof(cp));memset(&fake,0,sizeof(fake));
  cp[1].tag=7;cp[1].a=2;
  cp[2].tag=1;cp[2].bytes=owner;cp[2].length=5;
  cp[3].tag=1;cp[3].bytes=method;cp[3].length=1;
  cp[4].tag=1;cp[4].bytes=descriptor;cp[4].length=3;
  cp[5].tag=12;cp[5].a=3;cp[5].b=4;
  cp[6].tag=10;cp[6].a=1;cp[6].b=5;
  fake.constant_pool=cp;fake.constant_pool_count=7;fake.major_version=52;
  memset(&invoke_view,0,sizeof(invoke_view));invoke_view.max_stack=1;invoke_view.max_locals=1;
  invoke_view.code=invokevirtual_ok;invoke_view.code_length=sizeof(invokevirtual_ok);
  assert(tz_jvm_validate_bytecode(&fake,&invoke_view)==TZ_JVM_OK);
  invoke_view.code=reserved_opcode;invoke_view.code_length=sizeof(reserved_opcode);
  assert(tz_jvm_validate_bytecode(&fake,&invoke_view)==TZ_JVM_E_STRUCTURE);
  invoke_view.code=invalid_wide;invoke_view.code_length=sizeof(invalid_wide);
  assert(tz_jvm_validate_bytecode(&fake,&invoke_view)==TZ_JVM_E_STRUCTURE);
  invoke_view.code=branch_into_operand;invoke_view.code_length=sizeof(branch_into_operand);
  assert(tz_jvm_validate_bytecode(&fake,&invoke_view)==TZ_JVM_E_STRUCTURE);
  invoke_view.code=truncated_branch;invoke_view.code_length=sizeof(truncated_branch);
  assert(tz_jvm_validate_bytecode(&fake,&invoke_view)==TZ_JVM_E_STRUCTURE);
  invoke_view.code=invokevirtual_ok;invoke_view.code_length=sizeof(invokevirtual_ok);
  cp[6].tag=11;
  assert(tz_jvm_validate_bytecode(&fake,&invoke_view)==TZ_JVM_E_STRUCTURE);
  invoke_view.code=invoke_view_code;invoke_view.code_length=sizeof(invoke_view_code);
  fake.major_version=51;
  assert(tz_jvm_validate_bytecode(&fake,&invoke_view)==TZ_JVM_E_STRUCTURE);
  fake.major_version=52;
  assert(tz_jvm_validate_bytecode(&fake,&invoke_view)==TZ_JVM_OK);
  invoke_view.code=invokeinterface_ok;invoke_view.code_length=sizeof(invokeinterface_ok);
  assert(tz_jvm_validate_bytecode(&fake,&invoke_view)==TZ_JVM_OK);
  invokeinterface_ok[3]=2;
  assert(tz_jvm_validate_bytecode(&fake,&invoke_view)==TZ_JVM_E_STRUCTURE);
  cp[6].tag=10;
  {
   uint8_t invokespecial_init[]={0xb7,0,6,0x57,0xb1};
   uint8_t new_array_class[]={0xbb,0,1,0xb1};
   static const uint8_t clinit_name[]="<clinit>",init_name[]="<init>",array_name[]="[I";
   cp[3].bytes=clinit_name;cp[3].length=(uint16_t)(sizeof(clinit_name)-1u);
   invoke_view.code=invokespecial_init;invoke_view.code_length=sizeof(invokespecial_init);
   assert(tz_jvm_validate_bytecode(&fake,&invoke_view)==TZ_JVM_E_STRUCTURE);
   cp[3].bytes=init_name;cp[3].length=(uint16_t)(sizeof(init_name)-1u);
   invoke_view.code=invokevirtual_ok;invoke_view.code_length=sizeof(invokevirtual_ok);
   assert(tz_jvm_validate_bytecode(&fake,&invoke_view)==TZ_JVM_E_STRUCTURE);
   invoke_view.code=invokespecial_init;invoke_view.code_length=sizeof(invokespecial_init);
   assert(tz_jvm_validate_bytecode(&fake,&invoke_view)==TZ_JVM_OK);
   cp[2].bytes=array_name;cp[2].length=(uint16_t)(sizeof(array_name)-1u);
   invoke_view.code=new_array_class;invoke_view.code_length=sizeof(new_array_class);
   assert(tz_jvm_validate_bytecode(&fake,&invoke_view)==TZ_JVM_E_STRUCTURE);
  }
 }
 assert(tz_jvm_validate_descriptor((const uint8_t *)"Ljava/lang/String;",18u,0));
 assert(tz_jvm_validate_descriptor((const uint8_t *)"(IJ[Ljava/lang/String;)V",24u,1));
 assert(!tz_jvm_validate_descriptor((const uint8_t *)"Lbroken",7u,0));
 assert(!tz_jvm_validate_descriptor((const uint8_t *)"(V)V",4u,1));
 assert(tz_jvm_validate_descriptor((const uint8_t *)"Lpkg/Outer$Inner;",17u,0));
 assert(tz_jvm_validate_descriptor((const uint8_t *)"Lpkg/Type(Name);",16u,0));
 assert(!tz_jvm_validate_descriptor((const uint8_t *)"L/pkg/Type;",11u,0));
 assert(!tz_jvm_validate_descriptor((const uint8_t *)"Lpkg//Type;",11u,0));
 assert(!tz_jvm_validate_descriptor((const uint8_t *)"Lpkg/Type/;",11u,0));
 assert(!tz_jvm_validate_descriptor((const uint8_t *)"Lpkg.Type;",10u,0));
 assert(!tz_jvm_validate_descriptor((const uint8_t *)"Lpkg/[Type;",11u,0));
 if(argc>1){
  FILE *fp=fopen(argv[1],"rb");long sz;uint8_t *bytes;uint16_t i,j;
  assert(fp!=NULL);assert(fseek(fp,0,SEEK_END)==0);sz=ftell(fp);assert(sz>0&&sz<64*1024*1024);
  assert(fseek(fp,0,SEEK_SET)==0);bytes=(uint8_t*)malloc((size_t)sz);assert(bytes!=NULL);
  assert(fread(bytes,1,(size_t)sz,fp)==(size_t)sz);fclose(fp);
  assert(tz_jvm_parse_class(bytes,(size_t)sz,&c)==TZ_JVM_OK);
  assert(c.methods_count>0u);
  assert(c.fields_count>=5u);
  {
   uint8_t *tampered=(uint8_t*)malloc((size_t)sz);int found=0;uint16_t f,k;
   assert(tampered!=NULL);memcpy(tampered,bytes,(size_t)sz);
   for(f=0;f<c.fields_count&&!found;f++)for(k=0;k<c.fields[f].attribute_count;k++) {
    TzJvmAttribute *attribute=&c.fields[f].attributes[k];
    if(c.constant_pool[attribute->name_index].length==13u&&
       memcmp(c.constant_pool[attribute->name_index].bytes,"ConstantValue",13u)==0) {
     tampered[attribute->data_offset]=0u;tampered[attribute->data_offset+1u]=1u;
     found=1;break;
    }
   }
   assert(found);
   { TzJvmClass rejected;assert(tz_jvm_parse_class(tampered,(size_t)sz,&rejected)==TZ_JVM_E_STRUCTURE); }
   free(tampered);
  }
  for(i=0;i<c.methods_count;i++)for(j=0;j<c.methods[i].attribute_count;j++){
   TzJvmAttribute *a=&c.methods[i].attributes[j];
   if(c.constant_pool[a->name_index].length==4u&&memcmp(c.constant_pool[a->name_index].bytes,"Code",4u)==0){
    TzJvmCodeView view;assert(tz_jvm_decode_code_attribute(&c,a,&view)==TZ_JVM_OK);
   }
  }
  tz_jvm_class_free(&c);free(bytes);
 }

 {
  static const uint8_t signature_name[]="Signature";
  static const uint8_t field_sig[]="Ljava/util/List<Ljava/lang/String;>;";
  static const uint8_t bad_field_sig[]="Ljava/util/List<>;";
  static const uint8_t method_sig[]="<T:Ljava/lang/Object;>(TT;)TT;";
  static const uint8_t class_sig[]="<T:Ljava/lang/Object;>Ljava/lang/Object;Ljava/io/Serializable;";
  TzJvmCpEntry cp[3];TzJvmClass cf;TzJvmAttribute a;uint8_t payload[]={0,2};
  memset(cp,0,sizeof(cp));memset(&cf,0,sizeof(cf));memset(&a,0,sizeof(a));
  cp[1].tag=1;cp[1].bytes=signature_name;cp[1].length=(uint16_t)(sizeof(signature_name)-1u);
  cp[2].tag=1;cp[2].bytes=field_sig;cp[2].length=(uint16_t)(sizeof(field_sig)-1u);
  cf.constant_pool=cp;cf.constant_pool_count=3;cf.source=payload;cf.source_length=sizeof(payload);
  a.name_index=1;a.length=sizeof(payload);
  assert(tz_jvm_validate_attribute(&cf,&a)==1);
  cp[2].bytes=bad_field_sig;cp[2].length=(uint16_t)(sizeof(bad_field_sig)-1u);
  assert(tz_jvm_validate_attribute(&cf,&a)==0);
  cp[2].bytes=method_sig;cp[2].length=(uint16_t)(sizeof(method_sig)-1u);
  assert(tz_jvm_validate_attribute(&cf,&a)==1);
  cp[2].bytes=class_sig;cp[2].length=(uint16_t)(sizeof(class_sig)-1u);
  assert(tz_jvm_validate_attribute(&cf,&a)==1);
 }
 {
  static const uint8_t constant_name[]="ConstantValue";
  uint8_t payload[]={0,2};
  TzJvmCpEntry cp[3];TzJvmClass cf;TzJvmAttribute attr;
  memset(cp,0,sizeof(cp));memset(&cf,0,sizeof(cf));memset(&attr,0,sizeof(attr));
  cp[1].tag=1;cp[1].bytes=constant_name;
  cp[1].length=(uint16_t)(sizeof(constant_name)-1u);
  cp[2].tag=7;
  cf.constant_pool=cp;cf.constant_pool_count=3;cf.source=payload;
  cf.source_length=sizeof(payload);
  attr.name_index=1;attr.length=sizeof(payload);attr.data_offset=0;
  /* A class reference is not a legal ConstantValue payload. */
  assert(tz_jvm_validate_attribute(&cf,&attr)==0);
  cp[2].tag=8;
  assert(tz_jvm_validate_attribute(&cf,&attr)==1);
  cp[2].tag=5;
  assert(tz_jvm_validate_attribute(&cf,&attr)==1);
  attr.length=1;
  assert(tz_jvm_validate_attribute(&cf,&attr)==0);
 }
 puts("JVM class parser tests passed");return 0;
}
