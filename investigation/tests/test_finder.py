from tracezero.finder import find_frames, _instructions_for_source_line


def test_source_line_maps_entire_instruction_interval_not_only_line_start():
    code = {
        "code_length": 6,
        "attributes": [{"name": "LineNumberTable", "lines": [
            {"start_pc": 0, "line": 10},
            {"start_pc": 4, "line": 11},
        ]}],
        "instructions": [
            {"off": 0, "op": "aload_0", "length": 1, "loc": {"offset": "0x10", "length": 1}},
            {"off": 1, "op": "invokevirtual", "length": 3, "loc": {"offset": "0x11", "length": 3}},
            {"off": 4, "op": "return", "length": 1, "loc": {"offset": "0x14", "length": 1}},
        ],
    }
    selected = _instructions_for_source_line(code, 10)
    assert [item["off"] for item in selected] == [0, 1]


def test_finder_selects_exception_opcode_inside_source_line_range():
    doc = {
        "original": {"sha256": "a" * 64},
        "types": [{
            "id": "t0",
            "name": "sample/Example",
            "methods": [{
                "id": "m0",
                "name": "run",
                "descriptor": "(Ljava/lang/String;)V",
                "attributes": [{
                    "name": "Code",
                    "code_length": 6,
                    "attributes": [{"name": "LineNumberTable", "lines": [
                        {"start_pc": 0, "line": 10},
                        {"start_pc": 4, "line": 11},
                    ]}],
                    "instructions": [
                        {"off": 0, "op": "aload_1", "length": 1},
                        {"off": 1, "op": "invokevirtual", "length": 3,
                         "loc": {"offset": "0x101", "length": 3}},
                        {"off": 4, "op": "return", "length": 1},
                    ],
                }],
            }],
        }],
    }
    crash = {"exceptions": [{
        "type": "java.lang.NullPointerException",
        "frames": [{"class": "sample.Example", "method": "run", "line": 10,
                    "raw_line_no": 4}],
    }]}
    results = find_frames(crash, [doc])
    assert len(results) == 1
    record = results[0]["record"]
    assert record["confidence"] == "medium"
    assert "invokevirtual" in record["claim"]
    assert record["provenance"]["offset"] == "0x101"
    assert results[0]["validation_errors"] == []


def test_finder_does_not_claim_unique_location_for_multiple_matches():
    doc = {
        "original": {"sha256": "b" * 64},
        "types": [{
            "id": "t0",
            "name": "Example",
            "methods": [{
                "id": "m0", "name": "run", "descriptor": "()V",
                "attributes": [{"name": "Code", "code_length": 2,
                    "attributes": [{"name": "LineNumberTable", "lines": [{"start_pc": 0, "line": 5}]}],
                    "instructions": [
                        {"off": 0, "op": "invokevirtual", "length": 1},
                        {"off": 1, "op": "invokevirtual", "length": 1},
                    ]}],
            }],
        }],
    }
    crash = {"exceptions": [{
        "type": "NullPointerException",
        "frames": [{"class": "Example", "method": "run", "line": 5, "raw_line_no": 2}],
    }]}
    record = find_frames(crash, [doc])[0]["record"]
    assert record["confidence"] == "low"
    assert any("multiple candidate instructions" in item for item in record["limitations"])

def test_finder_opcode_hints_cover_monitor_array_store_and_linkage_failures():
    from tracezero.finder import OPCODE_HINTS

    assert "monitorexit" in OPCODE_HINTS["IllegalMonitorStateException"]
    assert "aastore" in OPCODE_HINTS["ArrayStoreException"]
    assert "invokeinterface" in OPCODE_HINTS["NoSuchMethodError"]
    assert "getfield" in OPCODE_HINTS["NoSuchFieldError"]
    assert "invokestatic" in OPCODE_HINTS["UnsatisfiedLinkError"]



def test_finder_skips_malformed_crash_and_bytebr_shapes():
    assert find_frames(None, []) == []
    assert find_frames({"exceptions": "bad"}, []) == []
    assert find_frames({"exceptions": [None, {"type": None}, {
        "type": "java.lang.NullPointerException", "frames": [
            None, {"class": None, "method": "run"}, {"class": "A", "method": "run"}
        ],
    }]}, [None, {"types": "bad"}]) == []


def test_finder_ignores_boolean_and_invalid_source_line_values():
    docs = [{
        "original": {"sha256": "a" * 64},
        "types": [{
            "id": "T", "name": "app/A",
            "methods": [{
                "id": "M", "name": "run", "descriptor": "()V",
                "attributes": [{
                    "name": "Code", "code_length": 2,
                    "instructions": [{"off": 0, "length": 1, "op": "getfield"}],
                    "attributes": [{"name": "LineNumberTable", "lines": [
                        {"start_pc": 0, "line": 7}
                    ]}],
                }],
            }],
        }],
    }]
    crash = {"exceptions": [{"type": "java.lang.NullPointerException", "frames": [
        {"class": "app.A", "method": "run", "line": True, "raw_line_no": -1}
    ]}]}
    results = find_frames(crash, docs)
    assert len(results) == 1
    assert results[0]["record"]["confidence"] == "low"
    assert results[0]["record"]["provenance"]["input_refs"] == []
