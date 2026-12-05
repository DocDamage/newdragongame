# Environment asset manifest

The eight source sets come from the local Fab cache at `F:/dev/VaultCache/FabLibrary`. A fresh inventory found 141 map files, 25 selected 4,096 × 4,096 JPEG inputs, and all 25 corresponding installed texture packages. The cached listing records identify Quixel Megascans as the publisher for all eight sets. The cache supplied no separate attribution or license files for these sets. The listing identifiers below preserve attribution to the specific downloads. Entitlement terms remain to be documented. [Fresh inventory](F:/ScalebornWork/Temp/ScalebornEnvironmentManifest-1392feac.json) · [Inventory command](../../Scripts/surface_vault_inventory.py)

## Sources and installed use

Each set supplied separate Base Color, Normal and Roughness maps. The Burnt Grass set also supplied the selected Opacity map. Source scale is the measurement recorded in the scan metadata. The installed package paths and all available maps, including the unselected maps, are enumerated in the inventory.

| Planned category | Download and Fab listing ID | Source coverage | Installed use and geometry |
| --- | --- | --- | --- |
| Beach sand | Beach Sand, `bd3d015b-4029-4ba1-aee7-d667635f1877` | 2 × 2 m | Dry and wet Pirate Beach. Base color and normal reuse the PirateIsland packages under `/Game/PIrateIsland/Textures/Surfaces/Beach_Sand`. The imported roughness and fine detail use the scan's 200 cm repeat. The established 335 cm ripple comes from the NativeAmericanVillage textures. Reference coast terrain supplies geometry and collision. |
| Cooled lava stone | Lava Stone Ripple, `36e7d299-d5d7-461d-96be-eb9a9a43c57e` | 2 × 2 m | `Source/LavaStone` maps feed the cooled VolcanoLand stone material on the reference terrain. The download contains surface maps only. |
| Volcanic sand | Icelandic Fine Lava Sand, `a7d593ce-5e54-495f-8009-6fc081012639` | 2 × 2 m | `Source/LavaSand` maps cover loose volcanic sand above the ash transition. Reference terrain provides the slopes. |
| Ash | Coal Ash, `83550d6e-50a8-4493-ba20-09dbaa30ac4d` | 36 × 36 cm | `Source/CoalAsh` maps cover low volcanic terrain. The pilot uses the ash physical material for slide and contact feedback. The download contains surface maps only. |
| Burnt firewood | Burnt Firewood Pack, `06a51e44-9f42-4f57-8c07-b06dfdc34d6c` | 26 × 15 × 12 cm | `Source/BurntFirewood` contains the imported maps and five static meshes from one FBX. Three imported pieces are placed beside the volcanic route. |
| Burnt grass | Burnt Grass, `3a6ff6b4-07d3-42ed-aebb-168c65019c7b` | 2 × 2 m | `Source/BurntGrass` maps feed the ground-projected opacity decal. The bake places six decals. The download contains no standing vegetation mesh. |
| Burnt forest floor | Burnt Forest Floor, `eeac3ab1-5510-4051-b94a-16bb6660dfc6` | 2 × 2 m | `Source/BurntForestFloor` maps cover the woodland soil and gravel shoulders. The surrounding trees use existing VolcanoLand meshes with a burned material instance. |
| Gravel roads | Gravel Road, `d253a4f4-cef5-4e2e-adad-6de5f81be3a6` | 2 × 2 m | `Source/GravelRoad` maps cover the graded 2.8 m approach. The route uses reference ground collision, with existing DwarvenCitadel gravel meshes around its shoulders. |

`Source/` in the table is relative to `/Game/Scaleborn/World/ReferenceCoast/SurfacePilot/`. The texture importer uses sRGB for newly imported Base Color, Normal Map compression for normals, and linear masks for Roughness and Opacity. It caps newly imported textures at 2,048 pixels for the pilot. The selected Lava Stone Roughness has an sRGB label in the source metadata, and the selected Burnt Firewood Normal has no color-space label. Verify the loaded roughness texture and its rendered response before changing the import.

## Normal and placement evidence

All eight current normal packages match the hashes from the Editor material audit. Each audited texture uses normal compression, has sRGB disabled, and appears in a saved Normal input path. The seven newly imported normals match their recorded source filenames and have Flip Green Channel disabled. The reused Beach Sand normal has Flip Green Channel enabled and its import record has no source filename. The exact source-pixel identity of that reused normal and the absolute tangent-space convention of these scans remain unverified. [Material and mesh audit](F:/ScalebornWork/Temp/ScalebornScanNormalAssetAudit-44db57a4/Saved/PlanVerification/normal_asset_audit.json) · [Source channel comparison](F:/ScalebornWork/Temp/ScalebornScanNormalAudit/crop_correlations.json)

The saved bake records 14 props and six decals on the volcanic approach. Packaged surface tests verify scoped ground materials, walk and slide feedback. The connected Burned Woodland replay still needs to verify the whole route in Win64. [Saved build receipt](../../Saved/PlanVerification/surface_pilot_build.json) · [Surface verification](Surface%20Verification.md)
