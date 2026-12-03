[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$WarmProfile,
    [Parameter(Mandatory)][string]$Fit,
    [string]$EditorExe = 'C:/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe',
    [string]$SharedCache = 'F:/ScalebornDDC',
    [switch]$Render,
    [switch]$Night,
    [switch]$CompareSeabed,
    [string]$SeabedShoulders,
    [switch]$InstallSeabedShoulders,
    [switch]$Infill,
    [string]$AuthorAudit,
    [string]$Mooring,
    [switch]$SaveFittedMap,
    [string]$InstalledReceipt,
    [switch]$DiagnoseBeachSwim,
    [switch]$RequireBeachCollisionFix,
    [switch]$Describe
)

$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$profile = (Resolve-Path -LiteralPath $WarmProfile).Path
$profileItem = Get-Item -LiteralPath $profile
if ($profileItem.Parent.FullName -ne (Resolve-Path -LiteralPath $env:TEMP).Path -or
    $profileItem.Name -notmatch '^ScalebornNortheastPierBaseline-[a-f0-9]{8}$' -or
    ($profileItem.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
    throw 'Use the isolated warm Northeast pier verification profile directly below TEMP'
}
$project = Join-Path $repo 'Scaleborn.uproject'
if ($AuthorAudit -and ($Render -or $Infill)) { throw 'Authoring is separate from a PIE replay' }
if ($SaveFittedMap -and (!$AuthorAudit -or !$Mooring)) {
    throw 'Saving the fitted map requires the passing rendered mooring replay and its fit'
}
if ($Mooring -and -not ($Infill -or $SaveFittedMap)) { throw 'A mooring replay includes the qualified timber fit' }
if (($Night -or $CompareSeabed) -and (!$Render -or !$InstalledReceipt)) {
    throw 'The night and seabed comparison replays require the rendered installed waterfront'
}
if ($SeabedShoulders -and !$CompareSeabed -and !$InstallSeabedShoulders) {
    throw 'Provide a candidate only for the installed comparison or its authoring transaction'
}
if ($InstallSeabedShoulders -and (!$SeabedShoulders -or !$AuthorAudit -or !$InstalledReceipt -or $SaveFittedMap)) {
    throw 'Installing seabed shoulders requires the candidate, rendered preview and installed waterfront receipt'
}
if ($Night -and $CompareSeabed) { throw 'The seabed visibility comparison uses noon exposure' }
if ($InstalledReceipt -and !$InstallSeabedShoulders -and (!$Mooring -or !$Infill -or $AuthorAudit)) {
    throw 'An installed replay needs the mooring plan and timber fit and does not author the level'
}
if ($DiagnoseBeachSwim -and (!$Mooring -or !$Infill -or $Render -or $AuthorAudit -or $InstalledReceipt)) {
    throw 'The beach A/B diagnostic requires a headless transient mooring preview'
}
if ($RequireBeachCollisionFix -and !$DiagnoseBeachSwim) {
    throw 'The beach collision regression check requires the fixed-cadence beach diagnostic'
}
$proof = if ($AuthorAudit) { (Resolve-Path -LiteralPath $AuthorAudit).Path } else { '' }
$mooringPlan = if ($Mooring) { (Resolve-Path -LiteralPath $Mooring).Path } else { '' }
$installedProof = if ($InstalledReceipt) { (Resolve-Path -LiteralPath $InstalledReceipt).Path } else { '' }
$fixture = Join-Path $PSScriptRoot $(if ($AuthorAudit) { 'audit_fjordstead_waterfront.py' } else { 'test_fjordstead_waterfront.py' })
$localCache = (Resolve-Path -LiteralPath (Join-Path $profile 'DerivedDataCache')).Path
$shared = (Resolve-Path -LiteralPath $SharedCache).Path.Replace('\', '/')
$approvedFit = (Resolve-Path -LiteralPath $Fit).Path
$fitHash = (Get-FileHash -LiteralPath $approvedFit).Hash
$fixtureHash = (Get-FileHash -LiteralPath $fixture).Hash
$layoutHash = (Get-FileHash -LiteralPath (Join-Path $PSScriptRoot 'fjordstead_layout.py')).Hash
$timberHash = if ($Infill -or $AuthorAudit) { (Get-FileHash -LiteralPath (Join-Path $PSScriptRoot 'fjordstead_timber.py')).Hash } else { $null }
$run = [Guid]::NewGuid().ToString('N').Substring(0, 8)
$slot = "FjordsteadPreview$run"
$saved = Join-Path $profile "Saved_$slot"
$archive = Join-Path $repo "Saved/PlanVerification/$slot"
$log = Join-Path $archive 'waterfront.log'
$report = Join-Path $saved 'PlanVerification/fjordstead_waterfront_preview.json'
$install = @(
    'Content/Maps/PirateBeach/LV_PirateBeach.umap'
    'Content/Scaleborn/World/Locations/LV_NortheastReach.umap'
    'Content/Scaleborn/World/ReferenceCoast/SM_NortheastReach.uasset'
    'Content/Scaleborn/World/ReferenceCoast/SM_FjordsteadNearshoreBed.uasset'
)
$shoulderAsset = 'Content/Scaleborn/World/ReferenceCoast/SM_FjordsteadSeabedShoulders.uasset'
if (Test-Path -LiteralPath (Join-Path $repo $shoulderAsset) -PathType Leaf) { $install += $shoulderAsset }
if ($DiagnoseBeachSwim) {
    $install += @(
        'Content/NativeAmericanVillage/Levels/Persistant/PL_Village.umap'
        'Content/NativeAmericanVillage/Levels/SubLevels/SL_Landscape.umap'
        'Content/NativeAmericanVillage/Levels/SubLevels/SL_Tipi.umap'
        'Content/NativeAmericanVillage/Levels/SubLevels/SL_Props.umap'
        'Content/NativeAmericanVillage/Levels/SubLevels/SL_Foliage.umap'
    )
}
$initialHashes = @{}
foreach ($file in $install) { $initialHashes[$file] = (Get-FileHash -LiteralPath (Join-Path $repo $file)).Hash }
$shoulders = if ($SeabedShoulders) { (Resolve-Path -LiteralPath $SeabedShoulders).ProviderPath } else { '' }
if ($shoulders) {
    $candidate = Get-Content -LiteralPath $shoulders -Raw | ConvertFrom-Json
    if ($candidate.installed_bed_sha256 -ne $initialHashes[$install[3]]) { throw 'Seabed candidate and installed bed hashes differ' }
}
$mooringHash = $null
if ($mooringPlan) {
    $mooringHash = (Get-FileHash -LiteralPath $mooringPlan).Hash
    $boatFit = Get-Content -LiteralPath $mooringPlan -Raw | ConvertFrom-Json
    $sourceMapHash = $initialHashes[$install[1]]
    if ($installedProof) {
        $installed = Get-Content -LiteralPath $installedProof -Raw | ConvertFrom-Json
        if (!$installed.passed -or !$installed.map_saved -or $installed.after_sha256 -ne $sourceMapHash) {
            throw 'The installed Northeast map does not match its successful authoring receipt'
        }
        $sourceMapHash = $installed.before_sha256
        if ($installed.seabed_shoulders) {
            $authorHost = Get-Content -LiteralPath (Join-Path (Split-Path -Parent $installedProof) 'host.json') -Raw | ConvertFrom-Json
            if ($authorHost.exit -ne 0 -or !$authorHost.preserved -or
                $authorHost.hash_before.($install[1]) -ne $installed.before_sha256 -or
                $authorHost.hash_after.($install[1]) -ne $installed.after_sha256 -or
                $initialHashes[$shoulderAsset] -ne $installed.asset_sha256 -or
                (Get-FileHash -LiteralPath $installed.backup).Hash -ne $installed.before_sha256) {
                throw 'The seabed shoulder receipt or backup does not match the saved waterfront'
            }
            $base = Get-Content -LiteralPath $authorHost.installed_receipt -Raw | ConvertFrom-Json
            if (!$base.passed -or !$base.map_saved -or $base.after_sha256 -ne $installed.before_sha256) {
                throw 'The seabed shoulders must extend the original fitted map'
            }
            $sourceMapHash = $base.before_sha256
        }
    }
    if ($boatFit.fit_sha256 -ne $fitHash -or $boatFit.map_sha256 -ne $sourceMapHash) {
        throw 'The mooring plan belongs to a different fitted level'
    }
}
$scriptCommand = "py __import__('runpy').run_path(__import__('os').environ['SCALEBORN_FJORDSTEAD_PREVIEW_SCRIPT'])"
if (!$AuthorAudit -and !$Mooring) { $scriptCommand = "scaleborn.ReferenceCoast.OceanCoveragePilot 1,$scriptCommand" }
if (!$AuthorAudit) { $scriptCommand = "Editor.AsyncStaticMeshPlayInEditorMode 2,Editor.AsyncTextureCompilationMaxConcurrency 1,$scriptCommand" }
$argsForEditor = @(
    ('"{0}"' -f $project), '/Engine/Maps/Entry',
    ('-UserDir="{0}"' -f $profile), "-saveddirsuffix=$slot", "-ScalebornFixtureSlot=$slot",
    ('-ExecCmds="{0}"' -f $scriptCommand),
    ('-abslog="{0}"' -f $log),
    '-DDC=(InstalledProjectPak,InstalledEnginePak,ScalebornLocal(ReadOnly=true),Local)',
    ('-ini:Engine:[DerivedDataCacheStores]:ScalebornLocal=(Type=FileSystem,Path={0})' -f $shared),
    ('-LocalDataCachePath="{0}"' -f $localCache),
    '-ini:Game:[/Script/CometforgeNPC.CometforgeSettings]:bAutoStart=False',
    '-unattended', '-nop4', '-nosplash', '-nosound', '-corelimit=3', '-windowed'
)
if ($Render) { $argsForEditor += @('-d3d12', '-RenderOffscreen', '-ResX=960', '-ResY=540') }
else { $argsForEditor += '-nullrhi' }
if ($DiagnoseBeachSwim) { $argsForEditor += @('-UseFixedTimeStep', '-FPS=30', '-LogCmds="LogMovement Verbose"') }

function Get-Headroom {
    $os = Get-CimInstance Win32_OperatingSystem
    [pscustomobject]@{
        physical = $os.FreePhysicalMemory / 1MB
        commit = $os.FreeVirtualMemory / 1MB
        profile_free = (Get-PSDrive -Name $profileItem.PSDrive.Name).Free / 1GB
        output_free = (Get-PSDrive -Name (Get-Item -LiteralPath $repo).PSDrive.Name).Free / 1GB
    }
}

$initial = Get-Headroom
if ($Describe) {
    [ordered]@{ profile = $profile; archive = $archive; fit = $approvedFit; fit_sha256 = $fitHash
        fixture_sha256 = $fixtureHash; layout_sha256 = $layoutHash; timber_sha256 = $timberHash; headroom = $initial; rendered = [bool]$Render
        author_audit_proof = $proof; mooring_plan_sha256 = $mooringHash; save_fitted_map = [bool]$SaveFittedMap
        installed_receipt = $installedProof; diagnose_beach_swim = [bool]$DiagnoseBeachSwim
        require_beach_collision_fix = [bool]$RequireBeachCollisionFix
        hashes = $initialHashes; arguments = $argsForEditor } | ConvertTo-Json -Depth 5
    return
}
if ($initial.physical -lt 24 -or $initial.commit -lt 28 -or $initial.profile_free -lt .94 -or $initial.output_free -lt .82) {
    throw "Fjordstead preview has insufficient memory or disk for startup ($($initial | ConvertTo-Json -Compress))"
}
if (Get-Process -Name 'Scaleborn*', 'UnrealEditor', 'UnrealEditor-Cmd', 'UnrealBuildTool' -ErrorAction SilentlyContinue) {
    throw 'The preview needs the exclusive Unreal process slot'
}
if ((Test-Path -LiteralPath $archive) -or (Test-Path -LiteralPath $saved)) { throw 'The fixture output already exists' }
New-Item -ItemType Directory -Path $archive | Out-Null
$variables = @{
    SCALEBORN_FJORDSTEAD_PREVIEW_PROFILE = $profile
    SCALEBORN_FJORDSTEAD_PREVIEW_RUN = $run
    SCALEBORN_FJORDSTEAD_PREVIEW_PLAN = $approvedFit
    SCALEBORN_FJORDSTEAD_PREVIEW_SCRIPT = $fixture
    SCALEBORN_FJORDSTEAD_PREVIEW_RENDER = if ($Render) { '1' } else { '0' }
    SCALEBORN_FJORDSTEAD_NIGHT = if ($Night) { '1' } else { '0' }
    SCALEBORN_FJORDSTEAD_COMPARE_SEABED = if ($CompareSeabed) { '1' } else { '0' }
    SCALEBORN_FJORDSTEAD_SEABED_SHOULDERS = $shoulders
    SCALEBORN_FJORDSTEAD_INSTALL_SEABED_SHOULDERS = if ($InstallSeabedShoulders) { '1' } else { '0' }
    SCALEBORN_FJORDSTEAD_PREVIEW_INFILL = if ($Infill) { '1' } else { '0' }
    SCALEBORN_FJORDSTEAD_AUTHOR_PROOF = $proof
    SCALEBORN_FJORDSTEAD_PREVIEW_MOORING = $mooringPlan
    SCALEBORN_FJORDSTEAD_SAVE_FITTED = if ($SaveFittedMap) { '1' } else { '0' }
    SCALEBORN_FJORDSTEAD_INSTALLED_RECEIPT = $installedProof
    SCALEBORN_FJORDSTEAD_DIAGNOSE_BEACH_SWIM = if ($DiagnoseBeachSwim) { '1' } else { '0' }
}
$restore = @{}
$owned = $null
$stop = $null
$lastHeadroom = $initial
$clock = [Diagnostics.Stopwatch]::StartNew()
try {
    foreach ($name in $variables.Keys) {
        $restore[$name] = [Environment]::GetEnvironmentVariable($name, 'Process')
        [Environment]::SetEnvironmentVariable($name, $variables[$name], 'Process')
    }
    $owned = Start-Process -FilePath $EditorExe -ArgumentList $argsForEditor -WindowStyle Hidden -PassThru -WorkingDirectory $repo
    "PID $($owned.Id), log $log"
    while (-not $owned.WaitForExit(4000)) {
        $lastHeadroom = Get-Headroom
        if ($lastHeadroom.physical -lt 11 -or $lastHeadroom.commit -lt 15 -or $lastHeadroom.profile_free -lt .75 -or
            $lastHeadroom.output_free -lt .75 -or $clock.Elapsed.TotalSeconds -gt 450) {
            $stop = 'Memory, disk or time watchdog'
            break
        }
    }
} finally {
    foreach ($name in $restore.Keys) { [Environment]::SetEnvironmentVariable($name, $restore[$name], 'Process') }
    if ($owned -and -not $owned.HasExited) { $owned.Kill(); $owned.WaitForExit(10000) | Out-Null }
    $finalHashes = @{}
    foreach ($file in $install) { $finalHashes[$file] = (Get-FileHash -LiteralPath (Join-Path $repo $file)).Hash }
    if (Test-Path -LiteralPath $report) {
        Copy-Item -LiteralPath $report -Destination $archive
        Get-ChildItem -LiteralPath (Split-Path -Parent $report) -File -Filter '*.png' |
            Copy-Item -Destination $archive
    }
    $protected = if ($SaveFittedMap -or $InstallSeabedShoulders) { $install | Where-Object { $_ -ne $install[1] } } else { $install }
    $matches = -not ($protected | Where-Object { $initialHashes[$_] -ne $finalHashes[$_] })
    $knownCache = (Test-Path -LiteralPath $log) -and
        (Select-String -LiteralPath $log -Pattern ('ScalebornLocal: Using data cache path ' + $shared + ': ReadOnly') -SimpleMatch -Quiet)
    [ordered]@{ pid = $owned.Id; exit = $owned.ExitCode; stop = $stop; seconds = $clock.Elapsed.TotalSeconds
        fit_sha256 = $fitHash; fixture_sha256 = $fixtureHash; layout_sha256 = $layoutHash; timber_sha256 = $timberHash; rendered = [bool]$Render
        author_audit_proof = $proof; mooring_plan_sha256 = $mooringHash; save_fitted_map = [bool]$SaveFittedMap
        installed_receipt = $installedProof; diagnose_beach_swim = [bool]$DiagnoseBeachSwim
        hash_before = $initialHashes; hash_after = $finalHashes; preserved = $matches; shared_read_only = $knownCache
        headroom_initial = $initial; headroom_last = $lastHeadroom } |
        ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $archive 'host.json') -Encoding utf8
}
if ($stop -or $owned.ExitCode -ne 0 -or -not $matches -or -not $knownCache -or -not (Test-Path -LiteralPath $report)) {
    throw "Fjordstead preview did not close cleanly. See $archive"
}
$evidence = Get-Content -LiteralPath $report -Raw | ConvertFrom-Json
if ($DiagnoseBeachSwim) {
    if (!$evidence.beach_swim_diagnostic_complete -or $evidence.passed) {
        throw "Fjordstead beach diagnostic stopped at $($evidence.stage). See $archive"
    }
    $regression = $null
    if ($RequireBeachCollisionFix) {
        $diagnostic = $evidence.beach_swim_diagnostic
        $released = @($diagnostic.penetration_meshes.PSObject.Properties.Value)
        if (!$diagnostic.scene_unchanged -or $released.Count -ne 2 -or
            @($released | Where-Object { $_.collision_enabled -ne 'NO_COLLISION' }).Count) {
            throw "The original water changed or a replacement mesh still has collision. See $archive"
        }
        foreach ($actorName in 'StaticMeshActor_77', 'StaticMeshActor_138') {
            $event = "Suppressing replaced village mountain .*PL_Village.*\.$actorName \(component registered: 0\)"
            if (!(Select-String -LiteralPath $log -Pattern $event -Quiet)) {
                throw "The native pre-registration check missed $actorName. See $archive"
            }
        }
        $penetration = 'ResolvePenetration: .*inside StaticMeshActor_(77|138)\.StaticMeshComponent0 at location X=(78167\.592|-31107\.350)'
        if (Select-String -LiteralPath $log -Pattern $penetration -Quiet) {
            throw "Unreal still corrected penetration into a replaced village mountain. See $archive"
        }
        $regression = foreach ($phase in 'before', 'after') {
            foreach ($name in 'stock', 'discard_animation_root_motion') {
                $attempt = $diagnostic.$phase.trials.$name
                $water = @($attempt.frames | Where-Object { $_.swimming -and $_.volume -eq $diagnostic.$phase.volume })
                if (!$attempt.entered_expected_water -or $attempt.maximum_lateral_drift_cm -gt 15 -or $water.Count -lt 18) {
                    throw "The original-volume swim drifted or ended early in $phase $name. See $archive"
                }
                [ordered]@{ phase = $phase; root_motion = $name; water_samples = $water.Count
                    maximum_lateral_drift_cm = $attempt.maximum_lateral_drift_cm }
            }
        }
        $regression | ConvertTo-Json -Depth 4 |
            Set-Content -LiteralPath (Join-Path $archive 'beach_collision_regression.json') -Encoding utf8
    }
    [ordered]@{ stage = $evidence.stage; report = (Join-Path $archive 'fjordstead_waterfront_preview.json')
        scene_unchanged = $evidence.beach_swim_diagnostic.scene_unchanged; collision_regression = $regression } | ConvertTo-Json -Depth 5
    return
}
if (-not $evidence.passed) { throw "Fjordstead preview stopped at $($evidence.stage). See $archive" }
if ($InstallSeabedShoulders) {
    if (!$evidence.map_saved -or !$evidence.seabed_shoulders -or
        $evidence.before_sha256 -ne $initialHashes[$install[1]] -or $evidence.after_sha256 -ne $finalHashes[$install[1]] -or
        $evidence.before_sha256 -eq $evidence.after_sha256 -or
        $evidence.asset_sha256 -ne (Get-FileHash -LiteralPath (Join-Path $repo $shoulderAsset)).Hash) {
        throw "Seabed shoulder authoring did not qualify. See $archive"
    }
    $evidence | Select-Object stage, untouched_actors, after_sha256, asset_sha256, backup | ConvertTo-Json
    return
}
if ($AuthorAudit) {
    if ($SaveFittedMap -and (!$evidence.map_saved -or $evidence.before_sha256 -ne $initialHashes[$install[1]] -or
        $evidence.after_sha256 -ne $finalHashes[$install[1]] -or $evidence.before_sha256 -eq $evidence.after_sha256)) {
        throw "The fitted map write failed verification. See $archive"
    }
    [ordered]@{ stage = $evidence.stage; preserved_actors = $evidence.untouched_actors
        added_parts = $evidence.parts.Count; timber = $evidence.timber; map_saved = $evidence.map_saved
        after_sha256 = $evidence.after_sha256; backup = $evidence.backup } | ConvertTo-Json -Depth 5
    return
}
[ordered]@{ first_epoch_samples = $evidence.first_epoch.walk.samples
    second_epoch_samples = $evidence.second_epoch.walk.samples
    screenshots = $evidence.screenshots } | ConvertTo-Json -Depth 5
