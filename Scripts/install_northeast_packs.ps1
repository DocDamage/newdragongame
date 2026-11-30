param(
    [string]$Vault = (Join-Path $PSScriptRoot '../../../VaultCache'),
    [string]$VikingCache
)

$ErrorActionPreference = 'Stop'
$Content = (Resolve-Path (Join-Path $PSScriptRoot '../Content')).Path
$Packs = [ordered]@{
    'BoneTemple'          = 'TempleOfc489afe603f3V1'
    'Cave'                = 'ModularCc282a4ce731fV2'
    'AncientCrypt'        = 'AncientC07f234923640V1'
    'FantasyCemetery'     = 'DarkFantf94d90678ca5V1'
    'CastleofEternalMist' = 'Fortresse9ac538c2d72V1'
}

function Mount-Pack([string]$Source, [string]$Root) {
    $From = Join-Path $Source $Root
    $Installed = Join-Path $Content $Root
    if (!(Test-Path -LiteralPath $From -PathType Container) -and !(Test-Path -LiteralPath $Installed -PathType Container)) {
        throw "Install the native Unreal pack for $Root through Fab. Expected cache folder $From."
    }
    foreach ($Relative in @($Root, "__ExternalActors__/$Root", "__ExternalObjects__/$Root")) {
        $From = Join-Path $Source $Relative
        if (!(Test-Path -LiteralPath $From -PathType Container)) { continue }
        $To = Join-Path $Content $Relative
        if (Test-Path -LiteralPath $To) { continue }
        $Parent = Split-Path -Parent $To
        if (!(Test-Path -LiteralPath $Parent)) { New-Item -ItemType Directory -Path $Parent | Out-Null }
        New-Item -ItemType Junction -Path $To -Target (Resolve-Path -LiteralPath $From).Path | Out-Null
        Write-Output "Mounted $Relative"
    }
}

foreach ($Root in $Packs.Keys) {
    Mount-Pack (Join-Path $Vault "$($Packs[$Root])/data/Content") $Root
}

if (!$VikingCache) { $VikingCache = Join-Path $Vault 'ModularV35970b841911V2' }
Mount-Pack (Join-Path $VikingCache 'data/Content') 'Viking_Village'
