# ADR-0001: Browser-first Phase 1 (no paid server)

Status: accepted

## Context
TraceZero cannot depend on a paid API server, hosted database, Redis, cloud worker, or object storage at this stage. Java binaries and crash logs can contain customer secrets.

## Decision
- React is a static web app deployable to free static hosting or runnable locally.
- Java class/JAR parsing will be compiled from C11 to WASM and executed locally in a Web Worker; no uploaded binary is sent to a hosted service.
- IndexedDB stores local investigation metadata and evidence; downloadable files provide export and user-controlled backup.
- Use Web Crypto SHA-256 for local artifact identity.
- Browser operations enforce explicit file/entry/memory/time budgets and fail closed.
- No external telemetry, LLM, or runtime execution of untrusted Java artifacts.
- Existing Python/FastAPI service remains an optional development/reference implementation, not a requirement for the MVP.
- Future backend integration is behind an interface; default frontend path must not issue upload requests.

## Consequences
The existing frontend upload-to-FastAPI path is incompatible with this decision and must be replaced before claiming P01 complete. Full JVM parsing in WASM and browser JAR handling remain implementation work. Browser sandboxing does not guarantee safety from resource exhaustion; use workers and limits.
