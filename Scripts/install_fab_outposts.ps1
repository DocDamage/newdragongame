param([string]$Vault = "F:/dev/VaultCache")

$ErrorActionPreference = "Stop"
$Project = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$Packs = @{
    "DwarvenCitadel" = "DwarvenCabdd49ceafa3V1"
    "ElvenWatchtower" = "ElvenWinc91e8b0d448bV1"
}
foreach ($PackName in $Packs.Keys) {
    $Source = Join-Path $Vault "$($Packs[$PackName])/data/Content"
    foreach ($Directory in @($PackName, "__ExternalActors__/$PackName")) {
        $From = Join-Path $Source $Directory
        $To = Join-Path $Project "Content/$Directory"
        if (-not (Test-Path -LiteralPath $From -PathType Container)) {
            throw "The $PackName download is missing $From"
        }
        & robocopy $From $To /E /XC /XN /XO /MT:8 /R:1 /W:1 /NFL /NDL /NJH /NJS /NP
        if ($LASTEXITCODE -ge 8) {
            throw "Asset copy failed for $From with robocopy code $LASTEXITCODE"
        }
    }
    Write-Output "Installed $PackName content and external actors"
}
exit 0
