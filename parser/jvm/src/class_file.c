#include "tz_jvm_class.h"
#include "tz_reader.h"
#include "tz_mutf8.h"
#include <stdlib.h>
#include <string.h>
enum { ATTR_CONTEXT_CLASS=0, ATTR_CONTEXT_FIELD=1,
       ATTR_CONTEXT_METHOD=2, ATTR_CONTEXT_CODE=3,
       ATTR_CONTEXT_RECORD_COMPONENT=4 };

static int cp_index_ok(const TzJvmClass *c,uint16_t i,uint8_t tag) {
 return i>0u && i<c->constant_pool_count && c->constant_pool[i].tag!=0u &&
        (tag==0u || c->constant_pool[i].tag==tag);
}
static TzJvmStatus fail(TzJvmClass *c,TzJvmStatus s,Reader *r) {
 c->status=s; c->error_offset=r==NULL?0u:r->pos; return s;
}
static int parse_attributes(Reader *r,TzJvmClass *c,uint16_t count,TzJvmAttribute **out) {
 uint16_t i; TzJvmAttribute *a=NULL;
 if(count){a=(TzJvmAttribute*)calloc(count,sizeof(*a));if(!a)return 0;}
 for(i=0;i<count;i++){
  uint32_t n;
  a[i].name_index=rd_u16be(r); n=rd_u32be(r); a[i].length=n;
  a[i].data_offset=r->pos;
  if(!cp_index_ok(c,a[i].name_index,1u) || rd_bytes(r,(size_t)n)==NULL){free(a);return 0;}
 }
 *out=a; return !r->err;
}
static int descriptor_type(const uint8_t *p,size_t n,size_t *pos,int allow_void) {
 size_t arrays=0u;
 while(*pos<n&&p[*pos]=='['){arrays++;(*pos)++;}
 if(arrays>255u||*pos>=n)return 0;
 switch(p[*pos]){
 case 'B':case 'C':case 'D':case 'F':case 'I':case 'J':case 'S':case 'Z':
  (*pos)++;return 1;
 case 'V':
  if(allow_void&&arrays==0u){(*pos)++;return 1;}return 0;
 case 'L':{
  size_t start,segment_start;
  (*pos)++;start=*pos;segment_start=start;
  while(*pos<n&&p[*pos]!=';'){
   uint8_t ch=p[*pos];
   /* JVMS 4.2.1: internal names use non-empty slash-separated
      unqualified-name components; descriptor delimiters are forbidden. */
   if(ch=='/' ){
    if(*pos==segment_start)return 0;
    segment_start=*pos+1u;
   } else if(ch=='.'||ch=='['||ch=='\0')return 0;
   (*pos)++;
  }
  if(*pos==start||*pos>=n||*pos==segment_start)return 0;
  (*pos)++;return 1;
 }
 default:return 0;
 }
}
int tz_jvm_validate_descriptor(const uint8_t *p,size_t n,int is_method) {
 size_t pos=0u;unsigned slots=0u;
 if(!p||n==0u)return 0;
 if(is_method){
  if(p[pos++]!='(')return 0;
  while(pos<n&&p[pos]!=')'){
   size_t before=pos;
   if(!descriptor_type(p,n,&pos,0))return 0;
   slots+=(p[before]=='J'||p[before]=='D')?2u:1u;
   if(slots>255u)return 0;
  }
  if(pos>=n||p[pos++]!=')')return 0;
  if(!descriptor_type(p,n,&pos,1))return 0;
 }else if(!descriptor_type(p,n,&pos,0))return 0;
 return pos==n;
}
static int valid_internal_name(const uint8_t *name,size_t length) {
 size_t i,segment=0u;
 if(!name||length==0u)return 0;
 for(i=0u;i<length;i++) {
  uint8_t ch=name[i];
  if(ch=='/') {
   if(i==segment)return 0;
   segment=i+1u;
  } else if(ch=='.'||ch==';'||ch=='['||ch=='\0')return 0;
 }
 return segment<length;
}
static int valid_class_constant_name(const TzJvmCpEntry *name) {
 if(!name||!name->bytes||name->length==0u)return 0;
 if(name->bytes[0]=='[')
  return tz_jvm_validate_descriptor(name->bytes,name->length,0);
 return valid_internal_name(name->bytes,name->length);
}
static int valid_member_descriptor(const TzJvmClass *c,uint16_t index,int is_method) {
 const TzJvmCpEntry *e;
 if(!cp_index_ok(c,index,1u))return 0;
 e=&c->constant_pool[index];
 return tz_jvm_validate_descriptor(e->bytes,e->length,is_method);
}
static int valid_member_name(const TzJvmClass *c,uint16_t index,int is_method) {
 const TzJvmCpEntry *name;
 size_t i;
 if(!cp_index_ok(c,index,1u))return 0;
 name=&c->constant_pool[index];
 if(name->length==0u)return 0;
 if(is_method&&((name->length==6u&&memcmp(name->bytes,"<init>",6u)==0)||
                (name->length==8u&&memcmp(name->bytes,"<clinit>",8u)==0)))return 1;
 for(i=0u;i<name->length;i++) {
  uint8_t ch=name->bytes[i];
  if(ch=='.'||ch==';'||ch=='['||ch=='/'||
     (is_method&&(ch=='<'||ch=='>')))return 0;
 }
 return 1;
}
static int same_utf8(const TzJvmClass *c,uint16_t left,uint16_t right) {
 const TzJvmCpEntry *a,*b;
 if(!cp_index_ok(c,left,1u)||!cp_index_ok(c,right,1u))return 0;
 a=&c->constant_pool[left];b=&c->constant_pool[right];
 return a->length==b->length&&memcmp(a->bytes,b->bytes,a->length)==0;
}
static int valid_name_and_type(const TzJvmClass *c,const TzJvmCpEntry *nt,
                              int is_method,int allow_init) {
 const TzJvmCpEntry *name,*descriptor;
 size_t i;
 if(!nt||!cp_index_ok(c,nt->a,1u)||!cp_index_ok(c,nt->b,1u))return 0;
 name=&c->constant_pool[nt->a];descriptor=&c->constant_pool[nt->b];
 if(!valid_member_descriptor(c,nt->b,is_method)||name->length==0u)return 0;
 if(is_method&&allow_init&&name->length==6u&&
    memcmp(name->bytes,"<init>",6u)==0)
  return descriptor->length>0u&&descriptor->bytes[descriptor->length-1u]=='V';
 for(i=0u;i<name->length;i++) {
  uint8_t ch=name->bytes[i];
  if(ch=='.'||ch==';'||ch=='['||ch=='/'||
     (is_method&&(ch=='<'||ch=='>')))return 0;
 }
 return 1;
}
static int parse_members(Reader *r,TzJvmClass *c,uint16_t count,TzJvmMember **out,int is_method) {
 uint16_t i; TzJvmMember *m=NULL;
 if(count>TZ_JVM_MAX_MEMBERS)return 0;
 if(count){m=(TzJvmMember*)calloc(count,sizeof(*m));if(!m)return 0;}
 for(i=0;i<count;i++){
  m[i].access_flags=rd_u16be(r);m[i].name_index=rd_u16be(r);
  m[i].descriptor_index=rd_u16be(r);m[i].attribute_count=rd_u16be(r);
  if(!valid_member_name(c,m[i].name_index,is_method)||
     !valid_member_descriptor(c,m[i].descriptor_index,is_method)||
     !parse_attributes(r,c,m[i].attribute_count,&m[i].attributes)){
   uint16_t j;for(j=0;j<=i;j++)free(m[j].attributes);free(m);return 0;
  }
  if(is_method&&c->constant_pool[m[i].name_index].length==6u&&
     memcmp(c->constant_pool[m[i].name_index].bytes,"<init>",6u)==0) {
   const TzJvmCpEntry *descriptor=&c->constant_pool[m[i].descriptor_index];
   if(descriptor->length==0u||descriptor->bytes[descriptor->length-1u]!='V') {
    uint16_t j;for(j=0;j<=i;j++)free(m[j].attributes);free(m);return 0;
   }
  }
  if(is_method&&c->constant_pool[m[i].name_index].length==8u&&
     memcmp(c->constant_pool[m[i].name_index].bytes,"<clinit>",8u)==0) {
   const TzJvmCpEntry *descriptor=&c->constant_pool[m[i].descriptor_index];
   if(descriptor->length!=3u||memcmp(descriptor->bytes,"()V",3u)!=0||
      (m[i].access_flags&0x0008u)==0u) {
    uint16_t j;for(j=0;j<=i;j++)free(m[j].attributes);free(m);return 0;
   }
  }
  {
   uint16_t previous;
   for(previous=0u;previous<i;previous++) {
    if(same_utf8(c,m[previous].name_index,m[i].name_index)&&
       same_utf8(c,m[previous].descriptor_index,m[i].descriptor_index)) {
     uint16_t j;for(j=0;j<=i;j++)free(m[j].attributes);free(m);return 0;
    }
   }
  }
 }
 *out=m;return !r->err;
}
static int valid_mutf8_entry(const TzJvmCpEntry *entry) {
 size_t i=0u;
 if(!entry||(!entry->bytes&&entry->length))return 0;
 while(i<entry->length) {
  uint8_t first=entry->bytes[i++];
  if(first>=1u&&first<=0x7fu)continue;
  if((first&0xe0u)==0xc0u) {
   uint8_t second;
   if(i>=entry->length)return 0;
   second=entry->bytes[i++];
   if((second&0xc0u)!=0x80u)return 0;
   if(first==0xc0u) { if(second!=0x80u)return 0; }
   else if(first<0xc2u)return 0;
   continue;
  }
  if((first&0xf0u)==0xe0u) {
   uint8_t second,third;
   if(entry->length-i<2u)return 0;
   second=entry->bytes[i++];third=entry->bytes[i++];
   if((second&0xc0u)!=0x80u||(third&0xc0u)!=0x80u||
      (first==0xe0u&&second<0xa0u))return 0;
   /* JVM MUTF-8 stores UTF-16 code units: isolated surrogate units
      are valid class-file data and must not be rejected as UTF-8 scalars. */
   continue;
  }
  return 0; /* Raw NUL and four-byte/invalid leading bytes are forbidden. */
 }
 return 1;
}
static int cp_member_name_equals(const TzJvmClass *c,uint16_t ref,const char *name);
static int validate_cp(const TzJvmClass *c) {
 uint16_t i;
 for(i=1;i<c->constant_pool_count;i++){
  const TzJvmCpEntry *e=&c->constant_pool[i];
  switch(e->tag){
  case 0:
   break;
  case 1:
   if(!valid_mutf8_entry(e))return 0;
   break;
  case 7: case 8: case 16: case 19: case 20:
   if((e->tag==16u&&c->major_version<51u)||
      ((e->tag==19u||e->tag==20u)&&c->major_version<53u)||
      !cp_index_ok(c,e->a,1u)) return 0;
   if(e->tag==7u&&!valid_class_constant_name(&c->constant_pool[e->a]))return 0;
   if(e->tag==16u&&!tz_jvm_validate_descriptor(
      c->constant_pool[e->a].bytes,c->constant_pool[e->a].length,1))return 0;
   if(e->tag==20u&&!valid_internal_name(c->constant_pool[e->a].bytes,
                                       c->constant_pool[e->a].length))return 0;
   break;
  case 9: case 10: case 11: {
   const TzJvmCpEntry *nt;
   if(e->tag==11u&&c->major_version<52u)return 0;
   if(!cp_index_ok(c,e->a,7u)||!cp_index_ok(c,e->b,12u)) return 0;
   nt=&c->constant_pool[e->b];
   if(!valid_name_and_type(c,nt,e->tag!=9u,e->tag==10u)) return 0;
   break;
  }
  case 12: {
   const TzJvmCpEntry *descriptor;
   if(!cp_index_ok(c,e->a,1u)||!cp_index_ok(c,e->b,1u))return 0;
   descriptor=&c->constant_pool[e->b];
   if(!valid_name_and_type(c,e,descriptor->length>0u&&descriptor->bytes[0]=='(',1))return 0;
   break;
  }
  case 15:
   if(c->major_version<51u||e->a<1u||e->a>9u||!cp_index_ok(c,e->b,0u)) return 0;
   if((e->a<=4u && c->constant_pool[e->b].tag!=9u) ||
      ((e->a==5u||e->a==8u) && c->constant_pool[e->b].tag!=10u) ||
      ((e->a==6u||e->a==7u) && c->constant_pool[e->b].tag!=10u && c->constant_pool[e->b].tag!=11u) ||
      (e->a==9u && c->constant_pool[e->b].tag!=11u)) return 0;
   if(e->a==8u) {
    if(!cp_member_name_equals(c,e->b,"<init>"))return 0;
   } else if(e->a>=5u&&
      (cp_member_name_equals(c,e->b,"<init>")||
       cp_member_name_equals(c,e->b,"<clinit>")))return 0;
   break;
  case 17: case 18: {
   const TzJvmCpEntry *nt;
   if((e->tag==17u&&c->major_version<55u)||
      (e->tag==18u&&c->major_version<51u))return 0;
   if(!cp_index_ok(c,e->b,12u)) return 0;
   nt=&c->constant_pool[e->b];
   if(!valid_name_and_type(c,nt,e->tag==18u,0))return 0;
   break;
  }
  default:
   break;
  }
 }
 return 1;
}


