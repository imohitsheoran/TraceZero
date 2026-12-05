#!/usr/bin/env bash
set -euo pipefail
verifier="${1:-build-jvm/class_file_corpus}"
java_home="${2:-${JAVA_HOME:-}}"
if [[ -z "$java_home" || ! -x "$java_home/bin/jimage" ]]; then
  echo "JAVA_HOME with jimage is required" >&2
  exit 2
fi
if [[ ! -x "$verifier" ]]; then
  echo "JVM corpus verifier not found: $verifier" >&2
  exit 2
fi
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
"$java_home/bin/jimage" extract --dir "$tmp/jdk-image" "$java_home/lib/modules"
mapfile -d '' -t classes < <(find "$tmp/jdk-image" -type f -name '*.class' -print0 | sort -z | head -z -n 10000)
if (( ${#classes[@]} < 10000 )); then
  echo "Expected at least 10,000 JDK class files; found ${#classes[@]}" >&2
  exit 1
fi
for ((i=0; i<10000; i+=200)); do
  batch=( "${classes[@]:i:200}" )
  if ! "$verifier" "${batch[@]}"; then
    for class_file in "${batch[@]}"; do
      if ! "$verifier" "$class_file"; then
        echo "javap diagnostic for rejected class: $class_file" >&2
        javap -v -c -p "$class_file" >&2 || true
        exit 1
      fi
    done
    exit 1
  fi
done
echo "JDK corpus acceptance passed: 10,000 class files"
