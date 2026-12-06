from pathlib import Path
import stat
import zipfile

import pytest

from tracezero.bytebr import parse_path


def _write_jar(path: Path, entries: list[tuple[str, bytes, int | None]]) -> None:
    with zipfile.ZipFile(path, "w") as archive:
        for name, payload, mode in entries:
            info = zipfile.ZipInfo(name)
            if mode is not None:
                info.external_attr = mode << 16
            archive.writestr(info, payload)


@pytest.mark.parametrize(
    "entries",
    [
        [("safe.txt", b"ok", None), ("../escape.txt", b"bad", None)],
        [("safe.txt", b"ok", None), ("safe.txt", b"duplicate", None)],
        [("A.txt", b"one", None), ("a.TXT", b"two", None)],
        [("node", b"file", None), ("node/child.txt", b"child", None)],
        [("node/child.txt", b"child", None), ("node", b"file", None)],
        [("link", b"target", stat.S_IFLNK | 0o777)],
        [("folder\\\\escape.txt", b"bad", None)],
    ],
)
def test_parse_path_rejects_unsafe_duplicate_or_special_jar_entries(
    tmp_path: Path, entries: list[tuple[str, bytes, int | None]]
):
    source = tmp_path / "input.jar"
    _write_jar(source, entries)

    output = tmp_path / "out"
    with pytest.raises(ValueError):
        parse_path(source, output)
    assert not [path for path in output.rglob("*") if path.is_file()]
