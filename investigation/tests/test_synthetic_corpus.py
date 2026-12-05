import json
from pathlib import Path
from tracezero.crash import parse_stacktrace

def test_fifty_synthetic_crash_fixtures():
    root=Path("corpus/crashes")
    manifest=json.loads((root/"MANIFEST.json").read_text())
    assert manifest["count"]==50
    for sample in manifest["samples"]:
        parsed=parse_stacktrace((root/"traces"/f"{sample['id']}.txt").read_text())
        assert parsed["exceptions"]
        assert parsed["exceptions"][0]["type"].endswith(sample["exception"].split(".")[-1])
