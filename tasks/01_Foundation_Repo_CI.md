# P01: Foundation (Repo, CI, Standards)

Status: **COMPLETE — acceptance criteria passed in CI.**

## Server-cost decision
The default MVP is browser-first and requires no paid API server, database, Redis, object storage, or worker. FastAPI and Docker Compose are optional local development/reference tools only. The browser must not upload customer binaries by default. See ADR-0001.

## Deliverables
- [x] Monorepo layout for parser, investigation, backend, frontend, schemas, corpus, docs and tasks.
- [x] CMake C11 build with strict warnings and optional ASan/UBSan.
- [x] Python pyproject with Ruff and pytest.
- [x] React + TypeScript frontend with ESLint and pnpm.
- [x] CI jobs for C sanitizers, Python tests/lint, browser build/lint, and Java corpus generation.
- [x] 20 owned Java source fixtures; CI compiles each for Java 8, 11, 17 and 21.
- [x] PR template, contribution rules, ADR template, dependency/license inventory, gitignore.
- [x] Browser-local storage/hash/evidence export scaffold; no default API upload.
- [x] Fresh-machine build/test under 15 minutes: documented verification script completed in 27.5 seconds on GitHub runner (workflow run 47531727335).
- [x] Frontend CI job green: pnpm install, production build and ESLint passed.
- [x] Pinned Gitleaks CI secret scan passed (workflow run 47531702453); repository-level GitHub setting remains separately unverified.
- [x] Contribution policy and PR template require at least one reviewer before merge.

## Verified CI evidence
- CMake configure/build and CTest: 4/4 tests passed with ASan/UBSan on workflow run 47531616202.
- Python Ruff, schema generation check, crash corpus generation and pytest: 7/7 passed on workflow run 47531616202.
- Java corpus: 80 .class files generated from 20 owned .java sources across Java 8/11/17/21 on workflow run 47531616202.
- Frontend pnpm install, TypeScript/Vite production build, and ESLint all passed on workflow run 47531616202.
- All four build/test CI jobs and the clean-machine verification passed on workflow run 47531616202.

## Handoff note
Implemented repository scaffolding, local browser persistence, frontend static shell, Python/C foundations, and CI. The frontend currently performs local SHA-256 and a minimal magic-byte classification only; it is not yet a Java class/JAR parser. C11 core does not yet include strbuf, hashmap, canonical JSON streaming, or full limit/error modules. The default browser workflow is not yet connected to C/WASM. Do not claim full investigation capability until later tasks and acceptance tests pass.