static int cp_utf8_equals(const TzJvmClass *c,uint16_t ix,const char *s);
static int cp_member_name_equals(const TzJvmClass *c,uint16_t ref,const char *name) {
 const TzJvmCpEntry *entry,*nt;
 if(!cp_index_ok(c,ref,0u))return 0;
 entry=&c->constant_pool[ref];
 if(entry->tag!=9u&&entry->tag!=10u&&entry->tag!=11u)return 0;
 if(!cp_index_ok(c,entry->b,12u))return 0;
 nt=&c->constant_pool[entry->b];
 return cp_utf8_equals(c,nt->a,name);
}
static int cp_utf8_equals(const TzJvmClass *c,uint16_t ix,const char *s) {
 size_t n=strlen(s);
 return cp_index_ok(c,ix,1u)&&c->constant_pool[ix].length==n&&
        memcmp(c->constant_pool[ix].bytes,s,n)==0;
}
static int attr_payload_u2_index(const TzJvmClass *c,const TzJvmAttribute *a,uint8_t tag) {
 Reader r=rd_init(c->source+a->data_offset,a->length);
 uint16_t ix=rd_u16be(&r);
 return !r.err&&r.pos==r.len&&cp_index_ok(c,ix,tag);
}
static int annotation_value(Reader *r,const TzJvmClass *c,unsigned depth);
static int annotation_body(Reader *r,const TzJvmClass *c,unsigned depth) {
 uint16_t type_index=rd_u16be(r),pairs,i,*names;
 const TzJvmCpEntry *type;
 if(r->err||!cp_index_ok(c,type_index,1u))return 0;
 type=&c->constant_pool[type_index];
 if(!tz_jvm_validate_descriptor(type->bytes,type->length,0)||type->bytes[0]!='L')return 0;
 pairs=rd_u16be(r);
 names=pairs?(uint16_t*)calloc(pairs,sizeof(uint16_t)):NULL;
 if(pairs&&!names)return 0;
 for(i=0;i<pairs;i++) {
  uint16_t name=rd_u16be(r),j;
  if(!cp_index_ok(c,name,1u)){free(names);return 0;}
  for(j=0;j<i;j++) {
   const TzJvmCpEntry *left=&c->constant_pool[names[j]],*right=&c->constant_pool[name];
   if(left->length==right->length&&memcmp(left->bytes,right->bytes,left->length)==0) {
    free(names);return 0;
   }
  }
  names[i]=name;
  if(!annotation_value(r,c,depth+1u)){free(names);return 0;}
 }
 free(names);return !r->err;
}
static int annotation_value(Reader *r,const TzJvmClass *c,unsigned depth) {
 uint8_t tag;uint16_t ix;
 if(depth>64u)return 0;
 tag=rd_u1(r);
 switch(tag) {
 case 'B':case 'C':case 'I':case 'S':case 'Z':
  ix=rd_u16be(r);return !r->err&&cp_index_ok(c,ix,3u);
 case 'D':ix=rd_u16be(r);return !r->err&&cp_index_ok(c,ix,6u);
 case 'F':ix=rd_u16be(r);return !r->err&&cp_index_ok(c,ix,4u);
 case 'J':ix=rd_u16be(r);return !r->err&&cp_index_ok(c,ix,5u);
 case 's':ix=rd_u16be(r);return !r->err&&cp_index_ok(c,ix,1u);
 case 'e': {
  uint16_t type=rd_u16be(r),name=rd_u16be(r);
  if(!cp_index_ok(c,type,1u)||!cp_index_ok(c,name,1u))return 0;
  return tz_jvm_validate_descriptor(c->constant_pool[type].bytes,c->constant_pool[type].length,0)&&
         c->constant_pool[type].bytes[0]=='L'&&!r->err;
 }
 case 'c':
  ix=rd_u16be(r);return !r->err&&cp_index_ok(c,ix,1u)&&
    ((c->constant_pool[ix].length==1u&&c->constant_pool[ix].bytes[0]=='V')||
     tz_jvm_validate_descriptor(c->constant_pool[ix].bytes,c->constant_pool[ix].length,0));
 case '@':return annotation_body(r,c,depth+1u);
 case '[': {
  uint16_t n=rd_u16be(r),i;
  for(i=0;i<n;i++)if(!annotation_value(r,c,depth+1u))return 0;
  return !r->err;
 }
 default:return 0;
 }
}
static int annotation_target(Reader *r,uint8_t target) {
 uint16_t n;
 switch(target) {
 case 0x00:case 0x01:case 0x16:(void)rd_u1(r);break;
 case 0x10:case 0x17:case 0x42: (void)rd_u16be(r);break;
 case 0x11:case 0x12:(void)rd_u1(r);(void)rd_u1(r);break;
 case 0x13:case 0x14:case 0x15:break;
 case 0x40:case 0x41:
  n=rd_u16be(r);while(n--){(void)rd_u16be(r);(void)rd_u16be(r);(void)rd_u16be(r);}break;
 case 0x43:case 0x44:case 0x45:case 0x46:(void)rd_u16be(r);break;
 case 0x47:case 0x48:case 0x49:case 0x4a:case 0x4b:(void)rd_u16be(r);(void)rd_u1(r);break;
 default:return 0;
 }
 return !r->err;
}
int tz_jvm_validate_annotation_attribute(const TzJvmClass *c,const TzJvmAttribute *a) {
 Reader r;uint16_t n,i;uint8_t count;
 if(!c||!a||!c->source||!cp_index_ok(c,a->name_index,1u)||
    a->data_offset>c->source_length||a->length>c->source_length-a->data_offset)return 0;
 r=rd_init(c->source+a->data_offset,a->length);
 if(cp_utf8_equals(c,a->name_index,"RuntimeVisibleAnnotations")||
    cp_utf8_equals(c,a->name_index,"RuntimeInvisibleAnnotations")) {
  n=rd_u16be(&r);for(i=0;i<n;i++)if(!annotation_body(&r,c,0u))return 0;
 } else if(cp_utf8_equals(c,a->name_index,"RuntimeVisibleParameterAnnotations")||
           cp_utf8_equals(c,a->name_index,"RuntimeInvisibleParameterAnnotations")) {
  count=rd_u1(&r);
  for(i=0;i<count;i++){uint16_t j,m=rd_u16be(&r);for(j=0;j<m;j++)if(!annotation_body(&r,c,0u))return 0;}
 } else if(cp_utf8_equals(c,a->name_index,"AnnotationDefault")) {
  if(!annotation_value(&r,c,0u))return 0;
 } else if(cp_utf8_equals(c,a->name_index,"RuntimeVisibleTypeAnnotations")||
           cp_utf8_equals(c,a->name_index,"RuntimeInvisibleTypeAnnotations")) {
  n=rd_u16be(&r);
  for(i=0;i<n;i++) {
   uint8_t target=rd_u1(&r),path_len;uint8_t j;
   if(!annotation_target(&r,target))return 0;
   path_len=rd_u1(&r);
   for(j=0;j<path_len;j++){uint8_t kind=rd_u1(&r),arg=rd_u1(&r);if(kind>3u||(kind!=3u&&arg!=0u))return 0;}
   if(!annotation_body(&r,c,0u))return 0;
  }
 } else return 0;
 return !r.err&&r.pos==r.len;
}
static int validate_fixed_attribute(const TzJvmClass *c,const TzJvmAttribute *a);
static int attribute_context_allowed(const TzJvmClass *c,
                                     const TzJvmAttribute *a,int context);
