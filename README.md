# TraceZero

Evidence-driven Java software investigation. Phase 1 supports Java .class/.jar and Java crash artifacts; static analysis only.

## Quick start
```bash
python -m venv .venv
. .venv/bin/activate
pip install -e '.[dev]'
pytest
cmake -S parser/core -B build -DTZ_ENABLE_SANITIZERS=ON
cmake --build build && ctest --test-dir build --output-on-failure
```

Commands: tz-validate, tz-parse, tz-restore, tz-verify. The C11 core supplies bounds-checked primitives; initial JVM decoding and ByteBr orchestration are Python prototypes and are not yet the final C parser implementation.

Never execute uploaded bytecode. Treat uploads as untrusted, apply size/depth limits, isolate production parsing in workers, and keep customer artifacts out of git, logs, and shared CI.
