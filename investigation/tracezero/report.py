from __future__ import annotations

import hashlib
import html
import json
import re
import stat
import zipfile
from io import BytesIO
from pathlib import PurePosixPath
from typing import Any

MAX_PACKAGE_BYTES = 64 * 1024 * 1024
MAX_PACKAGE_FILES = 20_000
MAX_MEMBER_BYTES = 32 * 1024 * 1024
VERIFY_SCRIPT = b"""#!/usr/bin/env python3
import hashlib, json, pathlib, sys, zipfile
p = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else 'investigation.tzpkg')
with zipfile.ZipFile(p) as z:
    names = z.namelist()
    if len(names) != len(set(names)):
        raise SystemExit('FAIL: duplicate paths')
    if len(names) > 20000:
        raise SystemExit('FAIL: too many files')
    for name in names:
        q = pathlib.PurePosixPath(name)
        if q.is_absolute() or '..' in q.parts or '\\\\' in name:
            raise SystemExit('FAIL: unsafe path')
    m = json.loads(z.read('manifest.json'))
    if m.get('format') != 'TZPKG/1':
        raise SystemExit('FAIL: unsupported format')
    files = m.get('files')
    if not isinstance(files, dict) or set(names) != set(files) | {'manifest.json'}:
        raise SystemExit('FAIL: manifest/file set mismatch')
    for name, expected in files.items():
        data = z.read(name)
        if hashlib.sha256(data).hexdigest() != expected:
            raise SystemExit('FAIL: ' + name)
    digest = hashlib.sha256(json.dumps(files, sort_keys=True, separators=(',', ':')).encode()).hexdigest()
    if digest != m.get('package_hash'):
        raise SystemExit('FAIL: package hash')
print('OK: verified', len(files), 'files')
"""

def canonical_json(value: Any) -> bytes:
    return json.dumps(value, ensure_ascii=False, sort_keys=True, separators=(",", ":"), allow_nan=False).encode("utf-8")

def build_report(investigation: dict[str, Any], evidence: list[dict[str, Any]]) -> dict[str, Any]:
    by_id = {item.get("id"): item for item in evidence if isinstance(item, dict) and isinstance(item.get("id"), str)}
    verified, hypotheses = [], []
    for item in evidence:
        if not isinstance(item, dict):
            continue
        entry = {"evidence_id": item.get("id"), "claim": item.get("claim", ""),
                 "source": item.get("source", "unknown"), "confidence": item.get("confidence", "low"),
                 "confidence_reason": item.get("confidence_reason", ""),
                 "limitations": item.get("limitations", [])}
        is_verified = item.get("verified") is True and item.get("source") != "model_hypothesis"
        if item.get("source") == "model_hypothesis":
            supports = [by_id.get(ref) for ref in item.get("supports", []) if isinstance(ref, str)]
            is_verified = is_verified and any(
                supporting and supporting.get("source") in {"parser", "experiment"}
                for supporting in supports
            )
        (verified if is_verified else hypotheses).append(entry)
    return {
        "record_type": "report", "schema_version": "1.0.0",
        "id": investigation.get("report_id", investigation.get("id", "report")),
        "investigation_id": investigation.get("id", "unknown"),
        "created_at": investigation.get("created_at", "1970-01-01T00:00:00Z"),
        "summary": investigation.get("summary", "Investigation evidence summary"),
        "status": investigation.get("status", "incomplete"),
        "verified_findings": verified, "unverified_findings": hypotheses,
        "evidence": evidence, "evidence_ids": sorted(by_id),
        "limitations": list(investigation.get("limitations", [])),
        "crash_details": investigation.get("crash_details", {}),
        "location": investigation.get("location", []),
        "root_cause_candidates": investigation.get("root_cause_candidates", []),
        "reproduction": investigation.get("reproduction", {
            "status": "not_run", "reason": "Dynamic execution is disabled in Phase 1."
        }),
        "input_hashes": investigation.get("input_hashes", []),
        "module_versions": investigation.get("module_versions", {}),
        "timeline": investigation.get("timeline", [])
    }

def render_html(report: dict[str, Any]) -> str:
    esc = html.escape
    sections = []
    for title, key in (("Verified findings", "verified_findings"),
                       ("Unverified findings / hypotheses", "unverified_findings")):
        rows = "".join(
            f"<li><strong>{esc(str(x.get('claim', '')))}</strong><p><small>Evidence: "
            f"{esc(str(x.get('evidence_id', '')))} · {esc(str(x.get('source', '')))} · "
            f"confidence: {esc(str(x.get('confidence', 'low')))} — "
            f"{esc(str(x.get('confidence_reason', '')))}</small></p></li>"
            for x in report.get(key, [])
        )
        sections.append(f"<section><h2>{title}</h2><ul>{rows or '<li>None recorded</li>'}</ul></section>")
    limits = "".join(f"<li>{esc(str(x))}</li>" for x in report.get("limitations", []))
    return ("<!doctype html><html lang='en'><meta charset='utf-8'>"
            "<meta name='viewport' content='width=device-width'><title>TraceZero report</title>"
            "<body><main><h1>TraceZero investigation report</h1><p>"
            + esc(str(report.get("summary", ""))) + "</p><p><b>Status:</b> "
            + esc(str(report.get("status", ""))) + "</p>"
            + "".join(sections) + "<section><h2>Limitations / missing information</h2><ul>"
            + (limits or "<li>None recorded</li>") + "</ul></section>"
            + "<section><h2>Reproduction</h2><p>"
            + esc(str(report.get("reproduction", {}).get("status", "not_run")))
            + " — " + esc(str(report.get("reproduction", {}).get("reason", "Not performed")))
            + "</p></section></main></body></html>")

