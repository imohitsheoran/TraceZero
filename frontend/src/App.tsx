import { useState } from 'react';
import { downloadEvidence, saveInvestigation, sha256 } from './storage';

const MAX_BYTES = 64 * 1024 * 1024;
export default function App() {
  const [file, setFile] = useState<File | null>(null);
  const [result, setResult] = useState<unknown>(null);
  const [error, setError] = useState('');
  const [busy, setBusy] = useState(false);
  async function inspect() {
    if (!file) return;
    setBusy(true); setError('');
    try {
      if (file.size > MAX_BYTES) throw new Error('64 MiB local artifact limit exceeded');
      const header = new Uint8Array(await file.slice(0, 8).arrayBuffer());
      const kind = header.length >= 4 && header[0] === 0xca && header[1] === 0xfe && header[2] === 0xba && header[3] === 0xbe
        ? 'java_class' : header.length >= 4 && header[0] === 0x50 && header[1] === 0x4b ? 'zip_or_jar' : 'unknown';
      const digest = await sha256(file);
      const record = {
        id: digest,
        artifactName: file.name,
        artifactSha256: digest,
        createdAt: new Date().toISOString(),
        evidence: [{ kind: 'observation', claim: 'Artifact type identified from leading bytes', value: kind,
          provenance: { artifact_sha256: digest, offset: '0x0', length: Math.min(header.length, 4) },
          limitations: ['Header recognition is not complete parsing or Java bytecode validation.'] }]
      };
      await saveInvestigation(record);
      setResult(record);
    } catch (e) { setError(e instanceof Error ? e.message : 'Local inspection failed'); }
    finally { setBusy(false); }
  }
  return <main><header><span className="mark">TZ</span><div><h1>TraceZero</h1><p>Private, browser-local investigation</p></div></header>
    <section><h2>Inspect locally</h2><p>No file is uploaded. Phase 1 foundation currently identifies artifact headers and calculates SHA-256; full JVM/WASM parsing is not yet connected.</p>
      <input type="file" accept=".class,.jar,.txt,.log" onChange={e => { setFile(e.target.files?.[0] ?? null); setResult(null); }} />
      <button disabled={!file || busy} onClick={inspect}>{busy ? 'Inspecting...' : 'Inspect artifact locally'}</button>
      {error && <p role="alert">{error}</p>}
      {result !== null && <><pre>{JSON.stringify(result, null, 2)}</pre><button onClick={() => downloadEvidence(file?.name ?? 'tracezero', result)}>Download evidence JSON</button></>}
    </section></main>;
}
