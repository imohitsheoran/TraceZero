# TraceZero Sandbox & Crash Reproduction — Phase 1 Design

**Status:** Design only. Dynamic execution is disabled. This document is not authorization to execute customer artifacts.

## 1. Security objective

Run an explicitly approved experiment in a disposable environment while preventing the target process from accessing the host, other tenants, the TraceZero supervisor, evidence storage, credentials, or the network. The system must report what reproduced and what did not; it must never imply that every crash is reproducible.

## 2. Threat model

Treat every uploaded class, JAR, native executable, archive, argument, environment variable, and crash artifact as untrusted. Threats include archive/path traversal, decompression bombs, parser vulnerabilities, malicious bytecode, runtime/JVM escape attempts, network exfiltration, resource exhaustion, filesystem disclosure, credential theft, cross-tenant access, and forged/replayed evidence.

The investigator control plane, scheduler, evidence store, and signing keys are outside the execution trust domain. A target process must never receive write access to supervisor state or evidence storage.

## 3. Isolation options

| Option | Strengths | Limitations / decision |
|---|---|---|
| gVisor | Additional syscall boundary; operationally lighter than a VM | Kernel interface compatibility and configuration need validation |
| Firecracker microVM | Strong VM boundary, disposable guest, explicit resource controls | Requires host virtualization support and a hardened microVM manager |
| Dedicated VM | Broad compatibility and clear host boundary | Higher startup and infrastructure cost; isolation depends on host configuration |

**Proposed production direction:** Firecracker microVM for untrusted dynamic execution where supported; gVisor may be evaluated for lower-risk workloads only after independent security review. A dedicated VM is the fallback where microVM support is unavailable. No option is considered secure merely because it is selected.

## 4. Mandatory controls before implementation

- Network disabled by default; no metadata-service or host-network access.
- Read-only base image; per-run temporary scratch filesystem only.
- Fresh environment for each run; destroy it after completion, timeout, or failure.
- CPU, memory, disk, process-count, output-size, and wall-clock limits enforced outside the guest.
- No host mounts, Docker socket, cloud credentials, SSH keys, or supervisor/evidence-store credentials.
- Artifact passed through a one-way, size-limited input channel; output returned through a bounded channel.
- Supervisor owns lifecycle and evidence; guest cannot edit or delete evidence.
- Secrets and customer content excluded from ordinary logs; audit lifecycle events.
- Per-tenant storage isolation and explicit retention/deletion behavior.
- Fail closed if isolation, resource enforcement, or cleanup cannot be confirmed.

## 5. Proposed Java experiment contract (future phase)

A run request will pin the artifact SHA-256, JVM distribution/version, command (java -jar or java -cp), allowlisted JVM flags, arguments, environment, stdin hash, timeout, memory limit, and random seed where applicable. Capture stdout, stderr, exit code, termination reason, JVM metadata, and exact configuration. Reproduction evidence records each attempt separately; require at least three repeated runs before describing a result as consistently reproduced.

No arbitrary shell command, host path, network access, or unrestricted JVM option is accepted. The initial implementation should use a fixed launcher and structured argument array, never shell interpolation.

## 6. Evidence and reporting

Record the exact environment/configuration and artifact hashes. Compare crash signatures and stack traces across runs. Link every reproduction claim to raw output and run metadata. Distinguish:
- **Reproduced:** observed in the isolated run with attached evidence.
- **Not reproduced:** the configured attempt completed without the target failure.
- **Inconclusive:** timeout, infrastructure failure, missing prerequisite, or non-deterministic result.

Do not convert "not reproduced" into proof that the defect is absent.

## 7. Security validation and release gates

Before any customer artifact execution: independent security review, escape/containment tests, network-denial tests, resource-exhaustion tests, cross-tenant tests, cleanup verification, log-redaction tests, and penetration testing. A failed cleanup or uncertain containment blocks release. Security sign-off is required.

Synthetic reproduction target of 60% is an indicative product metric, not a safety criterion or guarantee.

## 12. Phase boundary

This phase delivers the design and threat model only. It does not implement dynamic execution, run customer binaries, enable networking, or claim sandbox containment. Implementation belongs to the later reproduction phase after review and sign-off.


