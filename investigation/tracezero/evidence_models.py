# Generated from schemas/evidence.schema.json; do not edit.
from __future__ import annotations
from typing import Literal, NotRequired, TypedDict

class EvidenceRecord(TypedDict):
    schema_version: str
    id: str
    investigation_id: str
    kind: Literal["location", "instruction", "exception_cause", "dependency", "observation", "root_cause_candidate", "reproduction"]
    claim: str
    source: Literal["parser", "analyzer", "experiment", "model_hypothesis"]
    module: EvidenceRecordModule
    provenance: EvidenceRecordProvenance
    confidence: Literal["high", "medium", "low"]
    confidence_reason: str
    supports: list[str]
    contradicts: list[str]
    limitations: list[str]
    created_at: str
    verified: NotRequired[bool]
    superseded_by: NotRequired[str]

class InvestigationRecord(TypedDict):
    record_type: Literal["investigation"]
    schema_version: str
    id: str
    inputs: list[InvestigationRecordInputsItem]
    module_versions: dict[str, object]
    status: Literal["created", "running", "completed", "failed"]
    started_at: str
    ended_at: NotRequired[str | None]
    limitations: list[str]

class ReportRecord(TypedDict):
    record_type: Literal["report"]
    schema_version: str
    id: str
    investigation_id: str
    summary: str
    evidence_ids: list[str]
    verified_findings: list[str]
    unverified_findings: list[str]
    limitations: list[str]
    created_at: str

class EvidenceRecordModule(TypedDict):
    name: str
    version: str

class EvidenceRecordProvenance(TypedDict):
    artifact_sha256: str
    byteBr_ref: NotRequired[str]
    offset: NotRequired[str]
    length: NotRequired[int]
    input_refs: NotRequired[list[str]]

class InvestigationRecordInputsItem(TypedDict):
    name: str
    artifact_sha256: str
