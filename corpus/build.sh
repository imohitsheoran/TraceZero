#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
for release in 8 11 17 21; do
  mkdir -p "$ROOT/classes/java$release"
  javac --release "$release" -g -parameters -d "$ROOT/classes/java$release" "$ROOT"/src/*.java
done
find "$ROOT/classes" -name '*.class' -type f | wc -l
