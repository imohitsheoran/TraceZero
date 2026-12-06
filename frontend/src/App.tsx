import { useEffect, useMemo, useState } from 'react';
import { downloadEvidence, listInvestigations, saveInvestigation, sha256 } from './storage';

const MAX_BYTES = 64 * 1024 * 1024;
type EvidenceReport = {
  id: string; artifactName: string; artifactSha256: string; createdAt: string;
  artifactKind: string; status: string; rawPreview?: string; evidence: Array<{ id: string; kind: string; claim: string; source: string; verified: boolean; provenance: { artifact_sha256: string; offset: string } }>;
};
const API_BASE = (import.meta as ImportMeta & { env?: { VITE_API_URL?: string } }).env?.VITE_API_URL ?? '';

export default function App() {
  const [file, setFile] = useState<File | null>(null);
  const [report, setReport] = useState<EvidenceReport | null>(null);
  const [history, setHistory] = useState<EvidenceReport[]>([]);
  const [error, setError] = useState('');
  const [busy, setBusy] = useState(false);
  const [active, setActive] = useState('overview');
  const [query, setQuery] = useState('');
  const [dragging, setDragging] = useState(false);
  const [viewerTab, setViewerTab] = useState<'summary' | 'facts' | 'hex' | 'provenance' | 'activity'>('summary');

  useEffect(() => {
    let active = true;
    listInvestigations()
      .then(records => {
        if (active) setHistory(records as EvidenceReport[]);
      })
      .catch(() => {
        if (active) setError('Could not load saved investigations from this browser.');
      });
    return () => { active = false; };
  }, []);

  const evidence = useMemo(() => report?.evidence.filter(item =>
    [item.claim, item.kind, item.source].join(' ').toLowerCase().includes(query.toLowerCase())
  ) ?? [], [report, query]);

  async function inspect() {
    if (!file) return;
    setBusy(true); setError(''); setReport(null);
    try {
      if (file.size > MAX_BYTES) throw new Error('64 MiB artifact limit exceeded.');
      const previewBytes = new Uint8Array(await file.slice(0, 256).arrayBuffer());
      const header = previewBytes.slice(0, 16);
      const rawPreview = Array.from({ length: Math.ceil(previewBytes.length / 16) }, (_, row) => {
        const start = row * 16;
        const bytes = Array.from(previewBytes.slice(start, start + 16));
        const hex = bytes.map(value => value.toString(16).padStart(2, '0')).join(' ').padEnd(47, ' ');
        const ascii = bytes.map(value => value >= 32 && value <= 126 ? String.fromCharCode(value) : '.').join('');
        return start.toString(16).padStart(8, '0') + '  ' + hex + '  ' + ascii;
      }).join('\n');
      const prefix = new TextDecoder().decode(header.slice(0, 9));
      const extension = file.name.toLowerCase().split('.').pop() ?? '';
      const artifactKind = prefix === 'BYTEBR/1\n' ? 'ByteBr package'
        : header.length >= 4 && header[0] === 0xca && header[1] === 0xfe && header[2] === 0xba && header[3] === 0xbe
          ? 'Java class file' : header.length >= 4 && header[0] === 0x50 && header[1] === 0x4b
            ? 'ZIP / JAR archive' : ['txt', 'log', 'dump', 'out', 'err', 'hs_err'].includes(extension)
              ? 'JVM diagnostic artifact' : 'Unknown artifact';
      const digest = await sha256(file);
      let facts: EvidenceReport['evidence'] = [{
        id: `obs-${digest.slice(0, 12)}`, kind: 'observation',
        claim: `Leading bytes match the ${artifactKind} signature`, source: 'browser-header-check',
        verified: false, provenance: { artifact_sha256: digest, offset: '0x0' }
      }];
      const supportedArtifact = ['Java class file', 'ZIP / JAR archive', 'JVM diagnostic artifact', 'ByteBr package'].includes(artifactKind);
      if (supportedArtifact && !API_BASE && artifactKind !== 'Java class file') {
        throw new Error('This artifact needs the configured parser API. No header-only result was saved.');
      }
      let status = 'Header signature observed; structural parsing not requested';
      if (!API_BASE && artifactKind === 'Java class file') {
        const worker = new Worker('/jvm-parser.worker.js');
        const parsed = await new Promise<Record<string, unknown>>((resolve, reject) => {
          const id = crypto.randomUUID();
          const timeout = window.setTimeout(() => { worker.terminate(); reject(new Error('Local JVM parser timed out.')); }, 30000);
          worker.onmessage = (event: MessageEvent<{ id: string; ok: boolean; result?: Record<string, unknown>; error?: string }>) => {
            if (event.data?.id !== id) return;
            window.clearTimeout(timeout); worker.terminate();
            if (event.data.ok && event.data.result) resolve(event.data.result);
            else reject(new Error(event.data.error ?? 'Local JVM parser failed.'));
          };
          worker.onerror = () => { window.clearTimeout(timeout); worker.terminate(); reject(new Error('Could not load the local JVM WebAssembly parser.')); };
          file.arrayBuffer().then(buffer => worker.postMessage({ id, bytes: buffer }, [buffer])).catch(error => { window.clearTimeout(timeout); worker.terminate(); reject(error); });
        });
        const className = String(parsed.class_name ?? '(unnamed)');
        const fields = Array.isArray(parsed.fields) ? parsed.fields : [];
        const methods = Array.isArray(parsed.methods) ? parsed.methods : [];
        const interfaces = Array.isArray(parsed.interfaces) ? parsed.interfaces : [];
        facts = [
          { id: `class-${digest.slice(0, 12)}`, kind: 'class_structure',
            claim: `Parsed class ${className}; class-file version ${String(parsed.major_version ?? '?')}.`,
            source: 'jvm-parser-wasm', verified: true, provenance: { artifact_sha256: digest, offset: '0x0' } },
          ...fields.map((field, index) => ({ id: `field-${index + 1}-${digest.slice(0, 8)}`, kind: 'field',
            claim: `Field ${String((field as { name?: unknown }).name ?? '?')} ${String((field as { descriptor?: unknown }).descriptor ?? '')}`,
            source: 'jvm-parser-wasm', verified: true, provenance: { artifact_sha256: digest, offset: 'class-file:field-table' } })),
          ...methods.map((method, index) => ({ id: `method-${index + 1}-${digest.slice(0, 8)}`, kind: 'method',
            claim: `Method ${String((method as { name?: unknown }).name ?? '?')} ${String((method as { descriptor?: unknown }).descriptor ?? '')}`,
            source: 'jvm-parser-wasm', verified: true, provenance: { artifact_sha256: digest, offset: 'class-file:method-table' } })),
          ...interfaces.map((name, index) => ({ id: `interface-${index + 1}-${digest.slice(0, 8)}`, kind: 'interface',
            claim: `Implements ${String(name)}`, source: 'jvm-parser-wasm', verified: true,
            provenance: { artifact_sha256: digest, offset: 'class-file:interfaces' } }))
        ];
        status = 'Local JVM WebAssembly parser completed';
      } else if (API_BASE && supportedArtifact) {
        const body = new FormData(); body.append('file', file);
        const endpoint = artifactKind === 'Java class file' ? '/v1/inspect/class' : artifactKind === 'ZIP / JAR archive' ? '/v1/inspect/jar' : artifactKind === 'ByteBr package' ? '/v1/bytebr/verify' : '/v1/inspect/stacktrace';
        const response = await fetch(`${API_BASE}${endpoint}`, { method: 'POST', body, credentials: 'include' });
        if (!response.ok) throw new Error(`Parser API returned HTTP ${response.status}`);
        const parsed = await response.json();
        if (artifactKind === 'Java class file') {
          facts = [{ id: `parser-${digest.slice(0, 12)}`, kind: 'observation',
            claim: `Parser accepted class ${String(parsed.class?.name ?? '(unnamed)')} and returned structural facts`,
            source: 'parser', verified: true, provenance: { artifact_sha256: digest, offset: '0x0' } }];
        } else if (artifactKind === 'ByteBr package') {
          facts = [{ id: `bytebr-${digest.slice(0, 12)}`, kind: 'integrity_verification',
            claim: `ByteBr verified: original SHA-256 ${String(parsed.original_sha256 ?? 'unavailable')}, ${String(parsed.original_size ?? 0)} bytes`,
            source: 'bytebr-verifier', verified: parsed.ok === true,
            provenance: { artifact_sha256: digest, offset: '0x0' } }];
        } else if (artifactKind === 'ZIP / JAR archive') {
          facts = (parsed.entries ?? []).map((entry: { path?: string; kind?: string; sha256?: string; class_name?: string; class_version?: number; method_count?: number; field_count?: number; parse_error?: string }, index: number) => ({
            id: `jar-entry-${index + 1}-${digest.slice(0, 8)}`,
            kind: entry.kind === 'class' ? 'class_entry' : 'resource_entry',
            claim: entry.parse_error
              ? `Class entry ${String(entry.path)} could not be parsed: ${entry.parse_error}`
              : entry.kind === 'class'
                ? `Parsed ${String(entry.class_name ?? entry.path)} (class version ${String(entry.class_version ?? '?')}, ${String(entry.method_count ?? 0)} methods, ${String(entry.field_count ?? 0)} fields)`
                : `Archive resource ${String(entry.path)} fingerprinted`,
            source: 'parser', verified: !entry.parse_error,
            provenance: { artifact_sha256: digest, offset: `zip:${String(entry.path ?? index)}` }
          }));
          if (!facts.length) facts = [{ id: `jar-empty-${digest.slice(0, 8)}`, kind: 'observation',
            claim: 'JAR archive contains no regular file entries', source: 'parser', verified: true,
            provenance: { artifact_sha256: digest, offset: '0x0' } }];
        } else {
          const extracted: EvidenceReport['evidence'] = [];
          for (const [index, exception] of (parsed.exceptions ?? []).entries()) {
            extracted.push({ id: `exception-${index + 1}-${digest.slice(0, 8)}`, kind: 'exception',
              claim: `${String(exception.type ?? 'Exception')}: ${String(exception.message ?? '')}`,
              source: 'parser', verified: true,
              provenance: { artifact_sha256: digest, offset: `line:${String(exception.raw_line_no ?? 0)}` } });
            for (const [frameIndex, frame] of (exception.frames ?? []).entries()) {
              extracted.push({ id: `frame-${index + 1}-${frameIndex + 1}-${digest.slice(0, 8)}`,
                kind: 'stack_frame',
                claim: `${String(frame.class ?? '?')}.${String(frame.method ?? '?')} (${String(frame.file ?? 'unknown source')}${frame.line ? `:${frame.line}` : ''})`,
                source: 'parser', verified: true,
                provenance: { artifact_sha256: digest, offset: `line:${String(frame.raw_line_no ?? 0)}` } });
            }
          }
          for (const [index, thread] of [...(parsed.threads ?? []), ...(parsed.thread?.entries ?? [])].entries()) {
            extracted.push({ id: `thread-${index + 1}-${digest.slice(0, 8)}`, kind: 'thread',
              claim: String(thread.header ?? thread.raw ?? 'JVM thread record'),
              source: 'parser', verified: true,
              provenance: { artifact_sha256: digest, offset: '0x0' } });
          }
          if (parsed.problematic_frame) {
            extracted.push({ id: `problem-frame-${digest.slice(0, 8)}`, kind: 'problematic_frame',
              claim: String(parsed.problematic_frame), source: 'parser', verified: true,
              provenance: { artifact_sha256: digest, offset: '0x0' } });
          }
          facts = extracted.length ? extracted : [{ id: `parser-${digest.slice(0, 12)}`, kind: 'observation',
            claim: `Parser identified ${String(parsed.kind ?? 'diagnostic artifact')} but extracted no structured records`,
            source: 'parser', verified: true, provenance: { artifact_sha256: digest, offset: '0x0' } }];
        }
        status = 'Parser response received';
      }
      const next: EvidenceReport = { id: digest, artifactName: file.name, artifactSha256: digest,
        createdAt: new Date().toISOString(), artifactKind, status, rawPreview, evidence: facts };
      await saveInvestigation(next);
      setHistory(previous => [next, ...previous.filter(item => item.id !== next.id)]);
      setReport(next); setViewerTab('summary'); setQuery(''); setActive('evidence');
    } catch (cause) {
      setError(cause instanceof Error ? cause.message : 'Inspection failed.');
    } finally { setBusy(false); }
  }

  async function downloadByteBr() {
    if (!file || !API_BASE) return;
    setBusy(true); setError('');
    try {
      const body = new FormData(); body.append('file', file);
      const endpoint = report?.artifactKind === 'ZIP / JAR archive' ? '/v1/bytebr/jar' : '/v1/bytebr/class';
      const response = await fetch(`${API_BASE}${endpoint}`, { method: 'POST', body, credentials: 'include' });
      if (!response.ok) throw new Error(`ByteBr conversion returned HTTP ${response.status}`);
      const blob = await response.blob();
      const url = URL.createObjectURL(blob);
      const anchor = document.createElement('a');
      anchor.href = url; anchor.download = `${file.name}.ByteBr`;
      document.body.appendChild(anchor); anchor.click(); anchor.remove();
      URL.revokeObjectURL(url);
    } catch (cause) {
      setError(cause instanceof Error ? cause.message : 'ByteBr conversion failed.');
    } finally { setBusy(false); }
  }

  async function restoreByteBr() {
    if (!file || !API_BASE) return;
    setBusy(true); setError('');
    try {
      const body = new FormData(); body.append('file', file);
      const response = await fetch(`${API_BASE}/v1/bytebr/restore`, { method: 'POST', body, credentials: 'include' });
      if (!response.ok) throw new Error(`ByteBr restore returned HTTP ${response.status}`);
      const blob = await response.blob();
      const url = URL.createObjectURL(blob);
      const anchor = document.createElement('a');
      anchor.href = url; anchor.download = `restored-${file.name.replace(/\.ByteBr$/i, '')}`;
      document.body.appendChild(anchor); anchor.click(); anchor.remove();
      URL.revokeObjectURL(url);
    } catch (cause) {
      setError(cause instanceof Error ? cause.message : 'ByteBr restore failed.');
    } finally { setBusy(false); }
  }

  function chooseFile(next: File | undefined) {
    if (!next) return;
    if (next.size > MAX_BYTES) {
      setError('64 MiB artifact limit exceeded. Choose a smaller file.');
      return;
    }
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
        {active === 'overview' && <><div className="page-heading"><div><span className="eyebrow">YOUR WORKSPACE</span><h1>Investigation overview</h1><p>Upload a file, review what TraceZero found, and inspect its evidence.</p></div><button className="primary" onClick={() => setActive('upload')}>＋ New investigation</button></div>
          <div className="metric-grid"><article className="metric"><span>INVESTIGATIONS</span><b>{history.length}</b><small>Saved in this browser</small></article><article className="metric"><span>EVIDENCE RECORDS</span><b>{history.reduce((total, item) => total + item.evidence.length, 0)}</b><small>Across saved investigations</small></article><article className="metric"><span>LATEST FILE</span><b>{history[0]?.artifactName ?? '—'}</b><small>{history[0]?.artifactKind ?? 'Upload your first file'}</small></article></div>
          <section className="panel"><div className="panel-title"><div><h2>Recent investigation</h2><p>Open any saved investigation to inspect its results</p></div><button className="text-button" onClick={() => setActive('evidence')} disabled={!report}>Open evidence →</button></div>
            {history.length ? <div className="history-list">{history.slice(0, 8).map(item => <button className="recent-row history-item" key={item.id} onClick={() => { setReport(item); setViewerTab('summary'); setQuery(''); setActive('evidence'); }}><span className="file-icon">⌁</span><span className="file-details"><b>{item.artifactName}</b><small>{item.artifactSha256.slice(0, 24)}… · {new Date(item.createdAt).toLocaleString()}</small></span><span className="neutral-pill">{item.evidence.length} records</span></button>)}</div> : <div className="empty-state"><div className="empty-symbol">⌕</div><b>No investigations yet</b><p>Start by adding a Java class, JAR, or diagnostic artifact.</p><button className="secondary" onClick={() => setActive('upload')}>Choose an artifact</button></div>}
          </section>
          <div className="notice"><b>What these results mean</b><span>TraceZero keeps observations separate from parser facts. Uploaded files are inspected, not executed.</span></div>
        </>}
        {active === 'upload' && <><div className="page-heading"><div><span className="eyebrow">START HERE</span><h1>New investigation</h1><p>Add an artifact to begin a traceable inspection.</p></div></div>
          <section className="panel upload-panel"><h2>Upload artifact</h2><p>Supported inputs: Java .class, .jar, stack traces, JVM crash logs and text diagnostics. Maximum 64 MiB.</p>
            <label className={dragging ? 'drop-zone dragging' : 'drop-zone'} onDragOver={e => { e.preventDefault(); setDragging(true); }} onDragLeave={() => setDragging(false)} onDrop={e => { e.preventDefault(); setDragging(false); chooseFile(e.dataTransfer.files[0]); }}>
              <input type="file" accept=".class,.jar,.ByteBr,.bytebr,.txt,.log,.hs_err,.dump" onChange={e => chooseFile(e.target.files?.[0])} />
              <span className="upload-icon">↑</span><b>Drop an artifact here</b><span>or browse files on your device</span><small>Files stay in this browser unless an API endpoint is configured.</small>
            </label>
            {file && <div className="selected-file"><span className="file-icon">⌁</span><div><b>{file.name}</b><small>{(file.size / 1024).toFixed(1)} KB</small></div><button className="text-button" onClick={() => setFile(null)}>Remove</button></div>}
            {error && <p className="error" role="alert">{error}</p>}
            <div className="form-footer"><span>SHA-256 fingerprint is calculated before saving.</span><button className="primary" disabled={!file || busy} onClick={inspect}>{busy ? 'Inspecting…' : 'Inspect artifact →'}</button></div>
          </section>
          <div className="notice"><b>Safety boundary</b><span>TraceZero does not execute uploaded artifacts. Reproduction is marked “not run” until a separately reviewed sandbox is available.</span></div>
        </>}
        {active === 'evidence' && report && <><div className="page-heading"><div><span className="eyebrow">INVESTIGATION DETAILS</span><h1>{report.artifactName}</h1><p>{report.artifactKind} · Inspected {new Date(report.createdAt).toLocaleString()}</p></div><div className="header-actions"><button className="secondary" onClick={() => downloadEvidence(report.artifactName, report)}>↓ Export JSON</button>{['Java class file', 'ZIP / JAR archive'].includes(report.artifactKind) && API_BASE && <button className="secondary" disabled={busy} onClick={downloadByteBr}>{busy ? 'Converting…' : '↓ Download ByteBr'}</button>}{report.artifactKind === 'ByteBr package' && API_BASE && <button className="secondary" disabled={busy} onClick={restoreByteBr}>{busy ? 'Restoring…' : '↓ Restore original'}</button>}</div></div>
          <section className="panel">
            <div className="report-head"><div><h2>Investigation summary</h2><p>Understand what TraceZero has checked</p></div><span className="neutral-pill">{report.evidence.length} evidence records</span></div>
            <div className="hash-line"><span>SHA-256 fingerprint</span><code>{report.artifactSha256}</code></div>
            <div className="viewer-tabs" role="tablist" aria-label="Evidence views">
              <button className={viewerTab === 'summary' ? 'active' : ''} onClick={() => setViewerTab('summary')}>Summary</button>
              <button className={viewerTab === 'facts' ? 'active' : ''} onClick={() => setViewerTab('facts')}>Evidence & facts</button>
              <button className={viewerTab === 'hex' ? 'active' : ''} onClick={() => setViewerTab('hex')}>Hex preview</button>
              <button className={viewerTab === 'provenance' ? 'active' : ''} onClick={() => setViewerTab('provenance')}>File details</button>
              <button className={viewerTab === 'activity' ? 'active' : ''} onClick={() => setViewerTab('activity')}>Activity</button>
            </div>
            {viewerTab === 'summary' && <div className="viewer-content"><div className="result-callout"><b>{report.status === 'Header check only' ? 'Basic file identification completed' : 'Parser inspection response received'}</b><p>{report.evidence[0]?.claim ?? 'No observations were produced.'}</p><small>{report.status === 'Header check only' ? 'This is an initial file-header observation, not a complete parser investigation.' : 'Open Evidence & facts to inspect the records returned by the parser.'}</small></div><button className="primary" onClick={() => setViewerTab('facts')}>View evidence records →</button></div>}
            {viewerTab === 'facts' && <div className="viewer-content"><div className="evidence-toolbar"><b>{report.evidence.length} evidence record(s)</b><input aria-label="Filter evidence" placeholder="Search evidence…" value={query} onChange={e => setQuery(e.target.value)} /></div>{evidence.map(item => <article className="evidence-card" key={item.id}><div className="evidence-top"><b>{item.kind.replaceAll('_', ' ')}</b><span className={item.verified ? 'verified-pill' : 'hypothesis-pill'}>{item.verified ? 'Parser response' : 'Unverified observation'}</span></div><p>{item.claim}</p><div className="evidence-meta"><span>Source: {item.source}</span><span>Offset: {item.provenance.offset}</span><span>ID: {item.id}</span></div><details className="evidence-details"><summary>Inspect record details</summary><dl><dt>Evidence ID</dt><dd>{item.id}</dd><dt>Evidence type</dt><dd>{item.kind}</dd><dt>Artifact SHA-256</dt><dd>{item.provenance.artifact_sha256}</dd><dt>Source</dt><dd>{item.source}</dd><dt>Artifact location</dt><dd>{item.provenance.offset}</dd></dl></details></article>)}{evidence.length === 0 && <p className="empty-filter">No evidence matches this search.</p>}</div>}
            {viewerTab === 'hex' && <div className="viewer-content"><h3>Raw file preview</h3><p className="help-text">First 256 bytes of the uploaded file. Read-only preview, not disassembly.</p><pre className="hex-view">{report.rawPreview ?? 'Raw preview was not saved for this older investigation. Upload the artifact again to generate it.'}</pre></div>}
            {viewerTab === 'provenance' && <div className="viewer-content"><h3>Artifact fingerprint and provenance</h3><dl className="detail-list"><dt>Artifact name</dt><dd>{report.artifactName}</dd><dt>Detected type</dt><dd>{report.artifactKind}</dd><dt>SHA-256</dt><dd>{report.artifactSha256}</dd><dt>Inspection time</dt><dd>{new Date(report.createdAt).toLocaleString()}</dd><dt>Evidence sources</dt><dd>{report.evidence.map(item => item.source).filter((value, index, all) => all.indexOf(value) === index).join(', ') || 'None'}</dd></dl></div>}
            {viewerTab === 'activity' && <div className="viewer-content"><ol className="activity-list"><li><b>Artifact selected</b><span>{report.artifactName}</span></li><li><b>SHA-256 calculated</b><span>Fingerprint recorded for provenance</span></li><li><b>Inspection performed</b><span>{report.status}</span></li><li><b>Evidence saved</b><span>{report.evidence.length} record(s) stored in this browser</span></li></ol></div>}
          </section>
        </>}
      </div>
    </main>
  </div>;
}
