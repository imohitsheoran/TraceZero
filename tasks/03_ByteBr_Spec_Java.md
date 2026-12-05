# P03: ByteBr Specification (Java Phase)

Status: **COMPLETE — all P03 acceptance criteria passed.**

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
- [x] CI builds a real Hello.class + Hello.ByteBr pair, validates it, and publishes artifact bytebr-hello-world.
- [x] Parser/Finder contract cross-review completed against Tasks 05 and 09; mapping recorded in docs/ByteBr_Parser_Finder_Contract.md.

## Verified CI evidence
- Full CI workflow run 47533164115 completed successfully.
- Hello.class and Hello.ByteBr generated and verified by build_example.py; uploaded artifact ID 15938292878 (bytebr-hello-world, 4,296 bytes, expires 2027-03-05).
- Hello ByteBr JSON body validates against schemas/byteBr.schema.json.
- Footer, blob decompression, original SHA-256, content hash and section index offsets are checked by the example builder.

## Handoff note
The current Python ByteBr writer is explicitly a pre-P06 prototype and continues to use the legacy schema. Task 06 will migrate the writer, restore and verify CLI to this v1.0 contract. The Hello World binary pair is generated in CI; no binary artifact is checked into the source tree.
