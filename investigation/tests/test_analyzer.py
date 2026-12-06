from tracezero.analyzer import analyze


def test_analyzer_links_only_frames_from_the_matching_exception():
    crash = {
        "artifact_sha256": "a" * 64,
        "exceptions": [
            {"type": "java.lang.NullPointerException", "raw_line_no": 1,
             "frames": [{"class": "app.A", "method": "run", "raw_line_no": 2}]},
            {"type": "java.lang.ArithmeticException", "raw_line_no": 8,
             "frames": [{"class": "app.B", "method": "divide", "raw_line_no": 9}]},
        ],
    }
    locations = [{
        "record": {"id": "loc-a", "claim": "app.A.run resolved to ()V",
                   "contradicts": ["ev-counterexample"]},
    }]
    candidates = analyze(crash, locations)
    assert candidates[0]["supports"] == ["loc-a"]
    assert candidates[0]["contradicts"] == ["ev-counterexample"]
    assert candidates[1]["supports"] == []
    assert "stacktrace:line 2" in candidates[0]["provenance"]["input_refs"]


def test_analyzer_reports_repeated_stackoverflow_frames_as_a_signal_not_proof():
    crash = {
        "artifact_sha256": "b" * 64,
        "exceptions": [{
            "type": "java.lang.StackOverflowError",
            "raw_line_no": 1,
            "frames": [
                {"class": "app.Recursive", "method": "visit", "raw_line_no": 2},
                {"class": "app.Recursive", "method": "visit", "raw_line_no": 3},
                {"class": "app.Recursive", "method": "visit", "raw_line_no": 4},
            ],
        }],
    }
    candidate = analyze(crash, [])[0]
    assert "app.Recursive.visit observed 3 times" in candidate["claim"]
    assert candidate["confidence"] == "low"
    assert candidate["verified"] is False
    assert any("not a proven call cycle" in item for item in candidate["limitations"])


def test_analyzer_covers_class_loading_native_and_verification_failures():
    crash = {"exceptions": [
        {"type": "java.lang.NoClassDefFoundError", "frames": []},
        {"type": "java.lang.UnsatisfiedLinkError", "frames": []},
        {"type": "java.lang.VerifyError", "frames": []},
        {"type": "java.lang.ExceptionInInitializerError", "frames": []},
    ]}
    candidates = analyze(crash, [])
    assert len(candidates) == 4
    assert all(item["confidence"] == "low" and item["verified"] is False for item in candidates)
    assert "class-loader" in candidates[0]["claim"]
    assert "Native library" in candidates[1]["claim"]
    assert "bytecode verification" in candidates[2]["claim"]
    assert "initialization" in candidates[3]["claim"]


def test_analyzer_covers_array_store_and_linkage_subclasses():
    crash = {"exceptions": [
        {"type": "java.lang.ArrayStoreException", "frames": []},
        {"type": "java.lang.NoSuchMethodError", "frames": []},
        {"type": "java.lang.BootstrapMethodError", "frames": []},
    ]}
    candidates = analyze(crash, [])
    assert len(candidates) == 3
    assert "array store" in candidates[0]["claim"]
    assert "Runtime linkage" in candidates[1]["claim"]
    assert "Runtime linkage" in candidates[2]["claim"]
    assert all(item["confidence"] == "low" for item in candidates)


def test_analyzer_does_not_link_partial_class_or_method_names():
    crash = {"exceptions": [{
        "type": "java.lang.NullPointerException",
        "frames": [
            {"class": "app.A", "method": "run", "raw_line_no": 0},
            {"class": "app.B", "method": "", "raw_line_no": 7},
        ],
    }]}
    locations = [
        {"id": "partial-class", "claim": "app.AB.run resolved to ()V"},
        {"id": "partial-method", "claim": "app.B.runtime resolved to ()V"},
        {"id": "valid", "claim": "app.A.run resolved to ()V"},
    ]
    candidate = analyze(crash, locations)[0]
    assert candidate["supports"] == ["valid"]
    assert "stacktrace:line 0" in candidate["provenance"]["input_refs"]



def test_analyzer_skips_malformed_exception_and_location_records():
    crash = {
        "artifact_sha256": "not-a-sha",
        "exceptions": [
            None,
            {"type": None, "frames": []},
            {"type": "java.lang.NullPointerException", "frames": "not-a-list",
             "raw_line_no": "unknown"},
        ],
    }
    locations = [
        None,
        {"record": None},
        {"id": "bad", "claim": 42},
        {"id": "valid", "claim": "app.Safe.run resolved to ()V"},
    ]
    candidates = analyze(crash, locations)
    assert len(candidates) == 1
    assert candidates[0]["supports"] == []
    assert candidates[0]["provenance"]["artifact_sha256"] == "0" * 64
    assert candidates[0]["provenance"]["input_refs"] == ["crash:NullPointerException"]


def test_analyzer_rejects_invalid_container_shapes_without_raising():
    assert analyze(None, []) == []
    assert analyze({"exceptions": "not-a-list"}, []) == []
    assert analyze({"exceptions": [{"type": "java.lang.NullPointerException"}]}, None)[0]["supports"] == []


def test_analyzer_ignores_invalid_line_numbers_and_boolean_values():
    crash = {"exceptions": [{
        "type": "java.lang.NullPointerException",
        "raw_line_no": True,
        "frames": [{"class": "app.A", "method": "run", "raw_line_no": -1},
                   {"class": "app.B", "method": "run", "raw_line_no": 0}],
    }]}
    refs = analyze(crash, [])[0]["provenance"]["input_refs"]
    assert refs == ["crash:NullPointerException", "stacktrace:line 0"]
