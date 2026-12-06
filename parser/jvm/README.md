# C11 JVM class-file parser (P05)

Build and test the parser independently:

```sh
cmake -S parser/jvm -B build-jvm
cmake --build build-jvm --parallel
ctest --test-dir build-jvm --output-on-failure
```

## Implemented format checks

The parser reads Java class-file structures without loading or executing uploaded bytecode. It validates:

- Class-file magic, supported major/minor/preview version combinations, truncation, trailing bytes and bounded allocation.
- All defined constant-pool tags, two-slot long/double entries, version gates, reference tag constraints, NameAndType names/descriptors, MethodHandle reference-kind rules, Dynamic/InvokeDynamic descriptors, class/package names and JVM Modified UTF-8 byte grammar.
- Field and method descriptors, internal class-name segments, member names, duplicate name/descriptor pairs, constructor/class-initializer rules, class hierarchy references, class/interface access-flag constraints, duplicate interfaces and module-info structure.
- Attribute payload boundaries, predefined-attribute contexts and duplicate singleton attributes; typed ConstantValue references; annotations and type annotations; StackMapTable frame layout and instruction boundaries; Record and Module payloads; NestHost/NestMembers and PermittedSubclasses; Exceptions, InnerClasses, EnclosingMethod, BootstrapMethods, MethodParameters, SourceFile, Signature and related common attributes.
- Code attribute boundaries, instruction decoding, operand lengths, constant-pool operand kinds, local-variable indexes, invokeinterface argument slots, switch padding/targets, short/wide branch targets, exception-table instruction boundaries, LineNumberTable ranges and LocalVariableTable ranges/descriptors.

Constant-pool Modified UTF-8 is validated according to class-file byte rules. The parser preserves the original encoded bytes; the shared core decoder provides a lossless hexadecimal fallback when a UTF-16 code-unit sequence cannot be represented as Unicode scalar text.

## Verification

CI builds the parser with strict compiler warnings, runs parser tests and a real javac fixture, compares selected output with `javap`, verifies a 10,000-class JDK corpus, and runs a JVM parser libFuzzer smoke target. These are regression gates, not a claim that every JVM verifier rule or every future class-file extension has been implemented.

## Explicit limitations

- The parser is a class-file format and structural/operand validator, not a complete JVM bytecode verifier: it does not perform full operand-stack type-flow, control-flow type inference, or runtime linkage/access checks.
- Unknown attributes remain opaque after their declared byte ranges are bounds-checked.
- Generic-signature grammar is validated for class, field, and method signatures, including type parameters, bounds, type arguments, arrays, type variables, and throws signatures. Remaining standard-attribute nested semantic constraints are not yet exhaustive.
- It does not load or execute classes, resolve dependencies, or reproduce runtime behavior.

Input is untrusted. Parsing uses the shared bounded Reader, rejects malformed/truncated data and trailing bytes, caps member counts, and reports a stable status plus byte offset. The parser is suitable for static inspection only.
