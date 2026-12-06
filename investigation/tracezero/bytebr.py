from __future__ import annotations
import argparse
import hashlib
import json
import os
import struct
import tempfile
import unicodedata
import zlib
import zipfile
from pathlib import Path, PurePosixPath
from .jvm import parse_class

MAGIC=b"BYTEBR/1\n"; MARK=b"\n--BYTEBR-BLOB--\n"; FOOT=b"TZBF"; FOOTER=24
MAX_METADATA_BYTES=64*1024*1024
MAX_ARCHIVE_BYTES=512*1024*1024
MAX_RESTORED_BYTES=512*1024*1024

def canonical(obj):
    return json.dumps(obj,ensure_ascii=False,sort_keys=True,separators=(",",":"),allow_nan=False).encode()

def _wrap(data:bytes,name:str,parsed:dict|None=None,entries:list[dict]|None=None):
    digest=hashlib.sha256(data).hexdigest()
    body={"magic":"BYTEBR","schema_version":"1.0.0","dialect":"jvm","engine":{"name":"TraceZero","version":"0.1.0"},"original":{"name":Path(name).stem,"binaryExtension":Path(name).suffix,"file_name":Path(name).name,"size":len(data),"sha256":digest},"container":{"kind":"jar","entries":entries or []} if entries is not None else {},"runtime":{"minor_version":parsed["minor_version"],"class_version":parsed["major_version"]} if parsed else {},"types":[{"id":"t0","name":parsed["name"],"kind":"class","modifiers":parsed["access_flags"],"super":parsed["super"],"interfaces":parsed["interfaces"],"fields":parsed["fields"],"methods":parsed["methods"],"attributes":parsed["attributes"]}] if parsed else [],"bootstrap_calls":[],"constants":[],"externals":[],"resources":[e for e in (entries or []) if e.get("kind")=="resource"],"debug":{},"analysis":{},"fidelity":{"source_reconstruction":"compiled bytecode facts only; comments and formatting cannot be recovered"},"raw":{},"diagnostics":{"status":"partial","warnings":["Modern class attributes and full data-flow analysis are not yet implemented"],"errors":[]},"coverage":{"consumed":len(data),"total":len(data),"unaccounted":0},"integrity":{"content_hash":""},"volatile":{}}
    h={k:v for k,v in body.items() if k!="volatile"}; h["integrity"]["content_hash"]=""
    body["integrity"]["content_hash"]=hashlib.sha256(canonical(h)).hexdigest()
    jb=canonical(body); blob=zlib.compress(data,9); off=len(MAGIC)+len(jb)+len(MARK)
    return MAGIC+jb+MARK+blob+FOOT+struct.pack(">QQI",len(jb),off,1)

def make_bytebr(data:bytes,name:str)->bytes:
    return _wrap(data,name,parsed=parse_class(data))
def make_archive_bytebr(data:bytes,name:str,entries:list[dict])->bytes:
    return _wrap(data,name,entries=entries)

def decode_bytebr(raw:bytes):
    if len(raw)<len(MAGIC)+len(MARK)+FOOTER or not raw.startswith(MAGIC):raise ValueError("invalid ByteBr signature or truncated file")
    if raw[-FOOTER:-FOOTER+4]!=FOOT:raise ValueError("invalid ByteBr footer")
    body_len,blob_off,ver=struct.unpack(">QQI",raw[-20:])
    if ver!=1 or body_len>MAX_METADATA_BYTES or blob_off!=len(MAGIC)+body_len+len(MARK) or blob_off>len(raw)-FOOTER:raise ValueError("invalid ByteBr footer offsets/version or metadata size")
    if raw[len(MAGIC)+body_len:blob_off]!=MARK:raise ValueError("missing blob marker")
    body=json.loads(raw[len(MAGIC):len(MAGIC)+body_len])
    if body.get("magic")!="BYTEBR":raise ValueError("JSON magic mismatch")
    expected=body.get("integrity",{}).get("content_hash"); h={k:v for k,v in body.items() if k!="volatile"}; h["integrity"]=dict(body.get("integrity",{})); h["integrity"]["content_hash"]=""
    if expected!=hashlib.sha256(canonical(h)).hexdigest():raise ValueError("content hash mismatch")
    original_meta=body.get("original",{})
    declared_size=original_meta.get("size")
    if not isinstance(declared_size,int) or isinstance(declared_size,bool) or declared_size<0 or declared_size>MAX_RESTORED_BYTES:
        raise ValueError("declared original size outside restore limit")
    decompressor=zlib.decompressobj()
    compressed=raw[blob_off:-FOOTER]
    chunks=[]; total=0
    while compressed:
        chunk=decompressor.decompress(compressed,declared_size+1-total)
        chunks.append(chunk); total+=len(chunk)
        if total>declared_size:raise ValueError("decompressed data exceeds declared original size")
        compressed=decompressor.unconsumed_tail
        if compressed and total>=declared_size:
            raise ValueError("decompressed data exceeds declared original size")
    tail=decompressor.flush(declared_size+1-total)
    chunks.append(tail); total+=len(tail)
    if total>declared_size:raise ValueError("decompressed data exceeds declared original size")
    if not decompressor.eof or decompressor.unused_data:raise ValueError("invalid or trailing compressed blob data")
    original=b"".join(chunks)
    if total!=declared_size:raise ValueError("restored size does not match declared original size")
    if hashlib.sha256(original).hexdigest()!=original_meta.get("sha256"):raise ValueError("original blob hash mismatch")
    return body,original

