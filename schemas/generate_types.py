#!/usr/bin/env python3
"""Generate Python and TypeScript models from the canonical JSON Schema."""
from __future__ import annotations
import json
import re
from pathlib import Path
from typing import Any

ROOT = Path(__file__).resolve().parents[1]
SCHEMA_PATH = ROOT / "schemas" / "evidence.schema.json"
TS_PATH = ROOT / "schemas" / "evidence.ts"
PY_PATH = ROOT / "investigation" / "tracezero" / "evidence_models.py"
PACKAGED_SCHEMA = ROOT / "investigation" / "tracezero" / "data" / "evidence.schema.json"


def pascal(value: str) -> str:
    return "".join(part[:1].upper() + part[1:] for part in re.split(r"[^A-Za-z0-9]+", value) if part)


def render(schema: dict[str, Any]) -> tuple[str, str]:
    definitions = schema["$defs"]
    ts_named: dict[str, dict[str, Any]] = {}
    py_named: dict[str, dict[str, Any]] = {}
    root_names = {"evidence": "EvidenceRecord", "investigation": "InvestigationRecord", "report": "ReportRecord"}

    def ts_type(spec: dict[str, Any], name: str) -> str:
        if "$ref" in spec:
            return root_names.get(spec["$ref"].split("/")[-1], pascal(spec["$ref"].split("/")[-1]))
        if "const" in spec:
            return json.dumps(spec["const"])
        if "enum" in spec:
            return " | ".join(json.dumps(x) for x in spec["enum"])
        typ = spec.get("type")
        if isinstance(typ, list):
            return " | ".join(ts_type({"type": x}, name) for x in typ)
        if typ == "array":
            return f"Array<{ts_type(spec.get('items', {}), name + 'Item')}>"
        if typ == "object" and spec.get("properties"):
            ts_named[name] = spec
            return name
        if typ == "object":
            return "Record<string, unknown>"
        return {"string": "string", "integer": "number", "number": "number", "boolean": "boolean", "null": "null"}.get(typ, "unknown")

    def py_type(spec: dict[str, Any], name: str) -> str:
        if "$ref" in spec:
            return root_names.get(spec["$ref"].split("/")[-1], pascal(spec["$ref"].split("/")[-1]))
        if "const" in spec:
            return f"Literal[{json.dumps(spec['const'])}]"
        if "enum" in spec:
            return "Literal[" + ", ".join(json.dumps(x) for x in spec["enum"]) + "]"
        typ = spec.get("type")
        if isinstance(typ, list):
            return " | ".join(py_type({"type": x}, name) for x in typ)
        if typ == "array":
            return f"list[{py_type(spec.get('items', {}), name + 'Item')}]"
        if typ == "object" and spec.get("properties"):
            py_named[name] = spec
            return name
        if typ == "object":
            return "dict[str, object]"
        return {"string": "str", "integer": "int", "number": "float", "boolean": "bool", "null": "None"}.get(typ, "object")

    for key, spec in definitions.items():
        name = root_names[key]
        ts_named[name] = spec
        py_named[name] = spec

    def drain(target: dict[str, dict[str, Any]], converter, root: dict[str, dict[str, Any]]) -> None:
        done: set[str] = set()
        while True:
            pending = [(name, spec) for name, spec in target.items() if name not in done]
            if not pending:
                return
            for owner, spec in pending:
                for prop, child in spec.get("properties", {}).items():
                    converter(child, owner + pascal(prop))
                for prop, child in spec.get("properties", {}).items():
                    if child.get("type") == "array":
                        converter(child.get("items", {}), owner + pascal(prop) + "Item")
                done.add(owner)

    drain(ts_named, ts_type, ts_named)
    drain(py_named, py_type, py_named)

    def ts_interface(name: str, spec: dict[str, Any]) -> str:
        required = set(spec.get("required", []))
        lines = [f"export interface {name} {{"]
        for prop, child in spec.get("properties", {}).items():
            field_type = ts_type(child, name + pascal(prop))
            lines.append(f"  {prop}{'' if prop in required else '?'}: {field_type};")
        lines.append("}")
        return "\n".join(lines)

    def py_interface(name: str, spec: dict[str, Any]) -> str:
        required = set(spec.get("required", []))
        lines = [f"class {name}(TypedDict):"]
        props = spec.get("properties", {})
        if not props:
            lines.append("    pass")
        for prop, child in props.items():
            field_type = py_type(child, name + pascal(prop))
            if prop not in required:
                field_type = f"NotRequired[{field_type}]"
            lines.append(f"    {prop}: {field_type}")
        return "\n".join(lines)

    ts_lines = ["// Generated from schemas/evidence.schema.json; do not edit.", ""]
    ts_lines.extend([
        "export type EvidenceKind = " + " | ".join(json.dumps(x) for x in definitions["evidence"]["properties"]["kind"]["enum"]) + ";",
        "export type EvidenceSource = " + " | ".join(json.dumps(x) for x in definitions["evidence"]["properties"]["source"]["enum"]) + ";",
        ""
    ])
    for name, spec in ts_named.items():
        ts_lines.append(ts_interface(name, spec))
        ts_lines.append("")

    py_lines = ["# Generated from schemas/evidence.schema.json; do not edit.", "from __future__ import annotations", "from typing import Literal, NotRequired, TypedDict", ""]
    for name, spec in py_named.items():
        py_lines.append(py_interface(name, spec))
        py_lines.append("")
    return "\n".join(ts_lines).rstrip() + "\n", "\n".join(py_lines).rstrip() + "\n"


def main() -> None:
    schema = json.loads(SCHEMA_PATH.read_text(encoding="utf-8"))
    ts, py = render(schema)
    TS_PATH.write_text(ts, encoding="utf-8")
    PY_PATH.write_text(py, encoding="utf-8")
    PACKAGED_SCHEMA.write_text(json.dumps(schema, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
