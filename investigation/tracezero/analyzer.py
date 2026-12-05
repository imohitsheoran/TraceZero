from __future__ import annotations

from collections import Counter
import re

RULES = {
    "TZ-NPE-001": {
        "exceptions": {"NullPointerException"},
        "description": "Possible null dereference at a reference-consuming instruction.",
    },
    "TZ-BOUNDS-001": {
        "exceptions": {"ArrayIndexOutOfBoundsException", "IndexOutOfBoundsException"},
        "description": "Possible invalid array index at an array access.",
    },
    "TZ-ARITH-001": {
        "exceptions": {"ArithmeticException"},
        "description": "Possible zero divisor at integer divide/remainder.",
    },
    "TZ-CAST-001": {
        "exceptions": {"ClassCastException"},
        "description": "Possible runtime type mismatch at a checkcast instruction.",
    },
    "TZ-STACK-001": {
        "exceptions": {"StackOverflowError"},
        "description": "Repeated stack frames may indicate a recursive call cycle.",
    },
    "TZ-OOM-001": {
        "exceptions": {"OutOfMemoryError"},
        "description": "Crash indicates memory exhaustion; allocation-site attribution is not established.",
    },
    "TZ-CLASS-001": {
        "exceptions": {"NoClassDefFoundError", "ClassNotFoundException"},
        "description": "Class resolution failed; runtime classpath or class-loader state may be incomplete.",
    },
    "TZ-NATIVE-001": {
        "exceptions": {"UnsatisfiedLinkError"},
        "description": "Native library or symbol resolution failed; ABI and library compatibility require inspection.",
    },
    "TZ-MONITOR-001": {
        "exceptions": {"IllegalMonitorStateException"},
        "description": "A monitor operation may have occurred without the required ownership state.",
    },
    "TZ-ARRAY-STORE-001": {
        "exceptions": {"ArrayStoreException"},
        "description": "An array store may have supplied a value incompatible with the array component type.",
    },
    "TZ-VERIFY-001": {
        "exceptions": {"VerifyError"},
        "description": "JVM bytecode verification rejected a class; class-version and bytecode consistency need inspection.",
    },
    "TZ-INIT-001": {
        "exceptions": {"ExceptionInInitializerError"},
        "description": "Class initialization failed; inspect the linked underlying exception for the triggering operation.",
    },
    "TZ-LINKAGE-001": {
        "exceptions": {"LinkageError", "NoSuchMethodError", "NoSuchFieldError", "AbstractMethodError", "IncompatibleClassChangeError", "BootstrapMethodError"},
        "description": "Runtime linkage failed; binary compatibility, duplicate classes, or loader constraints may be involved.",
    },
}


def _claim_mentions_frame(claim: str, frame: dict) -> bool:
    class_name = frame.get("class")
    method_name = frame.get("method")
    if not isinstance(class_name, str) or not class_name:
        return False
    if not isinstance(method_name, str) or not method_name:
        return False
    qualified_name = re.escape(f"{class_name}.{method_name}")
    return re.search(rf"(?<![\w$]){qualified_name}(?![\w$])", claim) is not None


def _matching_location_records(frames: list[dict], locations: list[dict]) -> list[dict]:
    matches = []
    for item in locations:
        record = item.get("record", item)
        claim = record.get("claim", "")
        if (
            record.get("id")
            and isinstance(claim, str)
            and any(_claim_mentions_frame(claim, frame) for frame in frames)
        ):
            matches.append(record)
    return matches


def analyze(crash: dict, locations: list[dict]) -> list[dict]:
    results = []
    for idx, exception in enumerate(crash.get("exceptions", []), 1):
        exception_type = exception.get("type", "").rsplit(".", 1)[-1]
        found = next(
            ((rule_id, rule) for rule_id, rule in RULES.items()
             if exception_type in rule["exceptions"]),
            None,
        )
        if not found:
            continue

        rule_id, rule = found
        frames = exception.get("frames", [])
        related = _matching_location_records(frames, locations)
        support_ids = sorted({record["id"] for record in related})
        contradiction_ids = sorted({
            evidence_id
            for record in related
            for evidence_id in record.get("contradicts", [])
            if isinstance(evidence_id, str)
        })
        limitations = [
            "Static, path-insensitive candidate only; no dynamic reproduction was performed.",
            "Instruction-level stack/local data-flow and caller analysis are incomplete.",
            "Exception type alone does not establish the root cause.",
        ]
        claim = rule["description"]
        if exception_type == "StackOverflowError":
            counts = Counter(
                (frame.get("class"), frame.get("method"))
                for frame in frames
                if frame.get("class") and frame.get("method")
            )
            repeated = [(name, count) for name, count in counts.items() if count > 1]
            if repeated:
                name, count = max(repeated, key=lambda item: item[1])
                claim = (
                    f"StackOverflowError with repeated frame {name[0]}.{name[1]} "
                    f"observed {count} times; recursive causality is not proven."
                )
                limitations.append(
                    "Repeated frames indicate a possible recursion pattern, not a proven call cycle."
                )
            else:
                limitations.append("No repeated class/method frame was identified in the captured trace.")
        if exception_type == "OutOfMemoryError":
            limitations.append("Allocation-size and heap-state evidence is unavailable.")
        if contradiction_ids:
            limitations.append("One or more linked location records contain contradictory evidence.")

        input_refs = [f"crash:{exception_type}"]
        if exception.get("raw_line_no") is not None:
            input_refs.append(f"stacktrace:line {exception['raw_line_no']}")
        input_refs.extend(
            f"stacktrace:line {frame['raw_line_no']}"
            for frame in frames if frame.get("raw_line_no") is not None
        )
        results.append({
            "schema_version": "1.0.0",
            "id": f"ev_candidate_{idx}",
            "investigation_id": "inv_local",
            "kind": "root_cause_candidate",
            "claim": claim,
            "source": "analyzer",
            "module": {"name": rule_id, "version": "0.2.0"},
            "provenance": {
                "artifact_sha256": crash.get("artifact_sha256") or "0" * 64,
                "input_refs": input_refs,
            },
            "confidence": "low",
            "confidence_reason": (
                "Exception family matched a documented static rule; linked location evidence "
                "can narrow the search but does not prove causality."
            ),
            "supports": support_ids,
            "contradicts": contradiction_ids,
            "limitations": limitations,
            "created_at": "2026-12-05T00:00:00Z",
            "verified": False,
        })
    return results
