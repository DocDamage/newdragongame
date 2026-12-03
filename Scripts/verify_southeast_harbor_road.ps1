param(
    [ValidateSet('Audit','Apply','Replay','ArenaPreflight','ArenaPreview','ArenaReward')][string]$Mode = 'Audit',
    [Parameter(Mandatory = $true)][string]$EditorExe,
    [string]$WarmProfile,
    [string]$ApprovedReport,
    [string]$ArenaPlan,
    [string]$ArenaPreflightReceipt,
    [string]$ReadOnlyDdcRoot,
    [switch]$Render,
    [switch]$CompactArenaPreview,
    [switch]$ArenaSerialAssetCompilation,
    [ValidateSet('harbor_cobblestones','turning_junction','arena_approach','arena_portal','arena_sand_and_inner_trim')]
    [string]$ArenaCaptureView,
    [ValidateRange(8,15)]
    [double]$ArenaRenderCommitFloorGiB = 15,
    [switch]$ContinueArenaEntry,
    [switch]$PreviewArenaFit
)

$ErrorActionPreference = 'Stop'
$exe = (Resolve-Path -LiteralPath $EditorExe).Path
$projectRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$project = Join-Path $projectRoot 'Scaleborn.uproject'
$gameModule = Join-Path $projectRoot 'Binaries/Win64/UnrealEditor-Scaleborn.dll'
$trackPreviewBinaries = $Mode -eq 'ArenaPreview'
if ($trackPreviewBinaries -and !(Test-Path -LiteralPath $gameModule -PathType Leaf)) { throw 'The project editor module is missing' }
$editorExeSha256 = if ($trackPreviewBinaries) { (Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash }
$gameModuleSha256 = if ($trackPreviewBinaries) { (Get-FileHash -LiteralPath $gameModule -Algorithm SHA256).Hash }
$map = Join-Path $projectRoot 'Content/Scaleborn/World/Locations/LV_SoutheastCoast.umap'
$verification = Join-Path $projectRoot 'Saved/PlanVerification'
$mapBefore = (Get-FileHash -LiteralPath $map -Algorithm SHA256).Hash
$scriptName = switch ($Mode) {
    'Replay' { 'test_southeast_harbor_road.py' }
    'ArenaPreview' { 'test_southeast_harbor_road.py' }
    'ArenaReward' { 'test_southeast_harbor_road.py' }
    'ArenaPreflight' { 'preflight_southeast_arena_assembly.py' }
    default { 'fit_southeast_harbor_road.py' }
}
$script = Join-Path $PSScriptRoot $scriptName
if (!(Test-Path -LiteralPath $script -PathType Leaf)) { throw "Missing road script at $script" }
if ($Mode -ne 'Audit') {
    if (!$ApprovedReport) { throw "$Mode requires -ApprovedReport from the preceding qualified stage" }
    $ApprovedReport = (Resolve-Path -LiteralPath $ApprovedReport).Path
    $approval = Get-Content -LiteralPath $ApprovedReport -Raw | ConvertFrom-Json
    $expectedMode = if ($Mode -eq 'Apply') { 'Audit' } else { 'Apply' }
    if ($Mode -in @('Replay', 'ArenaReward') -and $approval.operation -eq 'ArenaRoadPreservation') {
        # A post-arena map has a different SHA; only its independent read-only
        # audit and linked host receipt may replace the original road receipt.
        $python = Get-Command python -ErrorAction Stop
        & $python.Source -c 'import sys; sys.path.insert(0,sys.argv[1]); from southeast_arena_road_receipt import validate; validate(sys.argv[2],sys.argv[3])' $PSScriptRoot $projectRoot $ApprovedReport
        if ($LASTEXITCODE -ne 0) { throw 'Post-arena road preservation receipt failed provenance validation' }
        $expectedMode = 'ArenaRoadPreservation'
    }
    if (!$approval.passed -or !$approval.finished -or !$approval.qualified -or
        $approval.operation -ne $expectedMode -or $approval.map_after_sha256 -ne $mapBefore) {
        throw "$Mode requires a qualified $expectedMode receipt for current map SHA $mapBefore"
    }
} elseif ($ApprovedReport) {
    throw 'Audit does not take an approval report'
}
if ($Render -and $Mode -notin @('Replay','ArenaPreview')) { throw 'Render is available for the read-only Replay and ArenaPreview stages' }
if ($PSBoundParameters.ContainsKey('ArenaRenderCommitFloorGiB') -and (!$Render -or $Mode -ne 'ArenaPreview')) {
    throw 'ArenaRenderCommitFloorGiB is available only for rendered Arena previews'
}
if ($CompactArenaPreview -and (!$Render -or $Mode -ne 'ArenaPreview')) { throw 'CompactArenaPreview requires rendered ArenaPreview' }
if ($ArenaSerialAssetCompilation -and $Mode -ne 'ArenaPreview') { throw 'ArenaSerialAssetCompilation requires ArenaPreview' }
if ($ArenaCaptureView -and (!$Render -or $Mode -ne 'ArenaPreview')) { throw 'ArenaCaptureView requires rendered ArenaPreview' }
if ($ContinueArenaEntry -and $Mode -ne 'Replay') { throw 'ContinueArenaEntry is available for the read-only Replay stage' }
if ($PreviewArenaFit -and $Mode -ne 'ArenaPreflight') { throw 'PreviewArenaFit is available for the read-only ArenaPreflight stage' }
if ($Mode -in @('ArenaPreflight','ArenaPreview')) {
    if (!$ArenaPlan) { throw "$Mode requires -ArenaPlan from the dry fit" }
    $ArenaPlan = (Resolve-Path -LiteralPath $ArenaPlan).Path
    $arenaInput = Get-Content -LiteralPath $ArenaPlan -Raw | ConvertFrom-Json
    if ($arenaInput.map_sha256 -ne $mapBefore -or $arenaInput.expected_actor_count -ne 55) {
        throw "$Mode requires the 55-role dry fit for the installed map SHA"
    }
} elseif ($ArenaPlan) {
    throw 'ArenaPlan is available for ArenaPreflight and ArenaPreview'
}
if ($Mode -eq 'ArenaPreview') {
    if (!$ArenaPreflightReceipt) { throw 'ArenaPreview requires -ArenaPreflightReceipt' }
    $ArenaPreflightReceipt = (Resolve-Path -LiteralPath $ArenaPreflightReceipt).Path
    $prior = Get-Content -LiteralPath $ArenaPreflightReceipt -Raw | ConvertFrom-Json
    if (!$prior.passed -or !$prior.finished -or !$prior.no_save_candidate -or $prior.operation -ne 'ArenaPreflight' -or
        $prior.map_before_sha256 -ne $mapBefore -or $prior.map_after_sha256 -ne $mapBefore -or
        $prior.dry_fit_sha256 -ne (Get-FileHash -LiteralPath $ArenaPlan -Algorithm SHA256).Hash) {
        throw 'ArenaPreview requires a passed no-save candidate for this exact installed map and dry fit'
    }
} elseif ($ArenaPreflightReceipt) {
    throw 'ArenaPreflightReceipt is available for ArenaPreview'
}

$profileParent = (Resolve-Path -LiteralPath $env:TEMP).Path
$runId = [Guid]::NewGuid().ToString('N').Substring(0,8)
$profileName = "ScalebornHarborArenaRoad-$runId"
$caseName = "ScalebornHarborArenaRoad-$Mode-$runId"
$slot = "HarborArenaRoad_$runId"
if ($WarmProfile) {
    $profile = (Resolve-Path -LiteralPath $WarmProfile).Path
    $item = Get-Item -LiteralPath $profile
    if (!$item.PSIsContainer -or (Split-Path -Parent $profile) -ne $profileParent -or
        (Split-Path -Leaf $profile) -cnotmatch '^Scaleborn(?:HarborArenaRoad|SoutheastPierReload)-[a-f0-9]{8}$' -or
        ($item.Attributes -band [System.IO.FileAttributes]::ReparsePoint)) {
        throw 'WarmProfile must be an existing isolated Harbor Arena Road or Southeast Pier replay directly under TEMP'
    }
} else {
    $profile = Join-Path $profileParent $profileName
    if (Test-Path -LiteralPath $profile) { throw 'The fresh road profile name is already in use' }
}
$localDdc = Join-Path $profile 'DerivedDataCache'
$log = Join-Path $verification "$caseName.log"
$report = Join-Path $verification "$caseName.json"
$receipt = Join-Path $verification "$caseName-receipt.json"
$captureDir = Join-Path $verification "$caseName-frames"
$pieReport = Join-Path $profile "Saved/PlanVerification/$slot.json"
$primary = Join-Path $profile "Saved/SaveGames/ScalebornInventoryPIE_$slot.sav"
$previous = Join-Path $profile "Saved/SaveGames/ScalebornInventoryPIE_${slot}_Previous.sav"
foreach ($path in @($log, $report, $receipt, $captureDir, $pieReport, $primary, $previous)) {
    if (Test-Path -LiteralPath $path) { throw "Fixture output or save already exists at $path" }
}
$combat = $Mode -eq 'ArenaReward'
$arenaPreview = $Mode -eq 'ArenaPreview'
if ($combat -or $arenaPreview) {
    foreach ($suffix in @('_Legacy','_Campaign2','_Campaign3','_Campaign2_Previous','_Campaign3_Previous')) {
        $variant = Join-Path $profile "Saved/SaveGames/ScalebornInventoryPIE_${slot}$suffix.sav"
        if (Test-Path -LiteralPath $variant) { throw "The migrated or additional fixture slot exists at $variant" }
    }
}

function Get-ProtectedSaveManifest {
    $manifest = [ordered]@{}
    $saveFolder = Join-Path $profile 'Saved/SaveGames'
    $ownedNames = @([IO.Path]::GetFileName($primary), [IO.Path]::GetFileName($previous))
    foreach ($folder in @((Join-Path $profile 'Saved'), $saveFolder)) {
        if (Test-Path -LiteralPath $folder) {
            $item = Get-Item -LiteralPath $folder
            if (!$item.PSIsContainer -or $item.Attributes.HasFlag([IO.FileAttributes]::ReparsePoint)) {
                throw "Expected an ordinary isolated save directory at $folder"
            }
        }
    }
    if (Test-Path -LiteralPath $saveFolder) {
        foreach ($save in Get-ChildItem -LiteralPath $saveFolder -Filter '*.sav' -File -Force | Sort-Object Name) {
            if ($save.Attributes.HasFlag([IO.FileAttributes]::ReparsePoint)) { throw "Unexpected linked save at $($save.FullName)" }
            if ($save.Name -notin $ownedNames) {
                $manifest[$save.Name] = (Get-FileHash -LiteralPath $save.FullName -Algorithm SHA256).Hash
            }
        }
    }
    return ($manifest | ConvertTo-Json -Compress)
}

function Get-Headroom {
    $os = Get-CimInstance -ClassName Win32_OperatingSystem
    $readings = (Get-Counter -Counter @('\Memory\Commit Limit', '\Memory\Committed Bytes')).CounterSamples
    $limit = ($readings | Where-Object Path -Like '*\commit limit').CookedValue
    $used = ($readings | Where-Object Path -Like '*\committed bytes').CookedValue
    if (!$limit -or !$used) { throw 'Could not read Windows commit counters' }
    [pscustomobject]@{ PhysicalGiB = $os.FreePhysicalMemory / 1MB; CommitGiB = ($limit - $used) / 1GB }
}

$ready = Get-Headroom
if ($ready.PhysicalGiB -lt 24 -or $ready.CommitGiB -lt 28) {
    throw ('24 GiB physical and 28 GiB commit required, currently {0:N1}/{1:N1}' -f $ready.PhysicalGiB, $ready.CommitGiB)
}
[double]$lowestPhysicalGiB = $ready.PhysicalGiB
[double]$lowestCommitGiB = $ready.CommitGiB
$lastHeadroom = $ready
$other = @(Get-Process -Name UnrealEditor,UnrealEditor-Cmd,Scaleborn -ErrorAction SilentlyContinue)
if ($other.Count) { throw "Wait for the active Unreal processes to exit (PID $($other.Id -join ', '))" }
$protectedSavesBefore = if ($combat -or $arenaPreview) { Get-ProtectedSaveManifest }
$profileDrive = (Split-Path -Qualifier $profile).TrimEnd(':')
$diskFloorGiB = 0.55
[double]$lowestProfileFreeGiB = (Get-PSDrive -Name $profileDrive).Free / 1GB
if ($lowestProfileFreeGiB -lt $diskFloorGiB) { throw "Free space on profile volume $profileDrive is below $diskFloorGiB GiB" }
$cacheArguments = @('-DDC=(InstalledProjectPak,InstalledEnginePak,Local)')
if ($ReadOnlyDdcRoot) {
    $sharedDdc = (Resolve-Path -LiteralPath $ReadOnlyDdcRoot).Path.Replace('\', '/')
    if (!(Test-Path -LiteralPath $sharedDdc -PathType Container) -or $sharedDdc -match '[,"\r\n]') {
        throw 'ReadOnlyDdcRoot must be a directory that can be represented in the Unreal DDC command line'
    }
    $cacheArguments = @(
        '-DDC=(InstalledProjectPak,InstalledEnginePak,ScalebornLocal(ReadOnly=true),Local)',
        ('"-ini:Engine:[DerivedDataCacheStores]:ScalebornLocal=(Type=FileSystem,Path={0})"' -f $sharedDdc)
    )
}
New-Item -ItemType Directory -Path $verification,$localDdc -Force | Out-Null

$env:SCALEBORN_HARBOR_ROAD_SCRIPT = $script
$env:SCALEBORN_HARBOR_ROAD_PROFILE = $profile
$env:SCALEBORN_HARBOR_ROAD_RUN = $runId
$env:SCALEBORN_HARBOR_ROAD_MAP_SHA256 = $mapBefore
$env:SCALEBORN_HARBOR_ROAD_REPORT = $report
$env:SCALEBORN_HARBOR_ROAD_AUDIT = if ($Mode -eq 'Apply') { $ApprovedReport } else { '' }
$env:SCALEBORN_HARBOR_ROAD_APPLIED = if ($Mode -in @('Replay', 'ArenaPreflight', 'ArenaPreview', 'ArenaReward')) { $ApprovedReport } else { '' }
$env:SCALEBORN_ARENA_DRY_FIT = if ($Mode -in @('ArenaPreflight','ArenaPreview')) { $ArenaPlan } else { '' }
$env:SCALEBORN_ARENA_PREFLIGHT_RECEIPT = if ($arenaPreview) { $ArenaPreflightReceipt } else { '' }
$env:SCALEBORN_ARENA_PREVIEW = if ($PreviewArenaFit) { '1' } else { '' }
$env:SCALEBORN_HARBOR_ROAD_CAPTURE_DIR = if ($Render) { $captureDir } else { '' }
$env:SCALEBORN_HARBOR_ROAD_CONTINUE = if ($ContinueArenaEntry) { '1' } else { '' }
$env:SCALEBORN_HARBOR_ARENA_REWARD = if ($combat) { '1' } else { '' }
$env:SCALEBORN_ARENA_COMPACT_RENDER = if ($CompactArenaPreview) { '1' } else { '' }
$env:SCALEBORN_ARENA_CAPTURE_VIEW = if ($ArenaCaptureView) { $ArenaCaptureView } else { '' }
$env:SCALEBORN_ARENA_SERIAL_COMPILATION = if ($ArenaSerialAssetCompilation) { '1' } else { '' }
$rhiArguments = if ($CompactArenaPreview) { @('-d3d12', '-ResX=960', '-ResY=540') }
                elseif ($Render) { @('-d3d12', '-ResX=1280', '-ResY=720') } else { @('-nullrhi') }
$execCommands = if ($ArenaSerialAssetCompilation) {
    '-ExecCmds="Editor.AsyncStaticMeshPlayInEditorMode 0,py __import__(''runpy'').run_path(__import__(''os'').environ[''SCALEBORN_HARBOR_ROAD_SCRIPT''])"'
} else {
    '-ExecCmds="py __import__(''runpy'').run_path(__import__(''os'').environ[''SCALEBORN_HARBOR_ROAD_SCRIPT''])"'
}
$assetCompilationArguments = if ($ArenaSerialAssetCompilation) {
    @('-asyncstaticmeshcompilationmaxconcurrency=1', '-asynctexturecompilationmaxconcurrency=1')
} else { @() }
$arguments = @(
    ('"{0}"' -f $project), '/Engine/Maps/Entry',
    $execCommands,
    ('-UserDir="{0}"' -f $profile), ('-abslog="{0}"' -f $log), "-ScalebornFixtureSlot=$slot",
    ('-LocalDataCachePath="{0}"' -f $localDdc),
    '-ini:Game:[/Script/CometforgeNPC.CometforgeSettings]:bAutoStart=False',
    '-unattended', '-nosplash', '-windowed', '-nosound', '-nop4', '-corelimit=3'
) + $cacheArguments + $rhiArguments + $assetCompilationArguments
$editor = Start-Process -FilePath $exe -ArgumentList $arguments -WorkingDirectory $projectRoot -WindowStyle Hidden -PassThru
$clock = [Diagnostics.Stopwatch]::StartNew()
$watchdogMinutes = if ($combat) { 12 } else { 8 }
$runtimeCommitFloorGiB = $ArenaRenderCommitFloorGiB
$runtimePhysicalFloorGiB = 11
$termination = $null
$nextMemorySample = 0.
$memorySamples = [System.Collections.Generic.List[object]]::new()
Write-Output "PID $($editor.Id), profile $profile, slot $slot, log $log"
while (!$editor.WaitForExit(2000)) {
    [double]$diskFreeGiB = (Get-PSDrive -Name $profileDrive).Free / 1GB
    $lowestProfileFreeGiB = [Math]::Min($lowestProfileFreeGiB, $diskFreeGiB)
    if ($diskFreeGiB -lt $diskFloorGiB) { $termination = 'profile disk guard' }
    if (!$termination -and $clock.Elapsed.TotalSeconds -ge $nextMemorySample) {
        $headroom = $null
        try { $headroom = Get-Headroom }
        catch { Write-Warning 'Memory counters were temporarily unavailable' }
        if ($headroom) {
            $lastHeadroom = $headroom
            $lowestPhysicalGiB = [Math]::Min($lowestPhysicalGiB, $headroom.PhysicalGiB)
            $lowestCommitGiB = [Math]::Min($lowestCommitGiB, $headroom.CommitGiB)
            $processPrivate = $null; $processWorkingSet = $null
            try {
                $editor.Refresh()
                if (!$editor.HasExited) { $processPrivate = $editor.PrivateMemorySize64; $processWorkingSet = $editor.WorkingSet64 }
            } catch { Write-Warning 'Editor process memory counters were temporarily unavailable' }
            $memorySamples.Add([pscustomobject]@{ ElapsedSeconds = $clock.Elapsed.TotalSeconds;
                PhysicalGiB = $headroom.PhysicalGiB; CommitGiB = $headroom.CommitGiB;
                ProcessPrivateBytes = $processPrivate; ProcessWorkingSetBytes = $processWorkingSet })
        }
        if ($headroom -and ($headroom.PhysicalGiB -lt $runtimePhysicalFloorGiB -or
            $headroom.CommitGiB -lt $runtimeCommitFloorGiB)) { $termination = 'memory guard' }
        $nextMemorySample = $clock.Elapsed.TotalSeconds + 5.
    }
    if (!$termination -and $clock.Elapsed.TotalMinutes -gt $watchdogMinutes) { $termination = "$watchdogMinutes-minute watchdog" }
    if ($termination) {
        if (!$editor.HasExited) { $editor.Kill() }
        $editor.WaitForExit()
        break
    }
}
$clock.Stop()
if (($Mode -eq 'Replay' -or $combat -or $arenaPreview) -and (Test-Path -LiteralPath $pieReport -PathType Leaf)) {
    Copy-Item -LiteralPath $pieReport -Destination $report
}
$mapAfter = (Get-FileHash -LiteralPath $map -Algorithm SHA256).Hash
$binaryInputsUnchanged = if ($trackPreviewBinaries) {
    $editorExeSha256 -eq (Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash -and
        $gameModuleSha256 -eq (Get-FileHash -LiteralPath $gameModule -Algorithm SHA256).Hash
} else { $true }
$noSaves = !(Test-Path -LiteralPath $primary) -and !(Test-Path -LiteralPath $previous)
$protectedSavesUnchanged = if ($combat -or $arenaPreview) { $protectedSavesBefore -ceq (Get-ProtectedSaveManifest) }
$fixtureSaveSha = if ($combat -and (Test-Path -LiteralPath $primary -PathType Leaf)) {
    (Get-FileHash -LiteralPath $primary -Algorithm SHA256).Hash
}
$reportSha256 = if (Test-Path -LiteralPath $report -PathType Leaf) { (Get-FileHash -LiteralPath $report -Algorithm SHA256).Hash }
[pscustomobject]@{
    Mode = $Mode; Pid = $editor.Id; ExitCode = $editor.ExitCode; ElapsedSeconds = $clock.Elapsed.TotalSeconds
    Termination = $termination; Profile = $profile; Slot = $slot; Log = $log; Report = $report; SaveSlotsAbsent = $noSaves
    ReportSha256 = $reportSha256
    EditorExecutable = $exe; EditorExecutableSha256 = $editorExeSha256
    GameModule = $gameModule; GameModuleSha256 = $gameModuleSha256; BinaryInputsUnchanged = $binaryInputsUnchanged
    LowestProfileFreeGiB = $lowestProfileFreeGiB; Render = [bool]$Render; CaptureDirectory = if ($Render) { $captureDir }
    CompactArenaPreview = [bool]$CompactArenaPreview
    ArenaCaptureView = $ArenaCaptureView
    ArenaSerialAssetCompilation = [bool]$ArenaSerialAssetCompilation
    RequestedLoaderSettings = if ($ArenaSerialAssetCompilation) { [pscustomobject]@{
        StaticMeshCompilationMaxConcurrency = 1; TextureCompilationMaxConcurrency = 1; StaticMeshPlayInEditorMode = 0
    } } else { $null }
    StartupPhysicalGiB = $ready.PhysicalGiB; StartupCommitGiB = $ready.CommitGiB
    RuntimePhysicalFloorGiB = $runtimePhysicalFloorGiB; RuntimeCommitFloorGiB = $runtimeCommitFloorGiB
    LowestPhysicalGiB = $lowestPhysicalGiB; LowestCommitGiB = $lowestCommitGiB
    LastSamplePhysicalGiB = $lastHeadroom.PhysicalGiB; LastSampleCommitGiB = $lastHeadroom.CommitGiB
    MemorySamples = $memorySamples.ToArray()
    ContinueArenaEntry = [bool]$ContinueArenaEntry
    PreviewArenaFit = [bool]$PreviewArenaFit
    ProtectedSavesUnchanged = $protectedSavesUnchanged; FixtureSaveSha256 = $fixtureSaveSha
    Map = $map; BeforeSha256 = $mapBefore; AfterSha256 = $mapAfter
} | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $receipt -Encoding utf8NoBOM
Write-Output "Receipt $receipt"
if ((!$combat -and !$noSaves) -or (($combat -or $arenaPreview) -and !$protectedSavesUnchanged) -or !$binaryInputsUnchanged -or
    ($mapBefore -ne $mapAfter -and $Mode -ne 'Apply')) {
    throw "The fixture wrote a save or unexpectedly changed the map. See $receipt"
}
if ($termination -or $editor.ExitCode -ne 0 -or !(Test-Path -LiteralPath $report -PathType Leaf)) {
    throw "The editor did not finish the road $Mode stage. See $log"
}
$result = Get-Content -LiteralPath $report -Raw | ConvertFrom-Json
if (!$result.finished -or !$result.passed -or ($Mode -eq 'Apply' -and $result.map_after_sha256 -ne $mapAfter)) {
    throw "The road $Mode stage did not pass. See $report"
}
if ($combat -and (!$result.arena_reward.passed -or !$fixtureSaveSha -or $result.arena_reward.final_save_sha256 -ne $fixtureSaveSha)) {
    throw "ArenaReward requires a completed two-round native reward and matching disposable save. See $report"
}
if ($arenaPreview -and ($result.operation -ne 'ArenaPreview' -or $result.map_after_sha256 -ne $mapAfter -or
    $result.arena_entry.gate.body_projection.intersecting_rays -ne 0 -or $result.editor_protection.actor_count -ne 1805)) {
    throw "ArenaPreview requires protected geometry and a clear grounded gate passage. See $report"
}
if ($Render) {
    $images = @($result.rendered_views | ForEach-Object { $_.image })
    $expectedFrames = if ($ArenaCaptureView) { 1 } elseif ($arenaPreview) { 5 } else { 3 }
    if ($images.Count -ne $expectedFrames -or @($images | Where-Object { !(Test-Path -LiteralPath $_ -PathType Leaf) }).Count) {
        throw "Rendered replay did not record all $expectedFrames grounded frames. See $report"
    }
    if ($ArenaCaptureView -and [IO.Path]::GetFileNameWithoutExtension($images[0]) -cne $ArenaCaptureView) {
        throw "The recorded frame does not match the requested view. See $report"
    }
}
Write-Output "Report $report"
