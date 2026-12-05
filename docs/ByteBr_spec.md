# ByteBr Java Container Specification

**Format:** ByteBr / 1.0.0  
**Dialect:** `jvm`  
**Schema:** `schemas/byteBr.schema.json` (JSON Schema Draft 2020-12)

This specification is the contract between the Java parser, Finder, Writer/Restore/Verify, and report pipeline. Phase 1 supports Java `.class` and `.jar` only. Reserved dialects `cli`, `dex`, and `native` are not implemented.

## 1. File layout

A ByteBr file is a byte sequence with these exact regions:

```text
BYTEBR/1\n
{canonical UTF-8 JSON body}
\n--BYTEBR-BLOB--\n
{original bytes compressed with DEFLATE}
{24-byte footer}
```

- Signature: exactly 9 ASCII bytes, `BYTEBR/1\n`.
- JSON body: UTF-8 JSON object. Its root `magic` and `header.magic` must both equal `BYTEBR`.
- Marker: exactly `\n--BYTEBR-BLOB--\n`.
- Blob: one DEFLATE stream containing the exact original input bytes.
- Footer: exactly 24 bytes, located at EOF.

### Fixed footer (big-endian)

| Byte range | Width | Meaning |
|---|---:|---|
| 0–3 | 4 | ASCII `TZBF` |
| 4–11 | 8 | JSON body length, unsigned uint64 BE |
| 12–19 | 8 | Absolute blob start offset from file byte 0, uint64 BE |
| 20–23 | 4 | Footer version, uint32 BE; currently `1` |

The footer's body length excludes the signature and marker. The absolute blob offset points to the first compressed byte after the marker. Readers must validate all lengths and offsets with overflow-safe arithmetic before slicing. No reader may infer the blob position by searching for the marker alone.

`original.blob.offset` is relative to the compressed blob region (currently `"0"`); the footer is authoritative for its absolute file offset.

## 2. Root sections

| Section | Required | Purpose |
|---|---|---|
| `magic` | yes | JSON magic, exactly `BYTEBR` |
| `schema_version` | yes | Semantic version `1.x.y` |
| `dialect` | yes | `jvm` |
| `header` | yes | Magic, schema version, dialect and section index |
| `engine` | yes | Engine/frontend versions, limits and options; no timestamp |
| `original` | yes | Original name, extension, formats, size, SHA-256 and blob metadata |
| `container` | JAR only | Manifest, entry order, paths, compression and entry hashes |
| `runtime` | yes | Class version, minor version, Java release and preview flag |
| `module` | module-info only | Java module descriptor facts |
| `types` | yes | Classes, interfaces, enums, records, fields and methods |
| `bootstrap_calls` | yes | Bootstrap method handles and arguments for invokedynamic |
| `constants` | yes | Constants and stable use references |
| `externals` | yes | External classes, methods and fields referenced by the input |
| `resources` | yes | Embedded resources (normally empty for a class file) |
| `debug` | yes | SourceFile, line tables and debug metadata |
| `analysis` | optional | Derived information only; never presented as parser fact |
| `fidelity` | yes | What was retained, generated or irrecoverably lost |
| `raw` | yes | Unknown attributes as hex and optional constant-pool dump |
| `diagnostics` | yes | complete/partial/failed status, warnings and errors |
| `coverage` | yes | Parsed and unaccounted input byte ranges |
| `integrity` | yes | Canonical JSON content hash |
| `volatile` | yes | mtime/permissions/creation metadata, excluded from content hash |
| Blob | yes | Compressed original bytes after the marker |

The header section index lists each present section by name, decimal byte offset and byte size within the canonical JSON body. Index offsets and sizes are decimal strings; implementations use fixed-width 20-digit values so index updates do not change the encoded width. Section entries are sorted by section name.

## 3. Type, field, method and instruction model

Every type, field and method has a stable ID **and** its display name:
- Type: `t0`, `t1`, ...
- Field: `t0.f0`, `t0.f1`, ...
- Method: `t0.m0`, `t0.m1`, ...

IDs are stable within one ByteBr artifact and are not derived from display names. Every parsed element carries `loc: { "offset": "0x...", "length": N }` referring to the original input bytes.

