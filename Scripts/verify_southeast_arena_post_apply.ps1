param(
    [Parameter(Mandatory=$true)][string]$EditorExe,
    [Parameter(Mandatory=$true)][string]$WarmProfile,
    [Parameter(Mandatory=$true)][string]$TransactionManifest,
    [string]$ReadOnlyDdcRoot
)
$ErrorActionPreference='Stop'
$root=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$exe=(Resolve-Path -LiteralPath $EditorExe).Path
$profile=(Resolve-Path -LiteralPath $WarmProfile).Path
$temp=(Resolve-Path -LiteralPath $env:TEMP).Path
$manifest=(Resolve-Path -LiteralPath $TransactionManifest).Path
$verification=(Resolve-Path -LiteralPath (Join-Path $root 'Saved/PlanVerification')).Path
if ((Split-Path -Parent $profile) -ne $temp -or (Split-Path -Leaf $profile) -cnotmatch '^Scaleborn(?:HarborArenaRoad|SoutheastPierReload)-[a-f0-9]{8}$' -or
    ((Get-Item -LiteralPath $profile).Attributes -band [IO.FileAttributes]::ReparsePoint)) { throw 'WarmProfile must be a closed isolated arena or pier profile directly under TEMP' }
if ((Split-Path -Parent $manifest) -ne $verification -or (Split-Path -Leaf $manifest) -cnotmatch '^SoutheastArenaApply-[A-Za-z0-9_-]+\.json$') { throw 'Transaction manifest must be an arena apply receipt under PlanVerification' }
$script=Join-Path $PSScriptRoot 'audit_southeast_arena_post_apply.py'
$road=Join-Path $verification 'ScalebornHarborArenaRoad-Apply-8a80a968.json'
$preflight=Join-Path $verification 'ScalebornHarborArenaRoad-ArenaPreflight-52b9a1c2.json'
$dry=Join-Path $verification 'SoutheastArenaAssemblyDryFit.json'
$map=Join-Path $root 'Content/Scaleborn/World/Locations/LV_SoutheastCoast.umap'
foreach ($path in @($script,$road,$preflight,$dry,$map)) { if (!(Test-Path -LiteralPath $path -PathType Leaf)) { throw "Missing $path" } }
$expected=@{ $road='60C22C5F9330425A7C249AC18BF5243E2674568BF325AB61BE035DED7CD48DC2';
 $preflight='6A2786278215A46A8CFDA6FCEFCA60061226FE71FEEC0533AAA43F675CAC5469';
 $dry='13F199FC98BDDCC623235721CA411E8C79A8E3ACE9AFB0D52C6FE75BABFBF847' }
foreach ($path in $expected.Keys) { if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ne $expected[$path]) { throw "Unexpected baseline: $path" } }
$transaction=Get-Content -LiteralPath $manifest -Raw | ConvertFrom-Json
$mapBefore=(Get-FileHash -LiteralPath $map -Algorithm SHA256).Hash
if ($transaction.state -ne 'saved_needs_installed_verification' -or $transaction.map_after_sha256 -ne $mapBefore -or
    $mapBefore -eq 'C1992ABF6536BE88624CF030DB8AEF18FAB6655802E8E3D3B0F8EB7FBFE69DF0') { throw 'No matching saved arena transaction' }
