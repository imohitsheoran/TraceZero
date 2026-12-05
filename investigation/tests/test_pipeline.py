from __future__ import annotations
import json
import subprocess
import tempfile
import zipfile
from pathlib import Path
import pytest
from jsonschema import Draft202012Validator
from tracezero.evidence import validate_record, validate_records
from tracezero.jvm import parse_class, ClassFormatError, decode_mutf8
from tracezero.bytebr import make_bytebr, decode_bytebr, parse_path
from tracezero.crash import parse_stacktrace, parse_hs_err, parse_thread_dump
from tracezero.finder import find_frames
from tracezero.analyzer import analyze

GOOD={"schema_version":"1.0.0","id":"ev1","investigation_id":"inv1","kind":"observation","claim":"class header is valid","source":"parser","module":{"name":"parser","version":"0.1.0"},"provenance":{"artifact_sha256":"a"*64,"offset":"0x0","length":4},"confidence":"high","confidence_reason":"header bytes matched","supports":[],"contradicts":[],"limitations":[],"created_at":"2026-12-05T00:00:00Z"}

def compile_java(root:Path,name:str,source:str)->bytes:
    src=root/f"{name}.java";src.write_text(source,encoding="utf-8")
    subprocess.run(["javac","-g","-d",str(root),str(src)],check=True,capture_output=True)
    return (root/f"{name}.class").read_bytes()

def test_evidence_contract():
    assert validate_record(GOOD)==[]
    assert validate_record({**GOOD,"provenance":{}})
    hyp={**GOOD,"id":"hyp","source":"model_hypothesis","verified":True}
    assert validate_record(hyp)
    assert validate_records([{**GOOD,"id":"parser_ev","verified":True},{**hyp,"supports":["parser_ev"]}])==[]

def test_mutf8_and_bad_class():
    assert decode_mutf8(b"A\xc0\x80B")=="A\x00B"
    assert decode_mutf8(b"\xff")=={"hex":"ff"}
    with pytest.raises(ClassFormatError):parse_class(b"bad")

def test_class_bytebr_and_schema():
    with tempfile.TemporaryDirectory() as td:
        root=Path(td);data=compile_java(root,"Hello","public class Hello { public String run(String s){return s.trim();} }")
        parsed=parse_class(data);assert parsed["name"]=="Hello" and parsed["methods"]
        body,restored=decode_bytebr(make_bytebr(data,"Hello.class"));assert restored==data
        Draft202012Validator(json.loads(Path("schemas/bytebr.schema.json").read_text())).validate(body)

def test_finder_and_analyzer_conservative():
    with tempfile.TemporaryDirectory() as td:
        root=Path(td);data=compile_java(root,"Hello","public class Hello { public String run(String s){return s.trim();} }")
        body,_=decode_bytebr(make_bytebr(data,"Hello.class"))
        crash=parse_stacktrace("java.lang.NullPointerException: Cannot invoke trim() because s is null\n\tat Hello.run(Hello.java:1)\n")
        locations=find_frames(crash,[body]);assert locations
        assert locations[0]["record"]["confidence"] in {"low","medium"}
        candidates=analyze(crash,locations);assert candidates and candidates[0]["confidence"]=="low"
        assert validate_record(candidates[0])==[]

def test_crash_artifacts_and_redaction():
    trace=parse_stacktrace("Exception in thread \"main\" java.lang.IllegalStateException: token=abc123\n\tat a.B.run(B.java:3)\n",redact=True)
    assert trace["exceptions"][0]["frames"][0]["method"]=="run" and trace["redacted"]
    assert parse_hs_err("# JRE version: OpenJDK 21\n# Problematic frame: C [libjvm.so+0x1]\n")["problematic_frame"]
    assert parse_thread_dump('"main" #1 prio=5\n java.lang.Thread.State: RUNNABLE\n at a.B.run(B.java:3)\n')["threads"]

def test_jar_archive_restore_and_zip_slip():
    with tempfile.TemporaryDirectory() as td:
        root=Path(td);data=compile_java(root,"JarSample","public class JarSample {}")
        jar=root/"sample.jar"
        with zipfile.ZipFile(jar,"w") as z:z.writestr("JarSample.class",data)
        out=root/"out";parse_path(jar,out)
        assert (out/"JarSample.ByteBr").exists()
        _,restored=decode_bytebr((out/"archive.ByteBr").read_bytes());assert restored==jar.read_bytes()
        bad=root/"bad.jar"
        with zipfile.ZipFile(bad,"w") as z:z.writestr("../escape.class",data)
        with pytest.raises(ValueError,match="unsafe ZIP path"):parse_path(bad,root/"badout")
