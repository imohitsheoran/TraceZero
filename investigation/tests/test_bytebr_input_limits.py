from pathlib import Path

import pytest

from tracezero.bytebr import MAX_ARCHIVE_BYTES, parse_path


@pytest.mark.parametrize("suffix", [".class", ".jar"])
def test_parse_path_rejects_oversized_source_before_reading_or_opening(tmp_path: Path, suffix: str):
    source = tmp_path / ("oversized" + suffix)
    with source.open("wb") as stream:
        stream.truncate(MAX_ARCHIVE_BYTES + 1)

    output = tmp_path / "out"
    with pytest.raises(ValueError, match="source size limit"):
        parse_path(source, output)

    assert not output.exists()
