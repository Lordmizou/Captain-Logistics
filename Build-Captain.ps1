# Build a fresh Captain Controls overlay from the pinned StarPhone source snapshot.
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$captainVersion = '0.5.28.2'
$buildScriptRevision = '0.5.28.2-liga-remote-individual-logistics-bridge1.1'
$commit = 'e9bd27f24543848160e1a718e527a834a78068b3'
$patchPath = Join-Path $root 'CaptainApp.patch'
$menuPath = Join-Path $root 'captainnav.json'
$expectedCaption = 'LOCAL SHIP NETWORK // CAPTAIN CONTROLS ' + $captainVersion
$expectedDiagnostic = 'captain ' + $captainVersion + ': default landing page opened (flight controls and quests)'

function Run([string]$exe, [string[]]$arguments) {
    & $exe @arguments
    if ($LASTEXITCODE -ne 0) { throw "$exe failed ($LASTEXITCODE). See output above." }
}

# Reject an incomplete update before doing the expensive native build.
$patchText = [System.IO.File]::ReadAllText($patchPath)
$menu = [System.IO.File]::ReadAllText($menuPath) | ConvertFrom-Json
if (($menu.id -ne 'captainnav') -or (@($menu.pages.home.blocks.note) -notcontains $expectedCaption)) {
    throw "captainnav.json is not the Captain Controls $captainVersion menu. Update the root menu file together with CaptainApp.patch."
}
if (-not $patchText.Contains($expectedDiagnostic)) {
    throw "CaptainApp.patch is not the Captain Controls $captainVersion patch. Update the repository root file."
}

foreach ($tool in @('git', 'xmake', 'python')) {
    if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) {
        throw "Missing $tool. Install Git for Windows and xmake, plus Visual Studio C++ Build Tools and a Windows SDK."
    }
}

$sourceCommit = $env:GITHUB_SHA
if (-not $sourceCommit) { $sourceCommit = 'local-build' }
$patchHash = (Get-FileHash -LiteralPath $patchPath -Algorithm SHA256).Hash.ToLowerInvariant()
$menuHash = (Get-FileHash -LiteralPath $menuPath -Algorithm SHA256).Hash.ToLowerInvariant()
Write-Host "Building Captain Controls $captainVersion from repository commit $sourceCommit"
Write-Host "Build helper: $buildScriptRevision"
Write-Host "CaptainApp.patch SHA-256: $patchHash"
Write-Host "captainnav.json SHA-256: $menuHash"

