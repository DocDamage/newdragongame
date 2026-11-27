import unreal
out=open(unreal.Paths.project_saved_dir()+"cloth_config_probe.txt","w")
for cls in (unreal.ChaosClothConfig, unreal.ChaosClothSharedSimConfig):
    out.write("== "+cls.__name__+"\n"+(cls.__doc__ or "")+"\n")
out.close()
