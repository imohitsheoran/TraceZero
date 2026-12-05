# Parser Core Safety Review

This review covers every raw input/output pointer path in the C11 core.

| Module | Pointer/size invariant |
|---|---|
| Reader | Check pos <= len and requested <= len-pos before pointer arithmetic; nonzero reads require non-NULL input. |
| Arena | Check used <= limit, size <= limit-used and header+payload overflow before malloc. |
| Vec | Check item cap, capacity growth overflow and next_capacity * element_size before realloc; indexed access requires index < len. |
| StrBuf | Check len <= max and additional <= max-len; reserve includes the NUL terminator before append. |
| HashMap | Table slots are checked against capacity; capacity is power-of-two; keys are copied and freed by map; values remain caller-owned. |
| Modified UTF-8 | Validate remaining input bytes before each continuation-byte access; validate output capacity before emitting; reject overlong encodings and unpaired surrogates. |
| JSON writer | Check depth before stack access; validate callback and writer state; string bytes are length-bounded; UTF-8 is validated before choosing string vs hex fallback. |
| SHA-256 | Input length determines complete blocks and remainder; callers must provide a readable buffer when len > 0. |

## Failure policy

- Any bounds, overflow, allocation or configured-limit failure sets an error state and prevents further writes through that object.
- Diagnostics have a caller-supplied maximum count and own their copied messages.
- Unknown Modified UTF-8 is retained as lowercase hex; it is never silently replaced.
- JSON object keys must be strictly increasing bytewise; duplicate or unsorted keys fail.
- JSON writer nesting is capped at 32. The caller supplies a bounded sink (e.g. TzStrBuf with a maximum size or a file writer with a quota).
- No C core function executes class-file bytecode or follows pointers encoded by the input.

## Audit checklist

- [x] No pointer arithmetic before range validation in Reader.
- [x] No subtraction-based cap check without verifying current usage first.
- [x] Allocation-size multiplication/addition overflow checks.
- [x] Array/vector indices checked against logical length.
- [x] UTF-8/MUTF-8 continuation reads checked before access.
- [x] JSON output depth and key-order checks.
- [x] ASan + UBSan CTest suite.
- [x] Reader and MUTF-8 libFuzzer targets.
