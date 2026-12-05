from __future__ import annotations
import hashlib
import re
from pathlib import Path

FRAME=re.compile(r'^\s*at\s+(?:(?P<module>[^/ ]+/))?/?(?P<class>[\w.$]+)\.(?P<method>[^ (]+)\((?P<source>[^)]*)\)\s*$')
HEADER=re.compile(r'^(?P<type>[\w.$]+(?:Error|Exception))(?::\s*(?P<message>.*))?$')
CAUSE=re.compile(r'^\s*Caused by:\s*(?P<type>[\w.$]+)(?::\s*(?P<message>.*))?$')
SUPP=re.compile(r'^\s*Suppressed:\s*(?P<type>[\w.$]+)(?::\s*(?P<message>.*))?$')
OMIT=re.compile(r'^\s*\.\.\.\s+(\d+)\s+more\s*$')

def detect_sensitive(text:str)->list[dict]:
    patterns=(("email",re.compile(r"\b[A-Z0-9._%+-]+@[A-Z0-9.-]+\.[A-Z]{2,}\b",re.I)),("token",re.compile(r"(?i)\b(?:token|api[_-]?key|password)\s*[:=]\s*[^\s,;]+")))
    return [{"kind":k,"start":m.start(),"end":m.end()} for k,p in patterns for m in p.finditer(text)]
def redact_sensitive(text:str):
    found=detect_sensitive(text)
    for item in reversed(found):text=text[:item["start"]]+"[REDACTED]"+text[item["end"]:]
    return text,found

def parse_stacktrace(text:str,artifact:bytes|None=None,redact:bool=False)->dict:
    raw=artifact if artifact is not None else text.encode("utf-8",errors="replace")
    sensitive=detect_sensitive(text)
    if redact:text,_=redact_sensitive(text)
    lines=text.splitlines(); exceptions=[]; current=None; root=None; last_cause=None; thread=None; warnings=[]
    for no,line in enumerate(lines,1):
        if line.startswith('Exception in thread '):
            m=re.match(r'Exception in thread "([^"]+)"\\s+(.+)',line)
            thread=m.group(1) if m else None
            line=m.group(2) if m else line
        cause=CAUSE.match(line); suppressed=SUPP.match(line); header=HEADER.match(line)
        match=cause or suppressed or header
        if match and match.groupdict().get("type"):
            relation="caused_by" if cause else "suppressed" if suppressed else "root"
            parent=(last_cause if last_cause is not None else root) if cause else root if suppressed else None
            current={
                "type":match.group("type"),"message":match.group("message") or "",
                "frames":[],"caused_by":None,"suppressed":[],"omitted_frames":0,
                "raw_line_no":no,"relation":relation,
            }
            index=len(exceptions); exceptions.append(current)
            if relation=="root":
                root=index; last_cause=None
            elif relation=="caused_by":
                if parent is not None:
                    exceptions[parent]["caused_by"]=index
                    current["parent_exception_index"]=parent
                last_cause=index
            elif relation=="suppressed" and parent is not None:
                exceptions[parent]["suppressed"].append(index)
                current["parent_exception_index"]=parent
            continue
        m=OMIT.match(line)
        if m and current is not None:
            current["omitted_frames"]+=int(m.group(1)); continue
        m=FRAME.match(line)
        if m and current is not None:
            source=m.group("source"); file=None; ln=None; native=source=="Native Method"
            if source not in ("Native Method","Unknown Source",""):
                z=re.match(r"^(.*?)(?::(\\d+))?$",source); file=z.group(1); ln=int(z.group(2)) if z and z.group(2) else None
            current["frames"].append({
                "class":m.group("class"),"method":m.group("method"),"file":file,"line":ln,
                "native":native,"module":m.group("module"),"raw_line_no":no,"raw":lines[no-1],
            })
    if not exceptions:warnings.append("no stack-trace exception header recognized")
    return {
        "artifact_sha256":hashlib.sha256(raw).hexdigest(),"kind":"java_stacktrace",
        "exceptions":exceptions,"thread":{"name":thread},"jvm":{},"warnings":warnings,
        "sensitive_patterns":sensitive,"redacted":redact,
    }

def parse_hs_err(text:str,artifact:bytes|None=None)->dict:
    raw=artifact if artifact is not None else text.encode()
    def one(pattern):
        m=re.search(pattern,text,re.MULTILINE); return m.group(1).strip() if m else None
    problem=one(r"^#\s+Problematic frame:\s*(.*)$"); jvm=one(r"^#\s+JRE version:\s*(.*)$"); vm=one(r"^#\s+Java VM:\s*(.*)$")
    threads=[{"raw":m.group(1)} for m in re.finditer(r"^Current thread \(([^)]*)\):",text,re.MULTILINE)]
    return {"artifact_sha256":hashlib.sha256(raw).hexdigest(),"kind":"hs_err_pid","exceptions":[],"thread":{"entries":threads},"jvm":{"version":jvm,"vm":vm},"problematic_frame":problem,"warnings":[] if problem else ["problematic frame not found"]}

def parse_thread_dump(text:str,artifact:bytes|None=None)->dict:
    raw=artifact if artifact is not None else text.encode(); threads=[]; current=None
    for line in text.splitlines():
        if line.startswith('"') and 'prio=' in line:current={"header":line,"frames":[]}; threads.append(current)
        elif current and line.lstrip().startswith("at "):current["frames"].append(line.strip()[3:])
        elif current and "java.lang.Thread.State:" in line:current["state"]=line.split(":",1)[1].strip()
    return {"artifact_sha256":hashlib.sha256(raw).hexdigest(),"kind":"java_thread_dump","threads":threads,"warnings":[]}

def parse_crash_file(path:Path)->dict:
    data=path.read_bytes()
    if len(data)>1024*1024*1024:raise ValueError("crash artifact exceeds 1 GiB limit")
    text=data.decode("utf-8",errors="replace")
    if "Problematic frame:" in text or "JRE version:" in text:return parse_hs_err(text,data)
    if re.search(r'^"[^\n]+prio=',text,re.MULTILINE):return parse_thread_dump(text,data)
    return parse_stacktrace(text,data)