## 8. Trust boundaries and run lifecycle

The proposed topology has four separate security domains:

1. **Control plane:** authenticates the requester, authorizes the run, allocates a one-time run ID and nonce, and selects a reviewed runtime image.
2. **Artifact staging:** accepts a size-limited, hash-checked input and exposes it to the guest through a read-only channel. It does not expose host paths.
3. **Disposable guest:** executes only the fixed launcher and structured argument vector. It has no credentials, network, host mounts, or route to supervisor services.
4. **Evidence sink:** receives bounded output from the supervisor after collection. The guest cannot address or mount this store.

The guest is never trusted to attest to its own isolation, completion, or evidence. The supervisor records lifecycle events and independently enforces limits. A control-plane or evidence-store outage must not cause a guest to gain additional privileges.

Proposed lifecycle:

| State | Required action | Fail-closed behavior |
|---|---|---|
| Requested | Authorize user, tenant, artifact hash and policy | Reject missing authorization or invalid artifact |
| Provisioning | Create fresh guest from pinned image digest | Destroy partial guest if isolation checks fail |
| Ready | Verify network, mounts, limits and credentials boundary | Do not launch unless every mandatory check passes |
| Running | Invoke fixed launcher with structured arguments | Enforce external CPU, memory, process, disk and time limits |
| Collecting | Stop guest and copy bounded output through supervisor | Reject oversized or malformed output |
| Verifying | Hash outputs, bind manifest and compare run identity | Mark inconclusive if evidence is incomplete or inconsistent |
| Destroyed | Remove guest, scratch storage and temporary credentials | Block further runs if cleanup cannot be confirmed |

## 9. Abuse-case and independent-verification matrix

| Abuse case | Required control | Independent test / observable evidence |
|---|---|---|
| Archive traversal or crafted paths | Validate paths before staging; no host path mapping | Malicious archive corpus; staging root remains unchanged |
| Guest attempts network access | No guest network interface or egress route | DNS, TCP, UDP and metadata-service probes fail |
| Guest attempts host/supervisor access | VM boundary, no host mounts or service credentials | Host-file and supervisor endpoint probes fail |
| Resource exhaustion | External CPU, memory, process, disk, output and wall-clock quotas | Each quota triggers bounded termination and an audit event |
| Cross-tenant read/write | Per-run scratch and tenant-scoped evidence authorization | Two-tenant isolation tests show zero cross-tenant access |
| Evidence forgery or replay | Supervisor-owned manifest, unique nonce and signed output hashes | Altered output, old nonce and mismatched artifact hash are rejected |
| Cleanup failure | Supervisor-owned teardown and cleanup verification | Injected teardown failure blocks subsequent runs and raises an alert |
| Sensitive-data leakage | Secret redaction and restricted log fields | Canary secrets do not appear in ordinary logs or telemetry |

## 10. Reproduction manifest contract

Every future run should produce a supervisor-authored manifest containing:

- schema version, investigation ID, run ID, tenant ID and one-time orchestrator nonce;
- original artifact SHA-256 and staged artifact SHA-256;
- immutable guest image digest, isolation backend and runtime/JVM identity;
- fixed launcher identity, structured argument hash, allowlisted environment hash and stdin hash;
- resource limits, timeout, start/end timestamps and termination reason;
- stdout/stderr hashes, exit code, output byte counts and cleanup result;
- supervisor signature and verification result.

The manifest must bind the final input and execution configuration. A report must distinguish **execution accepted** from **test outcome passed**. A valid signature or intact manifest does not itself prove that a test passed or that a root cause is correct.

## 11. Phase 1 design acceptance checklist

- [x] Threat actors, assets and trust boundaries documented.
- [x] Isolation alternatives and proposed direction documented.
- [x] Network, filesystem, credential and resource controls enumerated.
- [x] Fail-closed lifecycle and teardown states specified.
- [x] Abuse cases mapped to independent tests.
- [x] Reproduction manifest and evidence semantics specified.
- [ ] Independent security review completed.
- [ ] Backend isolation prototype and adversarial tests completed.
- [ ] Security sign-off granted for any customer-artifact execution.

Phase 1 remains a design deliverable. The unchecked items are release blockers, not permission to enable execution.
