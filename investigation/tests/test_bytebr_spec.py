from __future__ import annotations
import json
from pathlib import Path
from jsonschema import Draft202012Validator

ROOT = Path(__file__).resolve().parents[2]

def test_bytebr_v1_schema_and_hello_world_example():
    schema = json.loads((ROOT / "schemas" / "byteBr.schema.json").read_text(encoding="utf-8"))
    Draft202012Validator.check_schema(schema)
    example = json.loads((ROOT / "schemas" / "examples" / "hello.ByteBr.json").read_text(encoding="utf-8"))
    Draft202012Validator(schema, format_checker=Draft202012Validator.FORMAT_CHECKER).validate(example)

def test_bytebr_schema_requires_fixed_footer_metadata_and_all_sections():
    schema = json.loads((ROOT / "schemas" / "byteBr.schema.json").read_text(encoding="utf-8"))
    example = json.loads((ROOT / "schemas" / "examples" / "hello.ByteBr.json").read_text(encoding="utf-8"))
    broken = json.loads(json.dumps(example))
    del broken["original"]["sha256"]
    assert list(Draft202012Validator(schema).iter_errors(broken))
    broken = json.loads(json.dumps(example))
    broken["header"]["sections"][0]["offset"] = "0x20"
    assert list(Draft202012Validator(schema).iter_errors(broken))

def test_bytebr_instruction_encoding_is_resolved_object_form():
    schema = json.loads((ROOT / "schemas" / "byteBr.schema.json").read_text(encoding="utf-8"))
    example = json.loads((ROOT / "schemas" / "examples" / "hello.ByteBr.json").read_text(encoding="utf-8"))
    instruction = example["types"][0]["methods"][0]["code"]["instructions"][2]
    assert instruction["operand"]["kind"] == "method"
    broken = json.loads(json.dumps(example))
    broken["types"][0]["methods"][0]["code"]["instructions"][2]["operand"] = {"kind": "method", "constant_pool_index": 12}
    assert list(Draft202012Validator(schema).iter_errors(broken)) == []
