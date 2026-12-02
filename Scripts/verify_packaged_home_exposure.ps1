param(
    [Parameter(Mandatory)][string]$Executable,
    [ValidateSet('12','22')][string]$Hour='12',
    [string]$ProfileParent,
    [switch]$Describe
)
$ErrorActionPreference = 'Stop'
$exe = (Resolve-Path -LiteralPath $Executable).ProviderPath
$project = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).ProviderPath
$verification = (Resolve-Path -LiteralPath (Join-Path $project 'Saved/PlanVerification')).ProviderPath
$profileBase = (Resolve-Path -LiteralPath $env:TEMP).ProviderPath
if ($ProfileParent) {
    $profileBase = (Resolve-Path -LiteralPath $ProfileParent).ProviderPath
    if ($profileBase -ne $verification) { throw 'ProfileParent must resolve to this project Saved/PlanVerification directory' }
}
$token = ([guid]::NewGuid().ToString('N')).Substring(0,8)
$profile = (Join-Path $profileBase "ScalebornPackagedExposureVerification-$token").Replace('\','/')
$log = "$profile/HomeExposure.log"
$hostLog = "$profile/host_samples.json"
$reportDir = "$profile/Saved/PlanVerification/HomeGameplayExposure"
$report = "$reportDir/walk.json"
$archive = Join-Path $verification "LightingPairs/Home-Hour$Hour-$token"
$profileDrive = [IO.Path]::GetPathRoot($profileBase).Substring(0,1)
$archiveDrive = [IO.Path]::GetPathRoot($verification).Substring(0,1)
$systemDrive = $env:SystemDrive.TrimEnd(':')
$outputFloor = 0.75GB
$systemFloor = 0.5GB
function Get-DiskHeadroom {
    [pscustomobject]@{
        profile = (Get-PSDrive -Name $profileDrive).Free
        archive = (Get-PSDrive -Name $archiveDrive).Free
        system = (Get-PSDrive -Name $systemDrive).Free
    }
}
$argsForGame = @(
    '/Game/Maps/PirateBeach/LV_PirateBeach',
    ('-UserDir="{0}"' -f $profile),
    ('-ScalebornFixtureRoot="{0}"' -f $profile),
    "-ScalebornFixtureSlot=HomeExposure$token",
    ('-ExecCmds="scaleborn.TestPackagedHomeExposure {0}"' -f $Hour),
    ('-abslog="{0}"' -f $log),
    '-d3d12', '-RenderOffscreen', '-log', '-unattended', '-nosplash',
    '-windowed', '-ResX=960','-ResY=540','-nosound','-corelimit=3',
    '-ini:Game:[/Script/CometforgeNPC.CometforgeSettings]:bAutoStart=False'
)
if ($Describe) {
    [pscustomobject]@{exe=$exe; arguments=$argsForGame; profile=$profile; report=$report; archive=$archive;
        output_floor_gib=$outputFloor / 1GB; system_floor_gib=$systemFloor / 1GB; disk_headroom=Get-DiskHeadroom;
        prereq='Win64 Development executable linking ScalebornGameplayExposureVerification.cpp and cooked LV_ScarlettHome'} |
        ConvertTo-Json -Depth 4
    return
}
$others = @(Get-Process -Name 'Scaleborn*','UnrealEditor','UnrealEditor-Cmd','ShaderCompileWorker','UnrealBuildTool' -ErrorAction SilentlyContinue)
if ($others.Count) { throw "Unreal process already present ($($others.Id -join ', '))" }
$exeHash = (Get-FileHash -LiteralPath $exe).Hash
$disk = Get-DiskHeadroom
$os = Get-CimInstance -ClassName Win32_OperatingSystem
if ($os.FreePhysicalMemory -lt 24MB -or $os.FreeVirtualMemory -lt 28MB -or
    $disk.profile -lt $outputFloor -or $disk.archive -lt $outputFloor -or $disk.system -lt $systemFloor) {
    throw 'Need 24 GiB physical, 28 GiB commit, 0.75 GiB on output drives, and 0.5 GiB system reserve before launch'
}
New-Item -ItemType Directory -Path $profile,$archive | Out-Null
$samples = [Collections.Generic.List[object]]::new()
$clock = [Diagnostics.Stopwatch]::StartNew()
$game = $null
$reason = $null
try {
    $game = Start-Process -FilePath $exe -ArgumentList $argsForGame -WindowStyle Hidden -PassThru
    Write-Output "PID=$($game.Id) SHA=$exeHash PROFILE=$profile ARCHIVE=$archive"
    while (-not $game.WaitForExit(2500)) {
        $os = Get-CimInstance -ClassName Win32_OperatingSystem
        $disk = Get-DiskHeadroom
        $game.Refresh()
        if ($game.HasExited) { break }
        $samples.Add([pscustomobject]@{
            seconds=$clock.Elapsed.TotalSeconds
            free_physical_gib=$os.FreePhysicalMemory / 1MB
            free_commit_gib=$os.FreeVirtualMemory / 1MB
            profile_free_gib=$disk.profile / 1GB
            archive_free_gib=$disk.archive / 1GB
            system_free_gib=$disk.system / 1GB
            process_working_mib=$game.WorkingSet64 / 1MB
            process_private_mib=$game.PrivateMemorySize64 / 1MB
        })
        if ($clock.Elapsed.TotalSeconds -gt 255 -or $os.FreePhysicalMemory -lt 11MB -or $os.FreeVirtualMemory -lt 15MB -or
            $disk.profile -lt $outputFloor -or $disk.archive -lt $outputFloor -or $disk.system -lt $systemFloor) {
            $reason = 'Time, memory or disk guard'
            break
        }
    }
} finally {
    if ($game -and -not $game.HasExited) { $game.Kill(); $game.WaitForExit(10000) | Out-Null }
    [pscustomobject]@{pid=$game.Id;exit=$game.ExitCode;exe=$exe;sha256=$exeHash;profile=$profile;argument=$argsForGame;stop=$reason;samples=$samples.ToArray()} |
        ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $hostLog -Encoding utf8
    if (Test-Path -LiteralPath $log) { Copy-Item -LiteralPath $log -Destination $archive }
    if (Test-Path -LiteralPath $reportDir) { Copy-Item -LiteralPath $reportDir -Destination $archive -Recurse }
    Copy-Item -LiteralPath $hostLog -Destination $archive
}
Write-Output "PID=$($game.Id) EXIT=$($game.ExitCode)"
if ($reason -or $game.ExitCode -ne 0 -or -not (Test-Path -LiteralPath $report)) {
    throw "Home exposure replay did not complete. See $archive"
}
$proof = Get-Content -LiteralPath $report -Raw | ConvertFrom-Json
if (-not ($proof.passed -and $proof.cooked -and $proof.hour -eq [int]$Hour -and
    @($proof.screenshots.PSObject.Properties).Count -eq 4 -and $proof.exposure_samples.Count -ge 4)) {
    throw "Home exposure evidence was incomplete. See $archive"
}
$proof | Select-Object passed,cooked,hour,stage,map,home_streamed_level | ConvertTo-Json -Compress
