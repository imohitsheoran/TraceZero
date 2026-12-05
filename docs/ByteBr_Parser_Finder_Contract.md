# ByteBr parser/Finder interface review

Status: internal contract review completed against the Phase 1 Task 05 (Java Class Parser) and Task 09 (Finder) handoff requirements. Final implementer sign-off can be added when those modules are built.

| Consumer requirement | ByteBr contract location | Review result |
|---|---|---|
| Class names, access flags, superclass/interfaces | types[].name/kind/modifiers/super/interfaces | Covered |
| Fields, descriptors and constants | types[].fields, constants, externals | Covered |
| Overloaded method resolution | types[].methods[].descriptor/parameters/return_type | Covered |
| Bytecode offsets and exact instruction operands | methods[].code.instructions[].off/op/operand | Covered; resolved operand object only |
| Source line to bytecode mapping | methods[].code.line_numbers and debug.line_tables | Covered |
| Local variables and stack-map data | methods[].code.local_variables/stack_map_frames | Covered |
| invokedynamic and lambda mapping | bootstrap_calls | Covered |
| Inner, anonymous, bridge and synthetic metadata | types[].nesting, methods[].modifiers/name, analysis (derived) | Covered as storage; semantic mapping belongs to Finder |
| Missing external dependencies | externals | Covered |
| Multi-release JAR resolution | container.entries[].path/order | Covered |
| Version mismatch and original identity | original.sha256, runtime, fidelity/diagnostics | Covered; crash artifact comparison belongs to Finder |
| Byte-level evidence provenance | loc.offset/length on parsed elements | Covered |
| Unknown attributes | raw.unknown_attributes + diagnostics.warnings | Covered |

No Finder heuristic or root-cause conclusion is embedded into parser facts. Derived mappings remain under analysis or in evidence records with their own source and confidence.
