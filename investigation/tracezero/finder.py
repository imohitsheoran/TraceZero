from __future__ import annotations

from datetime import datetime, timezone
import re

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
    if not isinstance(code, dict):
        return []
    raw_instructions = code.get("instructions", [])
    instructions = [item for item in raw_instructions if isinstance(item, dict)] if isinstance(raw_instructions, list) else []
    attributes = code.get("attributes", [])
    attributes = attributes if isinstance(attributes, list) else []
    table = next((a.get("lines", []) for a in attributes
                  if isinstance(a, dict) and a.get("name") == "LineNumberTable"), [])
    if line is None or not table:
        return instructions

    ordered = sorted(
        (entry for entry in table if isinstance(entry, dict)
         and isinstance(entry.get("start_pc"), int) and not isinstance(entry.get("start_pc"), bool)
         and isinstance(entry.get("line"), int) and not isinstance(entry.get("line"), bool)),
        key=lambda entry: entry["start_pc"],
    )
    matching_starts = [entry["start_pc"] for entry in ordered if entry["line"] == line]
    if not matching_starts:
        return []

    code_length = code.get("code_length")
    if not isinstance(code_length, int) or isinstance(code_length, bool) or code_length < 0:
        code_length = max((item.get("off", 0) + item.get("length", 0)
                           for item in instructions
                           if isinstance(item.get("off"), int) and isinstance(item.get("length", 0), int)), default=0)

    selected: list[dict] = []
    for start in matching_starts:
        next_starts = [entry["start_pc"] for entry in ordered if entry["start_pc"] > start]
        end = min(next_starts) if next_starts else code_length
        selected.extend(item for item in instructions
                        if isinstance(item.get("off"), int) and not isinstance(item.get("off"), bool)
                        and start <= item["off"] < end)
    return list({item.get("off"): item for item in selected}.values())


def find_frames(crash: dict, bytebr_docs: list[dict]) -> list[dict]:
    if not isinstance(crash, dict) or not isinstance(bytebr_docs, list):
        return []
    exceptions = crash.get("exceptions", [])
    if not isinstance(exceptions, list):
        return []

    out = []
    for exception in exceptions:
        if not isinstance(exception, dict):
            continue
        exception_type = exception.get("type")
        if not isinstance(exception_type, str):
            continue
        exception_name = exception_type.rsplit(".", 1)[-1]
        hints = OPCODE_HINTS.get(exception_name, ())
        frames = exception.get("frames", [])
        if not isinstance(frames, list):
            continue
        for frame in frames:
            if not isinstance(frame, dict):
                continue
            class_name, method_name = frame.get("class"), frame.get("method")
            if not isinstance(class_name, str) or not class_name or not isinstance(method_name, str) or not method_name:
                continue
            frame_line = frame.get("line")
            if not isinstance(frame_line, int) or isinstance(frame_line, bool):
                frame_line = None
            candidates = []
            for doc in bytebr_docs:
                if not isinstance(doc, dict):
                    continue
                types = doc.get("types", [])
                if not isinstance(types, list):
                    continue
                for typ in types:
                    if not isinstance(typ, dict) or typ.get("name", "").replace("/", ".") != class_name:
                        continue
                    methods = typ.get("methods", [])
                    if not isinstance(methods, list):
                        continue
                    for method in methods:
                        if not isinstance(method, dict) or method.get("name") != method_name:
                            continue
                        attributes = method.get("attributes", [])
                        attributes = attributes if isinstance(attributes, list) else []
                        code = next((a for a in attributes if isinstance(a, dict) and a.get("name") == "Code"), None)
                        if code is None:
                            continue
                        code_attributes = code.get("attributes", [])
                        code_attributes = code_attributes if isinstance(code_attributes, list) else []
                        lines = next((a.get("lines", []) for a in code_attributes
                                      if isinstance(a, dict) and a.get("name") == "LineNumberTable"), [])
                        if not isinstance(lines, list):
                            lines = []
                        if frame_line is not None and lines and not any(
                            isinstance(entry, dict) and entry.get("line") == frame_line for entry in lines
                        ):
                            continue
                        line_instructions = _instructions_for_source_line(code, frame_line)
                        matches = [item for item in line_instructions if item.get("op") in hints]
                        chosen = matches[0] if len(matches) == 1 else None
                        candidates.append((doc, typ, method, code, lines, matches, chosen))

            for doc, typ, method, code, lines, matches, chosen in candidates:
                confidence = "medium" if chosen and frame_line is not None else "low"
                limitations = [
                    "crash-time class fingerprint unavailable; uploaded class may differ",
                    "source-line mapping uses LineNumberTable ranges and does not prove causality",
                ]
                if frame_line is None:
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
                if not isinstance(location, dict):
                    location = {}
                original_hash = doc.get("original", {})
                original_hash = original_hash.get("sha256") if isinstance(original_hash, dict) else None
                if not isinstance(original_hash, str) or re.fullmatch(r"[0-9a-fA-F]{64}", original_hash) is None:
                    original_hash = "0" * 64
                raw_line = frame.get("raw_line_no")
                input_refs = [f"stacktrace:line {raw_line}"] if isinstance(raw_line, int) and not isinstance(raw_line, bool) and raw_line >= 0 else []
                typ_id, method_id = typ.get("id"), method.get("id")
                ref = f"{typ_id}.{method_id}" if typ_id is not None and method_id is not None else class_name + "." + method_name
                if chosen:
                    ref += f".code[{chosen['off']}]"
                record = {
                    "schema_version": "1.0.0",
                    "id": f"ev_loc_{len(out) + 1}",
                    "investigation_id": "inv_local",
                    "kind": "location",
                    "claim": f"{class_name}.{method_name} resolved to {method.get('descriptor')}"
                    + (f" at {chosen['op']}" if chosen else ""),
                    "source": "parser",
                    "module": {"name": "finder", "version": "0.2.0"},
                    "provenance": {
                        "artifact_sha256": original_hash,
                        "byteBr_ref": ref,
                        "offset": location.get("offset", "0x0"),
                        "length": location.get("length", 0),
                        "input_refs": input_refs,
                    },
                    "confidence": confidence,
                    "confidence_reason": (
                        "method mapping plus source-line instruction range and exception-family "
                        "opcode heuristic; not proof of causality"
                    ),
                    "supports": [],
                    "contradicts": [],
                    "limitations": limitations,
                    "created_at": datetime.now(timezone.utc).isoformat().replace("+00:00", "Z"),
                }
                out.append({"record": record, "validation_errors": validate_record(record)})
    return out
