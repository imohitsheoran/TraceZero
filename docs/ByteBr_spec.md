# ByteBr Java container format 1.0

A .ByteBr file contains the signature BYTEBR/1 followed by canonical UTF-8 JSON, the blob marker, a deflate-compressed original artifact, and a fixed 24-byte footer: TZBF, uint64 body length BE, uint64 blob offset BE, uint32 version BE. JSON magic must be BYTEBR.

Canonical JSON is UTF-8, sorted keys, compact separators, no NaN. integrity.content_hash is SHA-256 of canonical JSON with content_hash empty and volatile excluded. original.sha256 hashes the original bytes. The footer determines blob offset.

Java sections include header/engine/original/container/runtime/module/types/bootstrap_calls/constants/externals/resources/debug/analysis/fidelity/raw/diagnostics/coverage/integrity/volatile. Each parsed member should carry stable IDs and source loc offsets. Instructions use resolved operands, not constant-pool indexes.

Unknown attributes are preserved as raw hex with warnings. Status is complete, partial, or failed. Comments, formatting, unused imports, and local names omitted by compiler debug settings cannot be reconstructed. Reserved future dialects: cli, dex, native (not implemented in Phase 1).