static int validate_record_attribute(const TzJvmClass *c,const TzJvmAttribute *a) {
 Reader r=rd_init(c->source+a->data_offset,a->length);uint16_t count,i,j;
 count=rd_u16be(&r);
 for(i=0;i<count;i++) {
  uint16_t name=rd_u16be(&r),desc=rd_u16be(&r),attrs=rd_u16be(&r);
  if(!cp_index_ok(c,name,1u)||!valid_member_descriptor(c,desc,0))return 0;
  for(j=0;j<attrs;j++) {
   TzJvmAttribute nested;uint32_t length;
   nested.name_index=rd_u16be(&r);length=rd_u32be(&r);nested.length=length;nested.data_offset=a->data_offset+r.pos;
   if(r.err||!cp_index_ok(c,nested.name_index,1u)||length>r.len-r.pos||
      !attribute_context_allowed(c,&nested,ATTR_CONTEXT_RECORD_COMPONENT)||
      !validate_fixed_attribute(c,&nested))return 0;
   (void)rd_bytes(&r,length);
  }
 }
 return !r.err&&r.pos==r.len;
}
static int module_duplicate(const uint16_t *items,uint16_t count,uint16_t value) {
 uint16_t i;for(i=0u;i<count;i++)if(items[i]==value)return 1;return 0;
}
static int validate_module_attribute(const TzJvmClass *c,const TzJvmAttribute *a) {
 Reader r=rd_init(c->source+a->data_offset,a->length);uint16_t n,i,j,ix;
 if(cp_utf8_equals(c,a->name_index,"Module")) {
  uint16_t flags,requires_count,exports_count,opens_count,uses_count,provides_count;
  uint16_t *seen=(uint16_t*)calloc(65535u,sizeof(uint16_t));
  if(!seen)return 0;
  ix=rd_u16be(&r);flags=rd_u16be(&r);j=rd_u16be(&r);
  if(!cp_index_ok(c,ix,19u)||(flags&~0x9020u)!=0u||
     (j&&!cp_index_ok(c,j,1u))){free(seen);return 0;}
  requires_count=rd_u16be(&r);
  for(i=0;i<requires_count;i++){
   ix=rd_u16be(&r);flags=rd_u16be(&r);j=rd_u16be(&r);
   if(!cp_index_ok(c,ix,19u)||(flags&~0x9060u)!=0u||
      (j&&!cp_index_ok(c,j,1u))||module_duplicate(seen,i,ix)){free(seen);return 0;}
   seen[i]=ix;
  }
  memset(seen,0,65535u*sizeof(uint16_t));
  exports_count=rd_u16be(&r);
  for(i=0;i<exports_count;i++){
   ix=rd_u16be(&r);flags=rd_u16be(&r);j=rd_u16be(&r);
   if(!cp_index_ok(c,ix,20u)||(flags&~0x9000u)!=0u||
      module_duplicate(seen,i,ix)){free(seen);return 0;}
   seen[i]=ix;
   while(j--){uint16_t target=rd_u16be(&r);if(!cp_index_ok(c,target,19u)){free(seen);return 0;}}
  }
  memset(seen,0,65535u*sizeof(uint16_t));
  opens_count=rd_u16be(&r);
  for(i=0;i<opens_count;i++){
   ix=rd_u16be(&r);flags=rd_u16be(&r);j=rd_u16be(&r);
   if(!cp_index_ok(c,ix,20u)||(flags&~0x9000u)!=0u||
      module_duplicate(seen,i,ix)){free(seen);return 0;}
   seen[i]=ix;
   while(j--){uint16_t target=rd_u16be(&r);if(!cp_index_ok(c,target,19u)){free(seen);return 0;}}
  }
  memset(seen,0,65535u*sizeof(uint16_t));
  uses_count=rd_u16be(&r);
  for(i=0;i<uses_count;i++){
   ix=rd_u16be(&r);if(!cp_index_ok(c,ix,7u)||module_duplicate(seen,i,ix)){free(seen);return 0;}seen[i]=ix;
  }
  memset(seen,0,65535u*sizeof(uint16_t));
  provides_count=rd_u16be(&r);
  for(i=0;i<provides_count;i++){
   ix=rd_u16be(&r);j=rd_u16be(&r);
   if(!cp_index_ok(c,ix,7u)||j==0u||module_duplicate(seen,i,ix)){free(seen);return 0;}seen[i]=ix;
   while(j--){uint16_t impl=rd_u16be(&r);if(!cp_index_ok(c,impl,7u)){free(seen);return 0;}}
  }
  free(seen);
  return !r.err&&r.pos==r.len;
 }
 if(cp_utf8_equals(c,a->name_index,"ModulePackages")) {
  uint16_t *seen=(uint16_t*)calloc(65535u,sizeof(uint16_t));
  if(!seen)return 0;
  n=rd_u16be(&r);
  for(i=0;i<n;i++){
   ix=rd_u16be(&r);
   if(!cp_index_ok(c,ix,20u)||module_duplicate(seen,i,ix)){free(seen);return 0;}
   seen[i]=ix;
  }
  free(seen);return !r.err&&r.pos==r.len;
 }
 if(cp_utf8_equals(c,a->name_index,"ModuleTarget")) {
  ix=rd_u16be(&r);return !r.err&&r.pos==r.len&&(ix==0u||cp_index_ok(c,ix,1u));
 }
 if(cp_utf8_equals(c,a->name_index,"ModuleResolution")) {
  uint16_t flags=rd_u16be(&r);
  return !r.err&&r.pos==r.len&&(flags&~0x000fu)==0u;
 }
 if(cp_utf8_equals(c,a->name_index,"ModuleHashes")) {
  uint16_t *seen=(uint16_t*)calloc(65535u,sizeof(uint16_t));
  ix=rd_u16be(&r);if(!cp_index_ok(c,ix,1u)||!seen){free(seen);return 0;}
  n=rd_u16be(&r);
  for(i=0;i<n;i++){
   uint16_t module=rd_u16be(&r),len=rd_u16be(&r);
   if(!cp_index_ok(c,module,19u)||module_duplicate(seen,i,module)||
      (len&&rd_bytes(&r,len)==NULL)){free(seen);return 0;}
   seen[i]=module;
  }
  free(seen);return !r.err&&r.pos==r.len;
 }
 return 0;
}

typedef struct { const uint8_t *p; size_t n,pos; unsigned depth; } SigParser;
static int sig_ident(SigParser *s) {
 size_t start=s->pos;
 while(s->pos<s->n) {
  uint8_t ch=s->p[s->pos];
  if(ch==';'||ch=='['||ch=='/'||ch=='.'||ch=='<'||ch=='>'||ch==':'||
     ch==':'||ch=='+'||ch=='-'||ch=='*'||ch=='^'||ch=='('||ch==')')break;
  s->pos++;
 }
 return s->pos>start;
}
static int sig_type_args(SigParser *s);
static int sig_class_type(SigParser *s) {
 if(s->pos>=s->n||s->p[s->pos++]!='L')return 0;
 if(!sig_ident(s))return 0;
 while(s->pos<s->n&&s->p[s->pos]=='/') {
  s->pos++;if(!sig_ident(s))return 0;
 }
 if(s->pos<s->n&&s->p[s->pos]=='<')if(!sig_type_args(s))return 0;
 while(s->pos<s->n&&s->p[s->pos]=='.') {
  s->pos++;if(!sig_ident(s))return 0;
  if(s->pos<s->n&&s->p[s->pos]=='<')if(!sig_type_args(s))return 0;
 }
 if(s->pos>=s->n||s->p[s->pos++]!=';')return 0;
 return 1;
}
static int sig_reference(SigParser *s);
static int sig_type_args(SigParser *s) {
 unsigned count=0u;
 if(s->pos>=s->n||s->p[s->pos++]!='<')return 0;
 while(s->pos<s->n&&s->p[s->pos]!='>') {
  if(s->p[s->pos]=='*'){s->pos++;count++;continue;}
  if(s->p[s->pos]=='+'||s->p[s->pos]=='-')s->pos++;
  if(!sig_reference(s))return 0;
  count++;
 }
 if(count==0u||s->pos>=s->n||s->p[s->pos++]!='>')return 0;
 return 1;
}
static int sig_reference(SigParser *s) {
 if(s->depth++>64u)return 0;
 if(s->pos>=s->n){s->depth--;return 0;}
 if(s->p[s->pos]=='L') {int ok=sig_class_type(s);s->depth--;return ok;}
 if(s->p[s->pos]=='T') {
  s->pos++;if(!sig_ident(s)||s->pos>=s->n||s->p[s->pos++]!=';'){s->depth--;return 0;}
  s->depth--;return 1;
 }
 if(s->p[s->pos]=='[') {
  s->pos++;
  if(s->pos<s->n&&(strchr("BCDFIJSZ",s->p[s->pos])!=NULL)){s->pos++;s->depth--;return 1;}
  {int ok=sig_reference(s);s->depth--;return ok;}
 }
 s->depth--;return 0;
}
static int sig_java_type(SigParser *s) {
 if(s->pos>=s->n)return 0;
 if(strchr("BCDFIJSZ",s->p[s->pos])!=NULL){s->pos++;return 1;}
 return sig_reference(s);
}
static int sig_type_parameters(SigParser *s) {
 unsigned count=0u;
 if(s->pos>=s->n||s->p[s->pos]!='<')return 1;
 s->pos++;
 while(s->pos<s->n&&s->p[s->pos]!='>') {
  int have_bound=0;
  if(!sig_ident(s)||s->pos>=s->n||s->p[s->pos++]!=':')return 0;
  if(s->pos<s->n&&s->p[s->pos]!=':') {
   if(!sig_reference(s))return 0;
   have_bound=1;
  }
  while(s->pos<s->n&&s->p[s->pos]==':') {
   s->pos++;if(!sig_reference(s))return 0;
   have_bound=1;
  }
  if(!have_bound)return 0;
  count++;
 }
 return count>0u&&s->pos<s->n&&s->p[s->pos++]=='>';
}
static int sig_parse_class(SigParser *s) {
 if(!sig_type_parameters(s)||!sig_class_type(s))return 0;
 while(s->pos<s->n)if(!sig_class_type(s))return 0;
 return 1;
}
static int sig_parse_method(SigParser *s) {
 if(!sig_type_parameters(s)||s->pos>=s->n||s->p[s->pos++]!='(')return 0;
 while(s->pos<s->n&&s->p[s->pos]!=')')if(!sig_java_type(s))return 0;
 if(s->pos>=s->n||s->p[s->pos++]!=')')return 0;
 if(s->pos<s->n&&s->p[s->pos]=='V')s->pos++;else if(!sig_java_type(s))return 0;
 while(s->pos<s->n) {
  if(s->p[s->pos++]!='^')return 0;
  if(s->pos>=s->n||(s->p[s->pos]!='L'&&s->p[s->pos]!='T')||!sig_reference(s))return 0;
 }
 return 1;
}
static int sig_parse_field(SigParser *s) { return sig_reference(s)&&s->pos==s->n; }
static int valid_generic_signature(const uint8_t *p,size_t n) {
 SigParser s;
 if(!p||n==0u)return 0;
 memset(&s,0,sizeof(s));s.p=p;s.n=n;
 if(sig_parse_field(&s))return 1;
 memset(&s,0,sizeof(s));s.p=p;s.n=n;
 if(sig_parse_method(&s)&&s.pos==n)return 1;
 memset(&s,0,sizeof(s));s.p=p;s.n=n;
 return sig_parse_class(&s)&&s.pos==n;
}
static int validate_signature_attribute(const TzJvmClass *c,const TzJvmAttribute *a) {
 Reader r=rd_init(c->source+a->data_offset,a->length);
 uint16_t ix=rd_u16be(&r);
 return !r.err&&r.pos==r.len&&cp_index_ok(c,ix,1u)&&
        valid_generic_signature(c->constant_pool[ix].bytes,c->constant_pool[ix].length);
}

