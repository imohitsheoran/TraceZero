from fastapi.testclient import TestClient
from tracezero.api import app

client = TestClient(app)

def test_health_reports_dynamic_execution_disabled():
    response = client.get("/health")
    assert response.status_code == 200
    assert response.json()["dynamic_execution"] is False

def test_report_json_html_and_package_endpoints():
    payload = {"investigation": {"id": "api-inv-1", "summary": "Synthetic integration"},
               "evidence": []}
    report = client.post("/v1/reports", json=payload)
    assert report.status_code == 200
    assert report.json()["reproduction"]["status"] == "not_run"

    html = client.post("/v1/reports/html", json=payload)
    assert html.status_code == 200
    assert "Content-Security-Policy" in html.headers
    assert "<h1>TraceZero investigation report</h1>" in html.text

    package = client.post("/v1/reports/package", json=payload)
    assert package.status_code == 200
    assert package.headers["content-type"].startswith("application/vnd.tracezero.tzpkg")
    verified = client.post("/v1/reports/verify-package",
                           files={"file": ("report.tzpkg", package.content, "application/octet-stream")})
    assert verified.status_code == 200
    assert verified.json()["ok"] is True

def test_report_api_rejects_invalid_evidence_shape():
    response = client.post("/v1/reports", json={"investigation": {}, "evidence": "not-an-array"})
    assert response.status_code == 422


def test_stacktrace_endpoint_supports_explicit_redaction():
    response = client.post(
        "/v1/inspect/stacktrace?redact=true",
        files={"file": ("crash.txt",
            b"java.lang.IllegalStateException: token=secret123\n\tat a.B.run(B.java:7)\n",
            "text/plain")},
    )
    assert response.status_code == 200
    payload = response.json()
    assert payload["redacted"] is True
    assert "secret123" not in str(payload["exceptions"])
    assert payload["exceptions"][0]["frames"][0]["line"] == 7

def test_jar_inspection_endpoint_parses_class_entries(tmp_path):
    import subprocess
    import zipfile

    source = tmp_path / "JarApiSample.java"
    source.write_text("public class JarApiSample { public int value() { return 3; } }", encoding="utf-8")
    subprocess.run(["javac", "-g", "-d", str(tmp_path), str(source)], check=True, capture_output=True)
    class_bytes = (tmp_path / "JarApiSample.class").read_bytes()
    jar_path = tmp_path / "sample.jar"
    with zipfile.ZipFile(jar_path, "w") as archive:
        archive.writestr("JarApiSample.class", class_bytes)
        archive.writestr("config.properties", "mode=test")

    response = client.post(
        "/v1/inspect/jar",
        files={"file": ("sample.jar", jar_path.read_bytes(), "application/java-archive")},
    )
    assert response.status_code == 200
    payload = response.json()
    assert payload["class_count"] == 1
    assert payload["resource_count"] == 1
    assert payload["classes"][0]["class_name"] == "JarApiSample"
    assert payload["classes"][0]["method_count"] >= 1

    encoded = client.post(
        "/v1/bytebr/jar",
        files={"file": ("sample.jar", jar_path.read_bytes(), "application/java-archive")},
    )
    assert encoded.status_code == 200
    verified = client.post(
        "/v1/bytebr/verify",
        files={"file": ("archive.ByteBr", encoded.content, "application/octet-stream")},
    )
    assert verified.status_code == 200
    assert verified.json()["ok"] is True
    restored = client.post(
        "/v1/bytebr/restore",
        files={"file": ("archive.ByteBr", encoded.content, "application/octet-stream")},
    )
    assert restored.status_code == 200
    assert restored.content == jar_path.read_bytes()


def test_jar_inspection_endpoint_rejects_zip_slip_paths():
    import io
    import zipfile

    data = io.BytesIO()
    with zipfile.ZipFile(data, "w") as archive:
        archive.writestr("../escape.class", b"not a class")
    response = client.post(
        "/v1/inspect/jar",
        files={"file": ("unsafe.jar", data.getvalue(), "application/java-archive")},
    )
    assert response.status_code == 422
    assert "unsafe JAR entry path" in response.text


def test_markdown_report_endpoint_returns_markdown():
    response = client.post("/v1/reports/markdown", json={
        "investigation": {"id": "api-md", "summary": "Markdown export"},
        "evidence": [],
    })
    assert response.status_code == 200
    assert response.headers["content-type"].startswith("text/markdown")
    assert "# TraceZero Investigation Report" in response.text

