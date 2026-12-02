# Pilot architecture materials

The source inspection used the embedded glTF images from the local archive staged under `Saved/ArchiveWorldImport/Architecture`. The inspection report is `Saved/PlanVerification/architecture_source_materials.json`. Texture sizes here are the source dimensions. Unreal imports the meshes and their materials through Interchange. The project's import script caps imported architectural textures at 2,048 pixels where they exceed that size.

| Model | Source base color | Source normal | Packed roughness and metallic | Other maps |
| --- | ---: | ---: | ---: | --- |
| Thatched Cottage A | 1,024² | 4,096² | 2,048² | 2,048² emissive |
| Rustic Timber Cottage | 1,024² | 2,048² | 2,048² | |
| Thatched Cottage B | 1,024² | 2,048² | 2,048² | 2,048² emissive |
| Blacksmith Forge | 2,048² | 2,048² | 2,048² | |
| Medieval Tavern Blue | 1,024² | 2,048² | 2,048² | 2,048² emissive |
| Mine Construction Site | 1,024² | 2,048² | 2,048² | |
| Lanternrock Mine Entrance | 2,048² | 2,048² | 2,048² | |

Each source uses one opaque material and one mesh primitive. The glTF texture stores roughness in green and metallic in blue. The observed sources use the default unit factors. The cottage, tavern, and mine meshes retain their modeled roof profiles.

Four-sided source views in `Saved/PlanVerification/SourceArchitectureViews` show the Tidemark cottage fronts. The palette uses Thatched Cottage A and Rustic Timber Cottage. Thatched Cottage B has jagged modeled facade planes visible in the source views and was set aside. The two selected cottages face the plaza and retain their closed residential doors. The village hearth remains the playable service point.

Thatched Cottage A is the only audited normal map above the import cap. Its visual and resident-memory comparison should use equivalent boots-on-ground and approach cameras. Keep the existing cap until the comparison establishes a benefit. Representative source and integrated views still need review for emissive response and material detail.
