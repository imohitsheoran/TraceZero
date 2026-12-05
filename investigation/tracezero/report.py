from __future__ import annotations

import hashlib
import html
import json
import zipfile
from datetime import datetime, timezone
from pathlib import Path
from typing import Any
from io import BytesIO

def canonical_json(value: Any) -> bytes:
    return json.dumps(value, ensure_ascii=False, sort_keys=True, separators=(",", ":"), allow_nan=False).encode("utf-8")

def build_report(investigation: dict[str, Any], evidence: list[dict[str, Any]]) -> dict[str, Any]:
    by_id = {item.get("id"): item for item in evidence if isinstance(item, dict)}
    verified, hypotheses = [], []
    for item in evidence:
        if not isinstance(item, dict):
            continue
        entry = {"evidence_id": item.get("id"), "claim": item.get("claim", ""),
                 "source": item.get("source", "unknown"), "confidence": item.get("confidence", "low"),
                 "confidence_reason": item.get("confidence_reason", ""),
                 "limitations": item.get("limitations", [])}
        if item.get("verified") is True and item.get("source") != "model_hypothesis":
            verified.append(entry)
        else:
            hypotheses.append(entry)
    return {
        "record_type": "report", "schema_version": "1.0.0",
        "id": investigation.get("report_id", investigation.get("id", "report")),
        "investigation_id": investigation.get("id"),
        "created_at": investigation.get("created_at", datetime.now(timezone.utc).isoformat()),
        "summary": investigation.get("summary", "Investigation evidence summary"),
        "status": investigation.get("status", "incomplete"),
        "verified_findings": verified, "unverified_findings": hypotheses,
        "evidence": evidence, "evidence_ids": sorted(by_id),
        "limitations": list(investigation.get("limitations", [])),
        "reproduction": {"status": "not_run", "reason": "Dynamic execution is disabled in this release."},
        "input_hashes": investigation.get("input_hashes", []),
        "module_versions": investigation.get("module_versions", {})
    }

def render_html(report: dict[str, Any]) -> str:
    esc = html.escape
    sections = []
    for title, key in (("Verified findings", "verified_findings"), ("Unverified findings / hypotheses", "unverified_findings")):
        rows = "".join(f"<li><strong>{esc(str(x.get('claim','')))}</strong><br><small>Evidence: {esc(str(x.get('evidence_id','')))} · {esc(str(x.get('source','')))} · confidence: {esc(str(x.get('confidence','low')))}</small></li>" for x in report.get(key, []))
        sections.append(f"<section><h2>{title}</h2><ul>{rows or '<li>None recorded</li>'}</ul></section>")
    limits = "".join(f"<li>{esc(str(x))}</li>" for x in report.get("limitations", []))
    return "<!doctype html><html lang='en'><meta charset='utf-8'><meta name='viewport' content='width=device-width'><title>TraceZero report</title><body><main><h1>TraceZero investigation report</h1><p>" + esc(str(report.get("summary", ""))) + "</p><p><b>Status:</b> " + esc(str(report.get("status", ""))) + "</p>" + "".join(sections) + "<section><h2>Limitations</h2><ul>" + (limits or "<li>None recorded</li>") + "</ul></section><section><h2>Reproduction</h2><p>Not run — dynamic execution is disabled.</p></section></main></body></html>"

def build_tzpkg(report: dict[str, Any]) -> bytes:
    files = {"report.json": canonical_json(report), "report.html": render_html(report).encode("utf-8")}
    manifest = {"format": "TZPKG/1", "files": {name: hashlib.sha256(data).hexdigest() for name, data in sorted(files.items())}}
    files["manifest.json"] = canonical_json(manifest)
    out = BytesIO()
    with zipfile.ZipFile(out, "w", compression=zipfile.ZIP_DEFLATED) as archive:
        for name, data in sorted(files.items()):
            info = zipfile.ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o600 << 16
            archive.writestr(info, data)
    return out.getvalue()

def verify_tzpkg(data: bytes) -> dict[str, Any]:
    from io import BytesIO
    with zipfile.ZipFile(BytesIO(data)) as archive:
        names = archive.namelist()
        if len(names) != len(set(names)) or any(name.startswith("/") or ".." in Path(name).parts for name in names):
            raise ValueError("unsafe or duplicate package path")
        manifest = json.loads(archive.read("manifest.json"))
        if manifest.get("format") != "TZPKG/1":
            raise ValueError("unsupported package format")
        for name, expected in manifest.get("files", {}).items():
            if name not in names or hashlib.sha256(archive.read(name)).hexdigest() != expected:
                raise ValueError(f"integrity check failed: {name}")
        return {"ok": True, "files_verified": len(manifest.get("files", {}))}
