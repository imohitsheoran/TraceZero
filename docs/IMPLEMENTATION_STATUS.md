# P01-P10 implementation status

| Task | Status | Verified implementation | Remaining acceptance gates |
|---|---|---|---|
| P01 Foundation | Partial | Monorepo, CI, Python/CMake, Docker/React scaffolds, 20 Java source fixtures | Fresh-machine 15-minute proof; complete dependency/security scans |
| P02 Evidence | Partial | Draft 2020-12 schema, CLI validator, TypeScript model generator | 10 valid/invalid fixtures, generated-model CI verification |
| P03 ByteBr | Partial | Java ByteBr spec/schema, fixed footer, canonical hash and blob round-trip | Full schema examples, all required fields/attributes and version compatibility |
| P04 C core | Partial | Bounds-checked Reader, arena, vector, SHA-256, MUTF-8; ASan/UBSan tests | strbuf/hashmap/diagnostics/canonical JSON, 100+ test cases, fuzz runtime |
| P05 JVM parser | Partial | Constant pool, class/field/method parsing, Code and common attributes, bytecode decode | Modern attributes, descriptors, javap differential, JDK 10k and 4h fuzz |
| P06 ByteBr CLI | Partial | tz-parse/restore/verify; class and JAR archive round-trip; ZIP path/size checks | Byte-identical JAR regression suite, zip-bomb tests, deterministic goldens |
| P07 Quality | Partial | Unit tests, C sanitizers, 50 synthetic crash fixtures, corpus build script | Nightly fuzz/automatic issue, reference comparison, 24h release run |
| P08 Crash parser | Partial | Stack traces, causes, hs_err key fields, thread dumps, redaction hooks | 100+ trace tests, 10 hs_err corpus, streaming 100MB performance |
| P09 Finder | Partial | Class/method/line mapping and conservative exception-opcode hints | Multi-release JARs, lambda mapping, ground-truth accuracy thresholds |
| P10 Analyzer | Partial | Rule-based low-confidence NPE/bounds/arithmetic/cast/stack/OOM candidates | CFG/dataflow/callers, positive/negative metrics, 75% top-3 benchmark |

No task is marked complete. Phase 1 excludes native binaries, .NET, DEX, Mach-O, LLM/Transformer and dynamic reproduction.
