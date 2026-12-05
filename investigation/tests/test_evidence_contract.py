from __future__ import annotations
import json
from pathlib import Path

from jsonschema import Draft202012Validator
from tracezero.evidence import canonical_hash_payload, canonical_json, load_schema, validate_record, validate_records

ROOT = Path(__file__).resolve().parents[2]
EXAMPLES = ROOT / "schemas" / "examples"

def read(name: str):
    return json.loads((EXAMPLES / name).read_text(encoding="utf-8"))

def test_schema_is_valid_draft_2020_12_and_matches_packaged_copy():
    schema = load_schema(ROOT / "schemas" / "evidence.schema.json")
    Draft202012Validator.check_schema(schema)
    packaged = ROOT / "investigation" / "tracezero" / "data" / "evidence.schema.json"
    assert json.loads(packaged.read_text(encoding="utf-8")) == schema

def test_ten_contract_examples_valid_and_invalid():
    valid = [
        "valid_parser.json",
        "valid_analyzer.json",
        "valid_hypothesis_unverified.json",
        "valid_investigation.json",
        "valid_report.json",
    ]
    invalid = [
        "invalid_missing_sha.json",
        "invalid_bad_sha.json",
        "invalid_missing_limitations.json",
        "invalid_hypothesis_verified.json",
        "invalid_major_version.json",
    ]
    for name in valid:
        assert validate_record(read(name)) == [], name
    for name in invalid:
        assert validate_record(read(name)), name

def test_verified_model_hypothesis_requires_parser_or_experiment_support():
    parser = read("valid_parser.json")
    hypothesis = read("valid_hypothesis_verified.json")
    assert validate_record(hypothesis, records=[parser, hypothesis]) == []
    unsupported = {**hypothesis, "supports": [], "id": "ev_unsupported"}
    assert any("supporting parser or experiment" in e for e in validate_record(unsupported, records=[unsupported]))

def test_evidence_references_and_immutable_supersession_links():
    parser = read("valid_parser.json")
    analyzer = read("valid_analyzer.json")
    assert validate_records([parser, analyzer]) == []
    broken = {**analyzer, "supports": ["missing_evidence"]}
    assert any("unresolved evidence reference" in e for e in validate_records([parser, broken]))
    superseding = {**parser, "id": "ev_parser_header_v2", "superseded_by": "ev_parser_header"}
    assert validate_records([parser, superseding]) == []

def test_minor_version_ignores_unknown_fields_but_major_is_rejected():
    current = read("valid_parser.json")
    future_minor = {**current, "schema_version": "1.1.0", "future_extension": {"opaque": True}}
    assert validate_record(future_minor) == []
    future_major = {**current, "schema_version": "2.0.0"}
    assert validate_record(future_major)

def test_canonical_serialization_is_stable_and_utf8():
    record = read("valid_parser.json")
    assert canonical_json(record) == canonical_json(dict(reversed(list(record.items()))))
    assert canonical_hash_payload(record) == canonical_hash_payload({**record, "created_at": "2027-01-01T00:00:00Z"})
    assert "CAFEBABE".encode() in canonical_json(record)
