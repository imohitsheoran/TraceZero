from tracezero.crash import parse_stacktrace


def test_stacktrace_preserves_suppressed_and_nested_cause_relationships():
    trace = parse_stacktrace(
        'Exception in thread "main" java.lang.RuntimeException: root\\n'
        '\\tat app.A.run(A.java:1)\\n'
        'Suppressed: java.io.IOException: close failed\\n'
        '\\tat app.A.close(A.java:2)\\n'
        'Caused by: java.lang.IllegalStateException: state\\n'
        '\\tat app.A.inner(A.java:3)\\n'
        'Caused by: java.lang.NullPointerException: null\\n'
        '\\tat app.A.deep(A.java:4)\\n'
    )
    root, suppressed, cause, nested = trace["exceptions"]
    assert trace["thread"]["name"] == "main"
    assert root["suppressed"] == [1]
    assert suppressed["parent_exception_index"] == 0
    assert root["caused_by"] == 2
    assert cause["parent_exception_index"] == 0
    assert cause["caused_by"] == 3
    assert nested["parent_exception_index"] == 2
    assert nested["frames"][0]["line"] == 4


def test_stacktrace_redaction_does_not_change_artifact_fingerprint():
    raw = 'java.lang.IllegalArgumentException: token=secret-value\\n'
    normal = parse_stacktrace(raw)
    redacted = parse_stacktrace(raw, redact=True)
    assert normal["artifact_sha256"] == redacted["artifact_sha256"]
    assert redacted["redacted"] is True
    assert "secret-value" not in str(redacted["exceptions"])