function Get-Headroom {
 $os=Get-CimInstance Win32_OperatingSystem
 $c=(Get-Counter -Counter @('\Memory\Commit Limit','\Memory\Committed Bytes')).CounterSamples
 $limit=($c | Where-Object Path -Like '*\commit limit').CookedValue
 $used=($c | Where-Object Path -Like '*\committed bytes').CookedValue
 if (!$limit -or !$used) { throw 'Memory counters unavailable' }
 [pscustomobject]@{ PhysicalGiB=$os.FreePhysicalMemory/1MB; CommitGiB=($limit-$used)/1GB }
}
function Get-Saves {
 $dir=Join-Path $profile 'Saved/SaveGames'; $result=[ordered]@{}
 if (Test-Path -LiteralPath $dir) {
  if ((Get-Item -LiteralPath $dir).Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'Linked save directory' }
  foreach ($file in Get-ChildItem -LiteralPath $dir -Filter '*.sav' -File -Force | Sort-Object Name) {
   if ($file.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'Linked save file' }
   $result[$file.Name]=(Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
  }
 }
 return ($result | ConvertTo-Json -Compress)
}
$ready=Get-Headroom
if ($ready.PhysicalGiB -lt 24 -or $ready.CommitGiB -lt 28) { throw 'Audit requires 24/28 GiB startup headroom' }
$other=@(Get-Process -Name UnrealEditor,UnrealEditor-Cmd,Scaleborn -ErrorAction SilentlyContinue)
if ($other.Count) { throw "Active Unreal process: $($other.Id -join ', ')" }
$drive=(Split-Path -Qualifier $profile).TrimEnd(':')
if ((Get-PSDrive -Name $drive).Free/1GB -lt .55) { throw 'Profile volume below 0.55 GiB' }
$id=[guid]::NewGuid().ToString('N').Substring(0,8)
$report=Join-Path $verification "SoutheastArenaPostApplyAudit-$id.json"
$receipt=Join-Path $verification "SoutheastArenaPostApplyAudit-$id-receipt.json"
$log=Join-Path $verification "SoutheastArenaPostApplyAudit-$id.log"
foreach($path in @($report,$receipt,$log)) { if(Test-Path -LiteralPath $path){throw "Output exists: $path"} }
$env:SCALEBORN_ARENA_AUDIT_MANIFEST=$manifest
$env:SCALEBORN_ARENA_AUDIT_ROAD=$road
$env:SCALEBORN_ARENA_AUDIT_PREFLIGHT=$preflight
$env:SCALEBORN_ARENA_AUDIT_DRY=$dry
$env:SCALEBORN_ARENA_AUDIT_REPORT=$report
$env:SCALEBORN_ARENA_AUDIT_SCRIPT=$script
$ddc=Join-Path $profile 'DerivedDataCache'
$cache=@('-DDC=(InstalledProjectPak,InstalledEnginePak,Local)')
if ($ReadOnlyDdcRoot) {
 $shared=(Resolve-Path -LiteralPath $ReadOnlyDdcRoot).Path.Replace('\','/')
 if ($shared -match '[,"\r\n]') { throw 'Unsupported read-only cache path' }
 $cache=@('-DDC=(InstalledProjectPak,InstalledEnginePak,ScalebornLocal(ReadOnly=true),Local)',
   ('"-ini:Engine:[DerivedDataCacheStores]:ScalebornLocal=(Type=FileSystem,Path={0})"' -f $shared))
}
$saveBefore=Get-Saves
$manifestHash=(Get-FileHash -LiteralPath $manifest -Algorithm SHA256).Hash
$scriptHash=(Get-FileHash -LiteralPath $script -Algorithm SHA256).Hash
$argsList=@(('"{0}"' -f (Join-Path $root 'Scaleborn.uproject')),'/Engine/Maps/Entry',
 '-ExecCmds="py __import__(''runpy'').run_path(__import__(''os'').environ[''SCALEBORN_ARENA_AUDIT_SCRIPT''])"',
 ('-UserDir="{0}"' -f $profile),('-abslog="{0}"' -f $log),('-LocalDataCachePath="{0}"' -f $ddc),
 '-ini:Game:[/Script/CometforgeNPC.CometforgeSettings]:bAutoStart=False',
 '-unattended','-nullrhi','-nosplash','-windowed','-nosound','-nop4','-corelimit=3')+$cache
$editor=Start-Process -FilePath $exe -ArgumentList $argsList -WorkingDirectory $root -WindowStyle Hidden -PassThru
$clock=[Diagnostics.Stopwatch]::StartNew(); $termination=$null; $lowestPhysical=$ready.PhysicalGiB; $lowestCommit=$ready.CommitGiB
Write-Output "Arena post-apply audit PID $($editor.Id); log $log"
while (!$editor.WaitForExit(5000)) {
 try { $h=Get-Headroom } catch { $h=$null; Write-Warning 'Memory counters unavailable' }
 if ($h) { $lowestPhysical=[Math]::Min($lowestPhysical,$h.PhysicalGiB); $lowestCommit=[Math]::Min($lowestCommit,$h.CommitGiB)
  if ($h.PhysicalGiB -lt 11 -or $h.CommitGiB -lt 15) { $termination='memory guard' } }
 if ((Get-PSDrive -Name $drive).Free/1GB -lt .55) { $termination='disk guard' }
 if ($clock.Elapsed.TotalMinutes -gt 8) { $termination='eight-minute watchdog' }
 if ($termination) { if(!$editor.HasExited){$editor.Kill()}; $editor.WaitForExit(); break }
}
$clock.Stop()
$mapAfter=(Get-FileHash -LiteralPath $map -Algorithm SHA256).Hash
$savesUnchanged=$saveBefore -ceq (Get-Saves)
$inputsUnchanged=$manifestHash -eq (Get-FileHash -LiteralPath $manifest -Algorithm SHA256).Hash -and $scriptHash -eq (Get-FileHash -LiteralPath $script -Algorithm SHA256).Hash
$reportHash=if(Test-Path -LiteralPath $report -PathType Leaf){(Get-FileHash -LiteralPath $report -Algorithm SHA256).Hash}else{$null}
$result=if($reportHash){Get-Content -LiteralPath $report -Raw | ConvertFrom-Json}else{$null}
$passed=(!$termination -and $editor.ExitCode -eq 0 -and $mapBefore -eq $mapAfter -and $savesUnchanged -and $inputsUnchanged -and
 $result -and $result.finished -and $result.passed -and $result.qualified -and $result.operation -eq 'ArenaRoadPreservation' -and $result.map_after_sha256 -eq $mapAfter)
[pscustomobject]@{Mode='ArenaPostApplyAudit';Passed=[bool]$passed;Pid=$editor.Id;ExitCode=$editor.ExitCode;Termination=$termination;
 ElapsedSeconds=$clock.Elapsed.TotalSeconds;Report=$report;ReportSha256=$reportHash;Log=$log;Profile=$profile;
 MapBeforeSha256=$mapBefore;MapAfterSha256=$mapAfter;SavesUnchanged=$savesUnchanged;InputsUnchanged=$inputsUnchanged;
 LowestPhysicalGiB=$lowestPhysical;LowestCommitGiB=$lowestCommit} | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $receipt -Encoding utf8NoBOM
Write-Output "Receipt $receipt"
if (!$passed) { throw "Post-apply audit failed; see $report and $log" }
Write-Output "Report $report"
