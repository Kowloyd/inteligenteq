# Builds and tests the x64 VST3 and Standalone. Requires Visual Studio 2022 (C++ workload) and CMake 3.22+.
$ErrorActionPreference = "Stop"
Set-Location (Join-Path $PSScriptRoot "..")
function Run { & $args[0] $args[1..($args.Length - 1)]; if ($LASTEXITCODE -ne 0) { throw "$($args[0]) failed" } }
Run cmake --preset windows-release
Run cmake --build --preset windows-release --parallel
Run ctest --preset windows-release
Write-Host "Results: build\windows-release\ResonanceHunter_artefacts\Release"
