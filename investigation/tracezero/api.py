from fastapi import FastAPI, HTTPException, UploadFile, File, Request
from fastapi.responses import HTMLResponse, Response
from .crash import parse_stacktrace, parse_hs_err, parse_thread_dump
from .jvm import parse_class, ClassFormatError
from .evidence import validate_records
from .report import build_report, build_tzpkg, render_html, verify_tzpkg
import hashlib
import json

app=FastAPI(title="TraceZero API",version="0.2.0")

@app.get("/health")
def health():
    return {"ok":True,"service":"tracezero","dynamic_execution":False}

@app.post("/v1/inspect/class")
async def inspect_class(file:UploadFile=File(...)):
    data=await file.read(64*1024*1024+1)
    if len(data)>64*1024*1024:raise HTTPException(413,"artifact too large")
    try:parsed=parse_class(data)
    except ClassFormatError as e:raise HTTPException(422,str(e)) from e
    return {"sha256":hashlib.sha256(data).hexdigest(),"class":parsed}

@app.post("/v1/inspect/stacktrace")
async def inspect_trace(file:UploadFile=File(...), redact:bool=False):
    data=await file.read(64*1024*1024+1)
    if len(data)>64*1024*1024:raise HTTPException(413,"artifact too large")
    text=data.decode("utf-8",errors="replace")
    if "Problematic frame:" in text:return parse_hs_err(text,data)
    if text.startswith('"') and "prio=" in text:return parse_thread_dump(text,data)
    return parse_stacktrace(text,data,redact=redact)

async def _report_payload(request: Request):
    try:
        payload = await request.json()
    except Exception as exc:
        raise HTTPException(400, "request body must be JSON") from exc
    if not isinstance(payload, dict):
        raise HTTPException(422, "request body must be an object")
    evidence = payload.get("evidence", [])
    if not isinstance(evidence, list) or len(evidence) > 10000:
        raise HTTPException(422, "evidence must be an array of at most 10000 records")
    errors = validate_records(evidence)
    if errors:
        raise HTTPException(422, {"message": "invalid evidence", "errors": errors[:100]})
    investigation = payload.get("investigation", {})
    if not isinstance(investigation, dict):
        raise HTTPException(422, "investigation must be an object")
    return build_report(investigation, evidence)

@app.post("/v1/reports")
async def create_report(request: Request):
    return await _report_payload(request)

@app.post("/v1/reports/html", response_class=HTMLResponse)
async def create_report_html(request: Request):
    report = await _report_payload(request)
    return HTMLResponse(render_html(report), headers={"Content-Security-Policy": "default-src 'none'; style-src 'unsafe-inline'; base-uri 'none'; frame-ancestors 'none'"})

@app.post("/v1/reports/package")
async def create_report_package(request: Request):
    report = await _report_payload(request)
    package = build_tzpkg(report)
    return Response(package, media_type="application/vnd.tracezero.tzpkg", headers={"Content-Disposition": 'attachment; filename="investigation.tzpkg"'})

@app.post("/v1/reports/verify-package")
async def verify_report_package(file: UploadFile=File(...)):
    data = await file.read(32*1024*1024+1)
    if len(data) > 32*1024*1024:
        raise HTTPException(413, "package too large")
    try:
        return verify_tzpkg(data)
    except (ValueError, KeyError, json.JSONDecodeError) as exc:
        raise HTTPException(422, str(exc)) from exc
