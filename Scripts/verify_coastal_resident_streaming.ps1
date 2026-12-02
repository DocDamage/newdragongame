param(
    [Parameter(Mandatory = $true)][string]$WarmProfile,
    [string]$EditorExe = 'C:/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe'
)

$ErrorActionPreference = 'Stop'
$projectRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$project = Join-Path $projectRoot 'Scaleborn.uproject'
$verification = Join-Path $projectRoot 'Saved/PlanVerification'
$fixture = Join-Path $PSScriptRoot 'test_coastal_resident_streaming.py'
$editorExeFull = (Resolve-Path -LiteralPath $EditorExe).Path
if (!(Test-Path -LiteralPath $editorExeFull -PathType Leaf) -or !(Test-Path -LiteralPath $fixture -PathType Leaf)) {
    throw 'The Editor executable and coastal resident Python fixture are required'
}
$profile = (Resolve-Path -LiteralPath $WarmProfile).Path
$tempRoot = (Resolve-Path -LiteralPath $env:TEMP).Path
if ([System.IO.Path]::GetPathRoot($tempRoot) -ne 'C:\' -or (Split-Path -Parent $profile) -ne $tempRoot -or
    (Split-Path -Leaf $profile) -cnotmatch '^ScalebornNortheastPierBaseline-[a-f0-9]{8}$' -or
    ((Get-Item -LiteralPath $profile).Attributes -band [System.IO.FileAttributes]::ReparsePoint)) {
    throw 'Provide the existing isolated C: Northeast pier baseline profile directly below TEMP'
}
$cache = Join-Path $profile 'Intermediate'
$ddc = Join-Path $profile 'DerivedDataCache'
if (!(Test-Path -LiteralPath (Join-Path $cache 'CachedAssetRegistryDiscovery.bin') -PathType Leaf) -or
    !(Test-Path -LiteralPath (Join-Path $cache 'CachedAssetRegistry') -PathType Container) -or
    !(Test-Path -LiteralPath $ddc -PathType Container)) {
    throw 'The existing fixture registry and cache directory are required for this read-only replay'
}

function Get-Headroom {
    $os = Get-CimInstance Win32_OperatingSystem
    $counters = (Get-Counter -Counter @('\Memory\Commit Limit', '\Memory\Committed Bytes')).CounterSamples
    $limit = ($counters | Where-Object Path -Like '*\commit limit').CookedValue
    $used = ($counters | Where-Object Path -Like '*\committed bytes').CookedValue
    if (!$limit -or !$used) { throw 'Could not read the Windows commit counters' }
    [pscustomobject]@{ PhysicalGiB = $os.FreePhysicalMemory / 1MB; CommitGiB = ($limit - $used) / 1GB }
}

$runId = [Guid]::NewGuid().ToString('N').Substring(0, 8)
$name = "ScalebornCoastalResidents-$runId"
$slot = "CoastalResidents_$runId"
$log = Join-Path $verification "$name.log"
$report = Join-Path $profile "Saved/PlanVerification/coastal_residents_$runId.json"
$evidence = Join-Path $verification "$name.json"
$save = Join-Path $profile "Saved/SaveGames/ScalebornInventoryPIE_$slot.sav"
$backup = Join-Path $profile "Saved/SaveGames/ScalebornInventoryPIE_${slot}_Previous.sav"
foreach ($path in @($report, $evidence, $log, $save, $backup)) {
    if (Test-Path -LiteralPath $path) { throw "Fixture paths must be fresh. Found $path" }
}

$packagePaths = @(
    'Content/Maps/PirateBeach/LV_PirateBeach.umap',
    'Content/NativeAmericanVillage/Levels/Persistant/PL_Village.umap',
    'Content/NativeAmericanVillage/Levels/SubLevels/SL_Landscape.umap',
    'Content/NativeAmericanVillage/Levels/SubLevels/SL_Tipi.umap',
    'Content/NativeAmericanVillage/Levels/SubLevels/SL_Props.umap',
    'Content/NativeAmericanVillage/Levels/SubLevels/SL_Foliage.umap',
    'Content/Scaleborn/World/Locations/LV_NortheastReach.umap'
)
$packageHashes = @{}
foreach ($path in $packagePaths) {
    $packageHashes[$path] = (Get-FileHash -LiteralPath (Join-Path $projectRoot $path) -Algorithm SHA256).Hash
}

