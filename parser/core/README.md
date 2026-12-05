# TraceZero C11 Parser Core

The core is portable C11 with no third-party runtime dependencies. It is compiled with -Wall -Wextra -Werror -pedantic. ASan and UBSan are enabled in CI.

## Modules

- Reader: checked bounded byte reads and bounded sub-readers.
- Arena: bounded bulk allocation.
- Vec: capped generic vector.
- StrBuf: capped dynamic byte/string buffer.
- HashMap: capped open-addressed string-key map; values remain caller-owned.
- Limits: shared default input, count, depth and allocation limits.
- Errors/Diagnostics: stable codes, severity, optional uint64 source offset and owned message.
- SHA-256: NIST test vectors.
- Modified UTF-8: strict JVM decoder and hex fallback for malformed sequences.
- JSON output: callback-based streaming writer, canonical sorted keys, deterministic escaping, u64 strings and invalid UTF-8 hex objects.

## Default limits

| Limit | Default |
|---|---:|
| Input file | 64 MiB |
| Constant-pool entries | 65,535 |
| Methods | 10,000 |
| Code bytes per method | 65,535 |
| Attributes | 65,535 |
| Nesting depth | 64 |
| Total tracked allocation | 256 MiB |
| JSON writer nesting | 32 |
| JSON object key bytes | 127 |

Callers must pass explicit caps to arena/vector/string/hashmap/diagnostics. The parser must fail closed when a cap is reached.

## Build and test

```bash
cmake -S parser/core -B build -DTZ_ENABLE_SANITIZERS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Clang additionally enables libFuzzer targets `reader_fuzz` and `mutf8_fuzz`. The scheduled workflow runs both fuzzers against synthetic seed corpora. No uploaded customer binary is used in CI.
