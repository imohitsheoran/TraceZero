from __future__ import annotations
import struct
from dataclasses import dataclass

class ClassFormatError(ValueError): pass

@dataclass
class Reader:
    data: bytes
    pos: int = 0
    def take(self,n:int)->bytes:
        if n<0 or self.pos>len(self.data) or n>len(self.data)-self.pos: raise ClassFormatError(f"truncated input at 0x{self.pos:x}")
        out=self.data[self.pos:self.pos+n]; self.pos+=n; return out
    def u1(self)->int: return self.take(1)[0]
    def u2(self)->int: return int.from_bytes(self.take(2),"big")
    def u4(self)->int: return int.from_bytes(self.take(4),"big")

def decode_mutf8(raw:bytes):
    units=[]; i=0
    while i<len(raw):
        b=raw[i]
        if b==0:return {"hex":raw.hex()}
        if b<128: units.append(b); i+=1
        elif b&0xe0==0xc0 and i+1<len(raw):
            b2=raw[i+1]
            if b2&0xc0!=0x80:return {"hex":raw.hex()}
            v=((b&31)<<6)|(b2&63)
            if v and v<128:return {"hex":raw.hex()}
            units.append(v); i+=2
        elif b&0xf0==0xe0 and i+2<len(raw):
            b2,b3=raw[i+1:i+3]
            if b2&0xc0!=0x80 or b3&0xc0!=0x80:return {"hex":raw.hex()}
            v=((b&15)<<12)|((b2&63)<<6)|(b3&63)
            if v<2048:return {"hex":raw.hex()}
            units.append(v); i+=3
        else:return {"hex":raw.hex()}
    out=[]; i=0
    while i<len(units):
        u=units[i]
        if 0xd800<=u<=0xdbff:
            if i+1>=len(units) or not 0xdc00<=units[i+1]<=0xdfff:return {"hex":raw.hex()}
            out.append(chr(0x10000+((u-0xd800)<<10)+(units[i+1]-0xdc00))); i+=2
        elif 0xdc00<=u<=0xdfff:return {"hex":raw.hex()}
        else:out.append(chr(u)); i+=1
    return "".join(out)

OPNAMES="nop aconst_null iconst_m1 iconst_0 iconst_1 iconst_2 iconst_3 iconst_4 iconst_5 lconst_0 lconst_1 fconst_0 fconst_1 fconst_2 dconst_0 dconst_1 bipush sipush ldc ldc_w ldc2_w iload lload fload dload aload iload_0 iload_1 iload_2 iload_3 lload_0 lload_1 lload_2 lload_3 fload_0 fload_1 fload_2 fload_3 dload_0 dload_1 dload_2 dload_3 aload_0 aload_1 aload_2 aload_3 iaload laload faload daload aaload baload caload saload istore lstore fstore dstore astore istore_0 istore_1 istore_2 istore_3 lstore_0 lstore_1 lstore_2 lstore_3 fstore_0 fstore_1 fstore_2 fstore_3 dstore_0 dstore_1 dstore_2 dstore_3 astore_0 astore_1 astore_2 astore_3 iastore lastore fastore dastore aastore bastore castore sastore pop pop2 dup dup_x1 dup_x2 dup2 dup2_x1 dup2_x2 swap iadd ladd fadd dadd isub lsub fsub dsub imul lmul fmul dmul idiv ldiv fdiv ddiv irem lrem frem drem ineg lneg fneg dneg ishl lshl ishr lshr iushr lushr iand land ior lor ixor lxor iinc i2l i2f i2d l2i l2f l2d f2i f2l f2d d2i d2l d2f i2b i2c i2s lcmp fcmpl fcmpg dcmpl dcmpg ifeq ifne iflt ifge ifgt ifle if_icmpeq if_icmpne if_icmplt if_icmpge if_icmpgt if_icmple if_acmpeq if_acmpne goto jsr ret tableswitch lookupswitch ireturn lreturn freturn dreturn areturn return getstatic putstatic getfield putfield invokevirtual invokespecial invokestatic invokeinterface invokedynamic new newarray anewarray arraylength athrow checkcast instanceof monitorenter monitorexit wide multianewarray ifnull ifnonnull goto_w jsr_w".split()

