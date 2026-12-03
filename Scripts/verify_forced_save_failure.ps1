param(
    [string]$EditorExe = 'C:/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe',
    [string]$WarmProfile,
    [string]$WarmProfileLog,
    [string]$ReadOnlyDdc,
    [switch]$Launch
)

$ErrorActionPreference = 'Stop'
if ([Environment]::OSVersion.Platform -ne [PlatformID]::Win32NT) {
    throw 'This fixture requires the Windows save backend.'
}
$projectRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$project = Join-Path $projectRoot 'Scaleborn.uproject'
$fixture = Join-Path $PSScriptRoot 'test_forced_save_failure.py'
$tempRoot = (Resolve-Path -LiteralPath $env:TEMP).Path
$verification = Join-Path $projectRoot 'Saved/PlanVerification'
$editor = (Get-Item -LiteralPath $EditorExe).FullName
$token = [Guid]::NewGuid().ToString('N').Substring(0,8)
$suffix = "SaveFailure_$token"
$slot = "ScalebornInventoryPIE_$suffix"
$receiptRoot = Join-Path $tempRoot 'ScalebornForcedSaveReceipts'
$receipt = Join-Path $receiptRoot $suffix
$report = Join-Path $receipt "$suffix.json"
$log = Join-Path $receipt "$suffix.log"
$null = Get-Item -LiteralPath $project,$fixture

function Assert-OrdinaryDirectory([string]$Path) {
    $directory = Get-Item -LiteralPath $Path
    if (!$directory.PSIsContainer -or $directory.Attributes.HasFlag([IO.FileAttributes]::ReparsePoint)) {
        throw "Expected an ordinary fixture directory at $Path"
    }
}

