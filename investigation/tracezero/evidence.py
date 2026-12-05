from __future__ import annotations

import argparse
import copy
import json
import re
from pathlib import Path
from typing import Any

from jsonschema import Draft202012Validator, FormatChecker

SCHEMA = Path(__file__).resolve().parent / "data" / "evidence.schema.json"
SUPPORTED_MAJOR = 1
CURRENT_MINOR = 0
RECORD_TYPES = {"evidence", "investigation", "report"}


def load_schema(schema_path: Path = SCHEMA) -> dict[str, Any]:
    schema = json.loads(schema_path.read_text(encoding="utf-8"))
    Draft202012Validator.check_schema(schema)
    return schema


def canonical_json(record: dict[str, Any]) -> bytes:
    """Stable UTF-8 representation; timestamps remain data, never reordered arrays."""
    return json.dumps(
        record, ensure_ascii=False, sort_keys=True, separators=(",", ":"), allow_nan=False
    ).encode("utf-8")


def canonical_hash_payload(record: dict[str, Any]) -> bytes:
    """Canonical hash input with volatile creation timestamps excluded."""
    stable = {key: value for key, value in record.items() if key not in {"created_at", "volatile"}}
    return canonical_json(stable)


def _schema_for(record: dict[str, Any], schema: dict[str, Any]) -> tuple[dict[str, Any], list[str]]:
    record_type = record.get("record_type", "evidence")
    if not isinstance(record_type, str) or record_type not in RECORD_TYPES:
        return {}, [f"unsupported record_type: {record_type}"]
    version = record.get("schema_version")
    if not isinstance(version, str):
        return {}, ["schema_version is required"]
    match = re.fullmatch(r"(\d+)\.(\d+)\.(\d+)", version)
    if not match:
        return {}, ["schema_version must use MAJOR.MINOR.PATCH"]
    major, minor, _patch = (int(x) for x in match.groups())
    if major != SUPPORTED_MAJOR:
        return {}, [f"unsupported schema major version {major}; supported major is {SUPPORTED_MAJOR}"]
    if minor < 0:
        return {}, ["schema minor version cannot be negative"]
    selected = copy.deepcopy(schema["$defs"][record_type])
    if minor > CURRENT_MINOR:
        def allow_future_minor(node: Any) -> None:
            if isinstance(node, dict):
                if node.get("type") == "object" or "properties" in node:
                    node["additionalProperties"] = True
                for value in node.values():
                    allow_future_minor(value)
            elif isinstance(node, list):
                for value in node:
                    allow_future_minor(value)
        allow_future_minor(selected)
    return selected, []


def validate_record(
    record: dict[str, Any],
    schema_path: Path = SCHEMA,
    records: list[dict[str, Any]] | None = None,
) -> list[str]:
    if not isinstance(record, dict):
        return ["record must be a JSON object"]
    try:
        schema = load_schema(schema_path)
    except (OSError, json.JSONDecodeError, ValueError) as exc:
        return [f"could not load schema: {exc}"]
    selected, compatibility_errors = _schema_for(record, schema)
    if compatibility_errors:
        return compatibility_errors
    errors = [
        error.message
        for error in Draft202012Validator(
            selected, format_checker=FormatChecker()
        ).iter_errors(record)
    ]

    if record.get("record_type", "evidence") == "evidence":
        source = record.get("source")
        if record.get("verified") is True and source == "model_hypothesis":
            by_id = {item.get("id"): item for item in (records or []) if isinstance(item, dict) and isinstance(item.get("id"), str)}
            refs = record.get("supports", [])
            supported = [by_id.get(ref) for ref in refs if isinstance(ref, str)] if isinstance(refs, list) else []
            if not any(
                item and item.get("source") in {"parser", "experiment"}
                for item in supported
            ):
                errors.append(
                    "model_hypothesis cannot be verified without supporting parser or experiment evidence"
                )
        elif record.get("verified") is True and source not in {"parser", "analyzer", "experiment"}:
            errors.append("only parser, analyzer, or experiment evidence may be verified")
        if record.get("superseded_by") == record.get("id"):
            errors.append("an evidence record cannot supersede itself")
    return errors


def validate_records(records: list[dict[str, Any]], schema_path: Path = SCHEMA) -> list[str]:
    if not isinstance(records, list):
        return ["evidence collection must be a JSON array"]
    ids = [item.get("id") for item in records if isinstance(item, dict) and isinstance(item.get("id"), str)]
    errors = [f"duplicate evidence id: {item}" for item in sorted({x for x in ids if ids.count(x) > 1})]
    known = set(ids)
    for record in records:
        if not isinstance(record, dict):
            errors.append("each evidence item must be a JSON object")
            continue
        record_id = record.get("id", "<missing-id>")
        if record.get("record_type", "evidence") != "evidence":
            errors.append(f"{record_id}: evidence collection may contain evidence records only")
            continue
        refs = []
        for field in ("supports", "contradicts"):
            value = record.get(field, [])
            if isinstance(value, list):
                refs.extend(ref for ref in value if isinstance(ref, str))
        for ref in refs:
            if ref not in known:
                errors.append(f"{record_id}: unresolved evidence reference {ref}")
        superseded_by = record.get("superseded_by")
        if isinstance(superseded_by, str) and superseded_by and superseded_by not in known:
            errors.append(f"{record_id}: unresolved superseded_by reference {superseded_by}")
        errors.extend(f"{record_id}: {message}" for message in validate_record(record, schema_path, records))
    return errors


def main() -> None:
    parser = argparse.ArgumentParser(prog="tz-validate", description="Validate TraceZero evidence, investigation or report JSON.")
    parser.add_argument("evidence", type=Path)
    args = parser.parse_args()
    try:
        payload = json.loads(args.evidence.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        print(json.dumps({"ok": False, "error": str(exc)}, sort_keys=True))
        raise SystemExit(2) from exc

    if isinstance(payload, list):
        errors = validate_records(payload)
    elif isinstance(payload, dict) and payload.get("record_type") == "evidence_collection":
        errors = validate_records(payload.get("records", []))
    else:
        errors = validate_record(payload)
    print(json.dumps({"ok": not errors, "errors": errors}, ensure_ascii=False, sort_keys=True))
    raise SystemExit(0 if not errors else 1)


if __name__ == "__main__":
    main()
