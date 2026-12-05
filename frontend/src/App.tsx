import { useMemo, useState } from 'react';
import { downloadEvidence, saveInvestigation, sha256 } from './storage';

const MAX_BYTES = 64 * 1024 * 1024;
type EvidenceReport = {
  id: string; artifactName: string; artifactSha256: string; createdAt: string;
  artifactKind: string; status: string; evidence: Array<{ id: string; kind: string; claim: string; source: string; verified: boolean; provenance: { artifact_sha256: string; offset: string } }>;
};
const API_BASE = (import.meta as ImportMeta & { env?: { VITE_API_URL?: string } }).env?.VITE_API_URL ?? '';

export default function App() {
  const [file, setFile] = useState<File | null>(null);
  const [report, setReport] = useState<EvidenceReport | null>(null);
  const [error, setError] = useState('');
  const [busy, setBusy] = useState(false);
  const [active, setActive] = useState('overview');
  const [query, setQuery] = useState('');
  const [dragging, setDragging] = useState(false);

  const evidence = useMemo(() => report?.evidence.filter(item =>
    [item.claim, item.kind, item.source].join(' ').toLowerCase().includes(query.toLowerCase())
  ) ?? [], [report, query]);

  async function inspect() {
    if (!file) return;
    setBusy(true); setError(''); setReport(null);
    try {
      if (file.size > MAX_BYTES) throw new Error('64 MiB artifact limit exceeded.');
      const header = new Uint8Array(await file.slice(0, 8).arrayBuffer());
      const artifactKind = header.length >= 4 && header[0] === 0xca && header[1] === 0xfe && header[2] === 0xba && header[3] === 0xbe
        ? 'Java class file' : header.length >= 4 && header[0] === 0x50 && header[1] === 0x4b ? 'ZIP / JAR archive' : 'Unknown artifact';
      const digest = await sha256(file);
      let facts: EvidenceReport['evidence'] = [{
        id: `obs-${digest.slice(0, 12)}`, kind: 'observation',
        claim: `Leading bytes match the ${artifactKind} signature`, source: 'browser-header-check',
        verified: false, provenance: { artifact_sha256: digest, offset: '0x0' }
      }];
      let status = 'Header check only';
      if (API_BASE && artifactKind === 'Java class file') {
        const body = new FormData(); body.append('file', file);
        const response = await fetch(`${API_BASE}/v1/inspect/class`, { method: 'POST', body, credentials: 'include' });
        if (!response.ok) throw new Error(`Parser API returned HTTP ${response.status}`);
        const parsed = await response.json();
        facts = [{ id: `parser-${digest.slice(0, 12)}`, kind: 'observation',
          claim: `Parser accepted class ${String(parsed.class?.name ?? '(unnamed)')} and returned structural facts`,
          source: 'parser', verified: true, provenance: { artifact_sha256: digest, offset: '0x0' } }];
        status = 'Parser response received';
      }
      const next: EvidenceReport = { id: digest, artifactName: file.name, artifactSha256: digest,
        createdAt: new Date().toISOString(), artifactKind, status, evidence: facts };
      await saveInvestigation(next);
      setReport(next); setActive('evidence');
    } catch (cause) {
      setError(cause instanceof Error ? cause.message : 'Inspection failed.');
    } finally { setBusy(false); }
  }

  function chooseFile(next: File | undefined) {
    if (!next) return;
    setFile(next); setReport(null); setError(''); setActive('upload');
  }

  return <div className="app-shell">
    <aside className="sidebar">
      <a className="brand" href="#" onClick={e => { e.preventDefault(); setActive('overview'); }}>
        <span className="brand-mark">TZ</span><span><b>TraceZero</b><small>SOFTWARE INVESTIGATOR</small></span>
      </a>
      <div className="workspace-label">WORKSPACE</div>
      <nav aria-label="Main navigation">
        <button className={active === 'overview' ? 'nav-item selected' : 'nav-item'} onClick={() => setActive('overview')}>◫ <span>Overview</span></button>
        <button className={active === 'upload' ? 'nav-item selected' : 'nav-item'} onClick={() => setActive('upload')}>＋ <span>New investigation</span></button>
        <button className={active === 'evidence' ? 'nav-item selected' : 'nav-item'} onClick={() => setActive('evidence')} disabled={!report}>▤ <span>Evidence viewer</span></button>
      </nav>
      <div className="sidebar-bottom"><span className="status-dot" /> Local workspace <small>V0.2 FOUNDATION</small></div>
    </aside>
    <main className="main-panel">
      <header className="topbar"><div><span className="breadcrumb">Workspace</span><span className="crumb-sep">/</span><b>{active === 'overview' ? 'Overview' : active === 'upload' ? 'New investigation' : 'Evidence viewer'}</b></div><span className="mode-pill">● {API_BASE ? 'API CONNECTED' : 'LOCAL MODE'}</span></header>
      <div className="page-content">
        {active === 'overview' && <><div className="page-heading"><div><span className="eyebrow">INVESTIGATION WORKSPACE</span><h1>Software, under investigation.</h1><p>Inspect artifacts, preserve evidence, and keep every conclusion traceable.</p></div><button className="primary" onClick={() => setActive('upload')}>＋ New investigation</button></div>
          <div className="metric-grid"><article className="metric"><span>WORKSPACE STATUS</span><b>Ready</b><small>Browser storage available</small></article><article className="metric"><span>LATEST ARTIFACT</span><b>{report ? report.artifactName : '—'}</b><small>{report ? report.artifactKind : 'No artifact inspected yet'}</small></article><article className="metric"><span>EVIDENCE RECORDS</span><b>{report?.evidence.length ?? 0}</b><small>Current local investigation</small></article></div>
          <section className="panel"><div className="panel-title"><div><h2>Recent investigation</h2><p>Your latest local inspection</p></div><button className="text-button" onClick={() => setActive('evidence')} disabled={!report}>Open evidence →</button></div>
            {report ? <div className="recent-row"><div className="file-icon">⌁</div><div className="file-details"><b>{report.artifactName}</b><small>{report.artifactSha256.slice(0, 24)}… · {new Date(report.createdAt).toLocaleString()}</small></div><span className="neutral-pill">{report.status}</span></div> : <div className="empty-state"><div className="empty-symbol">⌕</div><b>No investigations yet</b><p>Start by adding a Java class, JAR, or diagnostic artifact.</p><button className="secondary" onClick={() => setActive('upload')}>Choose an artifact</button></div>}
          </section>
          <div className="notice"><b>Evidence-first preview</b><span>Browser header checks are unverified observations. Full parser results are marked separately. Dynamic execution is disabled.</span></div>
        </>}
        {active === 'upload' && <><div className="page-heading"><div><span className="eyebrow">START HERE</span><h1>New investigation</h1><p>Add an artifact to begin a traceable inspection.</p></div></div>
          <section className="panel upload-panel"><h2>Upload artifact</h2><p>Supported inputs: Java .class, .jar, stack traces, JVM crash logs and text diagnostics. Maximum 64 MiB.</p>
            <label className={dragging ? 'drop-zone dragging' : 'drop-zone'} onDragOver={e => { e.preventDefault(); setDragging(true); }} onDragLeave={() => setDragging(false)} onDrop={e => { e.preventDefault(); setDragging(false); chooseFile(e.dataTransfer.files[0]); }}>
              <input type="file" accept=".class,.jar,.txt,.log,.hs_err,.dump" onChange={e => chooseFile(e.target.files?.[0])} />
              <span className="upload-icon">↑</span><b>Drop an artifact here</b><span>or browse files on your device</span><small>Files stay in this browser unless an API endpoint is configured.</small>
            </label>
            {file && <div className="selected-file"><span className="file-icon">⌁</span><div><b>{file.name}</b><small>{(file.size / 1024).toFixed(1)} KB</small></div><button className="text-button" onClick={() => setFile(null)}>Remove</button></div>}
            {error && <p className="error" role="alert">{error}</p>}
            <div className="form-footer"><span>SHA-256 fingerprint is calculated before saving.</span><button className="primary" disabled={!file || busy} onClick={inspect}>{busy ? 'Inspecting…' : 'Inspect artifact →'}</button></div>
          </section>
          <div className="notice"><b>Safety boundary</b><span>TraceZero does not execute uploaded artifacts. Reproduction is marked “not run” until a separately reviewed sandbox is available.</span></div>
        </>}
        {active === 'evidence' && <><div className="page-heading"><div><span className="eyebrow">TRACEABLE FINDINGS</span><h1>Evidence viewer</h1><p>Every observation retains its artifact fingerprint and provenance.</p></div>{report && <button className="secondary" onClick={() => downloadEvidence(report.artifactName, report)}>↓ Export JSON</button>}</div>
          {report && <section className="panel"><div className="report-head"><div><h2>{report.artifactName}</h2><p>{report.artifactKind} · {report.status}</p></div><span className="neutral-pill">NOT A FINAL REPORT</span></div><div className="hash-line"><span>SHA-256</span><code>{report.artifactSha256}</code></div>
            <div className="evidence-toolbar"><b>{report.evidence.length} evidence record(s)</b><input aria-label="Filter evidence" placeholder="Filter evidence…" value={query} onChange={e => setQuery(e.target.value)} /></div>
            {evidence.map(item => <article className="evidence-card" key={item.id}><div className="evidence-top"><b>{item.kind.replaceAll('_', ' ')}</b><span className={item.verified ? 'verified-pill' : 'hypothesis-pill'}>{item.verified ? 'Verified parser fact' : 'Unverified observation'}</span></div><p>{item.claim}</p><div className="evidence-meta"><span>Source: {item.source}</span><span>Offset: {item.provenance.offset}</span><span>ID: {item.id}</span></div></article>)}
            {evidence.length === 0 && <p className="empty-filter">No evidence matches this filter.</p>}
          </section>}
        </>}
      </div>
    </main>
  </div>;
}
