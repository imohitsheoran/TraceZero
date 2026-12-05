# P03: ByteBr Specification (Java Phase)

Status: **IN PROGRESS — schema and Hello World binary generation are under CI verification.**

## Deliverables
- [x] Full ByteBr v1.0.0 Java format specification.
- [x] Canonical JSON Schema Draft 2020-12 at schemas/byteBr.schema.json.
- [x] Fixed 24-byte footer contract: TZBF + body length + absolute blob offset + version, all big-endian.
- [x] Content-hash scope: empty content_hash and omit volatile; original.sha256 covers original uncompressed bytes.
- [x] Canonical JSON, UTF-8 escaping and 64-bit string representation documented.
- [x] Invalid Modified UTF-8 and lone-surrogate hex fallback documented.
- [x] One instruction object encoding selected; operands are resolved values, not constant-pool indexes.
- [x] Stable IDs for types, fields and methods, with names and loc provenance.
- [x] Version compatibility and complete/partial/failed diagnostics rules.
- [x] ADR-0002 records format decisions.
- [x] Hello.java and schema-valid Hello.ByteBr JSON body example.
- [ ] CI builds a real Hello.class + Hello.ByteBr pair, validates it, and publishes an artifact.
- [ ] Parser/Finder interface sign-off after reviewing the spec against Tasks 05 and 09.

## Handoff note
The current Python ByteBr writer is explicitly a pre-P06 prototype and continues to use the legacy schema. Task 06 will migrate the writer, restore and verify CLI to this v1.0 contract. The Hello World binary pair is generated in CI; no binary artifact is checked into the source tree.
