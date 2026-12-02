param(
    [Parameter(Mandatory = $true)][string]$Executable,
    [switch]$FixedRenderSample,
    [switch]$Describe
)

$ErrorActionPreference = 'Stop'
$exe = (Resolve-Path -LiteralPath $Executable).Path
$token = [Guid]::NewGuid().ToString('N').Substring(0, 8)
$profile = (Join-Path $env:TEMP "ScalebornPackagedLightingVerification-$token").Replace('\', '/')
$log = "$profile/KeepLighting.log"
$report = "$profile/Saved/PlanVerification/KeepLighting/walk.json"
$hostReport = "$profile/host_samples.json"
$commands = @('scaleborn.TestPackagedKeepLighting')
if ($FixedRenderSample) {
    $commands = @('r.StochasticLighting.FixedStateFrameIndex 0', 'r.TemporalAA.Debug.OverrideTemporalIndex 0') + $commands
}
$arguments = @(
    '/Game/Maps/PirateBeach/LV_PirateBeach',
    ('-UserDir="{0}"' -f $profile),
    ('-ScalebornFixtureRoot="{0}"' -f $profile),
    "-ScalebornFixtureSlot=KeepLighting$token",
    ('-ExecCmds="{0}"' -f ($commands -join ',')),
    ('-abslog="{0}"' -f $log),
    '-d3d12', '-RenderOffscreen', '-log', '-unattended', '-nosplash',
    '-windowed', '-ResX=960', '-ResY=540', '-nosound', '-corelimit=3',
    '-ini:Game:[/Script/CometforgeNPC.CometforgeSettings]:bAutoStart=False'
)
if ($Describe) {
    [pscustomobject]@{
        Exe = $exe; Arguments = $arguments; Log = $log; Report = $report; HostReport = $hostReport
        FixedRenderSample = [bool]$FixedRenderSample
        Prerequisite = 'Staged Win64 Development binary built with ScalebornPackagedKeepLighting.cpp'
    } | ConvertTo-Json -Depth 3
    return
}

$other = @(Get-Process -Name 'Scaleborn*','UnrealEditor','UnrealEditor-Cmd','ShaderCompileWorker','UnrealBuildTool' -ErrorAction SilentlyContinue)
if ($other.Count) { throw "An Unreal process is present ($($other.Id -join ', '))." }
$os = Get-CimInstance -ClassName Win32_OperatingSystem
# Win32_OperatingSystem reports KiB. PowerShell's MB constant converts to GiB here.
if ($os.FreePhysicalMemory -lt 24MB -or $os.FreeVirtualMemory -lt 28MB) {
    throw 'The lighting fixture requires 24 GiB of free physical memory and 28 GiB of free virtual memory at startup.'
}

$null = New-Item -ItemType Directory -Path $profile
$samples = [Collections.Generic.List[object]]::new()
$samples.Add([pscustomobject]@{
    ElapsedSeconds = 0; FreePhysicalGiB = $os.FreePhysicalMemory / 1MB; FreeVirtualGiB = $os.FreeVirtualMemory / 1MB
})
$clock = [Diagnostics.Stopwatch]::StartNew()
$game = Start-Process -FilePath $exe -ArgumentList $arguments -WindowStyle Hidden -PassThru
Write-Output "PID=$($game.Id) LOG=$log REPORT=$report HOST=$hostReport"
try {
    while (-not $game.WaitForExit(2500)) {
        $os = Get-CimInstance -ClassName Win32_OperatingSystem
        $game.Refresh()
        if ($game.HasExited) { break }
        $samples.Add([pscustomobject]@{
            ElapsedSeconds = $clock.Elapsed.TotalSeconds
            FreePhysicalGiB = $os.FreePhysicalMemory / 1MB
            FreeVirtualGiB = $os.FreeVirtualMemory / 1MB
            ProcessWorkingMiB = $game.WorkingSet64 / 1MB
            ProcessPrivateMiB = $game.PrivateMemorySize64 / 1MB
        })
        if ($clock.Elapsed.TotalSeconds -gt 270 -or $os.FreePhysicalMemory -lt 11MB -or $os.FreeVirtualMemory -lt 15MB) {
            if (-not $game.HasExited) { $game.Kill() }
            throw "Time or memory guard stopped only the lighting fixture. Read $log and $hostReport."
        }
    }
} finally {
    $samples.ToArray() | ConvertTo-Json -Depth 3 | Set-Content -LiteralPath $hostReport -Encoding UTF8
}
if ($game.ExitCode -ne 0) { throw "Packaged exit $($game.ExitCode). Read $log and $report." }
if (-not (Test-Path -LiteralPath $report -PathType Leaf)) { throw "Missing lighting report. Read $log." }
$result = Get-Content -LiteralPath $report -Raw | ConvertFrom-Json
if (-not ($result.passed -and $result.cooked -and $result.hour12 -and $result.hour22)) {
    throw "Packaged lighting evidence is incomplete. Read $report."
}
$result | Select-Object passed, cooked, camera_cm, viewport_px, fixed_exposure_ev | ConvertTo-Json -Compress