static int validate_fixed_attribute(const TzJvmClass *c,const TzJvmAttribute *a) {
 Reader r;uint16_t n,i,x,y,z;uint32_t len;
 if(!cp_index_ok(c,a->name_index,1u)||a->data_offset>c->source_length||
    a->length>c->source_length-a->data_offset)return 0;
 if(cp_utf8_equals(c,a->name_index,"ConstantValue")) {
  uint16_t index;
  uint8_t tag;
  if(a->length!=2u)return 0;
  index=(uint16_t)(((uint16_t)c->source[a->data_offset]<<8)|
                   (uint16_t)c->source[a->data_offset+1u]);
  if(!cp_index_ok(c,index,0u))return 0;
  tag=c->constant_pool[index].tag;
  return tag==3u||tag==4u||tag==5u||tag==6u||tag==8u;
 }
 if(cp_utf8_equals(c,a->name_index,"Signature"))
  return validate_signature_attribute(c,a);
 if(cp_utf8_equals(c,a->name_index,"SourceFile"))
  return attr_payload_u2_index(c,a,1u);
 if(cp_utf8_equals(c,a->name_index,"NestHost"))
  return c->major_version>=55u&&attr_payload_u2_index(c,a,7u);
 if(cp_utf8_equals(c,a->name_index,"ModuleMainClass"))
  return c->major_version>=53u&&attr_payload_u2_index(c,a,7u);
 if(cp_utf8_equals(c,a->name_index,"RuntimeVisibleAnnotations")||
    cp_utf8_equals(c,a->name_index,"RuntimeInvisibleAnnotations")||
    cp_utf8_equals(c,a->name_index,"RuntimeVisibleParameterAnnotations")||
    cp_utf8_equals(c,a->name_index,"RuntimeInvisibleParameterAnnotations")||
    cp_utf8_equals(c,a->name_index,"AnnotationDefault"))
  return c->major_version>=49u&&tz_jvm_validate_annotation_attribute(c,a);
 if(cp_utf8_equals(c,a->name_index,"RuntimeVisibleTypeAnnotations")||
    cp_utf8_equals(c,a->name_index,"RuntimeInvisibleTypeAnnotations"))
  return c->major_version>=52u&&tz_jvm_validate_annotation_attribute(c,a);
 if(cp_utf8_equals(c,a->name_index,"Record"))return c->major_version>=60u&&validate_record_attribute(c,a);
 if(cp_utf8_equals(c,a->name_index,"Module")||
    cp_utf8_equals(c,a->name_index,"ModulePackages")||
    cp_utf8_equals(c,a->name_index,"ModuleTarget")||
    cp_utf8_equals(c,a->name_index,"ModuleResolution")||
    cp_utf8_equals(c,a->name_index,"ModuleHashes"))
  return c->major_version>=53u&&validate_module_attribute(c,a);
 r=rd_init(c->source+a->data_offset,a->length);
 if(cp_utf8_equals(c,a->name_index,"Exceptions")||
    cp_utf8_equals(c,a->name_index,"NestMembers")||
    cp_utf8_equals(c,a->name_index,"PermittedSubclasses")) {
  uint16_t *seen=(uint16_t*)calloc(65535u,sizeof(uint16_t));
  if(!seen)return 0;
  if(cp_utf8_equals(c,a->name_index,"NestMembers")&&c->major_version<55u){free(seen);return 0;}
  if(cp_utf8_equals(c,a->name_index,"PermittedSubclasses")&&c->major_version<61u){free(seen);return 0;}
  n=rd_u16be(&r);
  for(i=0;i<n;i++){
   x=rd_u16be(&r);
   if(!cp_index_ok(c,x,7u)||module_duplicate(seen,i,x)){free(seen);return 0;}
   seen[i]=x;
  }
  free(seen);return !r.err&&r.pos==r.len;
 }
 if(cp_utf8_equals(c,a->name_index,"InnerClasses")) {
  uint16_t *seen=(uint16_t*)calloc(65535u,sizeof(uint16_t));
  if(!seen)return 0;
  n=rd_u16be(&r);
  for(i=0;i<n;i++){
   uint16_t inner=rd_u16be(&r),outer=rd_u16be(&r),inner_name=rd_u16be(&r),flags=rd_u16be(&r);
   unsigned visibility=(unsigned)((flags&0x0001u)!=0u)+
      (unsigned)((flags&0x0002u)!=0u)+(unsigned)((flags&0x0004u)!=0u);
   if(!cp_index_ok(c,inner,7u)||(outer&&!cp_index_ok(c,outer,7u))||
      (inner_name&&!cp_index_ok(c,inner_name,1u))||
      (flags&~0x761fu)!=0u||visibility>1u||
      ((flags&0x0010u)&&(flags&0x0400u))||
      ((flags&0x0200u)&&!(flags&0x0400u))||
      ((flags&0x2000u)&&!(flags&0x0200u))||
      module_duplicate(seen,i,inner)){free(seen);return 0;}
   seen[i]=inner;
  }
  free(seen);return !r.err&&r.pos==r.len;
 }
 if(cp_utf8_equals(c,a->name_index,"EnclosingMethod")) {
  x=rd_u16be(&r);y=rd_u16be(&r);
  return !r.err&&r.pos==r.len&&cp_index_ok(c,x,7u)&&(y==0u||cp_index_ok(c,y,12u));
 }
 if(cp_utf8_equals(c,a->name_index,"BootstrapMethods")) {
  if(c->major_version<51u)return 0;
  n=rd_u16be(&r);
  for(i=0;i<n;i++){
   uint16_t j,count;x=rd_u16be(&r);count=rd_u16be(&r);
   if(!cp_index_ok(c,x,15u))return 0;
   for(j=0;j<count;j++){
    uint8_t tag;y=rd_u16be(&r);
    if(!cp_index_ok(c,y,0u))return 0;
    tag=c->constant_pool[y].tag;
    if(tag!=3u&&tag!=4u&&tag!=5u&&tag!=6u&&tag!=7u&&
       tag!=8u&&tag!=15u&&tag!=16u&&tag!=17u)return 0;
   }
  }
  return !r.err&&r.pos==r.len;
 }
 if(cp_utf8_equals(c,a->name_index,"LineNumberTable")) {
  n=rd_u16be(&r);
  for(i=0;i<n;i++){(void)rd_u16be(&r);(void)rd_u16be(&r);}
  return !r.err&&r.pos==r.len;
 }
 if(cp_utf8_equals(c,a->name_index,"LocalVariableTable")||
    cp_utf8_equals(c,a->name_index,"LocalVariableTypeTable")) {
  n=rd_u16be(&r);
  for(i=0;i<n;i++){(void)rd_u16be(&r);(void)rd_u16be(&r);x=rd_u16be(&r);y=rd_u16be(&r);z=rd_u16be(&r);(void)z;if(!cp_index_ok(c,x,1u)||!cp_index_ok(c,y,1u))return 0;}
  return !r.err&&r.pos==r.len;
 }
 if(cp_utf8_equals(c,a->name_index,"Synthetic")||cp_utf8_equals(c,a->name_index,"Deprecated")||
    cp_utf8_equals(c,a->name_index,"SourceDebugExtension"))
  return cp_utf8_equals(c,a->name_index,"SourceDebugExtension")?1:a->length==0u;
 if(cp_utf8_equals(c,a->name_index,"MethodParameters")) {
  uint8_t count;
  if(c->major_version<52u)return 0;
  count=rd_u1(&r);
  for(i=0;i<count;i++){
   uint16_t flags;
   x=rd_u16be(&r);flags=rd_u16be(&r);
   if((x&&!cp_index_ok(c,x,1u))||(flags&~0x9010u)!=0u)return 0;
  }
  return !r.err&&r.pos==r.len;
 }
 (void)len;
 return 1; /* Unknown attributes are deliberately opaque. */
}
int tz_jvm_validate_attribute(const TzJvmClass *cf,const TzJvmAttribute *attribute) {
 return validate_fixed_attribute(cf,attribute);
}
static int build_instruction_boundary_map(const TzJvmCodeView *code,uint8_t *map) {
 size_t pc=0u;
 memset(map,0,(size_t)code->code_length+1u);
 while(pc<code->code_length) {
  size_t start=pc,next;uint8_t op=code->code[pc++];
  map[start]=1u;
  if(op==0xaau||op==0xabu) {
   size_t pad=(4u-(pc&3u))&3u,q;
   if(pad>code->code_length-pc)return 0;
   q=pc+pad;
   if(q>code->code_length||code->code_length-q<(op==0xaau?12u:8u))return 0;
   if(op==0xaau) {
    int32_t low=(int32_t)((uint32_t)code->code[q+4u]<<24|(uint32_t)code->code[q+5u]<<16|(uint32_t)code->code[q+6u]<<8|code->code[q+7u]);
    int32_t high=(int32_t)((uint32_t)code->code[q+8u]<<24|(uint32_t)code->code[q+9u]<<16|(uint32_t)code->code[q+10u]<<8|code->code[q+11u]);
    int64_t count=(int64_t)high-(int64_t)low+1;
    if(count<0||count>(int64_t)((code->code_length-q-12u)/4u))return 0;
    next=q+12u+(size_t)count*4u;
   } else {
    int32_t pairs=(int32_t)((uint32_t)code->code[q+4u]<<24|(uint32_t)code->code[q+5u]<<16|(uint32_t)code->code[q+6u]<<8|code->code[q+7u]);
    if(pairs<0||(uint64_t)pairs>(code->code_length-q-8u)/8u)return 0;
    next=q+8u+(size_t)pairs*8u;
   }
  } else if(op==0xc4u) {
   if(pc>=code->code_length)return 0;
   next=pc+((code->code[pc]==0x84u)?5u:3u);
  } else {
   size_t len=1u;
   if(op==0x10u||op==0x12u||(op>=0x15u&&op<=0x19u)||(op>=0x36u&&op<=0x3au)||op==0xa9u||op==0xbcu)len=2u;
   else if(op==0x11u||op==0x13u||op==0x14u||op==0x84u||(op>=0x99u&&op<=0xa8u)||(op>=0xb2u&&op<=0xb8u)||op==0xbbu||op==0xbdu||op==0xc0u||op==0xc1u||op==0xc6u||op==0xc7u)len=3u;
   else if(op==0xc5u)len=4u;
   else if(op==0xb9u||op==0xbau||op==0xc8u||op==0xc9u)len=5u;
   if(len>code->code_length-start)return 0;
   next=start+len;
  }
  if(next<=start||next>code->code_length)return 0;
  pc=next;
 }
 map[code->code_length]=1u;
 return 1;
}
static int stack_map_verification_type(Reader *r,const TzJvmClass *cf,
                                       const TzJvmCodeView *code,const uint8_t *boundary) {
 uint8_t tag=rd_u1(r);
 if(tag<=6u)return !r->err;
 if(tag==7u)return cp_index_ok(cf,rd_u16be(r),7u)&&!r->err;
 if(tag==8u) {
  uint16_t offset=rd_u16be(r);
  return !r->err&&offset<code->code_length&&boundary[offset]&&code->code[offset]==0xbbu;
 }
 return 0;
}
int tz_jvm_validate_stack_map_table(const TzJvmClass *cf,const TzJvmAttribute *a,
                                    const TzJvmCodeView *code) {
 Reader r;uint16_t count,i;int64_t previous=-1;uint8_t *boundary;
 if(!cf||!a||!code||!code->code||a->data_offset>cf->source_length||
    a->length>cf->source_length-a->data_offset)return 0;
 boundary=(uint8_t*)calloc((size_t)code->code_length+1u,1u);
 if(!boundary)return 0;
 if(!build_instruction_boundary_map(code,boundary)){free(boundary);return 0;}
 r=rd_init(cf->source+a->data_offset,a->length);
 count=rd_u16be(&r);
 for(i=0;i<count;i++) {
  uint8_t frame=rd_u1(&r);uint16_t delta=0u,j,locals=0u,stack=0u;
  if(frame<=63u)delta=frame;
  else if(frame<=127u) {
   delta=(uint16_t)(frame-64u);
   if(!stack_map_verification_type(&r,cf,code,boundary)){free(boundary);return 0;}
  } else if(frame==247u) {
   delta=rd_u16be(&r);
   if(!stack_map_verification_type(&r,cf,code,boundary)){free(boundary);return 0;}
  } else if(frame>=248u&&frame<=251u)delta=rd_u16be(&r);
  else if(frame>=252u&&frame<=254u) {
   delta=rd_u16be(&r);locals=(uint16_t)(frame-251u);
   for(j=0;j<locals;j++)if(!stack_map_verification_type(&r,cf,code,boundary)){free(boundary);return 0;}
  } else if(frame==255u) {
   delta=rd_u16be(&r);locals=rd_u16be(&r);
   for(j=0;j<locals;j++)if(!stack_map_verification_type(&r,cf,code,boundary)){free(boundary);return 0;}
   stack=rd_u16be(&r);
   for(j=0;j<stack;j++)if(!stack_map_verification_type(&r,cf,code,boundary)){free(boundary);return 0;}
  } else {free(boundary);return 0;}
  if(r.err){free(boundary);return 0;}
  previous+=((int64_t)delta+1);
  if(previous<0||(uint64_t)previous>=code->code_length||!boundary[(size_t)previous]){free(boundary);return 0;}
 }
 {int valid=!r.err&&r.pos==r.len;free(boundary);return valid;}
}
static int constant_value_matches_field(const TzJvmClass *c,const TzJvmMember *m,
                                       const TzJvmAttribute *attribute) {
 Reader r=rd_init(c->source+attribute->data_offset,attribute->length);
 uint16_t index=rd_u16be(&r);
 const TzJvmCpEntry *descriptor;
 uint8_t type;
 if(r.err||r.pos!=r.len||!cp_index_ok(c,m->descriptor_index,1u)||
    !cp_index_ok(c,index,0u))return 0;
 descriptor=&c->constant_pool[m->descriptor_index];
 if(descriptor->length==0u)return 0;
 type=descriptor->bytes[0];
 if(type=='B'||type=='C'||type=='I'||type=='S'||type=='Z')
  return c->constant_pool[index].tag==3u;
 if(type=='F')return c->constant_pool[index].tag==4u;
 if(type=='J')return c->constant_pool[index].tag==5u;
 if(type=='D')return c->constant_pool[index].tag==6u;
 return descriptor->length==18u&&
        memcmp(descriptor->bytes,"Ljava/lang/String;",18u)==0&&
        c->constant_pool[index].tag==8u;
}
static int attribute_context_allowed(const TzJvmClass *c,
                                     const TzJvmAttribute *a,int context) {
 static const char *const field_only[]={"ConstantValue"};
 static const char *const method_only[]={"Code","Exceptions","AnnotationDefault",
   "MethodParameters","RuntimeVisibleParameterAnnotations",
   "RuntimeInvisibleParameterAnnotations"};
 static const char *const code_only[]={"StackMapTable","LineNumberTable",
   "LocalVariableTable","LocalVariableTypeTable"};
 static const char *const class_only[]={"SourceFile","InnerClasses","EnclosingMethod",
   "SourceDebugExtension","BootstrapMethods","Module","ModulePackages",
   "ModuleTarget","ModuleResolution","ModuleHashes","ModuleMainClass",
   "NestHost","NestMembers","Record","PermittedSubclasses"};
 static const char *const no_code[]={"Signature","RuntimeVisibleAnnotations",
   "RuntimeInvisibleAnnotations"};
 static const char *const no_record[]={"Synthetic","Deprecated"};
 static const char *const record_component[]={"Signature","RuntimeVisibleAnnotations",
   "RuntimeInvisibleAnnotations"};
 size_t i;
 for(i=0u;i<sizeof(field_only)/sizeof(field_only[0]);i++)
  if(cp_utf8_equals(c,a->name_index,field_only[i]))return context==ATTR_CONTEXT_FIELD;
 for(i=0u;i<sizeof(method_only)/sizeof(method_only[0]);i++)
  if(cp_utf8_equals(c,a->name_index,method_only[i]))return context==ATTR_CONTEXT_METHOD;
 for(i=0u;i<sizeof(code_only)/sizeof(code_only[0]);i++)
  if(cp_utf8_equals(c,a->name_index,code_only[i]))return context==ATTR_CONTEXT_CODE;
 for(i=0u;i<sizeof(class_only)/sizeof(class_only[0]);i++)
  if(cp_utf8_equals(c,a->name_index,class_only[i]))return context==ATTR_CONTEXT_CLASS;
 for(i=0u;i<sizeof(no_code)/sizeof(no_code[0]);i++)
  if(cp_utf8_equals(c,a->name_index,no_code[i]))return context!=ATTR_CONTEXT_CODE;
 for(i=0u;i<sizeof(record_component)/sizeof(record_component[0]);i++)
  if(cp_utf8_equals(c,a->name_index,record_component[i]))
   return context!=ATTR_CONTEXT_CODE;
 for(i=0u;i<sizeof(no_record)/sizeof(no_record[0]);i++)
  if(cp_utf8_equals(c,a->name_index,no_record[i]))
   return context!=ATTR_CONTEXT_CODE&&context!=ATTR_CONTEXT_RECORD_COMPONENT;
 return 1; /* Unknown attributes are opaque and context-neutral. */
}
static int is_known_attribute(const TzJvmClass *c,uint16_t name_index) {
 static const char *const names[]={"ConstantValue","Code","StackMapTable","Exceptions",
  "InnerClasses","EnclosingMethod","Synthetic","Signature","SourceFile",
  "SourceDebugExtension","LineNumberTable","LocalVariableTable","LocalVariableTypeTable",
  "Deprecated","RuntimeVisibleAnnotations","RuntimeInvisibleAnnotations",
  "RuntimeVisibleParameterAnnotations","RuntimeInvisibleParameterAnnotations",
  "RuntimeVisibleTypeAnnotations","RuntimeInvisibleTypeAnnotations","AnnotationDefault",
  "BootstrapMethods","MethodParameters","Module","ModulePackages","ModuleMainClass",
  "NestHost","NestMembers","Record","PermittedSubclasses","ModuleTarget",
  "ModuleResolution","ModuleHashes"};
 size_t i;
 for(i=0u;i<sizeof(names)/sizeof(names[0]);i++)
  if(cp_utf8_equals(c,name_index,names[i]))return 1;
 return 0;
}
static int repeatable_attribute(const TzJvmClass *c,uint16_t name_index,int context) {
 return context==ATTR_CONTEXT_CODE&&
  (cp_utf8_equals(c,name_index,"LineNumberTable")||
   cp_utf8_equals(c,name_index,"LocalVariableTable")||
   cp_utf8_equals(c,name_index,"LocalVariableTypeTable"));
}
static int validate_attribute_uniqueness(const TzJvmClass *c,
                                         const TzJvmAttribute *attributes,
                                         uint16_t count,int context) {
 uint16_t i,j;
 for(i=0u;i<count;i++) {
  if(!is_known_attribute(c,attributes[i].name_index)||
     repeatable_attribute(c,attributes[i].name_index,context))continue;
  for(j=0u;j<i;j++)
   if(is_known_attribute(c,attributes[j].name_index)&&
      same_utf8(c,attributes[i].name_index,attributes[j].name_index))return 0;
 }
 return 1;
}
static int method_descriptor_parameter_count(const TzJvmClass *c,
                                                   uint16_t descriptor_index,
                                                   uint8_t *count_out) {
 const TzJvmCpEntry *descriptor;
 size_t pos=1u;
 unsigned count=0u;
 if(!count_out||!cp_index_ok(c,descriptor_index,1u))return 0;
 descriptor=&c->constant_pool[descriptor_index];
 if(descriptor->length<3u||descriptor->bytes[0]!='(')return 0;
 while(pos<descriptor->length&&descriptor->bytes[pos]!=')') {
  while(pos<descriptor->length&&descriptor->bytes[pos]=='[')pos++;
  if(pos>=descriptor->length)return 0;
  if(descriptor->bytes[pos]=='L') {
   pos++;
   while(pos<descriptor->length&&descriptor->bytes[pos]!=';')pos++;
   if(pos>=descriptor->length)return 0;
   pos++;
  } else {
   if(strchr("BCDFIJSZ",descriptor->bytes[pos])==NULL)return 0;
   pos++;
  }
  if(++count>255u)return 0;
 }
 if(pos>=descriptor->length||descriptor->bytes[pos]!=')')return 0;
 *count_out=(uint8_t)count;
 return 1;
}
static int parameter_annotation_count_matches(const TzJvmClass *c,
                                                const TzJvmMember *m,
                                                const TzJvmAttribute *a) {
 uint8_t expected;
 if(!method_descriptor_parameter_count(c,m->descriptor_index,&expected)||
    a->length==0u)return 0;
 return c->source[a->data_offset]==expected;
}
static int validate_member_attributes(const TzJvmClass *c,const TzJvmMember *m,
                                      int is_method) {
 uint16_t i,constant_values=0u;
 if(!validate_attribute_uniqueness(c,m->attributes,m->attribute_count,
       is_method?ATTR_CONTEXT_METHOD:ATTR_CONTEXT_FIELD))return 0;
 for(i=0;i<m->attribute_count;i++) {
  const TzJvmAttribute *attribute=&m->attributes[i];
  if(!attribute_context_allowed(c,attribute,is_method?ATTR_CONTEXT_METHOD:ATTR_CONTEXT_FIELD)||
     !validate_fixed_attribute(c,attribute))return 0;
  if(is_method&&
     (cp_utf8_equals(c,attribute->name_index,"RuntimeVisibleParameterAnnotations")||
      cp_utf8_equals(c,attribute->name_index,"RuntimeInvisibleParameterAnnotations"))&&
     !parameter_annotation_count_matches(c,m,attribute))return 0;
  if(cp_utf8_equals(c,attribute->name_index,"ConstantValue")) {
   constant_values++;
   if(is_method||constant_values>1u||
      !constant_value_matches_field(c,m,attribute))return 0;
  }
 }
 return 1;
}

