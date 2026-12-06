from fastapi import FastAPI, HTTPException, UploadFile, File, Request
from fastapi.responses import HTMLResponse, Response
from .crash import parse_stacktrace, parse_hs_err, parse_thread_dump
from .jvm import parse_class, ClassFormatError
from .bytebr import make_bytebr, make_archive_bytebr, decode_bytebr
from .evidence import validate_records
from .report import build_report, build_tzpkg, render_html, render_markdown, verify_tzpkg
import hashlib
import json
import io
import stat
import zipfile
import zlib
from pathlib import PurePosixPath
from .security import ApiKeyMiddleware, SecurityHeadersMiddleware

app=FastAPI(title="TraceZero API",version="0.2.0")
app.add_middleware(SecurityHeadersMiddleware)
app.add_middleware(ApiKeyMiddleware)
MAX_REPORT_REQUEST_BYTES = 16 * 1024 * 1024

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


@app.post("/v1/inspect/jar")
async def inspect_jar(file:UploadFile=File(...)):
    data=await file.read(64*1024*1024+1)
    if len(data)>64*1024*1024:raise HTTPException(413,"JAR upload too large")
    try:
        archive=zipfile.ZipFile(io.BytesIO(data))
        infos=archive.infolist()
        if len(infos)>10000:raise ValueError("JAR entry-count limit exceeded")
        total=0;seen=set();entries=[];classes=[];warnings=[]
        for info in infos:
            name=info.filename
            path=PurePosixPath(name)
            if not name or path.is_absolute() or ".." in path.parts or "\\" in name or (path.parts and ":" in path.parts[0]):
                raise ValueError("unsafe JAR entry path")
            if name in seen:raise ValueError("duplicate JAR entry path")
            seen.add(name)
            mode=(info.external_attr>>16)&0xffff
            kind=stat.S_IFMT(mode)
            if kind not in (0,stat.S_IFREG,stat.S_IFDIR):
                raise ValueError("JAR contains a non-regular entry")
            if info.is_dir():continue
            total+=info.file_size
            if total>512*1024*1024:raise ValueError("JAR uncompressed-size limit exceeded")
            if info.file_size>64*1024*1024 or (info.file_size and not info.compress_size):
                raise ValueError("JAR entry size/compression limit exceeded")
            if info.compress_size and info.file_size/info.compress_size>200:
                raise ValueError("JAR compression ratio limit exceeded")
            payload=archive.read(info)
            if len(payload)!=info.file_size:raise ValueError("JAR entry size mismatch")
            digest=hashlib.sha256(payload).hexdigest()
            entry={"path":name,"size":len(payload),"sha256":digest,
                   "kind":"class" if name.endswith(".class") else "resource"}
            if name.endswith(".class"):
                try:
                    parsed=parse_class(payload)
                    entry["class_name"]=parsed["name"]
                    entry["class_version"]=parsed["major_version"]
                    entry["method_count"]=len(parsed["methods"])
                    entry["field_count"]=len(parsed["fields"])
                    classes.append(entry)
                except ClassFormatError as exc:
                    entry["parse_error"]=str(exc)
                    warnings.append(f"{name}: {exc}")
            entries.append(entry)
    except (zipfile.BadZipFile,RuntimeError,ValueError) as exc:
        raise HTTPException(422,str(exc)) from exc
    finally:
        try:archive.close()
        except (UnboundLocalError,AttributeError):pass
    return {
        "sha256":hashlib.sha256(data).hexdigest(),
        "entry_count":len(entries),"class_count":len(classes),
        "resource_count":sum(1 for item in entries if item["kind"]=="resource"),
        "entries":entries,"classes":classes,"warnings":warnings,
    }

@app.post("/v1/inspect/stacktrace")
async def inspect_trace(file:UploadFile=File(...), redact:bool=False):
    data=await file.read(64*1024*1024+1)
    if len(data)>64*1024*1024:raise HTTPException(413,"artifact too large")
    text=data.decode("utf-8",errors="replace")
    if "Problematic frame:" in text:return parse_hs_err(text,data)
    if text.startswith('"') and "prio=" in text:return parse_thread_dump(text,data)
    return parse_stacktrace(text,data,redact=redact)

async def _report_payload(request: Request):
    declared_length = request.headers.get("content-length")
    if declared_length is not None:
        try:
            if int(declared_length) > MAX_REPORT_REQUEST_BYTES:
                raise HTTPException(413, "report request body too large")
        except ValueError as exc:
            raise HTTPException(400, "invalid Content-Length header") from exc

    body = bytearray()
    async for chunk in request.stream():
        body.extend(chunk)
        if len(body) > MAX_REPORT_REQUEST_BYTES:
            raise HTTPException(413, "report request body too large")
    try:
        payload = json.loads(body)
    except (json.JSONDecodeError, UnicodeDecodeError) as exc:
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

@app.post("/v1/bytebr/class")
async def convert_class_to_bytebr(file:UploadFile=File(...)):
    data=await file.read(64*1024*1024+1)
    if len(data)>64*1024*1024:raise HTTPException(413,"class artifact too large")
    try:package=make_bytebr(data,file.filename or "artifact.class")
    except (ClassFormatError,ValueError) as exc:raise HTTPException(422,str(exc)) from exc
    return Response(package,media_type="application/vnd.tracezero.bytebr",
                    headers={"Content-Disposition":'attachment; filename="artifact.ByteBr"'})

@app.post("/v1/bytebr/jar")
async def convert_jar_to_bytebr(file:UploadFile=File(...)):
    data=await file.read(64*1024*1024+1)
    if len(data)>64*1024*1024:raise HTTPException(413,"JAR artifact too large")
    await file.seek(0)
    summary=await inspect_jar(file)
    package=make_archive_bytebr(data,file.filename or "archive.jar",summary["entries"])
    return Response(package,media_type="application/vnd.tracezero.bytebr",
                    headers={"Content-Disposition":'attachment; filename="archive.ByteBr"'})

@app.post("/v1/bytebr/verify")
async def verify_bytebr(file:UploadFile=File(...)):
    data=await file.read(576*1024*1024+1)
    if len(data)>576*1024*1024:raise HTTPException(413,"ByteBr package too large")
    try:
        body,original=decode_bytebr(data)
    except (ValueError,KeyError,TypeError,zipfile.BadZipFile,zlib.error) as exc:
        raise HTTPException(422,str(exc)) from exc
    return {
        "ok":True,"content_hash":body["integrity"]["content_hash"],
        "original_sha256":body["original"]["sha256"],"original_size":len(original),
        "dialect":body.get("dialect"),"type_count":len(body.get("types",[])),
    }

@app.post("/v1/bytebr/restore")
async def restore_bytebr(file:UploadFile=File(...)):
    data=await file.read(576*1024*1024+1)
    if len(data)>576*1024*1024:raise HTTPException(413,"ByteBr package too large")
    try:body,original=decode_bytebr(data)
    except (ValueError,KeyError,TypeError,zlib.error) as exc:raise HTTPException(422,str(exc)) from exc
    return Response(original,media_type="application/octet-stream",
                    headers={"Content-Disposition":'attachment; filename="restored-artifact.bin"',
                             "X-TraceZero-SHA256":body["original"]["sha256"]})

@app.post("/v1/reports/markdown")
async def create_report_markdown(request: Request):
    report = await _report_payload(request)
    return Response(render_markdown(report), media_type="text/markdown; charset=utf-8")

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
