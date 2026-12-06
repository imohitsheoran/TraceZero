/** Browser-local investigation persistence. No artifact is uploaded to a server. */
const DB_NAME = 'tracezero-local';
const STORE = 'investigations';
const DB_VERSION = 1;
export interface LocalInvestigation {
  id: string;
  artifactName: string;
  artifactSha256: string;
  createdAt: string;
  evidence: unknown[];
}
function openDatabase(): Promise<IDBDatabase> {
  return new Promise((resolve, reject) => {
    const request = indexedDB.open(DB_NAME, DB_VERSION);
    request.onupgradeneeded = () => {
      const db = request.result;
      if (!db.objectStoreNames.contains(STORE)) db.createObjectStore(STORE, { keyPath: 'id' });
    };
    request.onerror = () => reject(request.error);
    request.onsuccess = () => resolve(request.result);
  });
}
export async function saveInvestigation(record: LocalInvestigation): Promise<void> {
  const db = await openDatabase();
  try {
    await new Promise<void>((resolve, reject) => {
      const tx = db.transaction(STORE, 'readwrite');
      tx.objectStore(STORE).put(record);
      tx.oncomplete = () => resolve();
      tx.onerror = () => reject(tx.error);
      tx.onabort = () => reject(tx.error);
    });
  } finally { db.close(); }
}
export async function listInvestigations(): Promise<LocalInvestigation[]> {
  const db = await openDatabase();
  try {
    return await new Promise((resolve, reject) => {
      const tx = db.transaction(STORE, 'readonly');
      const req = tx.objectStore(STORE).getAll();
      req.onsuccess = () => {
        const records = req.result as LocalInvestigation[];
        records.sort((a, b) => Date.parse(b.createdAt) - Date.parse(a.createdAt));
        resolve(records);
      }
      req.onerror = () => reject(req.error);
    });
  } finally { db.close(); }
}
export async function sha256(file: File): Promise<string> {
  const hash = await crypto.subtle.digest('SHA-256', await file.arrayBuffer());
  return Array.from(new Uint8Array(hash), x => x.toString(16).padStart(2, '0')).join('');
}
export function downloadEvidence(name: string, data: unknown): void {
  const blob = new Blob([JSON.stringify(data, null, 2)], { type: 'application/json' });
  const url = URL.createObjectURL(blob);
  const link = document.createElement('a');
  link.href = url;
  link.download = name.replace(/[^a-zA-Z0-9_.-]/g, '_') + '.evidence.json';
  link.click();
  setTimeout(() => URL.revokeObjectURL(url), 0);
}
