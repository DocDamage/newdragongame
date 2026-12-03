[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Executable,
    [Parameter(Mandatory)][ValidatePattern('^[0-9A-Fa-f]{64}$')][string]$ExpectedNativeSha256,
    [Parameter(Mandatory)][ValidateSet('Orderly','Queued','Ordinary','Pending')][string]$Mode,
    [string]$PakDir,
    [switch]$Describe
)
$ErrorActionPreference = 'Stop'
$project = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).ProviderPath
$parent = (Resolve-Path -LiteralPath (Join-Path $project 'Saved/PlanVerification')).ProviderPath
$exe = (Resolve-Path -LiteralPath $Executable).ProviderPath
$bin = Split-Path -Parent $exe
$pakArgs = if ($PakDir) { "-pakdir=`"$((Resolve-Path -LiteralPath $PakDir).ProviderPath)`"" }
$packageRoot = (Resolve-Path -LiteralPath (Join-Path $bin '../../..')).ProviderPath
$model = Join-Path $packageRoot 'Scaleborn/Plugins/CometforgeNPC/Content/Models/Ministral-3-3B-Instruct-2512-Q4_K_M.gguf'
$runtimeNames = @('llama.dll','ggml.dll','ggml-base.dll','ggml-cpu.dll','ggml-vulkan.dll','tbb12.dll','tbbmalloc.dll')
$runtimeFiles = @($runtimeNames | ForEach-Object { Join-Path $bin $_ }) + @($model)
function Get-RuntimeEvidence {
    @($runtimeFiles | ForEach-Object { $item=Get-Item -LiteralPath $_; [pscustomobject]@{file=$item.FullName; bytes=$item.Length; sha256=(Get-FileHash -LiteralPath $item.FullName -Algorithm SHA256).Hash} })
}
$runtimeBefore = Get-RuntimeEvidence
$profileDrive = [IO.Path]::GetPathRoot($parent).Substring(0,1)
$systemDrive = $env:SystemDrive.TrimEnd(':')
if ((Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash -ne $ExpectedNativeSha256) { throw 'Executable hash mismatch' }
$token = [guid]::NewGuid().ToString('N')
$profilePath = Join-Path $parent "ScalebornPackagedResidentVerification-$token"
$profile = $profilePath.Replace('\','/')
if ((Split-Path -Parent $profilePath) -ne $parent -or (Split-Path -Leaf $profilePath) -notmatch '^ScalebornPackagedResidentVerification-[0-9a-f]{32}$') { throw 'Unexpected profile location' }
$stageArgs = foreach ($stage in @('Write','Read')) {
    $commandStage = if ($Mode -eq 'Ordinary') { $stage } else { "$Mode$stage" }
    @('/Game/Maps/PirateBeach/LV_PirateBeach',("-UserDir=`"$profile`""),("-ScalebornFixtureRoot=`"$profile`""),
      ("-ExecCmds=`"scaleborn.TestPackagedResident $commandStage`""), ("-abslog=`"$profile/$Mode$stage.log`""),
      '-d3d12','-RenderOffscreen','-log','-unattended','-nosplash','-windowed','-ResX=960','-ResY=540','-nosound','-corelimit=3') + @($pakArgs) -join ' '
}
if ($Describe) { [pscustomobject]@{executable=$exe; sha256=$ExpectedNativeSha256; profile=$profile; mode=$Mode; arguments=$stageArgs; timeout_seconds_per_process=300; runtime=$runtimeBefore} | ConvertTo-Json -Depth 4; return }
if (Test-Path -LiteralPath $profile) { throw 'Profile already exists' }
if (@(Get-Process -Name 'Scaleborn*','UnrealEditor','UnrealEditor-Cmd','UnrealBuildTool' -ErrorAction SilentlyContinue).Count) { throw 'Unreal process already present' }
$os = Get-CimInstance Win32_OperatingSystem
if ($os.FreePhysicalMemory -lt 24MB -or $os.FreeVirtualMemory -lt 28MB -or (Get-PSDrive $profileDrive).Free -lt 0.75GB -or (Get-PSDrive $systemDrive).Free -lt 0.5GB) { throw 'Insufficient memory or disk headroom' }
New-Item -ItemType Directory -Path $profile | Out-Null
$savePath = Join-Path $profilePath 'Saved/SaveGames/ScalebornShatteredOath.sav'
$pendingSaveHash = $null
for ($i=0; $i -lt 2; ++$i) {
    if ((Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash -ne $ExpectedNativeSha256) { throw 'Executable changed before launch' }
    if ($Mode -eq 'Pending' -and $i -eq 1 -and (Get-FileHash -LiteralPath $savePath).Hash -ne $pendingSaveHash) { throw 'Pending save changed before cold read' }
    $process = Start-Process -FilePath $exe -WorkingDirectory $bin -ArgumentList $stageArgs[$i] -WindowStyle Hidden -PassThru
    Write-Output "PID=$($process.Id) PHASE=$(@('Write','Read')[$i]) PROFILE=$profile"
    $watch = [Diagnostics.Stopwatch]::StartNew()
    try {
        while (-not $process.WaitForExit(2500)) {
            $os = Get-CimInstance Win32_OperatingSystem
            if ($watch.Elapsed.TotalSeconds -gt 300 -or $os.FreePhysicalMemory -lt 11MB -or $os.FreeVirtualMemory -lt 15MB -or (Get-PSDrive $profileDrive).Free -lt 0.75GB -or (Get-PSDrive $systemDrive).Free -lt 0.5GB) { throw 'Time, memory or disk guard' }
        }
    } finally { if (-not $process.HasExited) { $process.Kill(); $process.WaitForExit() } }
    if ($process.ExitCode -ne 0) { throw "Native phase exited $($process.ExitCode); inspect $profile" }
    $phase = if ($i -eq 0) {'write'} else {'read'}
    $name = if ($Mode -ne 'Ordinary') { $Mode.ToLowerInvariant() + '_' } else {''}
    $reportPath = Join-Path $profile "Saved/PlanVerification/packaged_resident_${name}${phase}.json"
    $report = Get-Content -LiteralPath $reportPath -Raw | ConvertFrom-Json
    if (-not $report.passed -or -not $report.cooked) { throw "Incomplete receipt $reportPath" }
    $expectedMode = @{ Orderly='acknowledged'; Queued='queued_observation'; Pending='pending_reply' }
    if ($Mode -ne 'Ordinary' -and $report.mode -ne $expectedMode[$Mode]) { throw "Wrong receipt mode $reportPath" }
    if ($Mode -ne 'Ordinary' -and $i -eq 0 -and (-not $report.manual_save_acknowledged -or ($Mode -eq 'Queued' -and -not $report.queued_mutation_before_exit))) { throw 'Write evidence incomplete' }
    if ($Mode -ne 'Ordinary' -and $i -eq 1 -and -not $report.cold_live_and_primary_matched) { throw 'Acknowledged cold read evidence incomplete' }
    if ($Mode -ne 'Ordinary' -and ($report.acknowledged_sentinel -ne "QA.Orderly.A.$token" -or $report.queued_sentinel -ne "QA.Orderly.Q.$token")) { throw 'Receipt sentinel does not match this profile' }
    if ($Mode -eq 'Pending') {
        if (!$report.pending_question_excluded) { throw 'Pending question leaked into the checkpoint' }
        if ($i -eq 0) {
            if (!$report.pending_at_exit_request -or !$report.escape_restored_input -or !$report.load_blocked) { throw 'Pending exit or input evidence incomplete' }
            $pendingSaveHash = (Get-FileHash -LiteralPath $savePath).Hash
        } elseif ((Get-FileHash -LiteralPath $savePath).Hash -ne $pendingSaveHash) { throw 'Pending save changed during cold read' }
    }
    if ($i -eq 1 -and $Mode -eq 'Queued') { Write-Output "QUEUED_MUTATION_RESTORED=$($report.queued_mutation_restored)" }
}
$runtimeAfter = Get-RuntimeEvidence
for ($i=0; $i -lt $runtimeBefore.Count; ++$i) {
    if ($runtimeBefore[$i].file -ne $runtimeAfter[$i].file -or $runtimeBefore[$i].bytes -ne $runtimeAfter[$i].bytes -or $runtimeBefore[$i].sha256 -ne $runtimeAfter[$i].sha256) { throw "Runtime input changed: $($runtimeBefore[$i].file)" }
}
if ((Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash -ne $ExpectedNativeSha256) { throw 'Executable changed after replay' }
[ordered]@{mode=$Mode; executable=$exe; native_sha256=$ExpectedNativeSha256; profile=$profile; runtime_unchanged=$true; pending_save_sha256=$pendingSaveHash; runtime=$runtimeAfter} |
    ConvertTo-Json -Depth 5 | Out-File -LiteralPath (Join-Path $profilePath 'resident_shutdown_provenance.json') -NoClobber -Encoding utf8
Write-Output "PASS PROFILE=$profile MODE=$Mode"
