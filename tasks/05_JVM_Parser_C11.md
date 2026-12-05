# P05: JVM Class-File Parser (C11)

Status: **IN PROGRESS — structural parser, descriptor checks, Code structure and bytecode validation are implemented; verification and semantic coverage gates remain.**

## Implemented in this increment
- [x] C11 parser library under `parser/jvm`, linked to shared C11 core.
- [x] Class-file magic and supported major-version validation.
- [x] Constant-pool decoding for tags 1, 3–12, 15–20, including two-slot Long/Double entries.
- [x] Constant-pool reference validation, including method-handle kind/target compatibility.\n- [x] Field/method descriptor grammar validation (arrays, object types, parameter slot limits, return types).
- [x] Class header, interfaces, fields, methods, and generic attribute table parsing.
- [x] Attribute payload byte offsets and lengths retained without interpreting unknown payloads.\n- [x] Structured Code-attribute header/code/exception/nested-attribute boundary decoder with exception range and catch-type checks.
- [x] Validate Code attributes during class parsing; reject missing/duplicate Code on concrete/abstract/native methods as applicable.
- [x] Initial bytecode instruction-length, constant-pool operand, branch-boundary and switch-target validation.
- [x] Structural checks for common class/member attributes: ConstantValue, Signature, SourceFile, Exceptions, InnerClasses, EnclosingMethod, NestHost/NestMembers, PermittedSubclasses, BootstrapMethods, line/local-variable tables and MethodParameters.
- [x] Structural validation of recognized Code nested attributes.
- [x] Public Modified UTF-8 constant-pool decode API reusing the shared core decoder with malformed-byte hex fallback.
- [x] Reject non-zero switch padding and empty Code bodies.
- [x] Guard partial-allocation cleanup when member parsing fails.
- [x] Bounded Reader used for every read; malformed/truncated data and trailing bytes rejected.
- [x] CMake build and initial regression test for a minimal class, bad magic, and truncation.
- [x] GitHub Actions JVM parser job with ASan/UBSan enabled.
- [x] Dedicated JVM class-file libFuzzer harness and nightly fuzz workflow target added; 15-minute JVM fuzz acceptance run is pending.

## Remaining acceptance gates
- [ ] Obtain a green sanitizer CI run for the latest parser commit; earlier runs are still queued/in progress.
- [ ] Decode and validate signatures, annotations, StackMapTable, Exceptions, line/local-variable tables, BootstrapMethods, records, nest/inner/enclosing metadata, modules and permitted-subclass attributes.
- [ ] Decode bytecode instructions, validate operand widths/branch targets/switch padding and resolve constant-pool operands.
- [ ] Connect decoded Modified UTF-8 values and malformed-byte provenance into the ByteBr writer.
- [ ] Add malformed-input, overflow, deep-attribute, CP-reference and bytecode regression tests.
- [ ] Differential checks against `javap -v` on generated fixtures.
- [ ] Run corpus checks against at least 10,000 JDK class files and long-duration fuzzing.
- [ ] Connect parser output to ByteBr v1.0 writer and evidence IDs (P06 contract).

## Safety
- Uploaded classes are parsed as data only; never load or execute bytecode.
- Enforce bounded reads, explicit allocation limits and deterministic failure statuses.
- Unknown attributes remain opaque with source offsets; do not invent semantic interpretation.
