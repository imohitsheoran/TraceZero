import struct

import pytest

from tracezero.jvm import ClassFormatError, decode_bytecode, parse_class


def _class_with_code(code_payload: bytes) -> bytes:
    cp = b"".join((
        b"\x07\x00\x02",
        b"\x01\x00\x07Example",
        b"\x01\x00\x01m",
        b"\x01\x00\x03()V",
        b"\x01\x00\x04Code",
    ))
    header = b"\xca\xfe\xba\xbe\x00\x00\x00\x3d\x00\x06"
    class_body = (
        b"\x00\x21\x00\x01\x00\x00"
        b"\x00\x00"
        b"\x00\x00"
        b"\x00\x01"
        b"\x00\x01\x00\x03\x00\x04\x00\x01"
        b"\x00\x05" + struct.pack(">I", len(code_payload)) + code_payload
        + b"\x00\x00"
    )
    return header + cp + class_body


def _valid_code_payload() -> bytes:
    return (
        b"\x00\x01\x00\x01"
        b"\x00\x00\x00\x01\xb1"
        b"\x00\x00\x00\x00"
    )


def test_wide_rejects_non_local_variable_opcode():
    with pytest.raises(ClassFormatError, match="invalid wide opcode"):
        decode_bytecode(bytes((0xc4, 0x60, 0x00, 0x01)))


def test_wide_accepts_valid_iinc_and_ret_forms():
    decoded = decode_bytecode(bytes((0xc4, 0x84, 0x00, 0x01, 0x00, 0x02, 0xc4, 0xa9, 0x00, 0x03)))
    assert [item["op"] for item in decoded] == ["wide", "wide"]
    assert [item["length"] for item in decoded] == [6, 4]


def test_code_attribute_rejects_invalid_exception_table_range():
    payload = _valid_code_payload()[:9] + b"\x00\x01" + b"\x00\x00\x00\x00\x00\x00\x00\x00" + b"\x00\x00"
    with pytest.raises(ClassFormatError, match="exception-table range"):
        parse_class(_class_with_code(payload))


def test_code_attribute_rejects_unaccounted_trailing_bytes():
    with pytest.raises(ClassFormatError, match="unaccounted Code attribute bytes"):
        parse_class(_class_with_code(_valid_code_payload() + b"\x00"))


def test_valid_minimal_code_attribute_is_accepted():
    parsed = parse_class(_class_with_code(_valid_code_payload()))
    assert parsed["name"] == "Example"
    assert parsed["methods"][0]["attributes"][0]["name"] == "Code"
