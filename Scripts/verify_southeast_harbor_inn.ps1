param(
    [Parameter(Mandatory = $true)][string]$EditorExe,
    [string]$WarmProfile
)

$ErrorActionPreference = 'Stop'
$editorPath = (Resolve-Path -LiteralPath $EditorExe).Path
if (!(Test-Path -LiteralPath $editorPath -PathType Leaf)) { throw 'An Unreal Editor executable is required' }
$projectRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$project = Join-Path $projectRoot 'Scaleborn.uproject'
$map = Join-Path $projectRoot 'Content/Scaleborn/World/Locations/LV_SoutheastCoast.umap'
$script = Join-Path $PSScriptRoot 'test_southeast_harbor_inn.py'
$verification = Join-Path $projectRoot 'Saved/PlanVerification'
foreach ($path in @($project, $map, $script)) {
    if (!(Test-Path -LiteralPath $path -PathType Leaf)) { throw "Missing project replay input at $path" }
}
$profileParent = (Resolve-Path -LiteralPath $env:TEMP).Path
$runId = [Guid]::NewGuid().ToString('N').Substring(0,8)
$fixtureName = "ScalebornHarborInnReplay-$runId"
$slot = "HarborInnReplay_$runId"
if ($WarmProfile) {
    $profile = (Resolve-Path -LiteralPath $WarmProfile).Path
    $item = Get-Item -LiteralPath $profile
    if (!$item.PSIsContainer -or (Split-Path -Parent $profile) -ne $profileParent -or
        (Split-Path -Leaf $profile) -cnotmatch '^Scaleborn(?:HarborInnReplay|SoutheastPierReload)-[a-f0-9]{8}$' -or
        ($item.Attributes -band [System.IO.FileAttributes]::ReparsePoint)) {
        throw 'WarmProfile must be an existing isolated inn or Southeast pier fixture directly under TEMP'
    }
} else {
    $profile = Join-Path $profileParent $fixtureName
    if (Test-Path -LiteralPath $profile) { throw 'The fresh replay profile name is already in use' }
}
$localDdc = Join-Path $profile 'DerivedDataCache'
$log = Join-Path $verification "$fixtureName.log"
$report = Join-Path $profile "Saved/PlanVerification/$slot.json"
$evidence = Join-Path $verification "$fixtureName.json"
$receipt = Join-Path $verification "$fixtureName-receipt.json"
$primary = Join-Path $profile "Saved/SaveGames/ScalebornInventoryPIE_$slot.sav"
$previous = Join-Path $profile "Saved/SaveGames/ScalebornInventoryPIE_${slot}_Previous.sav"
foreach ($path in @($log, $report, $evidence, $receipt, $primary, $previous)) {
    if (Test-Path -LiteralPath $path) { throw "Fixture output or save already exists at $path" }
}
$other = @(Get-Process -Name UnrealEditor,UnrealEditor-Cmd,Scaleborn -ErrorAction SilentlyContinue)
if ($other.Count) { throw "Wait for the active Unreal processes to exit (PID $($other.Id -join ', '))" }
$mapBefore = (Get-FileHash -LiteralPath $map -Algorithm SHA256).Hash
New-Item -ItemType Directory -Path $verification,$localDdc -Force | Out-Null

$env:SCALEBORN_INN_REPLAY_SCRIPT = $script
$env:SCALEBORN_INN_REPLAY_PROFILE = $profile
$env:SCALEBORN_INN_REPLAY_ID = $runId
$arguments = @(
    ('"{0}"' -f $project), '/Engine/Maps/Entry',
    '-ExecCmds="py __import__(''runpy'').run_path(__import__(''os'').environ[''SCALEBORN_INN_REPLAY_SCRIPT''])"',
    ('-UserDir="{0}"' -f $profile), ('-abslog="{0}"' -f $log), "-ScalebornFixtureSlot=$slot",
    '-DDC=(InstalledProjectPak,InstalledEnginePak,Local)', ('-LocalDataCachePath="{0}"' -f $localDdc),
    '-ini:Game:[/Script/CometforgeNPC.CometforgeSettings]:bAutoStart=False',
    '-unattended', '-nullrhi', '-nosplash', '-windowed', '-nosound', '-nop4', '-corelimit=3'
)
$editor = Start-Process -FilePath $editorPath -ArgumentList $arguments -WorkingDirectory $projectRoot -WindowStyle Hidden -PassThru
$started = [Diagnostics.Stopwatch]::StartNew()
Write-Output "PID $($editor.Id), profile $profile, slot $slot, log $log"
$timeout = !$editor.WaitForExit(8 * 60 * 1000)
if ($timeout -and !$editor.HasExited) {
    $editor.Kill()
    $editor.WaitForExit()
}
$started.Stop()
if (Test-Path -LiteralPath $report -PathType Leaf) { Copy-Item -LiteralPath $report -Destination $evidence }
$mapAfter = (Get-FileHash -LiteralPath $map -Algorithm SHA256).Hash
$noSaves = !(Test-Path -LiteralPath $primary) -and !(Test-Path -LiteralPath $previous)
$seating = @()
if (Test-Path -LiteralPath $log -PathType Leaf) {
    $seating = @(Select-String -LiteralPath $log -Pattern 'Refitted Southeast harbor inn by ([0-9.-]+) cm with (\d+) surveyed treads' |
        ForEach-Object { [pscustomobject]@{ LiftCm = [double]$_.Matches[0].Groups[1].Value; Treads = [int]$_.Matches[0].Groups[2].Value } })
}
[pscustomobject]@{
    Pid = $editor.Id; ExitCode = $editor.ExitCode; ElapsedSeconds = $started.Elapsed.TotalSeconds; TimedOut = $timeout
    Profile = $profile; Slot = $slot; Log = $log; Report = $evidence; SaveSlotsAbsent = $noSaves
    Map = $map; BeforeSha256 = $mapBefore; AfterSha256 = $mapAfter; NativeSeating = $seating
} | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $receipt -Encoding utf8NoBOM
Write-Output "Receipt $receipt"
if (!$noSaves -or $mapBefore -ne $mapAfter) { throw "The replay wrote a save or changed the map. See $receipt" }
if ($timeout -or $editor.ExitCode -ne 0 -or !(Test-Path -LiteralPath $evidence -PathType Leaf)) {
    throw "The editor did not finish the Harbor Inn replay. See $log"
}
$result = Get-Content -LiteralPath $evidence -Raw | ConvertFrom-Json
if (!$result.passed -or !$result.finished -or $seating.Count -ne 2 -or
    $seating[0].Treads -ne $result.epochs[0].assembly.tread_count -or $seating[1].Treads -ne $result.epochs[1].assembly.tread_count) {
    throw "The Harbor Inn replay did not pass. See $evidence and $receipt"
}
Write-Output "Report $evidence"
