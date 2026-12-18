# DK64 Silikong Graphics
<img width="1318" height="782" alt="image" src="https://github.com/user-attachments/assets/fa2d1739-cd4f-4104-93c8-3f99784a93c4" />

A mod which allows for custom model assets to replace vanilla models. 
The `.nrm` from Releases will usually have the latest release mod.

## Making a model

You need Blender 5.0 with my [fast64](https://github.com/DorfDork/fast64/tree/dk64) fork. Be sure to use the dk64 branch if its not on there already.


## Building

You need MSYS2 with clang and lld so run these with `ucrt64.exe`

```console
pacman -S mingw-w64-ucrt-x86_64-clang mingw-w64-ucrt-x86_64-lld zip
git clone --recursive https://github.com/DorfDork/DK64Silikong-Graphics.git
```

Afterwards when you have custom model files using the fast64 fork, export the model from fast64 into the `src` folder.
Finally you run with `run.bat` to create the nrm.

The mods folder is set in `config.ini` which `run.bat` makes the first time it runs. Without a path the nrm gets placed
into the same folder where run.bat was used. After the config.ini generates then you can set up a path for your nrm file to
be generated into a custom folder.

```ini
mods_dir=C:\Users\you\AppData\Local\DK64Recompiled\mods
```

## Credits

- DorfDork for code and models
- Spoon for models
- Andrat for models
- Sunny for the mod icon

Special thanks to [RT64](https://github.com/rt64/rt64) and [DynOS](https://github.com/coop-deluxe/sm64coopdx) for help with model and texture loading. The build setup started from Ballaam's [All Kong Start](https://github.com/theballaam96/DK64AllKongStart).

