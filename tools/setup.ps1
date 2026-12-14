# tetorisu setup script for Windows (PowerShell 5.1+).
# Installs vcpkg if missing, installs raylib + enet through it (vcpkg.json
# manifest), then configures and builds the game with CMake.
#
# Usage (from the repo root):   powershell -ExecutionPolicy Bypass -File tools\setup.ps1
# Requires: git, CMake, Visual Studio 2022 with the "Desktop development with C++" workload.
$ErrorActionPreference = "Stop"
Set-Location (Split-Path $PSScriptRoot -Parent)

$vcpkgRoot = if ($env:VCPKG_ROOT) { $env:VCPKG_ROOT } else { "C:\vcpkg" }

if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    Write-Error "cmake not found. Install it (e.g. winget install Kitware.CMake) and re-run."
}

if (-not (Test-Path "$vcpkgRoot\vcpkg.exe")) {
    Write-Host "cloning vcpkg to $vcpkgRoot ..."
    git clone https://github.com/microsoft/vcpkg.git "$vcpkgRoot"
    & "$vcpkgRoot\bootstrap-vcpkg.bat"
}
$env:VCPKG_ROOT = $vcpkgRoot

Write-Host "installing raylib + enet via vcpkg (manifest mode, may take a few minutes)..."
& "$vcpkgRoot\vcpkg.exe" install --triplet x64-windows

cmake --preset windows-vcpkg
cmake --build --preset windows-vcpkg --configuration Release

Write-Host ""
Write-Host "Done. Run the game from the repo root (it loads data/ relative to cwd):"
Write-Host "  .\build-vcpkg\Release\tetorisu.exe"
