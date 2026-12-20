# Builds everything with g++ (MinGW / MSYS2) or MSVC (cl), runs the tests, then the demo.
#   .\build.ps1          build + test + demo
#   .\build.ps1 -Bench   also run a quick benchmark
param([switch]$Bench)
$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force build | Out-Null
$tests = Get-ChildItem tests -Filter *.cpp | ForEach-Object { $_.FullName }

function Check($what) { if ($LASTEXITCODE -ne 0) { throw "$what failed" } }

if (Get-Command g++ -ErrorAction SilentlyContinue) {
    Write-Host "Using g++"
    g++ -std=c++17 -O2 -Wall -Wextra -Iinclude -Itests $tests -o build/tests.exe;      Check "building tests"
    g++ -std=c++17 -O2 -Wall -Wextra -Iinclude src/main.cpp -o build/demo.exe;         Check "building demo"
    g++ -std=c++17 -O2 -Wall -Wextra -Iinclude src/sim_main.cpp -o build/sim.exe;      Check "building simulator"
    g++ -std=c++17 -O2 -Wall -Wextra -Iinclude src/bench_main.cpp -o build/bench.exe;  Check "building benchmark"
}
elseif (Get-Command cl -ErrorAction SilentlyContinue) {
    Write-Host "Using MSVC"
    cl /nologo /std:c++17 /EHsc /O2 /Iinclude /Itests tests\*.cpp /Fe:build\tests.exe /Fo:build\;    Check "building tests"
    cl /nologo /std:c++17 /EHsc /O2 /Iinclude src\main.cpp /Fe:build\demo.exe /Fo:build\;            Check "building demo"
    cl /nologo /std:c++17 /EHsc /O2 /Iinclude src\sim_main.cpp /Fe:build\sim.exe /Fo:build\;         Check "building simulator"
    cl /nologo /std:c++17 /EHsc /O2 /Iinclude src\bench_main.cpp /Fe:build\bench.exe /Fo:build\;     Check "building benchmark"
}
else {
    throw "No C++ compiler found. Install MSYS2 (g++) or Visual Studio Build Tools, or use the Developer PowerShell."
}

Write-Host "`n=== Tests ==="
& .\build\tests.exe
Check "tests"

Write-Host "`n=== Demo: boundary burst, limit 5 per 60 s ==="
& .\build\demo.exe
Check "demo"

Write-Host "`n=== Simulator: boundary traffic ==="
& .\build\sim.exe --pattern boundary --clients 10 --requests 10000 --limit 5
Check "simulator"

if ($Bench) {
    Write-Host "`n=== Quick benchmark ==="
    & .\build\bench.exe --quick
    Check "benchmark"
}