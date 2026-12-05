# Evidence contract v1.0

Every record requires an input SHA-256, explicit source, confidence rationale, and limitations array. parser, analyzer, and experiment records may be verified when checks pass. model_hypothesis cannot be verified unless supporting parser or experiment evidence is linked. Offsets and 64-bit values are strings. Records are immutable; supersede by creating a new record and linking superseded_by.

Example record:
```json
{"schema_version":"1.0.0","id":"ev_header","investigation_id":"inv_demo","kind":"observation","claim":"Class file magic is CAFEBABE","source":"parser","module":{"name":"jvm-parser","version":"0.1.0"},"provenance":{"artifact_sha256":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa","offset":"0x0","length":4},"confidence":"high","confidence_reason":"Four header bytes matched the JVM class-file magic","supports":[],"contradicts":[],"limitations":[],"created_at":"2026-12-05T00:00:00Z"}
```
