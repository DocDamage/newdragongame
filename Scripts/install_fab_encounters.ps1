param([string]$Vault = (Join-Path $PSScriptRoot '../../../VaultCache'))

$ErrorActionPreference = 'Stop'
$content = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../Content')).Path
$packs = [ordered]@{
    'ParagonGrux'     = 'ParagonGrux'
    'ParagonSevarog'  = 'ParagonSevarog'
    'ParagonRevenant' = 'ParagonRevenant'
    'ParagonBoris'    = 'ParagonBoris'
    'ParagonRampage'  = 'ParagonRampage'
    'TA_Sample_Statue' = 'FreeDark23ab87fdc8abV1'
}

foreach ($root in $packs.Keys) {
    $installed = Join-Path $content $root
    if (Test-Path -LiteralPath $installed -PathType Container) { continue }
    $source = Join-Path $Vault "$($packs[$root])/data/Content/$root"
    if (!(Test-Path -LiteralPath $source -PathType Container)) {
        throw "Download the native Unreal pack for $root through Fab. Expected $source."
    }
    New-Item -ItemType Junction -Path $installed -Target (Resolve-Path -LiteralPath $source).Path | Out-Null
    Write-Output "Mounted $root"
}
