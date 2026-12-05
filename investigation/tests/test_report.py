from tracezero.report import build_report, build_tzpkg, render_html, verify_tzpkg

def test_report_separates_verified_findings_from_hypotheses():
    report = build_report({"id": "inv-1", "summary": "Synthetic test"}, [
        {"id": "e1", "claim": "Class header parsed", "source": "parser", "verified": True},
        {"id": "e2", "claim": "Possible null dereference", "source": "model_hypothesis", "verified": False},
    ])
    assert [x["evidence_id"] for x in report["verified_findings"]] == ["e1"]
    assert [x["evidence_id"] for x in report["unverified_findings"]] == ["e2"]
    assert report["reproduction"]["status"] == "not_run"

def test_tzpkg_verifies_and_detects_tampering():
    report = build_report({"id": "inv-2"}, [])
    package = build_tzpkg(report)
    assert verify_tzpkg(package)["ok"] is True
    from io import BytesIO
    import zipfile
    out = BytesIO()
    with zipfile.ZipFile(BytesIO(package)) as src, zipfile.ZipFile(out, "w") as dst:
        for name in src.namelist():
            payload = src.read(name)
            if name == "report.html":
                payload += b"tampered"
            dst.writestr(name, payload)
    try:
        verify_tzpkg(out.getvalue())
    except ValueError as exc:
        assert "integrity" in str(exc)
    else:
        raise AssertionError("tampered package was accepted")

def test_html_escapes_untrusted_claims():
    report = build_report({"id": "inv-3"}, [{"id": "e1", "claim": "<script>alert(1)</script>", "source": "parser"}])
    assert "<script>" not in render_html(report)