static TzJvmStatus validate_bytecode_internal(const TzJvmClass *cf,const TzJvmCodeView *view,size_t *error_pc,uint32_t *error_detail);
static int class_constant_is_array(const TzJvmClass *c,uint16_t index) {
 const TzJvmCpEntry *class_entry,*name;
 if(!cp_index_ok(c,index,7u))return 1;
 class_entry=&c->constant_pool[index];
 if(!cp_index_ok(c,class_entry->a,1u))return 1;
 name=&c->constant_pool[class_entry->a];
 return name->length>0u&&name->bytes[0]=='[';
}
static int class_constant_name_equals(const TzJvmClass *c,uint16_t index,
                                      const char *expected) {
 const TzJvmCpEntry *class_entry;
 if(!cp_index_ok(c,index,7u))return 0;
 class_entry=&c->constant_pool[index];
 return cp_utf8_equals(c,class_entry->a,expected);
}
static int valid_module_class(const TzJvmClass *c) {
 const TzJvmCpEntry *this_class;
 uint16_t i,module_attributes=0u;
 if((c->access_flags&0x8000u)==0u)return 1;
 if(c->access_flags!=0x8000u||c->major_version<53u||c->super_class!=0u||
    c->interface_count!=0u||c->fields_count!=0u||c->methods_count!=0u||
    !cp_index_ok(c,c->this_class,7u))return 0;
 this_class=&c->constant_pool[c->this_class];
 if(!cp_index_ok(c,this_class->a,1u)||
    !cp_utf8_equals(c,this_class->a,"module-info"))return 0;
 for(i=0u;i<c->attributes_count;i++) {
  const TzJvmAttribute *attribute=&c->attributes[i];
  if(cp_utf8_equals(c,attribute->name_index,"Module"))module_attributes++;
 }
 return module_attributes==1u;
}
static TzJvmStatus parse_class_inner(const uint8_t *data,size_t length,TzJvmClass *out) {
 Reader r;uint32_t magic;uint16_t i;TzJvmStatus code_status;size_t code_pc=0u;uint32_t code_detail=0u;
 if(!out||(!data&&length))return TZ_JVM_E_ARGUMENT;
 memset(out,0,sizeof(*out));r=rd_init(data,length);
 magic=rd_u32be(&r);if(r.err)return fail(out,TZ_JVM_E_BOUNDS,&r);
 if(magic!=0xcafebabeu)return fail(out,TZ_JVM_E_MAGIC,&r);
 out->source=data;out->source_length=length;
 out->minor_version=rd_u16be(&r);out->major_version=rd_u16be(&r);
 if(out->major_version<45u||out->major_version>100u||
    (out->major_version==45u&&out->minor_version>3u)||
    (out->major_version>=46u&&out->major_version<56u&&out->minor_version!=0u)||
    (out->major_version>=56u&&out->minor_version!=0u&&out->minor_version!=65535u))
  return fail(out,TZ_JVM_E_VERSION,&r);
 out->constant_pool_count=rd_u16be(&r);
 if(out->constant_pool_count==0u)return fail(out,TZ_JVM_E_STRUCTURE,&r);
 out->constant_pool=(TzJvmCpEntry*)calloc(out->constant_pool_count,sizeof(*out->constant_pool));
 if(!out->constant_pool)return fail(out,TZ_JVM_E_LIMIT,&r);
 for(i=1;i<out->constant_pool_count;i++){
  TzJvmCpEntry *e=&out->constant_pool[i];e->tag=rd_u1(&r);
  switch(e->tag){
  case 1:e->length=rd_u16be(&r);e->bytes=rd_bytes(&r,e->length);break;
  case 3:case 4:e->u4=rd_u32be(&r);break;
  case 5:case 6:
   e->u8=rd_u64be(&r);
   if(i+1u>=out->constant_pool_count)return fail(out,TZ_JVM_E_STRUCTURE,&r);
   i++;break;
  case 7:case 8:case 16:case 19:case 20:e->a=rd_u16be(&r);break;
  case 9:case 10:case 11:case 12:case 17:case 18:e->a=rd_u16be(&r);e->b=rd_u16be(&r);break;
  case 15:e->a=rd_u1(&r);e->b=rd_u16be(&r);break;
  default:return fail(out,TZ_JVM_E_CONSTANT_TAG,&r);
  }
  if(r.err)return fail(out,TZ_JVM_E_BOUNDS,&r);
 }
 if(!validate_cp(out))return fail(out,TZ_JVM_E_CONSTANT_REF,&r);
 out->access_flags=rd_u16be(&r);out->this_class=rd_u16be(&r);out->super_class=rd_u16be(&r);
 if(!cp_index_ok(out,out->this_class,7u)||(out->super_class&&!cp_index_ok(out,out->super_class,7u))||
    class_constant_is_array(out,out->this_class)||
    (out->super_class&&(class_constant_is_array(out,out->super_class)||out->super_class==out->this_class))||
    ((out->access_flags&0x0010u)&&(out->access_flags&0x0400u))||
    ((out->access_flags&0x0200u)&&
     (!(out->access_flags&0x0400u)||(out->access_flags&0x0010u)))||
    ((out->access_flags&0x2000u)&&!(out->access_flags&0x0200u))||
    (!(out->access_flags&0x8000u)&&
     ((class_constant_name_equals(out,out->this_class,"java/lang/Object")&&out->super_class!=0u)||
      (!class_constant_name_equals(out,out->this_class,"java/lang/Object")&&out->super_class==0u))))
  return fail(out,TZ_JVM_E_STRUCTURE,&r);
 out->interface_count=rd_u16be(&r);
 if(out->interface_count){out->interfaces=(uint16_t*)calloc(out->interface_count,sizeof(uint16_t));if(!out->interfaces)return fail(out,TZ_JVM_E_LIMIT,&r);}
 for(i=0;i<out->interface_count;i++){
  uint16_t j;out->interfaces[i]=rd_u16be(&r);
  if(!cp_index_ok(out,out->interfaces[i],7u)||class_constant_is_array(out,out->interfaces[i])||
     out->interfaces[i]==out->this_class)return fail(out,TZ_JVM_E_STRUCTURE,&r);
  for(j=0u;j<i;j++)if(out->interfaces[j]==out->interfaces[i])return fail(out,TZ_JVM_E_STRUCTURE,&r);
 }
 out->fields_count=rd_u16be(&r);
 if(!parse_members(&r,out,out->fields_count,&out->fields,0))return fail(out,TZ_JVM_E_STRUCTURE,&r);
 for(i=0;i<out->fields_count;i++)if(!validate_member_attributes(out,&out->fields[i],0))return fail(out,TZ_JVM_E_STRUCTURE,&r);
 out->methods_count=rd_u16be(&r);
 if(!parse_members(&r,out,out->methods_count,&out->methods,1))return fail(out,TZ_JVM_E_STRUCTURE,&r);
 for(i=0;i<out->methods_count;i++)if(!validate_member_attributes(out,&out->methods[i],1))return fail(out,TZ_JVM_E_STRUCTURE,&r);
 /* Validate every Code attribute before accepting the class structure. */
 for(i=0;i<out->methods_count;i++) {
  uint16_t j, code_count=0u;
  for(j=0;j<out->methods[i].attribute_count;j++) {
   TzJvmAttribute *a=&out->methods[i].attributes[j];
   const TzJvmCpEntry *name=&out->constant_pool[a->name_index];
   if(name->length==4u&&memcmp(name->bytes,"Code",4u)==0) {
    TzJvmCodeView view;
    code_count++;
    if(code_count>1u) {
     code_status=fail(out,TZ_JVM_E_STRUCTURE,&r);out->error_member_index=i;
     out->error_stage=1u;out->error_offset=a->data_offset;return code_status;
    }
    code_status=tz_jvm_decode_code_attribute(out,a,&view);
    if(code_status!=TZ_JVM_OK) {
     code_status=fail(out,TZ_JVM_E_STRUCTURE,&r);out->error_member_index=i;
     out->error_stage=1u;out->error_offset=a->data_offset;return code_status;
    }
    code_status=validate_bytecode_internal(out,&view,&code_pc,&code_detail);
    if(code_status!=TZ_JVM_OK) {
     code_status=fail(out,TZ_JVM_E_STRUCTURE,&r);out->error_member_index=i;
     out->error_stage=2u;out->error_code_start=(size_t)(view.code-out->source);out->error_code_pc=(uint32_t)code_pc;out->error_detail=code_detail;out->error_offset=out->error_code_start+code_pc;
     return code_status;
    }
   }
  }
  if((out->methods[i].access_flags&0x0500u)!=0u) {
   if(code_count!=0u)return fail(out,TZ_JVM_E_STRUCTURE,&r);
  } else if(code_count!=1u) return fail(out,TZ_JVM_E_STRUCTURE,&r);
 }
 out->attributes_count=rd_u16be(&r);
 if(!parse_attributes(&r,out,out->attributes_count,&out->attributes))return fail(out,TZ_JVM_E_STRUCTURE,&r);
 if(!validate_attribute_uniqueness(out,out->attributes,out->attributes_count,
                                   ATTR_CONTEXT_CLASS))return fail(out,TZ_JVM_E_STRUCTURE,&r);
 for(i=0;i<out->attributes_count;i++)
  if(!attribute_context_allowed(out,&out->attributes[i],ATTR_CONTEXT_CLASS)||
     !validate_fixed_attribute(out,&out->attributes[i]))
   return fail(out,TZ_JVM_E_STRUCTURE,&r);
 if(!valid_module_class(out))return fail(out,TZ_JVM_E_STRUCTURE,&r);
 {
  uint16_t bootstrap_count=0u;
  for(i=0u;i<out->attributes_count;i++)if(cp_utf8_equals(out,out->attributes[i].name_index,"BootstrapMethods")) {
   Reader br=rd_init(out->source+out->attributes[i].data_offset,out->attributes[i].length);
   bootstrap_count=rd_u16be(&br);
  }
  for(i=1u;i<out->constant_pool_count;i++) {
   const TzJvmCpEntry *entry=&out->constant_pool[i];
   if((entry->tag==17u||entry->tag==18u)&&entry->a>=bootstrap_count)
    return fail(out,TZ_JVM_E_CONSTANT_REF,&r);
  }
 }
 if(r.err||r.pos!=r.len)return fail(out,TZ_JVM_E_BOUNDS,&r);
 out->bytes_consumed=r.pos;out->status=TZ_JVM_OK;return TZ_JVM_OK;
}

