# TraceZero

Evidence-driven Java software investigation. Phase 1 targets Java `.class` / `.jar` files and Java crash artifacts (stack traces and `hs_err_pid` logs). Static analysis first; dynamic reproduction is Phase 2.

## Cost constraint and execution model

**The MVP does not require a paid server.** The default user workflow runs locally in the browser:
- React + TypeScript static frontend.
- Artifact selection, hashing and evidence export happen in the browser.
- Investigation metadata/evidence is stored in browser IndexedDB.
- The default frontend does not upload customer binaries to an API.
- The C11 parser is being prepared for WebAssembly + Web Worker execution; full Java parsing is not yet connected to the browser UI.

The FastAPI service and Docker Compose stack are optional local development/reference components only. They are not required to use the browser MVP and must not be deployed as a paid dependency at this stage. For a local all-in-one developer stack, run `docker compose up --build`, then open `http://localhost:5173`; the local API is at `http://localhost:8000/health`.

## Quick start (Windows PowerShell)

Prerequisites: Python 3.12, CMake, a C11 compiler (MSVC or MinGW-w64), JDK 21, Node.js 22 and pnpm 9.15.

```powershell
py -3.12 -m venv .venv
.\.venv\Scripts\Activate.ps1
python -m pip install -e ".[dev]"
ruff check .
python schemas/generate_types.py
python corpus/crashes/generate.py
pytest
cmake -S parser/core -B build -DTZ_ENABLE_SANITIZERS=OFF
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cd frontend
corepack prepare pnpm@9.15.0 --activate
pnpm install
pnpm build
pnpm lint
```

ASan/UBSan CI runs on Linux. On Windows, use a compatible Clang/GCC toolchain if sanitizer support is needed.

## Quick start (Linux/macOS)

```bash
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
cd frontend
corepack prepare pnpm@9.15.0 --activate
pnpm install
pnpm build
pnpm lint
```

## Static deployment

The browser-first frontend is configured for Vercel static hosting. Set the Vercel project root to `frontend`; deployment settings and production safety checks are documented in [`docs/deployment/vercel.md`](docs/deployment/vercel.md). Deploy only the static frontend for Phase 1—do not deploy the optional API/database/Redis stack as a customer-data service.

## Optional local API reference

`docker compose up --build` starts local containers only. It does not provision or require a paid cloud server. The default browser workflow does not depend on this stack.

## Current implementation boundaries

Commands: `tz-validate`, `tz-parse`, `tz-restore`, `tz-verify`. The C11 core provides bounds-checked primitives; the current JVM parser and ByteBr orchestration are Python prototypes. Full JVM parsing in C/WASM, Web Worker integration, and production-quality sandboxing remain incomplete.

Never execute uploaded bytecode. Treat all artifacts as untrusted, enforce size/depth/time limits, and keep customer artifacts out of git, logs, and shared CI. See `docs/adr/0001-browser-first-no-paid-server.md`.
