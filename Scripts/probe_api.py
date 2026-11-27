import unreal
out=open(unreal.Paths.project_saved_dir()+"api_probe.txt","w")
names=[n for n in dir(unreal) if any(k in n.lower() for k in ("cloth","clothing"))]
out.write("CLASSES "+" ".join(names)+"\n")
for cls in ("SkeletalMesh","SkeletalMeshEditorSubsystem","ClothingAssetCommon","ChaosClothAssetEditorFunctionLibrary","ClothingAssetFactory","SkeletalMeshComponent"):
    c=getattr(unreal,cls,None)
    if c: out.write(cls+": "+" ".join(m for m in dir(c) if not m.startswith("_") and any(k in m.lower() for k in ("cloth","section","lod","bind"))) +"\n")
out.close()
