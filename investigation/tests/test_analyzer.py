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
