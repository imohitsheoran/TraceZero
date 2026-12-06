import hashlib
import json
import struct
from pathlib import Path

import pytest

from tracezero.bytebr import (
    FOOT,
    FOOTER,
    MAGIC,
    MARK,
    _safe_restore_filename,
    canonical,
    make_archive_bytebr,
    restore_path,
)


def _rewrite_original_filename(raw: bytes, filename: str) -> bytes:
    body_len, blob_offset, version = struct.unpack(">QQI", raw[-20:])
    body_start = len(MAGIC)
    body = json.loads(raw[body_start:body_start + body_len])
    body["original"]["file_name"] = filename
    body["integrity"]["content_hash"] = ""
    hash_body = {key: value for key, value in body.items() if key != "volatile"}
    hash_body["integrity"] = dict(body["integrity"])
    hash_body["integrity"]["content_hash"] = ""
    body["integrity"]["content_hash"] = hashlib.sha256(canonical(hash_body)).hexdigest()
    encoded = canonical(body)
    blob = raw[blob_offset:-FOOTER]
    new_offset = len(MAGIC) + len(encoded) + len(MARK)
    return MAGIC + encoded + MARK + blob + FOOT + struct.pack(">QQI", len(encoded), new_offset, version)


@pytest.mark.parametrize("filename", ["../escape.bin", "..\\\\escape.bin", "/tmp/escape.bin", "C:escape.bin", ".", "..", "bad\\x00name"])
def test_safe_restore_filename_rejects_paths(filename: str):
    with pytest.raises(ValueError, match="unsafe original filename"):
        _safe_restore_filename({"file_name": filename})


def test_restore_rejects_path_traversal_even_with_valid_metadata_hash(tmp_path: Path):
    original = b"not really a class file, but payload restoration is format independent"
    encoded = make_archive_bytebr(original, "safe.jar", [])
    malicious = _rewrite_original_filename(encoded, "../escape.bin")
    source = tmp_path / "malicious.ByteBr"
    source.write_bytes(malicious)

    with pytest.raises(ValueError, match="unsafe original filename"):
        restore_path(source, tmp_path / "restore")

    assert not (tmp_path / "escape.bin").exists()
    assert not (tmp_path / "restore" / "escape.bin").exists()


def test_restore_uses_valid_original_basename(tmp_path: Path):
    original = b"payload"
    source = tmp_path / "input.ByteBr"
    source.write_bytes(make_archive_bytebr(original, "sample.jar", []))

    destination = restore_path(source, tmp_path / "restore")
    assert destination.name == "sample.jar"
    assert destination.read_bytes() == original