TzJvmStatus tz_jvm_parse_class(const uint8_t *data,size_t length,TzJvmClass *out) {
 TzJvmStatus status;size_t offset,code_start;uint32_t code_pc,detail;uint16_t member;uint8_t stage;
 if(!out)return TZ_JVM_E_ARGUMENT;
 status=parse_class_inner(data,length,out);
 if(status==TZ_JVM_OK)return status;
 offset=out->error_offset;member=out->error_member_index;stage=out->error_stage;code_start=out->error_code_start;code_pc=out->error_code_pc;detail=out->error_detail;
 tz_jvm_class_free(out);
 out->status=status;out->error_offset=offset;out->error_member_index=member;out->error_stage=stage;out->error_code_start=code_start;out->error_code_pc=code_pc;out->error_detail=detail;
 return status;
}

static int validate_code_nested_semantics(const TzJvmClass *cf,
                                          const TzJvmAttribute *a,
                                          const TzJvmCodeView *code) {
 Reader r=rd_init(cf->source+a->data_offset,a->length);
 uint16_t count,i;
 if(cp_utf8_equals(cf,a->name_index,"LineNumberTable")) {
  count=rd_u16be(&r);
  for(i=0u;i<count;i++) {
   uint16_t start=rd_u16be(&r);(void)rd_u16be(&r);
   if(start>=code->code_length)return 0;
  }
  return !r.err&&r.pos==r.len;
 }
 if(cp_utf8_equals(cf,a->name_index,"LocalVariableTable")||
    cp_utf8_equals(cf,a->name_index,"LocalVariableTypeTable")) {
  int descriptors=cp_utf8_equals(cf,a->name_index,"LocalVariableTable");
  count=rd_u16be(&r);
  for(i=0u;i<count;i++) {
   uint16_t start=rd_u16be(&r),length=rd_u16be(&r);
   uint16_t name=rd_u16be(&r),type=rd_u16be(&r),slot=rd_u16be(&r);
   unsigned width=1u;
   if((uint32_t)start+(uint32_t)length>code->code_length||
      !cp_index_ok(cf,name,1u)||!cp_index_ok(cf,type,1u))return 0;
   if(descriptors) {
    const TzJvmCpEntry *descriptor=&cf->constant_pool[type];
    if(!tz_jvm_validate_descriptor(descriptor->bytes,descriptor->length,0))return 0;
    if(descriptor->length==1u&&(descriptor->bytes[0]=='J'||descriptor->bytes[0]=='D'))width=2u;
   }
   if(slot>=code->max_locals||width>(unsigned)code->max_locals-slot)return 0;
  }
  return !r.err&&r.pos==r.len;
 }
 return 1;
}
TzJvmStatus tz_jvm_decode_code_attribute(const TzJvmClass *cf,const TzJvmAttribute *a,TzJvmCodeView *out) {
 Reader r;uint16_t i,stack_maps=0u,visible_type_annotations=0u,invisible_type_annotations=0u;uint32_t n;size_t end;
 if(!cf||!a||!out||!cf->source||a->data_offset>cf->source_length||
    a->length>cf->source_length-a->data_offset) return TZ_JVM_E_ARGUMENT;
 memset(out,0,sizeof(*out));
 if(!cp_index_ok(cf,a->name_index,1u))return TZ_JVM_E_STRUCTURE;
 {
  const TzJvmCpEntry *name=&cf->constant_pool[a->name_index];
  static const uint8_t code_name[]={'C','o','d','e'};
  if(name->length!=4u||memcmp(name->bytes,code_name,4u)!=0)return TZ_JVM_E_ARGUMENT;
 }
 r=rd_init(cf->source+a->data_offset,a->length);
 out->max_stack=rd_u16be(&r);out->max_locals=rd_u16be(&r);n=rd_u32be(&r);
 if(n==0u||n>65535u||n>r.len-r.pos)return TZ_JVM_E_STRUCTURE;
 out->code_length=n;out->code=rd_bytes(&r,n);
 out->exception_count=rd_u16be(&r);out->exception_table_offset=a->data_offset+r.pos;
 for(i=0;i<out->exception_count;i++){
  uint16_t start=rd_u16be(&r),finish=rd_u16be(&r),handler=rd_u16be(&r),catch_type=rd_u16be(&r);
  if(start>=finish||finish>out->code_length||handler>=out->code_length||
     (catch_type&&!cp_index_ok(cf,catch_type,7u)))return TZ_JVM_E_STRUCTURE;
 }
 out->nested_attribute_count=rd_u16be(&r);
 out->nested_attributes_offset=a->data_offset+r.pos;
 for(i=0;i<out->nested_attribute_count;i++){
  TzJvmAttribute nested;uint32_t length;
  nested.name_index=rd_u16be(&r);length=rd_u32be(&r);nested.length=length;
  nested.data_offset=a->data_offset+r.pos;
  if(cp_utf8_equals(cf,nested.name_index,"StackMapTable")&&++stack_maps>1u)return TZ_JVM_E_STRUCTURE;
  if(cp_utf8_equals(cf,nested.name_index,"RuntimeVisibleTypeAnnotations")&&
     ++visible_type_annotations>1u)return TZ_JVM_E_STRUCTURE;
  if(cp_utf8_equals(cf,nested.name_index,"RuntimeInvisibleTypeAnnotations")&&
     ++invisible_type_annotations>1u)return TZ_JVM_E_STRUCTURE;
  if(!cp_index_ok(cf,nested.name_index,1u)||length>r.len-r.pos||
     !attribute_context_allowed(cf,&nested,ATTR_CONTEXT_CODE)||
     !validate_fixed_attribute(cf,&nested)||
     !validate_code_nested_semantics(cf,&nested,out))return TZ_JVM_E_STRUCTURE;
  if(cp_utf8_equals(cf,nested.name_index,"StackMapTable")&&
     (cf->major_version<50u||!tz_jvm_validate_stack_map_table(cf,&nested,out)))return TZ_JVM_E_STRUCTURE;
  (void)rd_bytes(&r,length);
 }
 end=r.pos;
 if(r.err||end!=r.len)return TZ_JVM_E_STRUCTURE;
 return TZ_JVM_OK;
}



