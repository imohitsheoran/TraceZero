import hashlib
import struct
import zlib

import pytest

from tracezero.bytebr import FOOT, MAGIC, MARK, canonical, decode_bytebr, make_bytebr


def _compiled_class(tmp_path):
    import subprocess

    source = tmp_path / "Tiny.java"
    source.write_text("public class Tiny { public int value() { return 7; } }", encoding="utf-8")
    subprocess.run(["javac", "-g", "-d", str(tmp_path), str(source)], check=True, capture_output=True)
    return (tmp_path / "Tiny.class").read_bytes()


def test_bytebr_restore_rejects_payload_larger_than_declared_size(tmp_path):
    original = _compiled_class(tmp_path)
    body, restored = decode_bytebr(make_bytebr(original, "Tiny.class"))
    assert restored == original

    body["original"]["size"] = len(original) - 1
    integrity = dict(body["integrity"])
    integrity["content_hash"] = ""
    body["integrity"] = integrity
    hashable = {key: value for key, value in body.items() if key != "volatile"}
    hashable["integrity"] = dict(body["integrity"])
    hashable["integrity"]["content_hash"] = ""
    body["integrity"]["content_hash"] = hashlib.sha256(canonical(hashable)).hexdigest()
    encoded = canonical(body)
    blob = zlib.compress(original, 9)
    blob_offset = len(MAGIC) + len(encoded) + len(MARK)
    malicious = MAGIC + encoded + MARK + blob + FOOT + struct.pack(">QQI", len(encoded), blob_offset, 1)

    with pytest.raises(ValueError, match="exceeds declared original size"):
        decode_bytebr(malicious)


def test_bytebr_restore_rejects_truncated_compressed_payload(tmp_path):
    original = _compiled_class(tmp_path)
    valid = make_bytebr(original, "Tiny.class")
    body, _ = decode_bytebr(valid)
    body_bytes = canonical(body)
    blob_offset = len(MAGIC) + len(body_bytes) + len(MARK)
    truncated_blob = zlib.compress(original)[:-2]
    malformed = MAGIC + body_bytes + MARK + truncated_blob + FOOT + struct.pack(">QQI", len(body_bytes), blob_offset, 1)
    # The compressed payload is not covered by the metadata hash, but must still be structurally valid.
    with pytest.raises(ValueError, match="invalid or trailing compressed blob data"):
        decode_bytebr(malformed)
