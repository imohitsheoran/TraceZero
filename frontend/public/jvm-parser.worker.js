/* TraceZero JVM parser worker. The generated Emscripten module is built by CI. */
let modulePromise;
async function getModule() {
  if (!modulePromise) {
    importScripts('/wasm/tzjvm_wasm.js');
    modulePromise = self.createTzJvmModule({ locateFile: (path) => `/wasm/${path}` });
  }
  return modulePromise;
}
self.onmessage = async (event) => {
  const { id, bytes } = event.data || {};
  try {
    if (!(bytes instanceof ArrayBuffer) || bytes.byteLength === 0 || bytes.byteLength > 64 * 1024 * 1024) {
      throw new Error('Invalid class-file buffer or 64 MiB limit exceeded.');
    }
    const module = await getModule();
    const input = new Uint8Array(bytes);
    const inputPtr = module._malloc(input.byteLength);
    const lengthPtr = module._malloc(4);
    if (!inputPtr || !lengthPtr) throw new Error('WASM memory allocation failed.');
    let outputPtr = 0;
    try {
      module.HEAPU8.set(input, inputPtr);
      module.HEAPU32[lengthPtr >>> 2] = 0;
      outputPtr = module._tz_jvm_wasm_inspect(inputPtr, input.byteLength, lengthPtr);
      if (!outputPtr) throw new Error('JVM class parser rejected the file or could not serialize its facts.');
      const outputLength = module.HEAPU32[lengthPtr >>> 2];
      if (!outputLength || outputLength > 8 * 1024 * 1024) throw new Error('Invalid parser output length.');
      const json = new TextDecoder().decode(module.HEAPU8.slice(outputPtr, outputPtr + outputLength));
      self.postMessage({ id, ok: true, result: JSON.parse(json) });
    } finally {
      if (outputPtr) module._tz_jvm_wasm_free(outputPtr);
      module._free(lengthPtr);
      module._free(inputPtr);
    }
  } catch (error) {
    self.postMessage({ id, ok: false, error: error instanceof Error ? error.message : 'WASM parser failed.' });
  }
};
