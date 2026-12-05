from __future__ import annotations
import json
import subprocess
import sys
from pathlib import Path

from jsonschema import Draft202012Validator
from tracezero.evidence import canonical_hash_payload, canonical_json, load_schema, validate_record, validate_records
from tracezero.evidence_models import EvidenceRecord, InvestigationRecord, ReportRecord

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
    ongoing = {**read("valid_investigation.json"), "status": "running"}
    ongoing.pop("ended_at")
    assert validate_record(ongoing) == []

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
    old = {**parser, "superseded_by": "ev_parser_header_v2"}
    replacement = {**parser, "id": "ev_parser_header_v2", "claim": "Updated parser observation"}
    assert validate_records([old, replacement]) == []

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

def test_generated_python_models_are_available():
    assert EvidenceRecord and InvestigationRecord and ReportRecord

def test_validator_cli_exit_codes():
    good = subprocess.run(
        [sys.executable, "-c", "import sys; from tracezero.evidence import main; sys.argv=['tz-validate', sys.argv[1]]; main()", str(EXAMPLES / "valid_parser.json")],
        capture_output=True, text=True,
    )
    bad = subprocess.run(
        [sys.executable, "-c", "import sys; from tracezero.evidence import main; sys.argv=['tz-validate', sys.argv[1]]; main()", str(EXAMPLES / "invalid_missing_sha.json")],
        capture_output=True, text=True,
    )
    assert good.returncode == 0 and json.loads(good.stdout)["ok"] is True
    assert bad.returncode == 1 and json.loads(bad.stdout)["ok"] is False
