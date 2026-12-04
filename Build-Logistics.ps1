# Run from a 64-bit Visual Studio Developer PowerShell on Windows.
# Once the Captain bridge ABI 1.1 is installed, rebuild this addon alone.
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
# Flat repository: no source subdirectories are required for browser uploads.
$required = @('make_freight_esm.py','captain_logistics_policy.h','logistics_abi.h','logistics_engine.h','logistics_layout.h','ground_plan.h','ground_plan_test.cpp','multi_freight.h','multi_layout.h','multi_freight_test.cpp','GroundScene_0001295A.txt','logistics_module.cpp','captain_logistics_test.cpp','captain_logistics_engine_test.cpp','captainlogistics.json','README_Logistics.txt')
$missing = @($required | Where-Object { -not (Test-Path -LiteralPath (Join-Path $root $_) -PathType Leaf) })
if ($missing.Count -gt 0) { throw ('Missing repository files (upload all flat source files): ' + ($missing -join ', ')) }
Write-Host 'All required flat source files are present.'
function Run([string]$exe, [string[]]$arguments) {
    & $exe @arguments
    if ($LASTEXITCODE -ne 0) { throw "$exe failed ($LASTEXITCODE)." }
}
foreach ($tool in @('cl.exe','python')) {
    if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) { throw "Missing $tool. Use x64 Visual Studio Developer PowerShell with Python." }
}
if ($env:VSCMD_ARG_TGT_ARCH -ne 'x64') { throw 'Use an x64 Visual Studio Developer PowerShell.' }
$work = Join-Path ([System.IO.Path]::GetTempPath()) ('CaptainLogistics-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force $work | Out-Null
Push-Location $work
try {
    Run 'python' @((Join-Path $root 'make_freight_esm.py'))
    $include = '/I' + $root
    foreach ($test in @('captain_logistics_test','captain_logistics_engine_test','ground_plan_test','multi_freight_test')) {
        Run 'cl.exe' @('/nologo','/std:c++20','/EHsc','/utf-8','/O2','/MT',$include,(Join-Path $root ($test + '.cpp')),('/Fe:' + $test + '.exe'))
        Run (Join-Path $work ($test + '.exe')) @()
    }
    Run 'cl.exe' @('/nologo','/std:c++20','/EHsc','/utf-8','/O2','/MT','/LD','/DNOMINMAX','/DWIN32_LEAN_AND_MEAN',$include,(Join-Path $root 'logistics_module.cpp'),'/link','/OUT:CaptainLogistics.dll')
    $dll = Join-Path $work 'CaptainLogistics.dll'
    if (-not (Test-Path -LiteralPath $dll)) { throw 'Missing compiled Logistics DLL.' }
    $dllText = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($dll))
    foreach ($symbol in @('CaptainLogistics_Init','CaptainLogistics_Dispatch','CaptainLogistics_Page','CaptainLogistics_GroundPlan','CaptainLogistics_Route','payment verified: ')) { if (-not $dllText.Contains($symbol)) { throw "Missing $symbol" } }
    $stage = Join-Path $work 'MO2'
    New-Item -ItemType Directory -Force $stage | Out-Null
    Copy-Item -LiteralPath (Join-Path $root 'addon/CaptainLogistics.esm') -Destination $stage
    Copy-Item -LiteralPath (Join-Path $root 'README_Logistics.txt') -Destination $stage
    $web = Join-Path $stage 'SFSE/Plugins/PhoneTest/web'
    New-Item -ItemType Directory -Force $web | Out-Null
    Copy-Item -LiteralPath (Join-Path $root 'captainlogistics.json') -Destination $web
    $dest = Join-Path $stage 'SFSE/Plugins/CaptainLogistics'
    New-Item -ItemType Directory -Force $dest | Out-Null
    Copy-Item -LiteralPath $dll -Destination $dest
    Copy-Item -LiteralPath (Join-Path $root 'GroundScene_0001295A.txt') -Destination $dest
    $manifest = [ordered]@{addon='Captain Logistics';addon_version='0.3.0';requires_captain_version='0.5.28.2';requires_bridge_abi='1.1';requires_core_revision='0.5.28.6';shipment_slots=4;runtime='1.16.244.0';dll_sha256=(Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash.ToLowerInvariant();esm_sha256=(Get-FileHash -LiteralPath (Join-Path $stage 'CaptainLogistics.esm') -Algorithm SHA256).Hash.ToLowerInvariant()}
    $manifest | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $stage 'LOGISTICS_BUILD.json') -Encoding utf8
    $archive = Join-Path $root 'CaptainLogistics_v0.3.0_MO2.zip'
    Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $archive -Force
    # Existing GitHub Actions workflow uploads the old filename. Keep a byte-
    # identical alias so existing repositories require no workflow edit.
    $compat = Join-Path $root 'CaptainLogistics_v0.1.1_MO2.zip'
    Copy-Item -LiteralPath $archive -Destination $compat -Force
    Write-Host "Built independent Logistics addon v0.3.0: $archive" -ForegroundColor Green
    Write-Host "Legacy workflow artifact alias: $compat (contains v0.3.0)"
} finally { Pop-Location }
