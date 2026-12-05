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
            m=re.match(r'Exception in thread "([^"]+)"\s+(.+)',line)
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
                z=re.match(r"^(.*?)(?::(\d+))?$",source); file=z.group(1); ln=int(z.group(2)) if z and z.group(2) else None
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
    problem=one(r"^#\s+Problematic frame:\s*(.*)$")
    jvm=one(r"^#\s+JRE version:\s*(.*)$")
    vm=one(r"^#\s+Java VM:\s*(.*)$")
    crash_header=re.search(r"^#\s+(SIG[A-Z0-9]+)\s+\(([^)]*)\).*?pid=(\d+),\s*tid=(\d+)",text,re.MULTILINE)
    signal={"name":crash_header.group(1),"code":crash_header.group(2)} if crash_header else None
    pid=int(crash_header.group(3)) if crash_header else None
    tid=crash_header.group(4) if crash_header else None
    current_line=next((line for line in text.splitlines() if line.startswith("Current thread (")),None)
    current_raw=one(r"^Current thread \(([^)]*)\):")
    current_name=None
    if current_line:
        named=re.search(r'JavaThread "([^"]+)"',current_line)
        current_name=named.group(1) if named else None
    threads=[{"raw":m.group(1)} for m in re.finditer(r"^Current thread \(([^)]*)\):",text,re.MULTILINE)]
    def section(name):
        match=re.search(r"^"+re.escape(name)+r":\s*$",text,re.MULTILINE)
        if not match:return []
        tail=text[match.end():]
        lines=[]
        for line in tail.splitlines():
            if not line.strip():
                if lines:break
                continue
            if re.match(r"^[A-Z][A-Za-z /_-]+:\s*$",line):break
            lines.append(line.strip())
        return lines
    native_frames=section("Native frames")
    java_frames=section("Java frames")
    return {
        "artifact_sha256":hashlib.sha256(raw).hexdigest(),"kind":"hs_err_pid",
        "exceptions":[],"thread":{"entries":threads,"current_name":current_name,"current_raw":current_raw},
        "jvm":{"version":jvm,"vm":vm},"signal":signal,"pid":pid,"tid":tid,
        "problematic_frame":problem,"native_frames":native_frames,"java_frames":java_frames,
        "warnings":[] if problem else ["problematic frame not found"],
    }

def parse_thread_dump(text:str,artifact:bytes|None=None)->dict:
    raw=artifact if artifact is not None else text.encode()
    threads=[]; current=None; deadlock_lines=[]; in_deadlock=False
    header_re=re.compile(r'^"(?P<name>.*)"\s+#(?P<number>\d+)\s+(?P<attrs>.*)$')
    lock_re=re.compile(r'^\s*-\s+(?P<kind>waiting to lock|waiting on|parking to wait for|locked|waiting to re-lock in wait)\s+<(?P<id>[^>]+)>(?:\s+\((?P<owner>[^)]*)\))?')
    for line in text.splitlines():
        if "Java-level deadlock" in line or "Found one Java-level deadlock" in line:
            in_deadlock=True
        if in_deadlock:
            deadlock_lines.append(line)
        match=header_re.match(line)
        if match:
            attrs=match.group("attrs")
            def attr(name):
                found=re.search(r"(?:^|\s)"+re.escape(name)+r"=(\S+)",attrs)
                return found.group(1) if found else None
            current={
                "name":match.group("name"),"number":int(match.group("number")),
                "daemon":bool(re.search(r"(?:^|\s)daemon(?:\s|$)",attrs)),
                "priority":int(attr("prio")) if (attr("prio") or "").isdigit() else None,
                "os_priority":int(attr("os_prio")) if (attr("os_prio") or "").isdigit() else None,
                "tid":attr("tid"),"nid":attr("nid"),"header":line,
                "state":None,"frames":[],"parsed_frames":[],"locks":[],
            }
            threads.append(current)
            continue
        if current is None:
            continue
        stripped=line.strip()
        if stripped.startswith("java.lang.Thread.State:"):
            current["state"]=stripped.split(":",1)[1].strip()
            continue
        if stripped.startswith("at "):
            frame_text=stripped[3:]
            current["frames"].append(frame_text)
            parsed=FRAME.match("    at "+frame_text)
            if parsed:
                source=parsed.group("source")
                location=None; line_no=None
                if source not in ("Native Method","Unknown Source",""):
                    found=re.match(r"^(.*?)(?::(\d+))?$",source)
                    location=found.group(1)
                    line_no=int(found.group(2)) if found.group(2) else None
                current["parsed_frames"].append({
                    "class":parsed.group("class"),"method":parsed.group("method"),
                    "file":location,"line":line_no,"native":source=="Native Method",
                })
            continue
        lock=lock_re.match(line)
        if lock:
            current["locks"].append({
                "kind":lock.group("kind"),"id":lock.group("id"),"owner":lock.group("owner"),
            })
    return {
        "artifact_sha256":hashlib.sha256(raw).hexdigest(),"kind":"java_thread_dump",
        "threads":threads,"deadlock_detected":bool(deadlock_lines),
        "deadlock_report":"\\n".join(deadlock_lines) if deadlock_lines else None,
        "warnings":[] if threads else ["no JVM thread headers recognized"],
    }

def parse_crash_file(path:Path)->dict:
    data=path.read_bytes()
    if len(data)>1024*1024*1024:raise ValueError("crash artifact exceeds 1 GiB limit")
    text=data.decode("utf-8",errors="replace")
    if "Problematic frame:" in text or "JRE version:" in text:return parse_hs_err(text,data)
    if re.search(r'^"[^\n]+prio=',text,re.MULTILINE):return parse_thread_dump(text,data)
    return parse_stacktrace(text,data)