$work = Join-Path ([System.IO.Path]::GetTempPath()) ('CaptainApp-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $work | Out-Null
# Windows checkout can turn the patch transport into CRLF. Git's binary-patch
# parser then reports a misleading filename-header error. Keep repository files
# intact and apply a BOM-free UTF-8/LF copy. Encoded asset bytes stay unchanged.
$applyPatchPath = Join-Path $work 'CaptainApp.apply.patch'
[System.IO.File]::WriteAllText($applyPatchPath, $patchText.Replace("`r`n", "`n"), [System.Text.UTF8Encoding]::new($false))
$appliedPatchHash = (Get-FileHash -LiteralPath $applyPatchPath -Algorithm SHA256).Hash.ToLowerInvariant()
if ($appliedPatchHash -ne '5ebcb97ba2b182a138ba8b847a7b4268cf4059d7c7d8a05a0cddf15366f3b0a7') {
    throw 'This bridge build is pinned to the original 0.5.28.2 patch. Keep your current files and rebase the bridge for newer updates.'
}
$menuNormalized = [System.IO.File]::ReadAllText($menuPath).Replace("`r`n", "`n")
$menuHasher = [System.Security.Cryptography.SHA256]::Create()
try { $normalizedMenuHash = [BitConverter]::ToString($menuHasher.ComputeHash([System.Text.Encoding]::UTF8.GetBytes($menuNormalized))).Replace('-', '').ToLowerInvariant() } finally { $menuHasher.Dispose() }
if ($normalizedMenuHash -ne '91a986be97474a4e1f60a1e93b4363f92b5d844a6db448d9ec4c3ac67352c063') {
    throw 'Captain menu differs from the verified 0.5.28.2 source. No build attempted.'
}
Write-Host "Applying UTF-8/LF patch SHA-256: $appliedPatchHash"
$src = Join-Path $work 'starfield-phone'
Run 'git' @('clone', 'https://github.com/Stevenzsc/starfield-phone.git', $src)
Push-Location $src
try {
    Run 'git' @('checkout', '--detach', $commit)
    Run 'git' @('submodule', 'update', '--init', '--recursive')
    Run 'git' @('apply', '--check', $applyPatchPath)
    Run 'git' @('apply', $applyPatchPath)
    # Optional UI/host bridge only; freight DLL is built in a separate repository.
    Run 'python' @((Join-Path $root 'LogisticsBridge/apply_bridge.py'), $src)
    # A development checkpoint may contain the finished model before the exact
    # vanilla wall snap record has been collected. Never package that state.
    $monitorManifestPath = Join-Path $src 'defaults/addons/Monitors/CAPTAIN_ADDON.json'
    $monitorManifest = [System.IO.File]::ReadAllText($monitorManifestPath) | ConvertFrom-Json
    if ($monitorManifest.wall_attachment_status -ne 'configured') {
        throw 'Wall console attachment is not configured. This is a development checkpoint, not a release. Use the completed source update.'
    }
    # These are generated internal material objects. Their final word carries
    # a native resource-kind tag and must not be randomized as an opaque GUID.
    $monitorMaterialPath = Join-Path $src 'defaults/addons/Monitors/Materials/CaptainControls/CaptainMonitorScreen.mat'
    $monitorMaterial = [System.IO.File]::ReadAllText($monitorMaterialPath) | ConvertFrom-Json
    $monitorIds = @($monitorMaterial.Objects | Where-Object { $_.ID } | ForEach-Object { $_.ID })
    if (($monitorIds.Count -ne 5) -or (@($monitorIds | Select-Object -Unique).Count -ne 5)) {
        throw 'Monitor material must contain five distinct internal object IDs.'
    }
    foreach ($monitorId in $monitorIds) {
        if ($monitorId -notmatch '^res:[0-9A-F]{8}:[0-9A-F]{8}:A[0-7][0-9A-F]{6}$') {
            throw "Monitor material has an invalid generated-resource tag: $monitorId"
        }
    }
    Push-Location 'plugin'
    try {
        Run 'xmake' @('config', '-y', '--mode=releasedbg', '--toolchain=msvc')
        foreach ($testTarget in @('CaptainGravStateTest', 'CaptainFTLGuardTest', 'CaptainContactTravelTest', 'CaptainContactsTest', 'CaptainOrbitTest', 'CaptainRadarTest', 'CaptainVesselRequestTest', 'CaptainVesselPolicyTest', 'CaptainPatrolTest', 'CaptainSystemHistoryTest', 'CaptainCruiseThrottleTest', 'CaptainHudLayoutTest', 'CaptainHudPoseTest', 'CaptainHudShaderTest', 'CaptainLandingCommandsTest', 'CaptainLandingTest', 'CaptainLogTest', 'CaptainTransitTest', 'CaptainMonitorFocusTest', 'CaptainMonitorImageTest', 'CaptainCrewGroupsTest', 'CaptainCrewSearchTest', 'CaptainDockingMotionTest')) {
            Run 'xmake' @('build', '-y', $testTarget)
            Run 'xmake' @('run', $testTarget)
        }
        Run 'xmake' @('build', '-y', 'PhoneTest')
    } finally { Pop-Location }
    $dll = @(Get-ChildItem (Join-Path $src 'plugin/build') -Filter 'PhoneTest.dll' -Recurse -File)
    if ($dll.Count -ne 1) { throw "Expected one freshly built PhoneTest.dll, found $($dll.Count)." }
    $dllText = [System.Text.Encoding]::ASCII.GetString([System.IO.File]::ReadAllBytes($dll[0].FullName))
    if (-not $dllText.Contains($expectedDiagnostic)) {
        throw "The compiled PhoneTest.dll does not contain the expected Captain Controls $captainVersion diagnostic. Refusing to package it."
    }

    $stage = Join-Path $work 'MO2'
    $plugins = Join-Path $stage 'SFSE/Plugins'
    $web = Join-Path $plugins 'PhoneTest/web'
    New-Item -ItemType Directory -Force $web | Out-Null
    Copy-Item -LiteralPath $dll[0].FullName -Destination (Join-Path $plugins 'PhoneTest.dll')
    Copy-Item -LiteralPath $menuPath -Destination (Join-Path $web 'captainnav.json')
    if (-not $dllText.Contains('captain logistics: optional DLL connected (ABI 1.1)')) {
        throw 'Missing Logistics bridge ABI 1.1 diagnostic; refusing to package.'
    }
    $manifest = [ordered]@{
        logistics_bridge_abi = '1.1'
        captain_version = $captainVersion
        build_script_revision = $buildScriptRevision
        repository_commit = $sourceCommit
        starphone_source_commit = $commit
        built_utc = [DateTime]::UtcNow.ToString('o')
        patch_sha256 = $patchHash
        applied_patch_sha256 = $appliedPatchHash
        menu_sha256 = $menuHash
        dll_sha256 = (Get-FileHash -LiteralPath $dll[0].FullName -Algorithm SHA256).Hash.ToLowerInvariant()
    }
    $manifest | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $stage 'CAPTAIN_BUILD.json') -Encoding utf8

    # Bundle independently installable companion apps/assets inside the existing artifact.
    # They do not enter the core MO2 overlay and each can be disabled separately.
    $extras = Join-Path $stage 'Optional_Addons'
    New-Item -ItemType Directory -Force $extras | Out-Null
    foreach ($addon in @('Followers', 'RealFuel', 'Monitors', 'ThirdPersonTablet')) {
        $addonSource = Join-Path $src ('defaults/addons/' + $addon)
        $addonManifestPath = Join-Path $addonSource 'CAPTAIN_ADDON.json'
        if (-not (Test-Path -LiteralPath $addonManifestPath -PathType Leaf)) {
            throw "Missing optional $addon manifest in the applied patch."
        }
        $addonManifest = [System.IO.File]::ReadAllText($addonManifestPath) | ConvertFrom-Json
        if ($addonManifest.captain_version -ne $captainVersion) {
            throw "Optional $addon requires a different Captain Controls version."
        }
        $addonVersion = if ($addonManifest.addon_version) { [string]$addonManifest.addon_version } else { $captainVersion }
        if ($addonVersion -notmatch '^\d+\.\d+\.\d+(\.\d+)?$') {
            throw "Invalid optional $addon version: $addonVersion"
        }
        $addonArchive = Join-Path $extras ('CaptainControls_' + $addon + '_v' + $addonVersion + '.zip')
        $requiredFiles = if ($addon -eq 'Monitors') {
            @('CaptainMonitorPrototype.esm', 'Meshes/CaptainControls/CaptainMonitorPrototype.nif', 'Meshes/CaptainControls/CaptainWallConsole.nif', 'Materials/CaptainControls/CaptainMonitorScreen.mat', 'Textures/CaptainControls/CaptainMonitorScreen.dds')
        } elseif ($addon -eq 'ThirdPersonTablet') {
            @('meshes/animtextdata/tables/graphs/Player_Melee.agx', 'meshes/animtextdata/tables/graphs/Player_Gun.agx')
        } elseif ($addon -eq 'Followers') {
            @('SFSE/Plugins/PhoneTest/web/captainfollowers.json')
        } else {
            @('SFSE/Plugins/PhoneTest/web/captainfuel.json')
        }
        if ($addon -eq 'Monitors') {
            if ($addonManifest.addon_version -ne '0.5.27') {
                throw 'Expected the Monitors 0.5.27 display variants.'
            }
            $geometryFiles = @($addonManifest.required_geometry_files)
            if ($geometryFiles.Count -ne 25) {
                throw 'The five displays require exactly 25 geometry assets.'
            }
            foreach ($geometryFile in $geometryFiles) {
                if ($geometryFile -notmatch '^Geometries/[a-f0-9]{20}/[a-f0-9]{20}\.mesh$') {
                    throw "Invalid wall geometry path: $geometryFile"
                }
            }
            $modelFiles = @($addonManifest.required_model_files)
            if ($modelFiles.Count -ne 5) { throw 'Expected five buildable Captain display models.' }
            foreach ($modelFile in $modelFiles) {
                if ($modelFile -notmatch '^Meshes/CaptainControls/Captain[A-Za-z]+\.nif$') { throw "Invalid display model path: $modelFile" }
            }
            $requiredFiles = @($requiredFiles) + $geometryFiles + $modelFiles
        }
        foreach ($requiredFile in $requiredFiles) {
            if (-not (Test-Path -LiteralPath (Join-Path $addonSource $requiredFile) -PathType Leaf)) {
                throw "Missing optional $addon file: $requiredFile"
            }
        }
        Compress-Archive -Path (Join-Path $addonSource '*') -DestinationPath $addonArchive -Force
    }

    # Keep the existing workflow's output path. CAPTAIN_BUILD.json records the actual version.
    $archive = Join-Path $root 'CaptainControls_v0.2_MO2.zip'
    Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $archive -Force
    Write-Host "Built and version-checked Captain Controls $captainVersion`: $archive" -ForegroundColor Green
    Write-Host 'Install as one MO2 overlay below StarPhone. Disable older Captain Controls overlays; keep StarPhone enabled.'
} finally { Pop-Location }
