from __future__ import annotations
RULES={"TZ-NPE-001":{"exceptions":{"NullPointerException"},"description":"Possible null dereference at a reference-consuming instruction."},"TZ-BOUNDS-001":{"exceptions":{"ArrayIndexOutOfBoundsException","IndexOutOfBoundsException"},"description":"Possible invalid array index at an array access."},"TZ-ARITH-001":{"exceptions":{"ArithmeticException"},"description":"Possible zero divisor at integer divide/remainder."},"TZ-CAST-001":{"exceptions":{"ClassCastException"},"description":"Possible runtime type mismatch at a checkcast instruction."},"TZ-STACK-001":{"exceptions":{"StackOverflowError"},"description":"Repeated stack frames may indicate a recursive call cycle."},"TZ-OOM-001":{"exceptions":{"OutOfMemoryError"},"description":"Crash indicates memory exhaustion; allocation-site attribution is not established."}}

def analyze(crash:dict,locations:list[dict])->list[dict]:
    results=[]
    frames=[f for e in crash.get("exceptions",[]) for f in e.get("frames",[])]
    for idx,ex in enumerate(crash.get("exceptions",[]),1):
        typ=ex.get("type","").rsplit(".",1)[-1]
        found=next(((rid,rule) for rid,rule in RULES.items() if typ in rule["exceptions"]),None)
        if not found:continue
        rid,rule=found
        related=[x.get("record",x) for x in locations if x.get("record",x).get("id")]
        support=[r for r in related if any(f.get("class") in r.get("claim","") and f.get("method") in r.get("claim","") for f in frames)][:3]
        limitations=["Static, path-insensitive candidate only; no dynamic reproduction was performed.","Instruction-level stack/local data-flow and caller analysis are incomplete."]
        if typ=="OutOfMemoryError":limitations.append("Allocation-size and heap-state evidence is unavailable.")
        results.append({"schema_version":"1.0.0","id":f"ev_candidate_{idx}","investigation_id":"inv_local","kind":"root_cause_candidate","claim":rule["description"],"source":"analyzer","module":{"name":rid,"version":"0.1.0"},"provenance":{"artifact_sha256":crash.get("artifact_sha256") or "0"*64,"input_refs":[f"crash:{typ}"]},"confidence":"low","confidence_reason":"Exception family matched a documented rule; causality has not been proven.","supports":[r["id"] for r in support],"contradicts":[],"limitations":limitations,"created_at":"2026-12-05T00:00:00Z","verified":False})
    return results
