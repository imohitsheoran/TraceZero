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
            b"java.lang.IllegalStateException: token=secret123\\n\\tat a.B.run(B.java:7)\\n",
            "text/plain")},
    )
    assert response.status_code == 200
    payload = response.json()
    assert payload["redacted"] is True
    assert "secret123" not in str(payload["exceptions"])
    assert payload["exceptions"][0]["frames"][0]["line"] == 7
