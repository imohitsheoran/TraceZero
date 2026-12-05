from fastapi import FastAPI, HTTPException, UploadFile, File
from .crash import parse_stacktrace, parse_hs_err, parse_thread_dump
from .jvm import parse_class, ClassFormatError
import hashlib
app=FastAPI(title="TraceZero API",version="0.1.0")
@app.get("/health")
def health():return {"ok":True,"service":"tracezero"}
@app.post("/v1/inspect/class")
async def inspect_class(file:UploadFile=File(...)):
    data=await file.read(64*1024*1024+1)
    if len(data)>64*1024*1024:raise HTTPException(413,"artifact too large")
    try:parsed=parse_class(data)
    except ClassFormatError as e:raise HTTPException(422,str(e)) from e
    return {"sha256":hashlib.sha256(data).hexdigest(),"class":parsed}
@app.post("/v1/inspect/stacktrace")
async def inspect_trace(file:UploadFile=File(...)):
    data=await file.read(64*1024*1024+1)
    if len(data)>64*1024*1024:raise HTTPException(413,"artifact too large")
    text=data.decode("utf-8",errors="replace")
    if "Problematic frame:" in text:return parse_hs_err(text,data)
    if text.startswith('"') and "prio=" in text:return parse_thread_dump(text,data)
    return parse_stacktrace(text,data)