def atomic_write(path:Path,data:bytes,force=False):
    path.parent.mkdir(parents=True,exist_ok=True)
    if path.exists() and not force:raise FileExistsError(f"refusing to overwrite {path}; use --force")
    fd,tmp=tempfile.mkstemp(prefix=".tz-",dir=path.parent)
    try:
        with os.fdopen(fd,"wb") as f:f.write(data);f.flush();os.fsync(f.fileno())
        if force:os.replace(tmp,path)
        else:os.link(tmp,path);os.unlink(tmp)
    finally:
        if os.path.exists(tmp):os.unlink(tmp)

def parse_path(src:Path,out:Path,force=False):
    if src.suffix.lower() not in (".class", ".jar"):
        raise ValueError("supported inputs are .class and .jar")
    try:
        source_size = src.stat().st_size
    except OSError as exc:
        raise ValueError(f"cannot stat input: {exc}") from exc
    if source_size > MAX_ARCHIVE_BYTES:
        raise ValueError("input file exceeds compressed/source size limit")
    if src.suffix.lower()==".class":
        atomic_write(out/(src.stem+".ByteBr"),make_bytebr(src.read_bytes(),src.name),force)
        return

    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".tz-stage-", dir=out.parent) as temporary:
        stage=Path(temporary)/"payload"
        stage.mkdir()
        total=0;entries=[];count=0;seen_paths=set();seen_files=set()
        with zipfile.ZipFile(src) as z:
            for info in z.infolist():
                count+=1
                if count>10000:raise ValueError("jar entry-count limit exceeded")
                raw_name=info.filename
                if not raw_name or "\\x00" in raw_name or "\\\\" in raw_name:
                    raise ValueError("unsafe ZIP path")
                normalized=raw_name[:-1] if info.is_dir() and raw_name.endswith("/") else raw_name
                parts=normalized.split("/")
                p=PurePosixPath(raw_name)
                if (p.is_absolute() or not parts or any(part in ("", ".", "..") for part in parts)
                        or (parts and ":" in parts[0])):
                    raise ValueError("unsafe ZIP path")
                path_key="/".join(unicodedata.normalize("NFC", part).casefold() for part in parts)
                if path_key in seen_paths:
                    raise ValueError("duplicate or case-colliding ZIP path")
                ancestors=("/".join(parts[:index]) for index in range(1,len(parts)))
                if any(unicodedata.normalize("NFC", parent).casefold() in seen_files for parent in ancestors):
                    raise ValueError("ZIP path conflicts with an existing file")
                if not info.is_dir() and any(existing.startswith(path_key + "/") for existing in seen_paths):
                    raise ValueError("ZIP file path conflicts with an existing directory")
                seen_paths.add(path_key)
                if not info.is_dir():
                    seen_files.add(path_key)
                mode=(info.external_attr >> 16) & 0xFFFF
                file_type=mode & 0o170000
                if file_type not in (0, 0o040000, 0o100000):
                    raise ValueError("unsupported special file in ZIP archive")
                if info.flag_bits & 0x1:
                    raise ValueError("encrypted ZIP entries are not supported")
                total+=info.file_size
                if total>512*1024*1024:raise ValueError("jar uncompressed-size limit exceeded")
                if info.file_size>64*1024*1024 or (info.file_size and not info.compress_size):raise ValueError("jar entry size/compression limit exceeded")
                if info.compress_size and info.file_size/info.compress_size>200:raise ValueError("zip-bomb ratio limit exceeded")
                if info.is_dir():continue
                payload=z.read(info)
                if len(payload)!=info.file_size:
                    raise ValueError("ZIP entry size does not match its central-directory metadata")
                if len(payload)>64*1024*1024:raise ValueError("actual jar entry size limit exceeded")
                if info.filename.endswith(".class"):
                    target=(stage/PurePosixPath(info.filename)).with_suffix(".ByteBr")
                    atomic_write(target,make_bytebr(payload,Path(info.filename).name))
                    entries.append({"path":info.filename,"kind":"class","sha256":hashlib.sha256(payload).hexdigest()})
                else:
                    entries.append({"path":info.filename,"kind":"resource","sha256":hashlib.sha256(payload).hexdigest()})
        atomic_write(stage/"index.ByteBr",canonical({"magic":"BYTEBR-JAR-INDEX","entries":entries}))
        atomic_write(stage/"archive.ByteBr",make_archive_bytebr(src.read_bytes(),src.name,entries))

        staged_files=sorted(path for path in stage.rglob("*") if path.is_file())
        destinations=[(path,path.relative_to(stage),out/path.relative_to(stage)) for path in staged_files]
        if not force:
            conflicts=[str(destination) for _,_,destination in destinations if destination.exists()]
            if conflicts:
                raise FileExistsError(f"refusing to overwrite {conflicts[0]}; use --force")

        backup=Path(temporary)/"backup"
        backup.mkdir()
        published=[];backed_up=[]
        try:
            for _,relative,destination in destinations:
                destination.parent.mkdir(parents=True,exist_ok=True)
                if destination.exists():
                    if not force:
                        raise FileExistsError(f"refusing to overwrite {destination}; use --force")
                    saved=backup/relative
                    saved.parent.mkdir(parents=True,exist_ok=True)
                    os.replace(destination,saved)
                    backed_up.append((saved,destination))
            for staged,_,destination in destinations:
                if force:
                    os.replace(staged,destination)
                else:
                    os.link(staged,destination)
                published.append(destination)
        except Exception:
            for destination in reversed(published):
                try: destination.unlink()
                except FileNotFoundError: pass
            for saved,destination in reversed(backed_up):
                destination.parent.mkdir(parents=True,exist_ok=True)
                os.replace(saved,destination)
            raise