### Type
Name, kind, modifiers, superclass, interfaces, generic signature, nesting, annotations, record components, permitted subclasses, fields and methods.

### Field
Stable ID, name, descriptor, resolved type, modifiers, optional constant value and annotations.

### Method
Stable ID, name, JVM descriptor, parameters, return type, modifiers, throws list, generic signature, annotations and optional code. Abstract/native methods have no code.

### Code
`max_stack`, `max_locals`, instructions, exception table, line numbers, local variable table, stack-map frames and source `loc`.

### Instruction encoding (one form only)

Instructions are objects, never compact positional arrays:

```json
{"off":"0x00000004","op":"invokevirtual","operand":{"kind":"method","owner":"java.io.PrintStream","name":"println","desc":"(Ljava/lang/String;)V"},"loc":{"offset":"0x00000004","length":3}}
```

The operand is a resolved semantic value (method/field/class/constant/immediate/branch/local/switch/none). A constant-pool index must never be the only operand value. The bytecode offset is a string to avoid 64-bit JSON/JavaScript precision loss.

## 4. Canonical JSON and numeric representation

- Encode JSON as UTF-8, without a BOM.
- Sort object keys lexicographically by UTF-8 key bytes.
- Use compact separators: no insignificant whitespace.
- Encode non-ASCII Unicode directly as UTF-8; escape quote, backslash and control characters consistently.
- Reject NaN and Infinity.
- Preserve array order; instruction arrays remain in bytecode order.
- All offsets, addresses, file positions, and unsigned 64-bit values are decimal or hexadecimal **strings**. Do not emit them as JSON numbers.
- Bounded small counts/flags may be JSON integers when they are within the exact safe integer range.

## 5. String encoding and invalid text

Java constant-pool strings use Modified UTF-8. Decode valid sequences to Unicode text, including the two-byte `C0 80` representation of U+0000 and valid surrogate pairs. If the byte sequence is malformed or contains an unpaired surrogate that cannot be represented as valid Unicode, emit the original bytes as:

```json
{"hex":"c080ff"}
```

The hex string is lowercase, two characters per byte. Never silently replace invalid bytes with U+FFFD in an evidence-bearing string.

## 6. Integrity

- `original.sha256`: SHA-256 of the exact uncompressed input bytes.
- `integrity.content_hash`: SHA-256 of canonical JSON with `integrity.content_hash` set to the empty string and the entire `volatile` section omitted.
- The blob itself is verified against `original.sha256` after decompression.
- Section hashes and digital signatures are optional and disabled by default in Phase 1.

A reader must validate the content hash before trusting parsed facts. A content-hash mismatch is a verification failure, not a warning.

## 7. Diagnostics, status and recovery

`diagnostics.status` is exactly one of:
- `complete`: all supported structures were parsed without unresolved input gaps.
- `partial`: parsing completed with recoverable warnings, unsupported attributes or known gaps.
- `failed`: fatal signature/header/length corruption or an unsafe input prevented a trustworthy parse.

Fatal errors stop parsing and must not produce a trusted partial result. Recoverable unknown attributes are retained under `raw` as hex and produce a warning. Diagnostics have stable error/warning codes, optional input offsets and human-readable messages. Coverage lists every parsed byte range and explains any unaccounted bytes.

## 8. Honest reconstruction limits

ByteBr stores facts present in the binary. It cannot recover comments, source formatting, unused imports, original local variable names when debug metadata was stripped, or original symbolic names of inlined constants. The `fidelity` section must state these limits. Generated/synthetic names must be marked as generated, never presented as original names.

## 9. Version compatibility

- Major version mismatch: reject.
- Newer minor version within major 1: accept known fields and ignore unknown fields.
- Newer patch version: backward-compatible; accept if the major/minor contract remains compatible.
- Unknown attributes remain in `raw`; unknown top-level fields in a newer minor version are ignored by compatible readers.
- Any breaking change requires a major version increment and an ADR.

## 10. Reserved dialects

The schema reserves `cli` (.NET), `dex` (Android DEX) and `native` (ELF/PE/Mach-O) for future phases. They are not valid Phase 1 parser outputs.
