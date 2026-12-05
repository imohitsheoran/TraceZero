# C11 JVM class-file parser (P05)

The C11 parser is built independently with:

```sh
cmake -S parser/jvm -B build-jvm
cmake --build build-jvm --parallel
ctest --test-dir build-jvm --output-on-failure
```

The initial parser validates class-file magic/version, decodes standard constant-pool tags through Java 21 (including two-slot long/double entries, dynamic/invokedynamic, module and package constants), validates constant-pool references, and records class/interface/member/attribute structure with attribute byte offsets. Field/method descriptor grammar is validated. The Code attribute has a bounded structural decoder that exposes max stack/locals, bytecode span, exception-table span, and nested-attribute span while checking exception ranges and catch types. Bytecode instruction semantics and other standard attributes remain subsequent P05 work. The parser never loads or executes uploaded classes.

Input is untrusted. Parsing uses the shared bounded Reader, rejects malformed/truncated data and trailing bytes, caps member counts, and reports a stable status plus byte offset. Constant-pool UTF-8 payloads are preserved as raw Modified UTF-8 bytes; decoding uses the shared core Modified UTF-8 module at the ByteBr serialization boundary.


## Additional validation

The parser exposes `tz_jvm_cp_utf8_decode` to decode constant-pool Modified UTF-8 using the shared core decoder. Malformed sequences are preserved through the core hex-fallback contract. Common class/member attributes and recognized Code nested attributes receive structural length and constant-pool reference checks; unknown attributes remain opaque.
