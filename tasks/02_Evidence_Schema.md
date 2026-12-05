# P02: Evidence Schema

Status: **COMPLETE — all acceptance criteria passed.**

## Deliverables
- [x] JSON Schema Draft 2020-12 with evidence, investigation and report definitions.
- [x] Required artifact SHA-256 provenance and always-present limitations.
- [x] Source verification rules: model hypotheses need parser/experiment support; only parser/analyzer/experiment may be verified.
- [x] Version compatibility: reject unsupported major versions; accept newer minor versions while ignoring unknown fields.
- [x] Canonical JSON helper and hash payload excluding volatile created_at metadata.
- [x] Validator CLI with exit codes 0 (valid), 1 (invalid), 2 (file/JSON error).
- [x] Schema-driven Python TypedDict and TypeScript interface generator.
- [x] Investigation and report record models.
- [x] Ten valid/invalid schema example fixtures plus investigation/report examples.
- [x] Three end-to-end examples and field documentation.
- [x] CI generation check passes for TypeScript, Python and packaged schema copies.
- [x] All evidence-contract tests pass, including rule 1 and rule 2 rejection.

## Contract invariants
- Every evidence record carries artifact_sha256 and limitations.
- Offsets are decimal or hexadecimal strings; 64-bit values must not be represented as imprecise JS numbers.
- IDs are unique within a collection; supports/contradicts/superseded_by references must resolve.
- Claims are append-only; corrections create a replacement record and a supersession link.
- Canonical JSON sorts object keys, uses compact separators and rejects NaN/Infinity; array order is preserved.

## Verified CI evidence
- Draft 2020-12 schema validates; evidence, investigation and report models are generated from the canonical schema.
- TypeScript model, Python TypedDict model and packaged schema copy matched generator output in CI.
- 15 Python tests passed, including 10 valid/invalid example records, version compatibility, canonical serialization, CLI exit codes, and verification rules.
- Full CI workflow run 47532677126 completed successfully across C, Python, frontend, corpus, fresh-machine and secret-scan jobs.

## Handoff note
P02 has not been marked complete. Remaining work is to pass CI generation parity and the expanded validator tests, then review compatibility and error behavior against the task source.