if ($WarmProfile) {
    $profileItem = Get-Item -LiteralPath $WarmProfile
    $profile = $profileItem.FullName
    if ($profileItem.Parent.FullName -ne $tempRoot -or $profileItem.Name -notmatch '^Scaleborn(?:ResidentMatrix|ForcedSaveFailure)-[a-f0-9]{8}$') {
        throw 'Reuse requires a resident-matrix or forced-save fixture directly under TEMP.'
    }
    foreach ($path in @($profile, "$profile/Saved", "$profile/Saved/SaveGames", "$profile/Intermediate/CachedAssetRegistry")) {
        Assert-OrdinaryDirectory $path
    }
    $null = Get-Item -LiteralPath "$profile/Intermediate/CachedAssetRegistryDiscovery.bin"
    if (!$WarmProfileLog) {
        $WarmProfileLog = Join-Path $verification ($profileItem.Name + '-Read.log')
    }
    $tail = Get-Content -LiteralPath $WarmProfileLog -Tail 25
    $head = Get-Content -LiteralPath $WarmProfileLog -TotalCount 750
    $normalize = $profile.Replace('\','/')
    if (!($tail | Select-String -SimpleMatch 'Log file closed') -or
        !($head.Replace('\','/') | Select-String -SimpleMatch @("-UserDir=$normalize", "-UserDir=""$normalize"""))) {
        throw 'The warm profile needs a closed log with its exact Unreal UserDir.'
    }
}
else {
    if ($WarmProfileLog) { throw 'WarmProfileLog requires a WarmProfile.' }
    $profile = Join-Path $tempRoot "ScalebornForcedSaveFailure-$token"
    if (Test-Path -LiteralPath $profile) { throw 'The fresh fixture directory already exists.' }
}

$fallback = Join-Path $profile 'DerivedDataCache'
if (Test-Path -LiteralPath $fallback) { Assert-OrdinaryDirectory $fallback }
if (Test-Path -LiteralPath $receiptRoot) { Assert-OrdinaryDirectory $receiptRoot }
if (Test-Path -LiteralPath $receipt) { throw 'The fresh receipt directory already exists.' }
foreach ($part in @('', '_Previous', '_Legacy', '_Campaign2', '_Campaign3')) {
    if (Test-Path -LiteralPath "$profile/Saved/SaveGames/$slot$part.sav") { throw 'The fresh fixture slot is occupied.' }
}
$ddc = @('-DDC=(InstalledProjectPak,InstalledEnginePak,Local)')
if ($ReadOnlyDdc) {
    Assert-OrdinaryDirectory $ReadOnlyDdc
    $shared = (Resolve-Path -LiteralPath $ReadOnlyDdc).Path.Replace('\','/')
    if ($shared -match '[",()]') { throw 'ReadOnlyDdc is not safe in the command-line DDC configuration.' }
    $ddc = @(
        '-DDC=(InstalledProjectPak,InstalledEnginePak,ScalebornLocal(ReadOnly=true),Local)',
        ('-ini:Engine:[DerivedDataCacheStores]:ScalebornLocal=(Type=FileSystem,Path="{0}")' -f $shared)
    )
}
Write-Output "Save failure preflight profile=$profile slot=$slot report=$report"
if (!$Launch) {
    Write-Output 'Preflight passed. No Unreal process launched.'
    return
}

function Get-Headroom {
    $os = Get-CimInstance -ClassName Win32_OperatingSystem
    [pscustomobject]@{ RAM = $os.FreePhysicalMemory / 1MB; Commit = $os.FreeVirtualMemory / 1MB }
}
function Assert-EditorIdle {
    if (Get-Process -Name UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue) {
        throw 'The Unreal editor lane is occupied.'
    }
}
$memory = Get-Headroom
if ($memory.RAM -lt 24 -or $memory.Commit -lt 28) { throw 'Wait for 24 GiB RAM and 28 GiB commit headroom.' }
foreach ($root in @($tempRoot, $projectRoot)) {
    $drive = [IO.DriveInfo]::new([IO.Path]::GetPathRoot($root))
    if ($drive.AvailableFreeSpace -lt 700MB) { throw "Less than 700 MiB remains on $($drive.Name)" }
}
Assert-EditorIdle
$null = New-Item -ItemType Directory -Path $receipt
if (!(Test-Path -LiteralPath $fallback)) { $null = New-Item -ItemType Directory -Path $fallback }

$env:SCALEBORN_FORCED_SAVE_USERDIR = $profile
$env:SCALEBORN_FORCED_SAVE_SUFFIX = $suffix
$env:SCALEBORN_FORCED_SAVE_REPORT = $report
$env:SCALEBORN_FORCED_SAVE_SCRIPT = $fixture
$python = '-ExecCmds="py __import__(''runpy'').run_path(__import__(''os'').environ[''SCALEBORN_FORCED_SAVE_SCRIPT''])"'
$settings = '-ini:Game:[/Script/CometforgeNPC.CometforgeSettings]'
$arguments = @(
    ('"{0}"' -f $project), '/Engine/Maps/Entry', $python,
    ('-UserDir="{0}"' -f $profile), ('-abslog="{0}"' -f $log), "-ScalebornFixtureSlot=$suffix",
    ('-LocalDataCachePath="{0}"' -f $fallback),
    "$($settings):bAutoStart=False", "$($settings):BrainMode=OnDevice", "$($settings):MemoryPersistence=SaveGame",
    '-unattended', '-nullrhi', '-nosplash', '-nosound', '-nop4', '-corelimit=3'
) + $ddc
$dll = Get-FileHash -LiteralPath (Join-Path $projectRoot 'Binaries/Win64/UnrealEditor-Scaleborn.dll')
$stamp = [DateTime]::UtcNow
$owned = Start-Process -FilePath $editor -ArgumentList $arguments -WorkingDirectory $projectRoot -WindowStyle Hidden -PassThru
Write-Output "Save failure PID $($owned.Id) DLL $($dll.Hash) log=$log"
while (!$owned.WaitForExit(2000)) {
    $memory = Get-Headroom
    if ($memory.RAM -lt 11 -or $memory.Commit -lt 15 -or ([DateTime]::UtcNow - $stamp).TotalMinutes -gt 7) {
        if (!$owned.HasExited) {
            $owned.Kill()
            $owned.WaitForExit()
        }
        throw "Owned fixture PID $($owned.Id) stopped by the memory or time guard. Inspect $log"
    }
}
Write-Output "Save failure PID $($owned.Id) exited with $($owned.ExitCode)"
if ($owned.ExitCode -ne 0) { throw "PIE process failed. Inspect $log" }
if ((Get-Item -LiteralPath $report).LastWriteTimeUtc -lt $stamp) { throw 'No fresh result.' }
$data = Get-Content -LiteralPath $report -Raw | ConvertFrom-Json
if (!$data.passed -or $data.stage -ne 'complete' -or $data.slot -ne $slot) { throw "Failed fixture. Inspect $report" }
foreach ($case in @($data.cases.backup, $data.cases.primary)) {
    if ($null -eq $case -or $case.windows_error -ne 32 -or $case.blocked_save_return -ne $false -or $case.retry_save_return -ne $true) {
        throw "Both failed and retried native saves need their own proof. Inspect $report"
    }
}
$warnings = @(Select-String -LiteralPath $log -SimpleMatch 'LogTemp: Warning: Could not write the Scaleborn save')
if ($warnings.Count -ne 2) { throw "Expected exactly two native failed-write warnings in $log" }
if (!(Get-Content -LiteralPath $log -Tail 22 | Select-String -SimpleMatch 'Log file closed')) { throw "Missing orderly shutdown in $log" }
Write-Output "Save failure fixture PASS $report"
