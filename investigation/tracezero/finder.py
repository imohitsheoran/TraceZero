from __future__ import annotations

from .evidence import validate_record

OPCODE_HINTS = {
    "NullPointerException": ("invokevirtual", "invokeinterface", "getfield", "putfield", "arraylength", "athrow"),
    "ArrayIndexOutOfBoundsException": ("iaload", "aaload", "iastore", "aastore", "baload", "bastore", "caload", "castore", "saload", "sastore"),
    "ArithmeticException": ("idiv", "ldiv", "irem", "lrem"),
    "ClassCastException": ("checkcast",),
    "NegativeArraySizeException": ("newarray", "anewarray"),
    "ArrayStoreException": ("aastore",),
    "IllegalMonitorStateException": ("monitorexit", "monitorenter"),
    "NoSuchMethodError": ("invokevirtual", "invokespecial", "invokestatic", "invokeinterface", "invokedynamic"),
    "AbstractMethodError": ("invokevirtual", "invokeinterface"),
    "NoSuchFieldError": ("getfield", "putfield", "getstatic", "putstatic"),
    "IncompatibleClassChangeError": ("invokevirtual", "invokespecial", "invokestatic", "invokeinterface", "getfield", "putfield", "getstatic", "putstatic"),
    "UnsatisfiedLinkError": ("invokevirtual", "invokespecial", "invokestatic"),
}


def _instructions_for_source_line(code: dict, line: int | None) -> list[dict]:
    instructions = code.get("instructions", [])
    table = next((a.get("lines", []) for a in code.get("attributes", [])
                  if a.get("name") == "LineNumberTable"), [])
    if line is None or not table:
        return instructions

    ordered = sorted(
        (entry for entry in table if isinstance(entry, dict)
         and isinstance(entry.get("start_pc"), int)
         and isinstance(entry.get("line"), int)),
        key=lambda entry: entry["start_pc"],
    )
    matching_starts = [entry["start_pc"] for entry in ordered if entry["line"] == line]
    if not matching_starts:
        return []

    code_length = code.get("code_length")
    if not isinstance(code_length, int):
        code_length = max((item.get("off", 0) + item.get("length", 0)
                           for item in instructions), default=0)

    selected: list[dict] = []
    for start in matching_starts:
        next_starts = [entry["start_pc"] for entry in ordered if entry["start_pc"] > start]
        end = min(next_starts) if next_starts else code_length
        selected.extend(item for item in instructions
                        if isinstance(item.get("off"), int) and start <= item["off"] < end)
    # A repeated line-table entry can describe the same instruction interval.
    return list({item.get("off"): item for item in selected}.values())


def find_frames(crash: dict, bytebr_docs: list[dict]) -> list[dict]:
    out = []
    for exception in crash.get("exceptions", []):
        exception_name = exception.get("type", "").rsplit(".", 1)[-1]
        hints = OPCODE_HINTS.get(exception_name, ())
        for frame in exception.get("frames", []):
            candidates = []
            for doc in bytebr_docs:
                for typ in doc.get("types", []):
                    if typ.get("name", "").replace("/", ".") != frame.get("class"):
                        continue
                    for method in typ.get("methods", []):
                        if method.get("name") != frame.get("method"):
                            continue
                        code = next((a for a in method.get("attributes", [])
                                     if a.get("name") == "Code"), None)
                        if code is None:
                            continue
                        lines = next((a.get("lines", []) for a in code.get("attributes", [])
                                      if a.get("name") == "LineNumberTable"), [])
                        if frame.get("line") is not None and lines and not any(
                            entry.get("line") == frame["line"] for entry in lines
                        ):
                            continue
                        line_instructions = _instructions_for_source_line(code, frame.get("line"))
                        matches = [item for item in line_instructions if item.get("op") in hints]
                        chosen = matches[0] if len(matches) == 1 else None
                        candidates.append((doc, typ, method, code, lines, matches, chosen))

            for doc, typ, method, code, lines, matches, chosen in candidates:
                confidence = "medium" if chosen and frame.get("line") is not None else "low"
                limitations = [
                    "crash-time class fingerprint unavailable; uploaded class may differ",
                    "source-line mapping uses LineNumberTable ranges and does not prove causality",
                ]
                if frame.get("line") is None:
                    limitations.append("stack frame has no source line number")
                if not lines:
                    limitations.append("class lacks line-number debug information")
                if len(matches) > 1:
                    limitations.append("multiple candidate instructions match exception family")
                if not matches:
                    limitations.append("no exception-family opcode matched at source line")
                if len(candidates) > 1:
                    limitations.append("multiple methods or class artifacts match this stack frame")
                    confidence = "low"

                location = chosen.get("loc", {}) if chosen else {}
                record = {
                    "schema_version": "1.0.0",
                    "id": f"ev_loc_{len(out) + 1}",
                    "investigation_id": "inv_local",
                    "kind": "location",
                    "claim": f"{frame['class']}.{frame['method']} resolved to {method.get('descriptor')}"
                    + (f" at {chosen['op']}" if chosen else ""),
                    "source": "parser",
                    "module": {"name": "finder", "version": "0.2.0"},
                    "provenance": {
                        "artifact_sha256": doc.get("original", {}).get("sha256", "0" * 64),
                        "byteBr_ref": f"{typ.get('id')}.{method.get('id')}"
                        + (f".code[{chosen['off']}]" if chosen else ""),
                        "offset": location.get("offset", "0x0"),
                        "length": location.get("length", 0),
                        "input_refs": [f"stacktrace:line {frame.get('raw_line_no')}"],
                    },
                    "confidence": confidence,
                    "confidence_reason": (
                        "method mapping plus source-line instruction range and exception-family "
                        "opcode heuristic; not proof of causality"
                    ),
                    "supports": [],
                    "contradicts": [],
                    "limitations": limitations,
                    "created_at": "2026-12-05T00:00:00Z",
                }
                out.append({"record": record, "validation_errors": validate_record(record)})
    return out
