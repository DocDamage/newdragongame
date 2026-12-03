[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$WarmProfile,
    [string]$EditorExe = 'C:/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe',
    [string]$SharedCache = 'F:/ScalebornDDC',
    [string]$WritableCache,
    [switch]$Describe
)

$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$profile = (Get-Item -LiteralPath (Resolve-Path -LiteralPath $WarmProfile).Path -Force)
if ($profile.Parent.FullName -ne (Resolve-Path -LiteralPath $env:TEMP).Path -or
    $profile.Name -notmatch '^ScalebornPlanFixture-[a-f0-9]{8}$' -or
    ($profile.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
    throw 'Use the isolated warm Infernal verification profile directly below TEMP'
}

$caseId = [Guid]::NewGuid().ToString('N').Substring(0, 8)
$slot = "InfernalPhase$caseId"
$fixture = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot 'test_world_bosses.py')).Path
$saved = Join-Path $profile.FullName "Saved_$slot"
$report = Join-Path $saved 'PlanVerification/world_boss_envelope_Infernal_phase_floor.json'
$archive = Join-Path $repo "Saved/PlanVerification/$slot"
$log = Join-Path $archive 'phase.log'
$shared = (Resolve-Path -LiteralPath $SharedCache).Path.Replace('\', '/')
$cache = if ($WritableCache) { (Resolve-Path -LiteralPath $WritableCache).Path }
    else { Join-Path $profile.FullName 'DerivedDataCache' }
$protected = @('Content/Maps/PirateBeach/LV_PirateBeach.umap',
    'Content/Scaleborn/World/ReferenceCoast/SM_VolcanoLand.uasset',
    'Saved/SaveGames/ScalebornShatteredOath.sav')
function Get-ProtectedHash {
    $values = @{}
    foreach ($path in $protected) { $values[$path] = (Get-FileHash -LiteralPath (Join-Path $repo $path)).Hash }
    return $values
}
function Get-Headroom {
    $os = Get-CimInstance Win32_OperatingSystem
    [ordered]@{ ram = $os.FreePhysicalMemory / 1MB; commit = $os.FreeVirtualMemory / 1MB
        profile = (Get-PSDrive -Name $profile.PSDrive.Name).Free / 1GB
        archive = (Get-PSDrive -Name (Get-Item -LiteralPath $repo).PSDrive.Name).Free / 1GB }
}

$argsForEditor = @(
    ('"{0}"' -f (Join-Path $repo 'Scaleborn.uproject')), '/Engine/Maps/Entry',
    ('-UserDir="{0}"' -f $profile.FullName), "-saveddirsuffix=$slot", "-ScalebornFixtureSlot=$slot",
    '-ExecCmds="Editor.AsyncStaticMeshPlayInEditorMode 2,Editor.AsyncTextureCompilationMaxConcurrency 1,py __import__(''runpy'').run_path(__import__(''os'').environ[''SCALEBORN_INFERNAL_PHASE_SCRIPT''])"',
    ('-abslog="{0}"' -f $log),
    '-DDC=(InstalledProjectPak,InstalledEnginePak,ScalebornLocal(ReadOnly=true),Local)',
    ('-ini:Engine:[DerivedDataCacheStores]:ScalebornLocal=(Type=FileSystem,Path={0})' -f $shared),
    ('-LocalDataCachePath="{0}"' -f $cache),
    '-ini:Game:[/Script/CometforgeNPC.CometforgeSettings]:bAutoStart=False',
    '-unattended', '-nop4', '-nosplash', '-nosound', '-windowed', '-corelimit=3', '-nullrhi', '-UseFixedTimeStep', '-FPS=30'
)

$start = Get-Headroom
$before = Get-ProtectedHash
if ($Describe) {
    [ordered]@{ profile = $profile.FullName; archive = $archive; args = $argsForEditor
        headroom = $start; protected = $before; fixture_sha256 = (Get-FileHash -LiteralPath $fixture).Hash } |
        ConvertTo-Json -Depth 5
    return
}
if ($start.ram -lt 24 -or $start.commit -lt 28 -or $start.profile -lt .94 -or $start.archive -lt .82) {
    throw 'Wait for 24 GiB physical memory, 28 GiB commit and sufficient disk headroom.'
}
if (Get-Process UnrealEditor,UnrealEditor-Cmd,UnrealBuildTool,Scaleborn -ErrorAction SilentlyContinue) {
    throw 'The Infernal phase replay requires the exclusive Unreal slot.'
}
if ((Test-Path -LiteralPath $archive) -or (Test-Path -LiteralPath $saved)) { throw 'Fixture output already exists' }
[void](New-Item -Path $archive -ItemType Directory)

$variables = @{
    SCALEBORN_INFERNAL_PHASE_RUN = $caseId
    SCALEBORN_INFERNAL_PHASE_PROFILE = $profile.FullName
    SCALEBORN_INFERNAL_PHASE_SCRIPT = $fixture
    SCALEBORN_BOSS_TEST = 'Infernal'
    SCALEBORN_BOSS_TEST_EXTENDED = ''
    SCALEBORN_BOSS_TEST_VARIETY = ''
    SCALEBORN_BOSS_TEST_SIGNATURES = ''
    SCALEBORN_BOSS_TEST_AIR_DEFEAT = ''
}
$restore = @{}
$clock = [Diagnostics.Stopwatch]::StartNew()
$owned = $null
$stop = $null
$headroom = $start
try {
    foreach ($key in $variables.Keys) {
        $restore[$key] = [Environment]::GetEnvironmentVariable($key, 'Process')
        [Environment]::SetEnvironmentVariable($key, $variables[$key], 'Process')
    }
    $owned = Start-Process -FilePath $EditorExe -ArgumentList $argsForEditor -WindowStyle Hidden -PassThru -WorkingDirectory $repo
    "PID $($owned.Id), log $log"
    while (-not $owned.WaitForExit(4000)) {
        $headroom = Get-Headroom
        if ($headroom.ram -lt 11 -or $headroom.commit -lt 15 -or $headroom.profile -lt .75 -or
            $headroom.archive -lt .75 -or $clock.Elapsed.TotalSeconds -gt 450) {
            $stop = 'Memory, disk or time watchdog'
            break
        }
    }
} finally {
    foreach ($key in $restore.Keys) { [Environment]::SetEnvironmentVariable($key, $restore[$key], 'Process') }
    if ($owned -and !$owned.HasExited) { $owned.Kill(); $owned.WaitForExit(10000) | Out-Null }
    $after = Get-ProtectedHash
    $preserved = -not ($protected | Where-Object { $before[$_] -ne $after[$_] })
    if (Test-Path -LiteralPath $report) { Copy-Item -LiteralPath $report -Destination $archive }
    [ordered]@{ pid = $owned.Id; exit = $owned.ExitCode; stop = $stop; seconds = $clock.Elapsed.TotalSeconds
        headroom = $headroom; before = $before; after = $after; preserved = $preserved } |
        ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $archive 'host.json') -Encoding utf8
}
if ($stop -or $owned.ExitCode -ne 0 -or !$preserved -or !(Test-Path -LiteralPath $report)) {
    throw "Infernal phase replay did not close cleanly. See $archive"
}
$body = Get-Content -LiteralPath $report -Raw | ConvertFrom-Json
$phase = $body.results.Infernal
$labels = @('phase_04','phase_12','phase_18','phase_27','phase_39')
if (!$phase.passed -or !$phase.phase_entered -or $phase.arena_floors.Count -lt 39) {
    throw "The actual phase and arena contact did not qualify. See $archive"
}
$samples = @(
    foreach ($label in $labels) {
        $rows = @(Select-String -LiteralPath $log -Pattern "SCALEBORN_INFERNAL_SKIN SAMPLE label=$label .*action=Phase clip=A_Infernal_Phase .*floor_clearance_cm=(-?[\d.]+) floor_component=(\S+)")
        if ($rows.Count -ne 1) { throw "Actual skinned clearance is missing at $label. See $archive" }
        [ordered]@{ label = $label; clearance_cm = [double]::Parse($rows[0].Matches[0].Groups[1].Value,
            [Globalization.CultureInfo]::InvariantCulture); floor_component = $rows[0].Matches[0].Groups[2].Value }
    }
)
[ordered]@{ archive = $archive; samples = $samples; boss_hp = $phase.hp_at_phase; next_action = $phase.next_action } |
    ConvertTo-Json -Depth 5 | Tee-Object -FilePath (Join-Path $archive 'phase_floor.json')