def decode_bytecode(code:bytes):
    out=[]; pc=0
    fixed={16:1,17:2,18:1,19:2,20:2,21:1,22:1,23:1,24:1,25:1,54:1,55:1,56:1,57:1,58:1,132:2,**{i:2 for i in range(153,169)},178:2,179:2,180:2,181:2,182:2,183:2,184:2,185:4,186:4,187:2,188:1,189:2,192:2,193:2,196:-1,197:3,198:2,199:2,200:4,201:4}
    while pc<len(code):
        start=pc; op=code[pc]; pc+=1
        if op>=len(OPNAMES):raise ClassFormatError(f"invalid opcode {op}")
        name=OPNAMES[op]; operand=[]
        if op in (170,171):
            while pc%4:pc+=1
            if op==170:
                if pc+12>len(code):raise ClassFormatError("truncated tableswitch")
                default,low,high=struct.unpack_from(">iii",code,pc); pc+=12
                if high<low or high-low>100000 or pc+4*(high-low+1)>len(code):raise ClassFormatError("invalid tableswitch")
                jumps=list(struct.unpack_from(">"+ "i"*(high-low+1),code,pc)); pc+=4*(high-low+1); operand=[default,low,high,jumps]
            else:
                if pc+8>len(code):raise ClassFormatError("truncated lookupswitch")
                default,n=struct.unpack_from(">ii",code,pc); pc+=8
                if n<0 or n>100000 or pc+8*n>len(code):raise ClassFormatError("invalid lookupswitch")
                operand=list(struct.unpack_from(">"+"ii"*n,code,pc)); pc+=8*n; operand=[default,operand]
        elif op==196:
            if pc>=len(code):raise ClassFormatError("truncated wide")
            sub=code[pc]; pc+=1
            if sub==132:
                n=4
            elif sub in (21,22,23,24,25,54,55,56,57,58,169):
                n=2
            else:
                raise ClassFormatError(f"invalid wide opcode {sub}")
            if pc+n>len(code):raise ClassFormatError("truncated wide operand")
            operand=list(code[pc:pc+n]); pc+=n
        else:
            n=fixed.get(op,0)
            if pc+n>len(code):raise ClassFormatError(f"truncated {name} operand")
            operand=list(code[pc:pc+n]); pc+=n
        out.append({"off":start,"op":name,"operand":operand or None,"length":pc-start})
    return out

