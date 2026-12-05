// Generated from schemas/evidence.schema.json; do not edit.

export type EvidenceKind = "location" | "instruction" | "exception_cause" | "dependency" | "observation" | "root_cause_candidate" | "reproduction";
export type EvidenceSource = "parser" | "analyzer" | "experiment" | "model_hypothesis";

export interface EvidenceRecord {
  schema_version: string;
  id: string;
  investigation_id: string;
  kind: "location" | "instruction" | "exception_cause" | "dependency" | "observation" | "root_cause_candidate" | "reproduction";
  claim: string;
  source: "parser" | "analyzer" | "experiment" | "model_hypothesis";
  module: EvidenceRecordModule;
  provenance: EvidenceRecordProvenance;
  confidence: "high" | "medium" | "low";
  confidence_reason: string;
  supports: Array<string>;
  contradicts: Array<string>;
  limitations: Array<string>;
  created_at: string;
  verified?: boolean;
  superseded_by?: string;
}

export interface InvestigationRecord {
  record_type: "investigation";
  schema_version: string;
  id: string;
  inputs: Array<InvestigationRecordInputsItem>;
  module_versions: Record<string, unknown>;
  status: "created" | "running" | "completed" | "failed";
  started_at: string;
  ended_at?: string | null;
  limitations: Array<string>;
}

export interface ReportRecord {
  record_type: "report";
  schema_version: string;
  id: string;
  investigation_id: string;
  summary: string;
  evidence_ids: Array<string>;
  verified_findings: Array<string>;
  unverified_findings: Array<string>;
  limitations: Array<string>;
  created_at: string;
}

export interface EvidenceRecordModule {
  name: string;
  version: string;
}

export interface EvidenceRecordProvenance {
  artifact_sha256: string;
  byteBr_ref?: string;
  offset?: string;
  length?: number;
  input_refs?: Array<string>;
}

export interface InvestigationRecordInputsItem {
  name: string;
  artifact_sha256: string;
}
