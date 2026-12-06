from tracezero.crash import parse_stacktrace


def test_stacktrace_preserves_suppressed_and_nested_cause_relationships():
    trace = parse_stacktrace(
        'Exception in thread "main" java.lang.RuntimeException: root\n'
        '\tat app.A.run(A.java:1)\n'
        'Suppressed: java.io.IOException: close failed\n'
        '\tat app.A.close(A.java:2)\n'
        'Caused by: java.lang.IllegalStateException: state\n'
        '\tat app.A.inner(A.java:3)\n'
        'Caused by: java.lang.NullPointerException: null\n'
        '\tat app.A.deep(A.java:4)\n'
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
    raw = 'java.lang.IllegalArgumentException: token=secret-value\n'
    normal = parse_stacktrace(raw)
    redacted = parse_stacktrace(raw, redact=True)
    assert normal["artifact_sha256"] == redacted["artifact_sha256"]
    assert redacted["redacted"] is True
    assert "secret-value" not in str(redacted["exceptions"])


def test_thread_dump_extracts_thread_metadata_locks_and_deadlock():
    from tracezero.crash import parse_thread_dump

    text = (
        '"main" #1 daemon prio=5 os_prio=0 tid=0x0001 nid=0x10 waiting on condition\n'
        '   java.lang.Thread.State: BLOCKED (on object monitor)\n'
        '   at app.A.run(A.java:10)\n'
        '   - waiting to lock <0x123> (a java.lang.Object)\n'
        '   - locked <0x456> (a java.lang.Object)\n'
        '"worker" #2 prio=6 os_prio=1 tid=0x0002 nid=0x20 runnable\n'
        '   java.lang.Thread.State: RUNNABLE\n'
        '   at app.B.work(B.java:22)\n'
        'Found one Java-level deadlock:\n'
        '=============================\n'
        'main waits for worker\n'
    )
    parsed = parse_thread_dump(text)
    assert parsed["deadlock_detected"] is True
    assert "main waits for worker" in parsed["deadlock_report"]
    main, worker = parsed["threads"]
    assert main["name"] == "main" and main["daemon"] is True
    assert main["priority"] == 5 and main["tid"] == "0x0001"
    assert main["state"].startswith("BLOCKED")
    assert main["locks"][0]["kind"] == "waiting to lock"
    assert main["locks"][1]["kind"] == "locked"
    assert main["parsed_frames"][0]["line"] == 10
    assert worker["state"] == "RUNNABLE"


def test_hs_err_extracts_signal_process_and_java_native_frames():
    from tracezero.crash import parse_hs_err

    text = (
        "# SIGSEGV (0xb) at pc=0x1234, pid=123, tid=456\n"
        "# JRE version: OpenJDK 21\n"
        "# Java VM: OpenJDK 64-Bit Server VM\n"
        "# Problematic frame:\n"
        "# C [libjvm.so+0x1]\n"
        'Current thread (0xabc): JavaThread "main" [_thread_in_Java, id=456]\n'
        "Native frames:\n"
        "C [libjvm.so+0x1]\n"
        "\n"
        "Java frames:\n"
        "j app.Main.run()V+0\n"
        "\n"
    )
    parsed = parse_hs_err(text)
    assert parsed["signal"] == {"name": "SIGSEGV", "code": "0xb"}
    assert parsed["pid"] == 123 and parsed["tid"] == "456"
    assert parsed["thread"]["current_name"] == "main"
    assert parsed["native_frames"] == ["C [libjvm.so+0x1]"]
    assert parsed["java_frames"] == ["j app.Main.run()V+0"]
