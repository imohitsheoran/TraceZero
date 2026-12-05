# ADR-0002: ByteBr Java v1.0 container contract

Status: accepted

## Context
Parser, Finder and ByteBr writer need one deterministic, provenance-preserving exchange format. The format must retain the exact original bytes, be verifiable without trusting filenames, and avoid JSON precision loss for offsets.

## Decisions
1. The file layout is signature + canonical JSON body + fixed marker + DEFLATE-compressed original bytes + fixed 24-byte footer.
2. Footer is TZBF + uint64 body length BE + uint64 absolute blob offset BE + uint32 footer version BE.
3. JSON root and header magic must both be BYTEBR; Phase 1 dialect is jvm.
4. Canonical JSON uses UTF-8, lexicographically sorted keys, compact separators, deterministic escaping, and rejects NaN/Infinity.
5. integrity.content_hash is SHA-256 of canonical JSON with content_hash empty and volatile omitted; original.sha256 hashes the uncompressed input.
6. Offsets, addresses and uint64 values are strings. Section index offset/size values are fixed-width 20-digit decimal strings.
7. Instructions use one object representation: {off, op, operand}; operands are resolved semantic values, never bare constant-pool indexes.
8. Type/field/method IDs are stable within an artifact and coexist with human-readable names.
9. Invalid Modified UTF-8 is preserved as lowercase hex fallback, not silently replaced.
10. Unknown attributes are retained as raw hex and produce warnings. Diagnostics distinguish complete, partial and failed.
11. cli, dex and native dialects are reserved only; not accepted as Phase 1 outputs.

## Consequences
The ByteBr schema is strict for v1.0.0. Readers reject major-version mismatches and ignore unknown fields in compatible newer minor versions. The current Python writer remains a pre-P06 prototype and continues to use the legacy schema until Task 06 migrates it to this contract.
