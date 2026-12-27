# Builds the ts2drtrace DynamoRIO client and its self-test program into build-drtrace\ (never committed), with
# DynamoRIO's cmake package from local\tools\dynamorio (main checkout; never committed) and our MSVC 14.40 Win32 toolchain.
#   tools/drtrace/build.ps1            prints the client's path (build-drtrace\ts2drtrace.dll)
# DynamoRIO: tools/drtrace.ps1 -Setup downloads and unpacks it (docs/coverage.md, "Indirect calls of the original's own code").
param([switch]$Clean)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\..\common.ps1"
$out = "$root\build-drtrace"
$dr = Get-ChildItem "$local\tools\dynamorio\*\DynamoRIO-Windows-*\cmake\DynamoRIOConfig.cmake" -ErrorAction SilentlyContinue |
      Sort-Object FullName | Select-Object -Last 1
if (-not $dr) { throw "no DynamoRIO in $local\tools\dynamorio: run tools/drtrace.ps1 -Setup" }
if ($Clean -and (Test-Path $out)) { Remove-Item -Recurse -Force $out }
Use-MsvcEnvironment $out
$tools = "$env:VCToolsInstallDir" + 'bin\Hostx64\x86'
$cmake = Get-CMake
if (-not (Test-Path "$out\build.ninja")) {
    & $cmake -S "$PSScriptRoot" -B $out -G Ninja "-DCMAKE_MAKE_PROGRAM=$(Get-Ninja)" "-DCMAKE_C_COMPILER=$tools\cl.exe" `
        "-DCMAKE_CXX_COMPILER=$tools\cl.exe" -DCMAKE_BUILD_TYPE=RelWithDebInfo "-DDynamoRIO_DIR=$(Split-Path $dr.FullName)" | Out-Null
    if ($LASTEXITCODE) { throw "cmake configure failed ($LASTEXITCODE)" }
}
& $cmake --build $out 2>&1 | ForEach-Object { "$_" } | Where-Object { $_ -match 'error|warning' }
if ($LASTEXITCODE) { throw "build failed ($LASTEXITCODE)" }
"$out\ts2drtrace.dll"