int tz_jvm_cp_utf8_decode(const TzJvmClass *cf,uint16_t index,char *out,
                          size_t capacity,size_t *out_length,int *is_hex) {
 const TzJvmCpEntry *entry;
 if(!cf||!out||!out_length||!is_hex||!cp_index_ok(cf,index,1u))return 0;
 entry=&cf->constant_pool[index];
 return tz_mutf8_decode_or_hex(entry->bytes,entry->length,out,capacity,out_length,is_hex);
}

static int cp_ldc_valid(const TzJvmClass *c,uint16_t ix,int category_two) {
 const TzJvmCpEntry *e;
 if(!cp_index_ok(c,ix,0u))return 0;
 e=&c->constant_pool[ix];
 if(e->tag==5u||e->tag==6u)return category_two;
 if(e->tag==3u||e->tag==4u||e->tag==7u||e->tag==8u||e->tag==15u||e->tag==16u)
  return !category_two;
 if(e->tag==17u) {
  const TzJvmCpEntry *nt,*desc;
  if(!cp_index_ok(c,e->b,12u))return 0;
  nt=&c->constant_pool[e->b];
  if(!cp_index_ok(c,nt->b,1u))return 0;
  desc=&c->constant_pool[nt->b];
  if(desc->length==0u)return 0;
  return category_two ? (desc->bytes[0]=='J'||desc->bytes[0]=='D')
                      : (desc->bytes[0]!='J'&&desc->bytes[0]!='D');
 }
 return 0;
}
static unsigned descriptor_parameter_slots(const TzJvmClass *cf,uint16_t nt_index) {
 const TzJvmCpEntry *nt,*d; size_t p=0u; unsigned slots=1u;
 if(!cp_index_ok(cf,nt_index,12u))return 0u;
 nt=&cf->constant_pool[nt_index];
 if(!cp_index_ok(cf,nt->b,1u))return 0u;
 d=&cf->constant_pool[nt->b];
 if(d->length<3u||d->bytes[p++]!='(')return 0u;
 while(p<d->length&&d->bytes[p]!=')') {
  size_t start=p; unsigned width=1u;
  while(p<d->length&&d->bytes[p]=='[')p++;
  if(p>=d->length)return 0u;
  if(d->bytes[p]=='L') { while(p<d->length&&d->bytes[p]!=';')p++; if(p>=d->length)return 0u; p++; }
  else { if(d->bytes[p]=='J'||d->bytes[p]=='D')width=(p==start)?2u:1u; p++; }
  slots+=width;
  if(slots>255u)return 0u;
 }
 return (p<d->length&&d->bytes[p]==')')?slots:0u;
}
static int local_index_fits(uint16_t max_locals,unsigned index,unsigned width) {
 return width!=0u && index<max_locals && width<=(unsigned)max_locals-index;
}
static int validate_local_operands(const TzJvmCodeView *v,uint8_t op,size_t pc) {
 unsigned ix=0u,width=1u; uint8_t sub;
 if(op>=0x15u&&op<=0x19u) { ix=v->code[pc]; width=(op==0x16u||op==0x18u)?2u:1u; return local_index_fits(v->max_locals,ix,width); }
 if(op>=0x36u&&op<=0x3au) { ix=v->code[pc]; width=(op==0x37u||op==0x39u)?2u:1u; return local_index_fits(v->max_locals,ix,width); }
 if(op==0x84u||op==0xa9u) return local_index_fits(v->max_locals,v->code[pc],1u);
 if(op>=0x1au&&op<=0x2du) {
  unsigned group=(op-0x1au)/4u; ix=(op-0x1au)%4u;
  width=(group==1u||group==3u)?2u:1u;
  return local_index_fits(v->max_locals,ix,width);
 }
 if(op>=0x3bu&&op<=0x4eu) {
  unsigned group=(op-0x3bu)/4u; ix=(op-0x3bu)%4u;
  width=(group==1u||group==3u)?2u:1u;
  return local_index_fits(v->max_locals,ix,width);
 }
 if(op==0xc4u) {
  sub=v->code[pc]; ix=((unsigned)v->code[pc+1u]<<8)|v->code[pc+2u];
  if(sub==0x84u||sub==0xa9u)return local_index_fits(v->max_locals,ix,1u);
  width=(sub==0x16u||sub==0x18u||sub==0x37u||sub==0x39u)?2u:1u;
  return local_index_fits(v->max_locals,ix,width);
 }
 return 1;
}
static TzJvmStatus validate_bytecode_internal(const TzJvmClass *cf,const TzJvmCodeView *v,size_t *error_pc,uint32_t *error_detail) {
 uint8_t *boundary; size_t pc=0u,bad_pc=0u; int ok=1;
 if(error_pc)*error_pc=0u;
 if(error_detail)*error_detail=0u;
 if(!cf||!v||!v->code||v->code_length==0u||v->code_length>65535u)return TZ_JVM_E_ARGUMENT;
 boundary=(uint8_t*)calloc((size_t)v->code_length+1u,1u);
 if(!boundary)return TZ_JVM_E_LIMIT;
 while(pc<v->code_length&&ok) {
  size_t start=pc; uint8_t op=v->code[pc++]; size_t need=0u;
  bad_pc=start;boundary[start]=1u;
  if(op<=0x0fu || op==0x11u || (op>=0x1au&&op<=0x83u) ||
     (op>=0x85u&&op<=0x98u) || (op>=0xac&&op<=0xb1u) ||
     (op>=0xbe&&op<=0xc3u) || op==0x00u || op==0x01u || op==0x10u ||
     op==0x12u || op==0x13u || op==0x14u || (op>=0x15u&&op<=0x19u) ||
     (op>=0x36u&&op<=0x3au) || op==0x84u || (op>=0x99u&&op<=0xa8u) ||
     op==0xa9u || (op>=0xb2u&&op<=0xb8u) || op==0xb9u || op==0xbau ||
     op==0xbbu || op==0xbcu || op==0xbdu || op==0xc0u || op==0xc1u ||
     op==0xc5u || op==0xc6u || op==0xc7u || op==0xc8u || op==0xc9u) {
   switch(op) {
   case 0x10:case 0x12:case 0x15:case 0x16:case 0x17:case 0x18:case 0x19:
   case 0x36:case 0x37:case 0x38:case 0x39:case 0x3a:case 0xa9:case 0xbc: need=1u;break;
   case 0x11:case 0x13:case 0x14:case 0x84:
   case 0x99:case 0x9a:case 0x9b:case 0x9c:case 0x9d:case 0x9e:
   case 0x9f:case 0xa0:case 0xa1:case 0xa2:case 0xa3:case 0xa4:case 0xa5:case 0xa6:
   case 0xa7:case 0xa8:case 0xb2:case 0xb3:case 0xb4:case 0xb5:case 0xb6:
   case 0xb7:case 0xb8:case 0xbb:case 0xbd:case 0xc0:case 0xc1:case 0xc6:case 0xc7: need=2u;break;
   case 0xb9:case 0xba:case 0xc8:case 0xc9: need=4u;break;
   case 0xc5: need=3u;break;
   default: break;
   }
  } else if(op==0xaa) {
   size_t pad=(4u-(pc&3u))&3u; int32_t def,low,high; size_t count,k;
   if(pad>v->code_length-pc){ok=0;break;} {size_t z;for(z=0;z<pad;z++)if(v->code[pc+z]!=0u)ok=0;} pc+=pad;
   if(!ok||v->code_length-pc<12u){ok=0;break;}
   def=(int32_t)((uint32_t)v->code[pc]<<24|(uint32_t)v->code[pc+1]<<16|(uint32_t)v->code[pc+2]<<8|v->code[pc+3]);pc+=4;
   low=(int32_t)((uint32_t)v->code[pc]<<24|(uint32_t)v->code[pc+1]<<16|(uint32_t)v->code[pc+2]<<8|v->code[pc+3]);pc+=4;
   high=(int32_t)((uint32_t)v->code[pc]<<24|(uint32_t)v->code[pc+1]<<16|(uint32_t)v->code[pc+2]<<8|v->code[pc+3]);pc+=4;
   if(high<low||(uint64_t)((int64_t)high-low+1)>((v->code_length-pc)/4u)){ok=0;break;}
   count=(size_t)((int64_t)high-low+1); (void)def;
   for(k=0;k<count;k++)pc+=4u;
  } else if(op==0xab) {
   size_t pad=(4u-(pc&3u))&3u; int32_t pairs; size_t k; int32_t prev=INT32_MIN;
   if(pad>v->code_length-pc){ok=0;break;} {size_t z;for(z=0;z<pad;z++)if(v->code[pc+z]!=0u)ok=0;} pc+=pad;
   if(!ok||v->code_length-pc<8u){ok=0;break;}pc+=4u;
   pairs=(int32_t)((uint32_t)v->code[pc]<<24|(uint32_t)v->code[pc+1]<<16|(uint32_t)v->code[pc+2]<<8|v->code[pc+3]);pc+=4;
   if(pairs<0||(uint64_t)pairs>((v->code_length-pc)/8u)){ok=0;break;}
   for(k=0;k<(size_t)pairs;k++){int32_t key=(int32_t)((uint32_t)v->code[pc]<<24|(uint32_t)v->code[pc+1]<<16|(uint32_t)v->code[pc+2]<<8|v->code[pc+3]);pc+=4;if(k&&key<=prev){ok=0;break;}prev=key;pc+=4;}
  } else if(op==0xc4) {
   if(pc>=v->code_length){ok=0;break;}
   {uint8_t sub=v->code[pc++]; if(sub==0x84u)need=4u;else if((sub>=0x15u&&sub<=0x19u)||(sub>=0x36u&&sub<=0x3au)||sub==0xa9u)need=2u;else ok=0;}
  } else if(op>=0xca) ok=0;
  else if(op>=0x02u&&op<=0x0fu){} 
  else if((op>=0x1au&&op<=0x83u)||(op>=0x85u&&op<=0x98u)||(op>=0xac&&op<=0xb1u)||(op>=0xbe&&op<=0xc3u)){}
  else ok=0;
  if(!ok||need>v->code_length-pc){ok=0;break;}
  if(op==0x12u){uint8_t ix=v->code[pc];if(!cp_ldc_valid(cf,ix,0))ok=0;}
  if(op==0x13u||op==0x14u){uint16_t ix=(uint16_t)((v->code[pc]<<8)|v->code[pc+1]);if(!cp_ldc_valid(cf,ix,op==0x14u))ok=0;}
  if(op>=0xb2u&&op<=0xb5u){uint16_t ix=(uint16_t)((v->code[pc]<<8)|v->code[pc+1]);if(!cp_index_ok(cf,ix,9u))ok=0;}
  if(op>=0xb6u&&op<=0xb8u){
   uint16_t ix=(uint16_t)((v->code[pc]<<8)|v->code[pc+1]);
   if(op==0xb6u) {
    if(!cp_index_ok(cf,ix,10u))ok=0;
   } else if(!cp_index_ok(cf,ix,10u) &&
             !(cf->major_version>=52u && cp_index_ok(cf,ix,11u))) ok=0;
  }
  if(op==0xb9u){uint16_t ix=(uint16_t)((v->code[pc]<<8)|v->code[pc+1]);if(cf->major_version<49u||!cp_index_ok(cf,ix,11u)||v->code[pc+2]==0u||v->code[pc+3]!=0u)ok=0;}
  if(op==0xbau){uint16_t ix=(uint16_t)((v->code[pc]<<8)|v->code[pc+1]);if(cf->major_version<51u||!cp_index_ok(cf,ix,18u)||v->code[pc+2]!=0u||v->code[pc+3]!=0u)ok=0;}
  if(op==0xbb||op==0xbd||op==0xc0||op==0xc1){uint16_t ix=(uint16_t)((v->code[pc]<<8)|v->code[pc+1]);if(!cp_index_ok(cf,ix,7u))ok=0;
   else if(op==0xbbu){const TzJvmCpEntry *class_name=&cf->constant_pool[cf->constant_pool[ix].a];if(class_name->length&&class_name->bytes[0]=='[')ok=0;}
  }
  if(op>=0xb6u&&op<=0xb8u) {
   uint16_t ix=(uint16_t)((v->code[pc]<<8)|v->code[pc+1u]);
   if(cp_member_name_equals(cf,ix,"<clinit>"))ok=0;
   if(op==0xb6u&&cp_member_name_equals(cf,ix,"<init>"))ok=0;
   if(op==0xb7u&&cp_member_name_equals(cf,ix,"<init>")&&
      (!cp_index_ok(cf,ix,10u)||!valid_member_descriptor(cf,cf->constant_pool[cf->constant_pool[ix].b].b,1)))ok=0;
   if(op==0xb8u&&cp_member_name_equals(cf,ix,"<init>"))ok=0;
  }
  if(op==0xbc&&(v->code[pc]<4u||v->code[pc]>11u))ok=0;
  if(!validate_local_operands(v,op,op==0xc4u?start+1u:pc))ok=0;
  if(op==0xb9u&&ok) {
   uint16_t ix=(uint16_t)((v->code[pc]<<8)|v->code[pc+1u]);
   unsigned expected=descriptor_parameter_slots(cf,cf->constant_pool[ix].b);
   if(expected==0u||v->code[pc+2u]!=expected)ok=0;
  }
  if(op==0xc5u){
   uint16_t ix=(uint16_t)((v->code[pc]<<8)|v->code[pc+1]);
   uint8_t dims=v->code[pc+2];
   if(!cp_index_ok(cf,ix,7u)||dims==0u)ok=0;
   else {
    const TzJvmCpEntry *name=&cf->constant_pool[cf->constant_pool[ix].a];
    size_t rank=0u,k;
    while(rank<name->length&&name->bytes[rank]=='[')rank++;
    if(rank<dims)ok=0;
    for(k=0;k<rank;k++)if(name->bytes[k]!='[')ok=0;
   }
  }
  pc+=need;
  if(op==0xaa||op==0xab){if(pc>v->code_length)ok=0;}
 }
 boundary[v->code_length]=1u;
 if(pc!=v->code_length)ok=0;
 /* Exception-table ranges and handlers must land on decoded instruction boundaries. */
 if(ok&&v->exception_count) {
  size_t off=v->exception_table_offset;
  uint16_t i;
  if(!cf->source||off>cf->source_length||
     (size_t)v->exception_count>(cf->source_length-off)/8u)ok=0;
  for(i=0;i<v->exception_count&&ok;i++,off+=8u) {
   uint16_t start=(uint16_t)(((uint16_t)cf->source[off]<<8)|cf->source[off+1u]);
   uint16_t finish=(uint16_t)(((uint16_t)cf->source[off+2u]<<8)|cf->source[off+3u]);
   uint16_t handler=(uint16_t)(((uint16_t)cf->source[off+4u]<<8)|cf->source[off+5u]);
   uint16_t catch_type=(uint16_t)(((uint16_t)cf->source[off+6u]<<8)|cf->source[off+7u]);
   if(start>=finish||finish>v->code_length||handler>=v->code_length||
      !boundary[start]||!boundary[finish]||!boundary[handler]||
      (catch_type&&!cp_index_ok(cf,catch_type,7u)))ok=0;
  }
 }
 /* Validate all short and wide branch destinations against instruction boundaries. */
 if(ok){pc=0u;while(pc<v->code_length){uint8_t op=v->code[pc];size_t start=pc;int32_t rel=0;size_t len=1u;bad_pc=start;
  if(op>=0x99u&&op<=0xa8u){rel=(int16_t)((v->code[pc+1]<<8)|v->code[pc+2]);len=3u;}
  else if(op==0xc6u||op==0xc7u){rel=(int16_t)((v->code[pc+1]<<8)|v->code[pc+2]);len=3u;}
  else if(op==0xc8u||op==0xc9u){rel=(int32_t)((uint32_t)v->code[pc+1]<<24|(uint32_t)v->code[pc+2]<<16|(uint32_t)v->code[pc+3]<<8|v->code[pc+4]);len=5u;}
  else if(op==0xaa||op==0xab){size_t pad=(4u-((pc+1u)&3u))&3u;size_t q=pc+1u+pad,k;int32_t d=(int32_t)((uint32_t)v->code[q]<<24|(uint32_t)v->code[q+1]<<16|(uint32_t)v->code[q+2]<<8|v->code[q+3]);int64_t dest=(int64_t)start+d;if(dest<0||dest>=v->code_length||!boundary[(size_t)dest]){ok=0;if(error_detail)*error_detail=(uint32_t)dest;}
   if(op==0xaa){int32_t lo=(int32_t)((uint32_t)v->code[q+4]<<24|(uint32_t)v->code[q+5]<<16|(uint32_t)v->code[q+6]<<8|v->code[q+7]);int32_t hi=(int32_t)((uint32_t)v->code[q+8]<<24|(uint32_t)v->code[q+9]<<16|(uint32_t)v->code[q+10]<<8|v->code[q+11]);size_t n=(size_t)((int64_t)hi-lo+1);for(k=0;k<n;k++){size_t z=q+12u+k*4u;int32_t off=(int32_t)((uint32_t)v->code[z]<<24|(uint32_t)v->code[z+1]<<16|(uint32_t)v->code[z+2]<<8|v->code[z+3]);int64_t t=(int64_t)start+off;if(t<0||t>=v->code_length||!boundary[(size_t)t]){ok=0;if(error_detail)*error_detail=(uint32_t)t;}}len=1u+pad+12u+n*4u;}
   else {int32_t n=(int32_t)((uint32_t)v->code[q+4]<<24|(uint32_t)v->code[q+5]<<16|(uint32_t)v->code[q+6]<<8|v->code[q+7]);for(k=0;k<(size_t)n;k++){size_t z=q+8u+k*8u;int32_t off=(int32_t)((uint32_t)v->code[z+4]<<24|(uint32_t)v->code[z+5]<<16|(uint32_t)v->code[z+6]<<8|v->code[z+7]);int64_t t=(int64_t)start+off;if(t<0||t>=v->code_length||!boundary[(size_t)t])ok=0;}len=1u+pad+8u+(size_t)n*8u;}
  }
  if(rel){int64_t dest=(int64_t)start+rel;if(dest<0||dest>=v->code_length||!boundary[(size_t)dest])ok=0;}
  if(op==0xc4){len=(v->code[pc+1]==0x84u)?6u:4u;}
  else if(op==0xb9||op==0xba||op==0xc8||op==0xc9)len=5u;
  else if(op==0xc5)len=4u;
  else if(op==0x11||op==0x13||op==0x14||op==0x84||(op>=0x99&&op<=0xa8)||(op>=0xb2&&op<=0xb8)||op==0xbb||op==0xbd||op==0xc0||op==0xc1||op==0xc6||op==0xc7)len=3u;
  else if(op==0x10||op==0x12||(op>=0x15&&op<=0x19)||(op>=0x36&&op<=0x3a)||op==0xa9||op==0xbc)len=2u;
  if(len==1u&&(op==0xaa||op==0xab)){} 
  if(len==1u&&op==0xaa){size_t pad=(4u-((pc+1u)&3u))&3u;size_t q=pc+1u+pad;int32_t lo=(int32_t)((uint32_t)v->code[q+4]<<24|(uint32_t)v->code[q+5]<<16|(uint32_t)v->code[q+6]<<8|v->code[q+7]);int32_t hi=(int32_t)((uint32_t)v->code[q+8]<<24|(uint32_t)v->code[q+9]<<16|(uint32_t)v->code[q+10]<<8|v->code[q+11]);len=1u+pad+12u+(size_t)((int64_t)hi-lo+1)*4u;}
  if(len==1u&&op==0xab){size_t pad=(4u-((pc+1u)&3u))&3u;size_t q=pc+1u+pad;int32_t n=(int32_t)((uint32_t)v->code[q+4]<<24|(uint32_t)v->code[q+5]<<16|(uint32_t)v->code[q+6]<<8|v->code[q+7]);len=1u+pad+8u+(size_t)n*8u;}
  if(!ok)break;
  pc+=len;
 }}
 free(boundary);if(error_pc&&!ok)*error_pc=bad_pc;return ok?TZ_JVM_OK:TZ_JVM_E_STRUCTURE;
}
TzJvmStatus tz_jvm_validate_bytecode(const TzJvmClass *cf,const TzJvmCodeView *v) {
 return validate_bytecode_internal(cf,v,NULL,NULL);
}

void tz_jvm_class_free(TzJvmClass *c) {
 uint16_t i;if(!c)return;
 if(c->fields)for(i=0;i<c->fields_count;i++)free(c->fields[i].attributes);
 if(c->methods)for(i=0;i<c->methods_count;i++)free(c->methods[i].attributes);
 free(c->fields);free(c->methods);free(c->interfaces);free(c->attributes);free(c->constant_pool);
 memset(c,0,sizeof(*c));
}
const char *tz_jvm_status_name(TzJvmStatus s) {
 switch(s){case TZ_JVM_OK:return "OK";case TZ_JVM_E_ARGUMENT:return "ARGUMENT";case TZ_JVM_E_BOUNDS:return "BOUNDS";case TZ_JVM_E_MAGIC:return "MAGIC";case TZ_JVM_E_VERSION:return "VERSION";case TZ_JVM_E_CONSTANT_TAG:return "CONSTANT_TAG";case TZ_JVM_E_CONSTANT_REF:return "CONSTANT_REF";case TZ_JVM_E_STRUCTURE:return "STRUCTURE";case TZ_JVM_E_LIMIT:return "LIMIT";default:return "UNKNOWN";}
}