def _safe_member(name: str) -> bool:
    path = PurePosixPath(name)
    return bool(name) and not path.is_absolute() and ".." not in path.parts and "\\\\" not in name and not name.startswith("/")

def render_markdown(report: dict[str, Any]) -> str:
    def escape(value: Any) -> str:
        text = str(value).replace("\\", "\\\\")
        for char in ("*", "_", "{", "}", "[", "]", "(", ")", "#", "+", "-", ".", "!", "|", "<", ">"):
            text = text.replace(char, "\\" + char)
        return text.replace("\r", "").replace("\n", " ")

    lines = [
        "# TraceZero Investigation Report",
        "",
        f"**Investigation:** {escape(report.get('investigation_id', 'unknown'))}",
        f"**Status:** {escape(report.get('status', 'incomplete'))}",
        f"**Created:** {escape(report.get('created_at', 'unknown'))}",
        "",
        "## Summary",
        "",
        escape(report.get("summary", "")),
        "",
    ]
    for heading, key in (("Verified findings", "verified_findings"),
                         ("Unverified findings / hypotheses", "unverified_findings")):
        lines.extend((f"## {heading}", ""))
        records = report.get(key, [])
        if not records:
            lines.extend(("_None recorded._", ""))
            continue
        for item in records:
            lines.append(f"- **{escape(item.get('claim', ''))}**")
            lines.append(
                f"  - Evidence ID: {escape(item.get('evidence_id', ''))}; "
                f"source: {escape(item.get('source', 'unknown'))}; "
                f"confidence: {escape(item.get('confidence', 'low'))}"
            )
        lines.append("")
    lines.extend(("## Limitations", ""))
    limitations = report.get("limitations", [])
    lines.extend([f"- {escape(item)}" for item in limitations] or ["_None recorded._"])
    reproduction = report.get("reproduction", {})
    lines.extend(("", "## Reproduction", "",
                  f"**Status:** {escape(reproduction.get('status', 'not_run'))}",
                  escape(reproduction.get('reason', 'Not performed')), ""))
    return "\n".join(lines)


def build_tzpkg(report: dict[str, Any]) -> bytes:
    files: dict[str, bytes] = {
        "report.json": canonical_json(report),
        "report.html": render_html(report).encode("utf-8"),
        "report.md": render_markdown(report).encode("utf-8"),
        "verify.py": VERIFY_SCRIPT,
    }
    for index, record in enumerate(report.get("evidence", []), 1):
        if isinstance(record, dict):
            files[f"evidence/{index:06d}.json"] = canonical_json(record)
    if len(files) > MAX_PACKAGE_FILES:
        raise ValueError("too many package files")
    file_hashes = {name: hashlib.sha256(data).hexdigest() for name, data in sorted(files.items())}
    manifest = {
        "format": "TZPKG/1", "investigation_id": report.get("investigation_id"),
        "module_versions": report.get("module_versions", {}),
        "input_hashes": report.get("input_hashes", []),
        "files": file_hashes,
        "package_hash": hashlib.sha256(canonical_json(file_hashes)).hexdigest()
    }
    files["manifest.json"] = canonical_json(manifest)
    out = BytesIO()
    with zipfile.ZipFile(out, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for name, data in sorted(files.items()):
            if not _safe_member(name) or len(data) > MAX_MEMBER_BYTES:
                raise ValueError(f"unsafe or oversized package member: {name}")
            info = zipfile.ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = (stat.S_IFREG | 0o600) << 16
            archive.writestr(info, data)
    result = out.getvalue()
    if len(result) > MAX_PACKAGE_BYTES:
        raise ValueError("evidence package exceeds size limit")
    return result

def verify_tzpkg(data: bytes) -> dict[str, Any]:
    if len(data) > MAX_PACKAGE_BYTES:
        raise ValueError("package exceeds size limit")
    try:
        with zipfile.ZipFile(BytesIO(data)) as archive:
            entries = archive.infolist()
            names = [entry.filename for entry in entries]
            if len(names) > MAX_PACKAGE_FILES or len(names) != len(set(names)):
                raise ValueError("too many or duplicate package paths")
            if any(not _safe_member(name) for name in names):
                raise ValueError("unsafe package path")
            for entry in entries:
                if entry.file_size > MAX_MEMBER_BYTES or entry.file_size > max(1, entry.compress_size) * 200:
                    raise ValueError(f"package member exceeds safety limits: {entry.filename}")
                mode = entry.external_attr >> 16
                file_type = stat.S_IFMT(mode)
                if file_type not in (0, stat.S_IFREG):
                    raise ValueError(f"non-regular package member: {entry.filename}")
            if "manifest.json" not in names:
                raise ValueError("manifest.json missing")
            manifest = json.loads(archive.read("manifest.json"))
            if manifest.get("format") != "TZPKG/1":
                raise ValueError("unsupported package format")
            file_hashes = manifest.get("files")
            if not isinstance(file_hashes, dict) or set(names) != set(file_hashes) | {"manifest.json"}:
                raise ValueError("manifest/file set mismatch")
            for name, expected in file_hashes.items():
                if not _safe_member(name) or not isinstance(expected, str) or not re.fullmatch(r"[a-f0-9]{64}", expected):
                    raise ValueError(f"invalid manifest entry: {name}")
                if hashlib.sha256(archive.read(name)).hexdigest() != expected:
                    raise ValueError(f"integrity check failed: {name}")
            package_hash = hashlib.sha256(canonical_json(file_hashes)).hexdigest()
            if package_hash != manifest.get("package_hash"):
                raise ValueError("package hash mismatch")
            return {"ok": True, "files_verified": len(file_hashes), "package_hash": package_hash}
    except zipfile.BadZipFile as exc:
        raise ValueError("invalid ZIP package") from exc
