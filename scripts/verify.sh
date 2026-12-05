#!/usr/bin/env sh
set -eu
command -v python3.12 >/dev/null || { echo "Python 3.12 required" >&2; exit 1; }
command -v cmake >/dev/null || { echo "CMake required" >&2; exit 1; }
command -v javac >/dev/null || { echo "JDK 21 required" >&2; exit 1; }
command -v corepack >/dev/null || { echo "Node.js 22/Corepack required" >&2; exit 1; }
python3.12 -m venv .venv
. .venv/bin/activate
python -m pip install -e '.[dev]'
ruff check .
python schemas/generate_types.py
python corpus/crashes/generate.py
pytest
cmake -S parser/core -B build -DTZ_ENABLE_SANITIZERS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
corepack prepare pnpm@9.15.0 --activate
cd frontend
corepack pnpm install --no-frozen-lockfile
corepack pnpm build
corepack pnpm lint
