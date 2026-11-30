param(
    [string]$Vault = (Join-Path $PSScriptRoot '../../../VaultCache'),
    [string]$ArenaCache,
    [switch]$SkipArena
)

$ErrorActionPreference = 'Stop'
$ProjectContent = (Resolve-Path (Join-Path $PSScriptRoot '../Content')).Path
$Packs = @(
    @{ Cache = 'ModularM43deebcc3fd4V1'; Root = 'CastleTown' },
    @{ Cache = 'ModularM10f0b86d84c7V1'; Root = 'Medieval_Megapack' },
    @{ Cache = 'TheMesse204d6fabbef6V1'; Root = 'TheMessenger' },
    @{ Cache = 'DemonicV3f2919ee1b44V1'; Root = 'Demonic_Village' }
)
if (!$SkipArena) {
    if (!$ArenaCache) { $ArenaCache = Join-Path $Vault 'Gladiato0ac1c3c4131aV1' }
    $ArenaContent = Join-Path $ArenaCache 'data/Content'
    $ArenaRoots = @(Get-ChildItem -LiteralPath $ArenaContent -Directory -ErrorAction SilentlyContinue |
        Where-Object Name -NotMatch '^__External')
    if (!$ArenaRoots) { throw "The Gladiator Arena cache at $ArenaCache has no installed Content. Wait for the Epic download to finish." }
    foreach ($Folder in $ArenaRoots) {
        $Packs += @{ Source = $ArenaContent; Root = $Folder.Name }
    }
}

foreach ($Pack in $Packs) {
    $Source = if ($Pack.Source) { $Pack.Source } else { Join-Path $Vault "$($Pack.Cache)/data/Content" }
    if (!(Test-Path -LiteralPath (Join-Path $Source $Pack.Root) -PathType Container)) {
        throw "The $($Pack.Root) content is missing from $Source."
    }
    foreach ($Directory in @($Pack.Root, "__ExternalActors__/$($Pack.Root)", "__ExternalObjects__/$($Pack.Root)")) {
        $From = Join-Path $Source $Directory
        if (!(Test-Path -LiteralPath $From)) { continue }
        $To = Join-Path $ProjectContent $Directory
        & robocopy $From $To /E /XC /XN /XO /MT:8 /R:1 /W:1 /NFL /NDL /NJH /NJS /NP
        if ($LASTEXITCODE -ge 8) { throw "Asset copy failed for $From with robocopy code $LASTEXITCODE." }
        Write-Output "Installed $Directory"
    }
}
exit 0
