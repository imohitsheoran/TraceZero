from __future__ import annotations
from .evidence import validate_record
OPCODE_HINTS={"NullPointerException":("invokevirtual","invokeinterface","getfield","putfield","arraylength","athrow"),"ArrayIndexOutOfBoundsException":("iaload","aaload","iastore","aastore","baload","bastore","caload","castore","saload","sastore"),"ArithmeticException":("idiv","ldiv","irem","lrem"),"ClassCastException":("checkcast",),"NegativeArraySizeException":("newarray","anewarray")}

def find_frames(crash:dict,bytebr_docs:list[dict])->list[dict]:
    out=[]
    for ex in crash.get("exceptions",[]):
        hints=OPCODE_HINTS.get(ex.get("type","").rsplit(".",1)[-1],())
        for frame in ex.get("frames",[]):
            candidates=[]
            for doc in bytebr_docs:
                for typ in doc.get("types",[]):
                    if typ.get("name","").replace("/",".")==frame.get("class"):
                        for method in typ.get("methods",[]):
                            if method.get("name")==frame.get("method"):
                                code=next((a for a in method.get("attributes",[]) if a.get("name")=="Code"),None)
                                if code:
                                    lines=next((a.get("lines",[]) for a in code.get("attributes",[]) if a.get("name")=="LineNumberTable"),[])
                                    if frame.get("line") is None or not lines or any(x.get("line")==frame["line"] for x in lines):candidates.append((doc,typ,method,code))
            for doc,typ,method,code in candidates:
                lines=next((a.get("lines",[]) for a in code.get("attributes",[]) if a.get("name")=="LineNumberTable"),[])
                starts=[x["start_pc"] for x in lines if frame.get("line") is not None and x.get("line")==frame["line"]]
                line_ins=[i for i in code.get("instructions",[]) if not starts or i["off"] in starts]
                matches=[i for i in line_ins if i.get("op") in hints]; chosen=matches[0] if len(matches)==1 else None
                confidence="medium" if chosen and frame.get("line") is not None else "low"
                limitations=["crash-time class fingerprint unavailable; uploaded class may differ"]
                if frame.get("line") is None:limitations.append("stack frame has no source line number")
                if not lines:limitations.append("class lacks line-number debug information")
                if len(matches)>1:limitations.append("multiple candidate instructions match exception family")
                if not matches:limitations.append("no exception-family opcode matched at source line")
                loc=chosen.get("loc",{}) if chosen else {}
                record={"schema_version":"1.0.0","id":f"ev_loc_{len(out)+1}","investigation_id":"inv_local","kind":"location","claim":f"{frame['class']}.{frame['method']} resolved to {method.get('descriptor')}"+(f" at {chosen['op']}" if chosen else ""),"source":"parser","module":{"name":"finder","version":"0.1.0"},"provenance":{"artifact_sha256":doc.get("original",{}).get("sha256","0"*64),"byteBr_ref":f"{typ.get('id')}.{method.get('id')}"+(f".code[{chosen['off']}]" if chosen else ""),"offset":loc.get("offset","0x0"),"length":loc.get("length",0),"input_refs":[f"stacktrace:line {frame.get('raw_line_no')}"]},"confidence":confidence,"confidence_reason":"method mapping plus exception-family opcode heuristic; not proof of causality","supports":[],"contradicts":[],"limitations":limitations,"created_at":"2026-12-05T00:00:00Z"}
                out.append({"record":record,"validation_errors":validate_record(record)})
    return out
