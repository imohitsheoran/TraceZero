import { useState } from 'react';
export default function App() {
  const [file,setFile]=useState<File|null>(null);
  const [result,setResult]=useState('');
  async function inspect() {
    if(!file)return;
    const form=new FormData();form.append('file',file);
    const endpoint=file.name.endsWith('.class')?'/v1/inspect/class':'/v1/inspect/stacktrace';
    const response=await fetch(endpoint,{method:'POST',body:form});
    setResult(JSON.stringify(await response.json(),null,2));
  }
  return <main><header><span className="mark">TZ</span><div><h1>TraceZero</h1><p>Evidence-driven software investigation</p></div></header><section><h2>Start an investigation</h2><p>Upload a Java class file or Java stack trace. Uploaded files are treated as untrusted input.</p><input type="file" accept=".class,.txt,.log" onChange={e=>setFile(e.target.files?.[0]??null)}/><button disabled={!file} onClick={inspect}>Inspect artifact</button>{result&&<pre>{result}</pre>}</section></main>;
}
