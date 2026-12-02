param(
    [string]$ReuseProfile,
    [string]$ReadOnlyDdc,
    [string]$LocalDdc,
    [string]$EditorExe = 'C:/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe',
    [switch]$Describe
)

$ErrorActionPreference = 'Stop'
$projectRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$project = (Resolve-Path -LiteralPath (Join-Path $projectRoot 'Scaleborn.uproject')).Path
$verification = Join-Path $projectRoot 'Saved/PlanVerification'
$exe = (Resolve-Path -LiteralPath $EditorExe).Path
$tempRoot = (Resolve-Path -LiteralPath $env:TEMP).Path
$run = [Guid]::NewGuid().ToString('N').Substring(0, 8)
$name = "StandaloneNativeDisplay-$run"
$profile = Join-Path $tempRoot "ScalebornStandaloneVerification-$run"
if ($ReuseProfile) {
    $profile = (Resolve-Path -LiteralPath $ReuseProfile).Path
    if ((Split-Path -Parent $profile) -ne $tempRoot -or
        (Split-Path -Leaf $profile) -notmatch '^ScalebornStandaloneVerification-[0-9a-f]{8}$' -or
        ((Get-Item -LiteralPath $profile).Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw 'Choose a closed standalone display fixture in the current TEMP directory'
    }
    if (!(Test-Path -LiteralPath (Join-Path $profile 'Intermediate/CachedAssetRegistry') -PathType Container)) {
        throw 'The requested profile has no warm asset registry'
    }
}

$ini = Join-Path $profile "Saved/Config/$name.ini"
$receipt = Join-Path $verification "$name.json"
$fallback = if ($LocalDdc) { (Resolve-Path -LiteralPath $LocalDdc).Path } else { Join-Path $profile 'DerivedDataCache' }
$ddcArgs = @('-DDC=(InstalledProjectPak,InstalledEnginePak,Local)')
if ($ReadOnlyDdc) {
    $cache = (Resolve-Path -LiteralPath $ReadOnlyDdc).Path.Replace('\', '/')
    if (!(Test-Path -LiteralPath $cache -PathType Container) -or $cache -match '[",()]') {
        throw 'Choose a directory with a config-compatible path for the shared cache'
    }
    if ([IO.Path]::GetFullPath($cache) -eq [IO.Path]::GetFullPath($fallback)) {
        throw 'Use separate paths for the read-only cache and writable fallback'
    }
    $ddcArgs = @(
        '-DDC=(InstalledProjectPak,InstalledEnginePak,ScalebornLocal(ReadOnly=true),Local)',
        ('-ini:Engine:[DerivedDataCacheStores]:ScalebornLocal=(Type=FileSystem,Path="{0}")' -f $cache)
    )
}

function Get-DisplayHeadroom {
    $os = Get-CimInstance -ClassName Win32_OperatingSystem
    $samples = (Get-Counter -Counter @('\Memory\Commit Limit', '\Memory\Committed Bytes')).CounterSamples
    $limit = ($samples | Where-Object Path -Like '*\commit limit').CookedValue
    $committed = ($samples | Where-Object Path -Like '*\committed bytes').CookedValue
    [pscustomobject]@{ PhysicalGiB = $os.FreePhysicalMemory / 1MB; CommitGiB = ($limit - $committed) / 1GB }
}

function Assert-DisplayStartup {
    $active = @(Get-Process UnrealEditor,UnrealEditor-Cmd,Scaleborn -ErrorAction SilentlyContinue)
    if ($active.Count) { throw "Wait for the active Unreal process (PID $($active.Id -join ', '))" }
    $ready = Get-DisplayHeadroom
    if ($ready.PhysicalGiB -lt 24 -or $ready.CommitGiB -lt 28) { throw 'Startup requires 24 GiB RAM and 28 GiB commit headroom' }
    Write-Output ('Headroom {0:N2} GiB RAM, {1:N2} GiB commit' -f $ready.PhysicalGiB, $ready.CommitGiB)
}

Write-Output "Fixture profile $profile"
Write-Output "Fresh settings file $ini"
Write-Output "Receipt $receipt"
if ($Describe) { return }
Assert-DisplayStartup
New-Item -ItemType Directory -Path (Split-Path -Parent $ini), $verification, $fallback -Force | Out-Null
if (Test-Path -LiteralPath $ini) { throw 'The isolated settings filename is already in use' }

$checkpoints = [ordered]@{ preview = 1; controller_revert = 2; timer_revert = 2; keep = 1; cold_start = 1 }
$result = [ordered]@{ fixture = $name; profile = $profile; settings_file = $ini; phases = @(); passed = $false }
foreach ($phase in 'Write', 'Read') {
    Assert-DisplayStartup
    $log = Join-Path $verification "$name-$phase.log"
    $arguments = @(
        ('"{0}"' -f $project), '/Game/Maps/PirateBeach/LV_PirateBeach', '-game',
        ('-ExecCmds="scaleborn.TestStandaloneDisplay {0}"' -f $phase),
        ('-UserDir="{0}"' -f $profile), ('-ScalebornFixtureRoot="{0}"' -f $profile),
        ('-GameUserSettingsINI="{0}"' -f $ini), ('-LocalDataCachePath="{0}"' -f $fallback), ('-abslog="{0}"' -f $log),
        '-ini:Game:[/Script/CometforgeNPC.CometforgeSettings]:bAutoStart=False',
        '-d3d12', '-unattended', '-nosplash', '-nosound', '-nop4', '-corelimit=3', '-ScalebornFixtureRequireWindow'
    ) + $ddcArgs
    if ($phase -eq 'Write') { $arguments += @('-windowed', '-ResX=960', '-ResY=540') }
    $child = Start-Process -FilePath $exe -ArgumentList $arguments -WorkingDirectory $projectRoot -WindowStyle Hidden -PassThru
    Write-Output "$phase PID $($child.Id), $log"
    $watch = [Diagnostics.Stopwatch]::StartNew()
    while (!$child.WaitForExit(5000)) {
        $headroom = Get-DisplayHeadroom
        if ($headroom.PhysicalGiB -lt 11 -or $headroom.CommitGiB -lt 15 -or $watch.Elapsed.TotalMinutes -gt 5) {
            if (!$child.HasExited) { $child.Kill() }
            $child.WaitForExit()
            throw "Stopped only the owned $phase process after the resource or time guard. See $log"
        }
    }
    if ($child.ExitCode -ne 0 -or !(Select-String -LiteralPath $log -SimpleMatch 'SCALEBORN_STANDALONE_DISPLAY PASS')) {
        throw "$phase did not pass. See $log"
    }
    $expected = @(if ($phase -eq 'Write') { 'preview', 'controller_revert', 'timer_revert', 'keep' } else { 'cold_start' })
    $rows = @(Select-String -LiteralPath $log -Pattern 'SCALEBORN_STANDALONE_DISPLAY WINDOW checkpoint=(\w+) mode=(\d+) size=(\d+)x(\d+)')
    if ($rows.Count -ne $expected.Count) { throw "$phase did not record every native checkpoint. See $log" }
    $windows = for ($i = 0; $i -lt $rows.Count; $i++) {
        $groups = $rows[$i].Matches[0].Groups
        $label = $groups[1].Value
        $mode = [int]$groups[2].Value
        $width = [int]$groups[3].Value
        $height = [int]$groups[4].Value
        if ($label -ne $expected[$i] -or $mode -ne $checkpoints[$label] -or $width -le 0 -or $height -le 0) {
            throw "Unexpected native window checkpoint $label in $log"
        }
        [ordered]@{ checkpoint = $label; mode = $mode; width = $width; height = $height }
    }
    if (!(Test-Path -LiteralPath $ini -PathType Leaf)) { throw 'The game did not write the isolated settings file' }
    $result.phases += [ordered]@{ phase = $phase; process = $child.Id; log = $log; seconds = $watch.Elapsed.TotalSeconds; windows = @($windows) }
    $result | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $receipt -Encoding utf8
    $rows | Select-Object -ExpandProperty Line
}
$result.passed = $true
$result | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $receipt -Encoding utf8
Write-Output "Native window verification passed. $receipt"