def parse_class(data:bytes,max_file:int=64*1024*1024,max_cp:int=65535)->dict:
    if len(data)>max_file:raise ClassFormatError("file size limit exceeded")
    r=Reader(data)
    if r.u4()!=0xcafebabe:raise ClassFormatError("invalid class magic")
    minor,major,count=r.u2(),r.u2(),r.u2()
    if count==0 or count>max_cp:raise ClassFormatError("constant pool count outside limits")
    cp=[None]*count; i=1
    while i<count:
        off=r.pos; tag=r.u1(); item={"tag":tag,"loc":{"offset":f"0x{off:x}"}}
        if tag==1:item["value"]=decode_mutf8(r.take(r.u2()))
        elif tag in (3,4):item["value"]=r.take(4).hex()
        elif tag in (5,6):
            if i+1>=count:raise ClassFormatError("long/double constant missing reserved constant-pool slot")
            item["value"]=r.take(8).hex(); cp[i]=item; i+=2; continue
        elif tag in (7,8,16,19,20):item["index"]=r.u2()
        elif tag in (9,10,11,12,17,18):item["a"],item["b"]=r.u2(),r.u2()
        elif tag==15:item["kind"],item["index"]=r.u1(),r.u2()
        else:raise ClassFormatError(f"unknown constant-pool tag {tag} at 0x{off:x}")
        cp[i]=item; i+=1
    def cp_entry(idx, expected=None):
        if not isinstance(idx,int) or idx<=0 or idx>=len(cp) or cp[idx] is None:
            raise ClassFormatError(f"invalid constant-pool index {idx}")
        item=cp[idx]
        if expected is not None:
            allowed=(expected,) if isinstance(expected,int) else expected
            if item["tag"] not in allowed:
                raise ClassFormatError(f"constant-pool index {idx} has tag {item['tag']}, expected {allowed}")
        return item
    def utf(idx):
        item=cp_entry(idx,1)
        return item["value"] if isinstance(item["value"],str) else "<invalid-utf8>"
    def cls(idx):
        item=cp_entry(idx,7)
        return utf(item["index"])
    def resolve(idx):
        e=cp_entry(idx); t=e["tag"]
        if t==7:return {"kind":"class","name":cls(idx)}
        if t in (9,10,11):
            nt=cp_entry(e["b"],12)
            return {"kind":"field" if t==9 else "method","owner":cls(e["a"]),"name":utf(nt["a"]),"desc":utf(nt["b"])}
        if t==8:return {"kind":"string","value":utf(e["index"])}
        return {"kind":"constant","tag":t,"value":e.get("value",e.get("index"))}
    for cp_index,item in enumerate(cp):
        if item is None:continue
        tag=item["tag"]
        if tag in (7,8,16,19,20):utf(item["index"])
        elif tag in (9,10,11):
            cls(item["a"]); nt=cp_entry(item["b"],12); utf(nt["a"]); utf(nt["b"])
        elif tag==12:
            utf(item["a"]); utf(item["b"])
        elif tag==15:
            kind=item["kind"]
            if kind not in range(1,10):raise ClassFormatError(f"invalid method-handle reference kind {kind}")
            expected=9 if kind<=4 else 11 if kind==9 else (10,11) if major>=52 else 10
            cp_entry(item["index"],expected)
        elif tag in (17,18):
            nt=cp_entry(item["b"],12); utf(nt["a"]); utf(nt["b"])
    access,this_idx,super_idx=r.u2(),r.u2(),r.u2(); name=cls(this_idx); sup=cls(super_idx) if super_idx else None
    interfaces=[cls(r.u2()) for _ in range(r.u2())]
    def attrs():
        out=[]
        for _ in range(r.u2()):
            off=r.pos; name0=utf(r.u2()); n=r.u4(); raw=r.take(n); a={"name":name0,"loc":{"offset":f"0x{off:x}","length":6+n}}
            if name0=="Code":
                ar=Reader(raw); ms,ml,cl=ar.u2(),ar.u2(),ar.u4()
                if cl==0 or cl>65535:raise ClassFormatError("Code attribute code_length outside JVM limits")
                code_off=off+14; code=ar.take(cl); ins=decode_bytecode(code)
                for x in ins:
                    if x["op"] in ("ldc","ldc_w","ldc2_w","getstatic","putstatic","getfield","putfield","invokevirtual","invokespecial","invokestatic","invokeinterface","invokedynamic","new","anewarray","checkcast","instanceof","multianewarray"):
                        ix=(x["operand"][0]<<8|x["operand"][1]) if len(x["operand"])>1 else x["operand"][0]; x["operand"]=resolve(ix)
                    x["loc"]={"offset":f"0x{code_off+x['off']:x}","length":x["length"]}
                a.update(max_stack=ms,max_locals=ml,code_length=cl,instructions=ins)
                exn=ar.u2(); a["exception_table"]=[]
                for __ in range(exn):
                    start,end,handler,catch_type=ar.u2(),ar.u2(),ar.u2(),ar.u2()
                    if start>=end or end>cl or handler>=cl:
                        raise ClassFormatError("invalid Code exception-table range")
                    if catch_type:cls(catch_type)
                    a["exception_table"].append({"start":start,"end":end,"handler":handler,"catch_type":catch_type})
                nested=[]
                for __ in range(ar.u2()):
                    ni,nl=ar.u2(),ar.u4(); nr=ar.take(nl); nn=utf(ni); item={"name":nn,"length":nl}
                    if nn=="LineNumberTable":
                        z=Reader(nr); line_count=z.u2(); item["lines"]=[]
                        for ___ in range(line_count):
                            start_pc,line=z.u2(),z.u2()
                            if start_pc>=cl:raise ClassFormatError("LineNumberTable start_pc outside Code")
                            item["lines"].append({"start_pc":start_pc,"line":line})
                        if z.pos!=len(nr):raise ClassFormatError("unaccounted LineNumberTable bytes")
                    else:item["raw_hex"]=nr.hex()
                    nested.append(item)
                if ar.pos!=len(raw):raise ClassFormatError("unaccounted Code attribute bytes")
                a["attributes"]=nested
            elif name0=="Exceptions":
                z=Reader(raw); a["exceptions"]=[cls(z.u2()) for __ in range(z.u2())]
                if z.pos!=len(raw):raise ClassFormatError("unaccounted Exceptions attribute bytes")
            else:a["raw_hex"]=raw.hex()
            out.append(a)
        return out
    fields=[]
    for j in range(r.u2()):
        off=r.pos; af,ni,di=r.u2(),r.u2(),r.u2(); fields.append({"id":f"f{j}","name":utf(ni),"descriptor":utf(di),"access_flags":af,"loc":{"offset":f"0x{off:x}"},"attributes":attrs()})
    methods=[]
    for j in range(r.u2()):
        off=r.pos; af,ni,di=r.u2(),r.u2(),r.u2(); methods.append({"id":f"m{j}","name":utf(ni),"descriptor":utf(di),"access_flags":af,"loc":{"offset":f"0x{off:x}"},"attributes":attrs()})
    class_attrs=attrs()
    if r.pos!=len(data):raise ClassFormatError(f"unaccounted trailing bytes at 0x{r.pos:x}")
    return {"minor_version":minor,"major_version":major,"access_flags":access,"name":name,"super":sup,"interfaces":interfaces,"constant_pool_count":count,"fields":fields,"methods":methods,"attributes":class_attrs,"consumed":r.pos}
