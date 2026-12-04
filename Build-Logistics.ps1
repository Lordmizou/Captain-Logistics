# Run from a 64-bit Visual Studio Developer PowerShell on Windows.
# Once the Captain bridge ABI 1.1 is installed, rebuild this addon alone.
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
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
    $include = '/I' + (Join-Path $root 'src')
    foreach ($test in @('captain_logistics_test','captain_logistics_engine_test')) {
        Run 'cl.exe' @('/nologo','/std:c++20','/EHsc','/utf-8','/O2','/MT',$include,(Join-Path $root ('test/' + $test + '.cpp')),('/Fe:' + $test + '.exe'))
        Run (Join-Path $work ($test + '.exe')) @()
    }
    Run 'cl.exe' @('/nologo','/std:c++20','/EHsc','/utf-8','/O2','/MT','/LD','/DNOMINMAX','/DWIN32_LEAN_AND_MEAN',$include,(Join-Path $root 'src/logistics_module.cpp'),'/link','/OUT:CaptainLogistics.dll')
    $dll = Join-Path $work 'CaptainLogistics.dll'
    if (-not (Test-Path -LiteralPath $dll)) { throw 'Missing compiled Logistics DLL.' }
    $dllText = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($dll))
    foreach ($symbol in @('CaptainLogistics_Init','CaptainLogistics_Dispatch','CaptainLogistics_Page','payment verified: ')) { if (-not $dllText.Contains($symbol)) { throw "Missing $symbol" } }
    $stage = Join-Path $work 'MO2'
    New-Item -ItemType Directory -Force $stage | Out-Null
    Copy-Item -Path (Join-Path $root 'addon/*') -Destination $stage -Recurse -Force
    $dest = Join-Path $stage 'SFSE/Plugins/CaptainLogistics'
    New-Item -ItemType Directory -Force $dest | Out-Null
    Copy-Item -LiteralPath $dll -Destination $dest
    $manifest = [ordered]@{addon='Captain Logistics';addon_version='0.1.1';requires_captain_version='0.5.28.2';requires_bridge_abi='1.1';runtime='1.16.244.0';dll_sha256=(Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash.ToLowerInvariant();esm_sha256=(Get-FileHash -LiteralPath (Join-Path $stage 'CaptainLogistics.esm') -Algorithm SHA256).Hash.ToLowerInvariant()}
    $manifest | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $stage 'LOGISTICS_BUILD.json') -Encoding utf8
    $archive = Join-Path $root 'CaptainLogistics_v0.1.1_MO2.zip'
    Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $archive -Force
    Write-Host "Built independent Logistics addon: $archive" -ForegroundColor Green
} finally { Pop-Location }
