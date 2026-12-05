#!/usr/bin/env python3
"""Build a real Hello.class + ByteBr v1.0 sample for CI artifacts."""
from __future__ import annotations
import argparse
import copy
import hashlib
import json
import shutil
import struct
import subprocess
import tempfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
MAGIC = b"BYTEBR/1\n"
MARKER = b"\n--BYTEBR-BLOB--\n"
FOOTER_MAGIC = b"TZBF"


def canonical(value: object) -> bytes:
    return json.dumps(value, ensure_ascii=False, sort_keys=True, separators=(",", ":"), allow_nan=False).encode("utf-8")


def root_value_spans(data: bytes) -> dict[str, tuple[int, int]]:
    text = data.decode("utf-8")
    decoder = json.JSONDecoder()
    spans: dict[str, tuple[int, int]] = {}
    pos = 1
    while pos < len(text):
        while pos < len(text) and text[pos] in " \t\r\n,":
            pos += 1
        if pos >= len(text) or text[pos] == "}":
            break
        key, pos = decoder.raw_decode(text, pos)
        while text[pos] in " \t\r\n":
            pos += 1
        if text[pos] != ":":
            raise ValueError("invalid canonical JSON object")
        pos += 1
        while text[pos] in " \t\r\n":
            pos += 1
        start = pos
        _value, pos = decoder.raw_decode(text, pos)
        start_byte = len(text[:start].encode("utf-8"))
        end_byte = len(text[:pos].encode("utf-8"))
        spans[key] = (start_byte, end_byte)
    return spans


def make_bytebr(class_bytes: bytes, template: dict) -> tuple[dict, bytes]:
    body = copy.deepcopy(template)
    compressed = zlib.compress(class_bytes, level=9)
    original = body["original"]
    original["size"] = len(class_bytes)
    original["sha256"] = hashlib.sha256(class_bytes).hexdigest()
    original["blob"]["offset"] = "0"
    original["blob"]["compressed_size"] = str(len(compressed))
    original["blob"]["uncompressed_size"] = str(len(class_bytes))
    body["types"][0]["loc"]["length"] = len(class_bytes)
    body["coverage"]["parsed_ranges"] = [{"offset": "0x0", "length": len(class_bytes)}]
    body["coverage"]["unaccounted_ranges"] = []
    body["coverage"]["unaccounted_bytes"] = 0

    # Section index entries have fixed-width values so replacing placeholders
    # never changes the canonical JSON byte positions.
    body["header"]["sections"] = sorted(body["header"]["sections"], key=lambda x: x["name"])
    for entry in body["header"]["sections"]:
        entry["offset"] = "0" * 20
        entry["size"] = "0" * 20
    provisional = canonical(body)
    spans = root_value_spans(provisional)
    for entry in body["header"]["sections"]:
        start, end = spans[entry["name"]]
        entry["offset"] = f"{start:020d}"
        entry["size"] = f"{end - start:020d}"

    hash_input = copy.deepcopy(body)
    hash_input["integrity"]["content_hash"] = ""
    hash_input.pop("volatile", None)
    body["integrity"]["content_hash"] = hashlib.sha256(canonical(hash_input)).hexdigest()
    json_body = canonical(body)
    check_hash = copy.deepcopy(body)
    check_hash["integrity"]["content_hash"] = ""
    check_hash.pop("volatile", None)
    if hashlib.sha256(canonical(check_hash)).hexdigest() != body["integrity"]["content_hash"]:
        raise ValueError("content hash verification failed")
    final_spans = root_value_spans(json_body)
    for entry in body["header"]["sections"]:
        start, end = final_spans[entry["name"]]
        if entry["offset"] != f"{start:020d}" or entry["size"] != f"{end - start:020d}":
            raise ValueError(f"section index mismatch for {entry['name']}")
    blob_offset = len(MAGIC) + len(json_body) + len(MARKER)
    footer = FOOTER_MAGIC + struct.pack(">QQI", len(json_body), blob_offset, 1)
    return body, MAGIC + json_body + MARKER + compressed + footer


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--out-dir", type=Path, default=ROOT / "corpus" / "hello" / "dist")
    args = parser.parse_args()
    out = args.out_dir.resolve()
    out.mkdir(parents=True, exist_ok=True)
    javac = shutil.which("javac")
    if not javac:
        raise SystemExit("JDK 21 javac is required")
    with tempfile.TemporaryDirectory(prefix="tz-hello-") as temp:
        class_dir = Path(temp)
        subprocess.run([javac, "--release", "8", "-g", "-d", str(class_dir), str(ROOT / "corpus" / "hello" / "Hello.java")], check=True)
        class_bytes = (class_dir / "Hello.class").read_bytes()
    template = json.loads((ROOT / "schemas" / "examples" / "hello.ByteBr.json").read_text(encoding="utf-8"))
    body, wrapped = make_bytebr(class_bytes, template)
    from jsonschema import Draft202012Validator
    schema = json.loads((ROOT / "schemas" / "byteBr.schema.json").read_text(encoding="utf-8"))
    Draft202012Validator(schema).validate(body)

    # Self-verify footer, body hash and restored original before publishing outputs.
    body_len, blob_offset, footer_version = struct.unpack(">QQI", wrapped[-20:])
    if footer_version != 1 or blob_offset != len(MAGIC) + body_len + len(MARKER):
        raise ValueError("footer verification failed")
    if zlib.decompress(wrapped[blob_offset:-24]) != class_bytes:
        raise ValueError("blob round-trip verification failed")
    (out / "Hello.class").write_bytes(class_bytes)
    (out / "Hello.ByteBr").write_bytes(wrapped)
    (out / "Hello.ByteBr.json").write_bytes(canonical(body) + b"\n")
    print(json.dumps({"ok": True, "class_bytes": len(class_bytes), "bytebr_bytes": len(wrapped), "sha256": body["original"]["sha256"], "output": str(out)}, sort_keys=True))


if __name__ == "__main__":
    main()
