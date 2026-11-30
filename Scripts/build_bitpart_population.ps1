param(
    [string]$Editor = 'C:/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
)

$ErrorActionPreference = 'Stop'
$project = (Resolve-Path (Join-Path $PSScriptRoot '../Scaleborn.uproject')).Path
$script = (Join-Path $PSScriptRoot 'build_bitpart_population.py').Replace('\', '/')
$redirect = '-ini:Engine:[CoreRedirects]:PackageRedirects=(OldName=/BitpartAI/Demo/Characters/Mannequins/Meshes/SK_Mannequin,NewName=/Game/HandyActionBase/Demo/Characters/Mannequins/Meshes/SK_Mannequin)'
& $Editor $project '-run=pythonscript' "-script=$script" $redirect '-Unattended' '-NullRHI' '-NoSound' '-stdout' @args
exit $LASTEXITCODE
