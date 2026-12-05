from tracezero.report import build_report, build_tzpkg, render_html, render_markdown, verify_tzpkg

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


def test_package_contains_offline_verifier_and_separate_evidence_files():
    import json
    from io import BytesIO
    import zipfile

    report = build_report({"id": "inv-package", "created_at": "2026-01-01T00:00:00Z"}, [
        {"id": "ev-1", "claim": "Parsed class header", "source": "parser", "verified": True}
    ])
    package = build_tzpkg(report)
    with zipfile.ZipFile(BytesIO(package)) as archive:
        names = set(archive.namelist())
        assert "verify.py" in names\n        assert "report.md" in names
        assert "evidence/000001.json" in names
        manifest = json.loads(archive.read("manifest.json"))
        assert "package_hash" in manifest
        assert "report.json" in manifest["files"]
    result = verify_tzpkg(package)
    assert result["ok"] is True
    assert result["files_verified"] == 5


def test_package_verifier_rejects_unmanifested_file():
    from io import BytesIO
    import zipfile

    report = build_report({"id": "inv-extra"}, [])
    package = build_tzpkg(report)
    out = BytesIO()
    with zipfile.ZipFile(BytesIO(package)) as source, zipfile.ZipFile(out, "w") as target:
        for name in source.namelist():
            target.writestr(name, source.read(name))
        target.writestr("extra.txt", b"not covered by manifest")
    try:
        verify_tzpkg(out.getvalue())
    except ValueError as exc:
        assert "manifest/file set mismatch" in str(exc)
    else:
        raise AssertionError("unmanifested package member was accepted")


def test_report_never_promotes_model_hypothesis_to_verified():
    report = build_report({"id": "inv-hyp"}, [
        {"id": "parser-1", "claim": "Class parsed", "source": "parser", "verified": True},
        {"id": "hyp-1", "claim": "Possible cause", "source": "model_hypothesis",
         "verified": True, "supports": ["parser-1"]},
    ])
    assert [x["evidence_id"] for x in report["verified_findings"]] == ["parser-1"]
    assert [x["evidence_id"] for x in report["unverified_findings"]] == ["hyp-1"]


def test_markdown_report_escapes_untrusted_claims():
    report = build_report({"id": "md-1", "summary": "# summary"}, [
        {"id": "md-e1", "claim": "[click](javascript:alert(1))", "source": "parser", "verified": True}
    ])
    markdown = render_markdown(report)
    assert "\\[click\\]" in markdown
    assert "\\# summary" in markdown