$ready = Get-Headroom
if ($ready.PhysicalGiB -lt 24 -or $ready.CommitGiB -lt 28) { throw 'The fixture requires 24 GiB RAM and 28 GiB commit headroom' }
$other = @(Get-Process -Name UnrealEditor,UnrealEditor-Cmd,Scaleborn -ErrorAction SilentlyContinue)
if ($other.Count) { throw "Wait for the active Unreal processes to exit (PID $($other.Id -join ', '))" }

$env:SCALEBORN_COASTAL_RESIDENT_SCRIPT = $fixture
$env:SCALEBORN_COASTAL_RESIDENT_PROFILE = $profile
$env:SCALEBORN_COASTAL_RESIDENT_RUN = $runId
$arguments = @(
    ('"{0}"' -f $project), '/Engine/Maps/Entry',
    '-ExecCmds="py __import__(''runpy'').run_path(__import__(''os'').environ[''SCALEBORN_COASTAL_RESIDENT_SCRIPT''])"',
    ('-UserDir="{0}"' -f $profile), ('-abslog="{0}"' -f $log), "-ScalebornFixtureSlot=$slot",
    '-DDC=(InstalledProjectPak,InstalledEnginePak,ScalebornLocal(ReadOnly=true),Local)',
    ('-LocalDataCachePath="{0}"' -f $ddc),
    '-ini:Engine:[DerivedDataCacheStores]:ScalebornLocal=(Type=FileSystem,Path=F:/ScalebornDDC)',
    '-ini:Game:[/Script/CometforgeNPC.CometforgeSettings]:bAutoStart=False',
    '-unattended', '-nullrhi', '-nosplash', '-windowed', '-nosound', '-nop4', '-corelimit=3'
)
$editor = Start-Process -FilePath $editorExeFull -ArgumentList $arguments -WorkingDirectory $projectRoot -WindowStyle Hidden -PassThru
$clock = [Diagnostics.Stopwatch]::StartNew()
Write-Output "PID $($editor.Id), profile $profile, slot $slot, log $log"
Write-Output ('Start headroom {0:N2} GiB RAM and {1:N2} GiB commit' -f $ready.PhysicalGiB, $ready.CommitGiB)

$termination = $null
$peakMiB = 0.0
while (!$editor.WaitForExit(5000)) {
    $editor.Refresh()
    if ($editor.HasExited) { break }
    $peakMiB = [Math]::Max($peakMiB, $editor.PeakWorkingSet64 / 1MB)
    $headroom = $null
    try { $headroom = Get-Headroom }
    catch { Write-Warning 'Memory counters were temporarily unavailable' }
    $memoryLimit = $headroom -and ($headroom.PhysicalGiB -lt 11 -or $headroom.CommitGiB -lt 15)
    if ($memoryLimit -or $clock.Elapsed.TotalMinutes -gt 7) {
        $termination = if ($memoryLimit) { 'memory guard' } else { 'seven-minute watchdog' }
        if (!$editor.HasExited) { $editor.Kill() }
        $editor.WaitForExit()
        break
    }
}
$editor.Refresh()
Write-Output ('Editor exit {0}, wall {1:N1} s, sampled peak {2:N1} MiB' -f $editor.ExitCode, $clock.Elapsed.TotalSeconds, $peakMiB)
if (Test-Path -LiteralPath $report -PathType Leaf) {
    Copy-Item -LiteralPath $report -Destination $evidence
    Write-Output "Report $evidence"
}
foreach ($path in $packagePaths) {
    $after = (Get-FileHash -LiteralPath (Join-Path $projectRoot $path) -Algorithm SHA256).Hash
    if ($after -ne $packageHashes[$path]) { throw "Installed map bytes changed for $path" }
}
Write-Output 'All seven map package hashes match.'
if ((Test-Path -LiteralPath $save) -or (Test-Path -LiteralPath $backup)) { throw 'The read-only fixture wrote its save slot' }
if ($termination) { throw "The $termination stopped only the fixture editor PID. See $log" }
if ($editor.ExitCode -ne 0 -or !(Test-Path -LiteralPath $evidence -PathType Leaf)) { throw "Fixture did not finish. See $log" }
$result = Get-Content -LiteralPath $evidence -Raw | ConvertFrom-Json
if (!$result.passed -or !$result.finished) { throw "Coastal resident replay failed. See $evidence" }
