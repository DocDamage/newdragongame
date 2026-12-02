param(
    [ValidateSet('Write', 'Read', 'WriteRead')][string]$Mode = 'WriteRead',
    [string]$FixtureRoot,
    [string]$EditorExe = 'C:/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe',
    [string]$WarmRegistryDir,
    [string]$ReadOnlyDdc
)

$ErrorActionPreference = 'Stop'
$projectRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$project = Join-Path $projectRoot 'Scaleborn.uproject'
if (!(Test-Path -LiteralPath $project -PathType Leaf)) { throw 'Scaleborn.uproject was not found' }
$verification = Join-Path $projectRoot 'Saved/PlanVerification'
$tempRoot = (Resolve-Path -LiteralPath $env:TEMP).Path
$exe = (Resolve-Path -LiteralPath $EditorExe).Path
if (!(Test-Path -LiteralPath $exe -PathType Leaf)) { throw 'The configured Unreal Editor executable was not found' }
if ([System.IO.Path]::GetPathRoot($tempRoot) -ne 'C:\') { throw 'Expected a C: fixture TEMP path' }
if ($Mode -eq 'Read') {
    if (!$FixtureRoot) { throw 'Read requires the isolated C: root from its passing Write' }
    $ownedRoot = (Resolve-Path -LiteralPath $FixtureRoot).Path
    if ((Get-Item -LiteralPath $ownedRoot).Attributes -band [System.IO.FileAttributes]::ReparsePoint) {
        throw 'Refusing a linked fixture directory'
    }
    $fixtureName = Split-Path -Leaf $ownedRoot
    $profileMatch = [regex]::Match($fixtureName, '^ScalebornResidentMatrix-([a-f0-9]{8})$')
    if ((Split-Path -Parent $ownedRoot) -ne $tempRoot -or !$profileMatch.Success) {
        throw 'Refusing an unowned fixture path'
    }
    $runId = $profileMatch.Groups[1].Value
} else {
    if ($FixtureRoot) { throw 'Write creates its own fresh fixture and save slots' }
    $runId = [Guid]::NewGuid().ToString('N').Substring(0,8)
    $fixtureName = 'ScalebornResidentMatrix-' + $runId
    $ownedRoot = Join-Path $tempRoot $fixtureName
    if (Test-Path -LiteralPath $ownedRoot) { throw 'The new isolated fixture name is already in use' }
}
$slot = 'ResidentMatrix_' + $runId
$reportSource = Join-Path $ownedRoot 'Saved/PlanVerification'
$expected = Join-Path $reportSource 'resident_campaign_matrix_expected.json'
$fixtureCache = Join-Path $ownedRoot 'Intermediate'
$fixtureDdc = Join-Path $ownedRoot 'DerivedDataCache'
$fixtureConfig = Join-Path $ownedRoot 'Saved/Config/WindowsEditor'
$fixtureScript = Join-Path $PSScriptRoot 'test_resident_campaign_matrix.py'
# Pass the local script path through the process environment so project paths containing spaces work.
$execPython = '-ExecCmds="py __import__(''runpy'').run_path(__import__(''os'').environ[''SCALEBORN_RESIDENT_MATRIX_SCRIPT''])"'
$ddcArgs = @('-DDC=(InstalledProjectPak,InstalledEnginePak,Local)')
if ($ReadOnlyDdc) {
    $cache = (Resolve-Path -LiteralPath $ReadOnlyDdc).Path.Replace('\', '/')
    if (!(Test-Path -LiteralPath $cache -PathType Container) -or $cache -match '[",()]') {
        throw 'The optional read-only DDC requires a directory with a config-compatible path'
    }
    $ddcArgs = @(
        '-DDC=(InstalledProjectPak,InstalledEnginePak,ScalebornLocal(ReadOnly=true),Local)',
        ('-ini:Engine:[DerivedDataCacheStores]:ScalebornLocal=(Type=FileSystem,Path="{0}")' -f $cache)
    )
}

function Assert-NoEditor {
    $active = @(Get-Process -Name UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue)
    if ($active.Count -gt 0) { throw "Wait for the active editor (PID $($active.Id -join ', '))" }
}

function Get-FixtureHeadroom {
    $os = Get-CimInstance -ClassName Win32_OperatingSystem
    $counters = (Get-Counter -Counter @('\Memory\Commit Limit', '\Memory\Committed Bytes')).CounterSamples
    $limit = ($counters | Where-Object Path -Like '*\commit limit').CookedValue
    $current = ($counters | Where-Object Path -Like '*\committed bytes').CookedValue
    if (!$limit -or !$current) { throw 'Could not read the Windows commit counters' }
    [pscustomobject]@{ PhysicalGiB = $os.FreePhysicalMemory / 1MB; CommitGiB = ($limit - $current) / 1GB }
}

if (!(Test-Path -LiteralPath $fixtureScript -PathType Leaf)) { throw 'Missing the resident campaign replay script' }
if ($Mode -ne 'Read') {
    $warmRoot = if ($WarmRegistryDir) { (Resolve-Path -LiteralPath $WarmRegistryDir).Path } else { Join-Path $projectRoot 'Intermediate' }
    $discovery = Join-Path $warmRoot 'CachedAssetRegistryDiscovery.bin'
    $registry = Join-Path $warmRoot 'CachedAssetRegistry'
    $haveWarmRegistry = (Test-Path -LiteralPath $discovery -PathType Leaf) -and (Test-Path -LiteralPath $registry -PathType Container)
    if ($WarmRegistryDir -and !$haveWarmRegistry) { throw 'The requested warm registry is unavailable' }
    Assert-NoEditor
    $initial = Get-FixtureHeadroom
    if ($initial.PhysicalGiB -lt 24 -or $initial.CommitGiB -lt 28) { throw 'Wait for 24 GiB RAM and 28 GiB commit headroom' }
    New-Item -ItemType Directory -Path $fixtureCache, $fixtureDdc, $fixtureConfig | Out-Null
    if ($haveWarmRegistry) {
        Copy-Item -LiteralPath $discovery -Destination $fixtureCache
        Copy-Item -LiteralPath $registry -Destination $fixtureCache -Recurse
    }
}
$env:SCALEBORN_RESIDENT_MATRIX_SCRIPT = $fixtureScript
$env:SCALEBORN_RESIDENT_MATRIX_ROOT = $ownedRoot
Write-Output "Profile $ownedRoot"
Write-Output "PIE slot $slot"
$cases = if ($Mode -eq 'WriteRead') { 'Write', 'Read' } else { @($Mode) }
foreach ($case in $cases) {
    if ($case -eq 'Read' -and !(Test-Path -LiteralPath $expected -PathType Leaf)) { throw 'The real Write did not produce expected records' }
    $stageReport = Join-Path $reportSource ('resident_campaign_matrix_{0}.json' -f $case.ToLowerInvariant())
    if (Test-Path -LiteralPath $stageReport) { throw "Fixture already has a $case report" }
    $evidence = Join-Path $verification "$fixtureName-$case.json"
    $log = Join-Path $verification "$fixtureName-$case.log"
    $autoModel = if ($case -eq 'Write') { 'True' } else { 'False' }
    $timeLimit = if ($case -eq 'Write') { 7.0 } else { 4.0 }
    @('[/Script/CometforgeNPC.CometforgeSettings]', 'BrainMode=OnDevice', 'MemoryPersistence=SaveGame', "bAutoStart=$autoModel") |
        Set-Content -LiteralPath (Join-Path $fixtureConfig 'Game.ini') -Encoding utf8NoBOM
    $env:SCALEBORN_RESIDENT_MATRIX_PHASE = $case
    $argumentList = @(
        ('"{0}"' -f $project), '/Engine/Maps/Entry', $execPython,
        ('-UserDir="{0}"' -f $ownedRoot), ('-abslog="{0}"' -f $log), ('-ScalebornFixtureSlot={0}' -f $slot),
        ('-LocalDataCachePath="{0}"' -f $fixtureDdc),
        ('-ini:Game:[/Script/CometforgeNPC.CometforgeSettings]:bAutoStart={0}' -f $autoModel),
        '-unattended', '-nullrhi', '-nosplash', '-windowed', '-nosound', '-nop4', '-corelimit=3'
    ) + $ddcArgs
    $ready = Get-FixtureHeadroom
    if ($ready.PhysicalGiB -lt 24 -or $ready.CommitGiB -lt 28) { throw 'Headroom is below the isolated editor startup guard' }
    Assert-NoEditor
    $editor = Start-Process -FilePath $exe -ArgumentList $argumentList -WorkingDirectory $projectRoot -WindowStyle Hidden -PassThru
    Write-Output "$case PID $($editor.Id), $log"
    Write-Output ('Start headroom {0:N2} GiB RAM and {1:N2} GiB commit' -f $ready.PhysicalGiB, $ready.CommitGiB)
    $started = [System.Diagnostics.Stopwatch]::StartNew()
    $peakMiB = 0.0
    $termination = $null
    while (!$editor.WaitForExit(5000)) {
        $editor.Refresh()
        if ($editor.HasExited) { break }
        $peakMiB = [Math]::Max($peakMiB, $editor.PeakWorkingSet64 / 1MB)
        $headroom = $null
        try { $headroom = Get-FixtureHeadroom }
        catch { Write-Warning 'Memory counters were temporarily unavailable' }
        $memoryGuard = $headroom -and ($headroom.PhysicalGiB -lt 11 -or $headroom.CommitGiB -lt 15)
        if ($memoryGuard -or $started.Elapsed.TotalMinutes -gt $timeLimit) {
            $termination = if ($memoryGuard) { 'memory guard' } else { 'phase watchdog' }
            if (!$editor.HasExited) { $editor.Kill() }
            $editor.WaitForExit()
            break
        }
    }
    $editor.Refresh()
    Write-Output ('{0} editor exit {1}, wall {2:N1} s, peak working set {3:N1} MiB' -f $case, $editor.ExitCode, $started.Elapsed.TotalSeconds, $peakMiB)
    if (Test-Path -LiteralPath $stageReport -PathType Leaf) {
        Copy-Item -LiteralPath $stageReport -Destination $evidence
        Write-Output "Report $evidence"
    }
    if ($termination) { throw "The fixture stopped only its own PID under the $termination" }
    if ($editor.ExitCode -ne 0 -or !(Test-Path -LiteralPath $evidence -PathType Leaf)) { throw "Missing completed $case evidence. See $log" }
    $result = Get-Content -LiteralPath $evidence -Raw | ConvertFrom-Json
    if (!$result.passed -or !$result.finished) { throw "$case verification did not pass. See $evidence" }
    if ($case -eq 'Write') {
        $archivedExpected = Join-Path $verification "$fixtureName-Expected.json"
        Copy-Item -LiteralPath $expected -Destination $archivedExpected
        Write-Output "Expected records and slot hashes $archivedExpected"
    }
}
