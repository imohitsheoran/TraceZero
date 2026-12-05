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

## 8. Phase boundary

This phase delivers the design and threat model only. It does not implement dynamic execution, run customer binaries, enable networking, or claim sandbox containment. Implementation belongs to the later reproduction phase after review and sign-off.