def test_bytebr_api_convert_verify_and_restore_round_trip(tmp_path):
    import hashlib
    import subprocess

    source = tmp_path / "ApiByteBr.java"
    source.write_text("public class ApiByteBr { public int value() { return 9; } }", encoding="utf-8")
    subprocess.run(["javac", "-g", "-d", str(tmp_path), str(source)], check=True, capture_output=True)
    original = (tmp_path / "ApiByteBr.class").read_bytes()

    converted = client.post(
        "/v1/bytebr/class",
        files={"file": ("ApiByteBr.class", original, "application/java-vm")},
    )
    assert converted.status_code == 200
    assert converted.headers["content-type"].startswith("application/vnd.tracezero.bytebr")

    verified = client.post(
        "/v1/bytebr/verify",
        files={"file": ("ApiByteBr.ByteBr", converted.content, "application/octet-stream")},
    )
    assert verified.status_code == 200
    assert verified.json()["ok"] is True
    assert verified.json()["original_sha256"] == hashlib.sha256(original).hexdigest()

    restored = client.post(
        "/v1/bytebr/restore",
        files={"file": ("ApiByteBr.ByteBr", converted.content, "application/octet-stream")},
    )
    assert restored.status_code == 200
    assert restored.content == original



def test_report_endpoint_rejects_oversized_json_body():
    from tracezero.api import MAX_REPORT_REQUEST_BYTES

    body = b'{"investigation":{},"evidence":[],"padding":"' + (
        b"x" * (MAX_REPORT_REQUEST_BYTES + 1)
    ) + b'"}'
    response = client.post(
        "/v1/reports",
        content=body,
        headers={"content-type": "application/json"},
    )
    assert response.status_code == 413


def test_api_responses_include_default_deny_security_headers():
    response = client.get("/health")
    assert response.status_code == 200
    assert response.headers["x-content-type-options"] == "nosniff"
    assert response.headers["x-frame-options"] == "DENY"
    assert response.headers["referrer-policy"] == "no-referrer"
    assert response.headers["cache-control"] == "no-store"
    assert response.headers["cross-origin-resource-policy"] == "same-origin"
    assert "default-src 'none'" in response.headers["content-security-policy"]


def test_report_html_keeps_its_narrow_inline_style_policy():
    response = client.post("/v1/reports/html", json={
        "investigation": {"id": "api-csp", "summary": "CSP regression"},
        "evidence": [],
    })
    assert response.status_code == 200
    policy = response.headers["content-security-policy"]
    assert "style-src 'unsafe-inline'" in policy
    assert "frame-ancestors 'none'" in policy
    assert response.headers["x-content-type-options"] == "nosniff"


def test_api_key_gate_requires_configured_key(monkeypatch):
    monkeypatch.setenv("TRACEZERO_ENV", "production")
    monkeypatch.setenv("TRACEZERO_API_KEY", "test-secret-key")

    missing = client.post("/v1/reports", json={"investigation": {}, "evidence": []})
    assert missing.status_code == 401
    assert missing.headers["www-authenticate"] == "ApiKey"

    invalid = client.post(
        "/v1/reports",
        json={"investigation": {}, "evidence": []},
        headers={"X-TraceZero-API-Key": "wrong-key"},
    )
    assert invalid.status_code == 401

    accepted = client.post(
        "/v1/reports",
        json={"investigation": {}, "evidence": []},
        headers={"X-TraceZero-API-Key": "test-secret-key"},
    )
    assert accepted.status_code == 200


def test_production_fails_closed_without_api_key(monkeypatch):
    monkeypatch.setenv("TRACEZERO_ENV", "production")
    monkeypatch.delenv("TRACEZERO_API_KEY", raising=False)

    response = client.post("/v1/reports", json={"investigation": {}, "evidence": []})
    assert response.status_code == 503
    assert response.json()["detail"] == "API authentication is not configured"

    # Health probes remain available so deployment orchestrators can report status.
    assert client.get("/health").status_code == 200


def test_development_mode_remains_usable_without_api_key(monkeypatch):
    monkeypatch.setenv("TRACEZERO_ENV", "development")
    monkeypatch.delenv("TRACEZERO_API_KEY", raising=False)

    response = client.post("/v1/reports", json={"investigation": {}, "evidence": []})
    assert response.status_code == 200
