# Weapon Reach

CJ takes his guns from his back or hip with his hand and puts them back.

An add-on for GTA San Andreas. It is part of [my custom GTA San Andreas mod set](https://github.com/Jorl17/gtasa-mods), the way in which I play the game. That repository lists all the parts.

## What you need

- GTA San Andreas **1.0 US** (`gta_sa.exe`). Other versions have other addresses, and Steam and Rockstar copies must be downgraded first.
- [Mod Loader](https://github.com/thelink2012/modloader) and an [ASI loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader).
- [Weapons on Straps](https://libertycity.net/files/gta-san-andreas/250956-weapons-on-straps-and-in-holster-on-cj.html) 0.9.1, the build of 20 March 2018.
- Optional: [Weapon Change Anim Fixed](https://libertycity.net/files/gta-san-andreas/228692-weapon-change-anim-fixed.html) 1.3. Its animation is hidden while CJ reaches.

## Install

1. Install everything under "What you need".
2. Build the add-on, see "Build". There are no ready builds here yet.
3. Close the game and put the `.asi` file and the `.ini` file into a new folder in `modloader`, for example `modloader/Weapon Reach/`.
4. Start the game. The `.log` file next to the add-on says whether it works. To remove the add-on, delete the files again.

Weapon Reach and Strap Models work together: with both, CJ also has a second holster or sling for two guns of one kind.

I install my own setup with [App Recipes](https://github.com/Jorl17/app-recipes), my personal tool that puts a whole modded game together from a recipe. You do not need it for this add-on.

## How it works

AppRecipes.WeaponReach.asi 1.2.0: CJ takes his guns from his body and puts them back, in GTA San Andreas 1.0 US.

Weapons on Straps draws the guns CJ carries. When the player selects another weapon, the game changes it at once, and we
only change what is visible: the old gun stays in his hand until the hand is at its place on his body, and the new gun
stays on his body until the hand is there. We move the right arm after the animations, so this works while he stands, walks
or runs. When the player aims or shoots, the new gun is in his hand at once.

Weapon Change Anim plays an animation of both hands for every change. We hide it while CJ takes a gun from his body or puts
one back, and it is unchanged for the other weapons.

Weapons on Straps shows at most two long guns, one over each shoulder, and chooses them and their shoulders again when the
selected slot changes. We therefore change the slot it reads once per move, when CJ has put the old gun away, and choose the
free shoulder for that gun, so the other one stays where it is. From then until CJ takes the new gun, we draw the new gun
where it hung. The straps follow the skin, so we let Weapons on Straps read the arm of the animation, not the one we move.

With the highest skill, CJ holds two pistols, sawn-off shotguns, micro SMGs or Tec-9s. The game draws the second one in his left
hand, and Weapons on Straps shows only one on his body. We draw the second one on the other side of his body, and move the
left arm together with the right one. The pistols are at both hips, and the others cross on his back.

The settings are in AppRecipes.WeaponReach.ini. Call AppRecipes_ReadSettings after changing them while the game runs.
AppRecipes.WeaponReach.log contains the place of each gun and the first changes.

## Addresses

What we read, call or change in `gta_sa.exe` 1.0 US, with the names from the source:

| Address | Name | |
|---|---|---|
| `0x4D6870` | `GET_ANIMATION` | uint8_t *__cdecl RpAnimBlendClumpGetAssociation(void *clump, const char *name) |
| `0x53E981` | `GAME_PROCESS_CALL` | in Idle: call CGame::Process |
| `0x5E3990` | `REMOVE_WEAPON_MODEL` | void __thiscall CPed::RemoveWeaponModel(int model), -1: whichever it is |
| `0x5E3B60` | `WEAPON_SKILL` | uint8_t __thiscall CPed::GetWeaponSkill(int type) |
| `0x5E5ED0` | `ADD_WEAPON_MODEL` | void __thiscall CPed::AddWeaponModel(int model) |
| `0x600F70` | `TASK_USE_GUN` | void *__thiscall CPedIntelligence::GetTaskUseGun() |
| `0x7330A9` | `SECOND_GUN_CALL` |  |
| `0x734A40` | `ANIM_HIERARCHY` | void *__cdecl GetAnimHierarchyFromSkinClump(void *clump) |
| `0x743C60` | `WEAPON_INFO` | uint8_t *__cdecl CWeaponInfo::GetWeaponInfo(int type, int skill) |
| `0x7C5120` | `BONE_MATRICES` | Mat *__cdecl RpHAnimHierarchyGetMatrixArray(void *hierarchy) |
| `0x7C51A0` | `BONE_INDEX` | int __cdecl RpHAnimIDGetIndex(void *hierarchy, int bone) |
| `0x86D1B0` | `PLAYER_RENDER` | CPlayerPed::Render in the virtual table |

## Settings

`AppRecipes.WeaponReach.ini` has the settings, each with an explanation.

## Build

`sh build.sh`, with the `bin` folder of [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) (i686) in `PATH`.

Tests: `test_real_straps.c`, `test_weapon_reach.c`. The comment at the top of each one says how to run it.

## Licence

GNU General Public License, version 3, see [LICENSE](LICENSE). GTA San Andreas belongs to Rockstar Games, and the other mods to their authors. This project has no connection to them.
