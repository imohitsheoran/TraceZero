$ErrorActionPreference = "Stop"
$required = @("py", "cmake", "javac", "corepack")
foreach ($tool in $required) {
  if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) { throw "Missing prerequisite: $tool" }
}
$java = (& javac -version 2>&1 | Out-String)
if ($java -notmatch "21") { throw "JDK 21 is required. Found: $java" }
py -3.12 -m venv .venv
& .\.venv\Scripts\python.exe -m pip install -e ".[dev]"
& .\.venv\Scripts\ruff.exe check .
& .\.venv\Scripts\python.exe schemas/generate_types.py
& .\.venv\Scripts\python.exe corpus/crashes/generate.py
& .\.venv\Scripts\python.exe -m pytest
cmake -S parser/core -B build -DTZ_ENABLE_SANITIZERS=OFF
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
corepack enable
corepack prepare pnpm@9.15.0 --activate
Push-Location frontend
pnpm install --no-frozen-lockfile
pnpm build
pnpm lint
Pop-Location
Write-Host "TraceZero local verification completed."
