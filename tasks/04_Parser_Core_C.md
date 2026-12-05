# P04: C11 Parser Core

Status: **COMPLETE — implementation, sanitizer tests, and full 30-minute fuzz soak passed.**

## Deliverables
- [x] Bounds-checked Reader: u1/u16/u32/u64 BE, u16/u32 LE, bytes and bounded sub-readers.
- [x] Arena allocator with explicit total-byte cap and overflow checks.
- [x] Capped generic vector with safe growth and bounds-checked access.
- [x] Bounded StrBuf with append/reserve/clear/free.
- [x] Capped open-addressed string HashMap; caller owns values, map owns copied keys.
- [x] Shared parser limits and validation.
- [x] Stable error codes and capped warning/error diagnostics with source offsets.
- [x] NIST SHA-256 vectors: empty, abc, 56-byte message, one million 'a' bytes.
- [x] Strict JVM Modified UTF-8 decoder; malformed/unpaired data can be emitted as lowercase hex.
- [x] Callback-based streaming canonical JSON writer: sorted keys, deterministic escaping, u64 strings, invalid UTF-8 hex fallback.
- [x] ASan/UBSan CTest suites for all modules.
- [x] Reader boundary loops exceed 100 cases; golden JSON output test.
- [x] Raw pointer arithmetic and allocation-size audit documented.
- [x] Reader and MUTF-8 libFuzzer targets plus scheduled 30-minute fuzz workflow.
- [x] All eight CTest suites pass with ASan/UBSan on CI workflow run 47534104827.
- [x] Full 30-minute fuzz soak completes without a crash: Reader 15 minutes + Modified UTF-8 15 minutes, GitHub Actions run [47534757014](https://github.com/imohitsheoran/TraceZero/actions/runs/47534757014), all steps successful; fuzz corpora/crash artifacts uploaded.

## Default limits
- File: 64 MiB
- Constant-pool entries: 65,535
- Methods: 10,000
- Code bytes per method: 65,535
- Attributes: 65,535
- Nesting depth: 64
- Total tracked allocation: 256 MiB
- JSON writer nesting: 32

## Verified test coverage
Reader: 512 boundary/overflow iterations plus endian/sub-reader cases. SHA-256: four NIST vectors. JSON writer: deterministic golden output and sorted-key rejection. MUTF-8: NUL, supplementary surrogate pair, malformed lead, overlong sequence and hex fallback.

## Handoff note
The core is portable C11 and has no third-party runtime dependency. The full 30-minute libFuzzer run passed on GitHub Actions run [47534757014](https://github.com/imohitsheoran/TraceZero/actions/runs/47534757014), with 15 minutes per target and successful corpus/crash-artifact upload. A shorter fuzz smoke job also runs in CI. No customer artifacts enter CI. The parser core is not yet compiled to WASM; that integration is a later browser-engine task.