def parse_main():
    p=argparse.ArgumentParser();p.add_argument("input",type=Path);p.add_argument("-o","--output",type=Path,required=True);p.add_argument("--force",action="store_true");a=p.parse_args()
    try:parse_path(a.input,a.output,a.force);print(json.dumps({"ok":True,"output":str(a.output)}))
    except Exception as e:print(json.dumps({"ok":False,"error":str(e)}));raise SystemExit(2)
def _safe_restore_filename(original_meta: dict) -> str:
    """Return a single safe filename; ByteBr metadata is untrusted input."""
    if not isinstance(original_meta, dict):
        raise ValueError("invalid original-file metadata")
    filename = original_meta.get("file_name")
    if filename is None:
        name = original_meta.get("name")
        extension = original_meta.get("binaryExtension")
        if not isinstance(name, str) or not isinstance(extension, str):
            raise ValueError("invalid original filename metadata")
        filename = name + extension
    if (not isinstance(filename, str) or not filename or filename in (".", "..")
            or "\x00" in filename or "/" in filename or "\\" in filename
            or ":" in filename or Path(filename).name != filename):
        raise ValueError("unsafe original filename in ByteBr metadata")
    return filename


def restore_path(src: Path, out: Path, force=False) -> Path:
    body, data = decode_bytebr(src.read_bytes())
    filename = _safe_restore_filename(body.get("original"))
    destination = out / filename
    atomic_write(destination, data, force)
    return destination


def restore_main():
    p=argparse.ArgumentParser();p.add_argument("input",type=Path);p.add_argument("-o","--output",type=Path,required=True);p.add_argument("--force",action="store_true");a=p.parse_args()
    try:
        destination=restore_path(a.input,a.output,a.force);print(json.dumps({"ok":True,"output":str(destination)}))
    except Exception as e:print(json.dumps({"ok":False,"error":str(e)}));raise SystemExit(1)
def verify_main():
    p=argparse.ArgumentParser();p.add_argument("input",type=Path);p.add_argument("original",nargs="?",type=Path);a=p.parse_args()
    try:
        _body,data=decode_bytebr(a.input.read_bytes())
        if a.original and hashlib.sha256(a.original.read_bytes()).digest()!=hashlib.sha256(data).digest():raise ValueError("provided original file hash mismatch")
        print(json.dumps({"ok":True,"sha256":hashlib.sha256(data).hexdigest()}))
    except Exception as e:print(json.dumps({"ok":False,"error":str(e)}));raise SystemExit(1)
