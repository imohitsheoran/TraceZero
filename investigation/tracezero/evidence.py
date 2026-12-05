from __future__ import annotations
import argparse
import json
from pathlib import Path
from jsonschema import Draft202012Validator, FormatChecker

SCHEMA = Path(__file__).resolve().parent / "data" / "evidence.schema.json"

def validate_record(record: dict, schema_path: Path = SCHEMA, records: list[dict] | None = None) -> list[str]:
    schema = json.loads(schema_path.read_text(encoding="utf-8"))
    errors = [e.message for e in Draft202012Validator(schema, format_checker=FormatChecker()).iter_errors(record)]
    if record.get("verified") is True and record.get("source") == "model_hypothesis":
        by_id = {r.get("id"): r for r in (records or [])}
        supported = [by_id.get(ref) for ref in record.get("supports", [])]
        if not any(r and r.get("source") in {"parser", "experiment"} for r in supported):
            errors.append("model_hypothesis requires supporting parser or experiment evidence before verification")
    elif record.get("verified") is True and record.get("source") not in {"parser", "analyzer", "experiment"}:
        errors.append("only parser, analyzer, or experiment evidence may be verified")
    return errors

def validate_records(records: list[dict], schema_path: Path = SCHEMA) -> list[str]:
    ids = [r.get("id") for r in records]
    errors = [f"duplicate evidence id: {x}" for x in set(ids) if ids.count(x) > 1]
    known = set(ids)
    for record in records:
        for ref in record.get("supports", []) + record.get("contradicts", []):
            if ref not in known: errors.append(f"{record.get('id')}: unresolved evidence reference {ref}")
        errors.extend(f"{record.get('id')}: {e}" for e in validate_record(record, schema_path, records))
    return errors

def main() -> None:
    p = argparse.ArgumentParser(prog="tz-validate")
    p.add_argument("evidence", type=Path)
    args = p.parse_args()
    try: record = json.loads(args.evidence.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        print(json.dumps({"ok": False, "error": str(exc)})); raise SystemExit(2)
    errors = validate_records(record) if isinstance(record, list) else validate_record(record)
    print(json.dumps({"ok": not errors, "errors": errors}, sort_keys=True))
    raise SystemExit(0 if not errors else 1)
