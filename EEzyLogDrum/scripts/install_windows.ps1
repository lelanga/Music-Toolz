<#
.SYNOPSIS
  Installs EEzy Log Drum on Windows (x64).
.DESCRIPTION
  Copies the VST3 bundle to C:\Program Files\Common Files\VST3 and, if it was built,
  the VST2 DLL to -Vst2Dir. Removes the "downloaded from the internet" mark so hosts
  load it without prompts. Must run elevated (Program Files is admin-only).
.EXAMPLE
  powershell -ExecutionPolicy Bypass -File scripts\install_windows.ps1 -BuildDir build -Config Release
#>
param(
    [string]$BuildDir = "build",
    [string]$Config = "Release",
    [string]$Vst2Dir = "C:\Program Files\VSTPlugins"
)
$ErrorActionPreference = "Stop"

$principal = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    throw "Run this script from an elevated (Administrator) PowerShell."
}

$art = Join-Path $BuildDir "EEzyLogDrum_artefacts\$Config"
if (-not (Test-Path $art)) { throw "$art not found - build first: cmake --build $BuildDir --config $Config" }

$installed = 0

$vst3Src = Join-Path $art "VST3\EEzy Log Drum.vst3"
if (Test-Path $vst3Src) {
    $vst3Dir = Join-Path $env:CommonProgramFiles "VST3"   # C:\Program Files\Common Files\VST3
    New-Item -ItemType Directory -Force -Path $vst3Dir | Out-Null
    $dest = Join-Path $vst3Dir "EEzy Log Drum.vst3"
    if (Test-Path $dest) { Remove-Item -Recurse -Force $dest }
    Copy-Item -Recurse -Force $vst3Src $dest
    Get-ChildItem -Recurse -File $dest | Unblock-File
    Write-Host "installed: $dest"
    $installed++
}

$vst2Src = Join-Path $art "VST\EEzy Log Drum.dll"   # only exists when built with VST2_SDK_PATH
if (Test-Path $vst2Src) {
    New-Item -ItemType Directory -Force -Path $Vst2Dir | Out-Null
    $dest = Join-Path $Vst2Dir "EEzy Log Drum.dll"
    Copy-Item -Force $vst2Src $dest
    Unblock-File $dest
    Write-Host "installed: $dest"
    $installed++
}

if ($installed -eq 0) { throw "No plug-in binaries found in $art" }
Write-Host "Done. Rescan plug-ins in your DAW (FL Studio: Options > Manage plugins > Find plugins)."
