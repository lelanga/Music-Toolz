# usage: build.ps1 -Zips <dir with Windows zips> -Version <x.y> -Out <dir>
# Extracts every plug-in zip, generates the Inno Setup script (one component per VST3) and compiles it.
param([Parameter(Mandatory)][string]$Zips, [Parameter(Mandatory)][string]$Version, [Parameter(Mandatory)][string]$Out)
$ErrorActionPreference = "Stop"
$here = $PSScriptRoot
$work = Join-Path ([IO.Path]::GetTempPath()) ("eezy-bundle-" + [guid]::NewGuid())
$payload = Join-Path $work "payload"
New-Item -ItemType Directory -Force -Path $payload, $Out | Out-Null
foreach ($z in Get-ChildItem -Path $Zips -Filter "*-Windows-x64.zip") { Expand-Archive -Path $z.FullName -DestinationPath (Join-Path $work "x") -Force }
$bundles = Get-ChildItem -Path (Join-Path $work "x") -Recurse -Directory -Filter "*.vst3"
if (-not $bundles) { throw "No .vst3 found in the zips" }
$components = @(); $files = @()
foreach ($b in $bundles) {
    $id = "p_" + ($b.BaseName -replace "[^A-Za-z0-9]", "").ToLower()
    Copy-Item -Recurse -Force $b.FullName (Join-Path $payload $b.Name)
    $components += "Name: `"$id`"; Description: `"$($b.BaseName) (VST3)`"; Types: full custom"
    $files += "Source: `"{#Payload}\$($b.Name)\*`"; DestDir: `"{commoncf64}\VST3\$($b.Name)`"; Components: $id; Flags: recursesubdirs ignoreversion createallsubdirs"
}
$iss = (Get-Content (Join-Path $here "EEzy-Bundle.iss.in") -Raw).Replace(";@COMPONENTS@", ($components -join "`r`n")).Replace(";@FILES@", ($files -join "`r`n"))
$issPath = Join-Path $work "bundle.iss"
Set-Content -Path $issPath -Value $iss -Encoding UTF8
$iscc = (Get-Command iscc -ErrorAction SilentlyContinue).Source
if (-not $iscc) { $iscc = @("${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe", "$env:ProgramFiles\Inno Setup 6\ISCC.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1 }
if (-not $iscc) { choco install innosetup -y --no-progress | Out-Host; $iscc = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe" }
& $iscc "/DAppVersion=$Version" "/DPayload=$payload" "/DOutDir=$((Resolve-Path $Out).Path)" $issPath
if ($LASTEXITCODE -ne 0) { throw "ISCC failed ($LASTEXITCODE)" }
Write-Host "Built $Out\EEzy-Plugins-Bundle-Windows-Setup.exe"
