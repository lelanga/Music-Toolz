# EEzy Log Drum installer for Windows. Installs the VST3 next to this script into
# C:\Program Files\Common Files\VST3. Asks for administrator rights if needed.
$ErrorActionPreference = "Stop"
$principal = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    Start-Process powershell -Verb RunAs -ArgumentList @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "`"$PSCommandPath`"")
    exit
}
try {
    $src = Join-Path $PSScriptRoot "EEzy Log Drum.vst3"
    if (-not (Test-Path $src)) { throw "EEzy Log Drum.vst3 not found next to this script. Extract the whole zip first." }
    $vst3Dir = Join-Path $env:CommonProgramFiles "VST3"
    New-Item -ItemType Directory -Force -Path $vst3Dir | Out-Null
    $dest = Join-Path $vst3Dir "EEzy Log Drum.vst3"
    if (Test-Path $dest) { Remove-Item -Recurse -Force $dest }
    Copy-Item -Recurse -Force $src $dest
    Get-ChildItem -Recurse -File $dest | Unblock-File
    Write-Host "Installed $dest"
    Write-Host "Done. Restart your DAW or rescan plug-ins."
} catch {
    Write-Host "Install failed: $_" -ForegroundColor Red
}
Read-Host "Press Enter to close"
