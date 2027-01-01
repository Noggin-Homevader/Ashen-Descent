# Ashen Descent, the Unreal version

The Unreal Engine 5.9 edition of Ashen Descent. A.D itself, its launcher and its server are in the rest of this repository and are not changed by anything here.

## What is here
- `Plugins/AshenDungeon`: the game's code, and the files it reads (towns, movements, patterns, lettering)
- `Content/AshenDescent`: models, materials, effects, sounds, maps and data
- `Config`: project settings
- `PORT_LIST.md`: what has come across from A.D, and what has not yet

## Opening it
1. Install Unreal Engine 5.9 and Git LFS, then clone this branch.
2. The hero moves with pieces of Epic's own **Third Person (Combat)** template, which may not be handed out here. Make a new project from that template and copy its `Content/Characters`, `Content/Input`, `Content/Variant_Combat`, `Content/LevelPrototyping` and `Content/ThirdPerson` into this `Content` folder.
3. Open `AshenDescent.uproject` and let it build the plugin.

Lettering: Almendra, under the SIL Open Font License (`Plugins/AshenDungeon/Resources/Fonts/OFL.txt`).
