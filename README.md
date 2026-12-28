# Weapon Reach

When you change weapons, CJ takes the new gun from his back or hip with his hand and puts the old one back. In the original game, guns appear in his hand out of nowhere. This works while he stands, walks and runs.

This is one part of [my custom GTA San Andreas mod set](https://github.com/Jorl17/gtasa-mods), the way in which I play the game.

## What you need

- GTA San Andreas **1.0 US** (`gta_sa.exe`). If you have the Steam or the Rockstar version, downgrade it to 1.0 US first.
- [Mod Loader](https://github.com/thelink2012/modloader) and an [ASI loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader).
- [Weapons on Straps](https://libertycity.net/files/gta-san-andreas/250956-weapons-on-straps-and-in-holster-on-cj.html) 0.9.1, the build of 20 March 2018.
- Optional: [Weapon Change Anim Fixed](https://libertycity.net/files/gta-san-andreas/228692-weapon-change-anim-fixed.html) 1.3.
- Optional: [Strap Models](https://github.com/Jorl17/gtasa-strap-models), which adds a second holster or sling when CJ has two guns of one kind.
- [llvm-mingw](https://github.com/mstorsjo/llvm-mingw), to build the add-on. There is no finished file to download yet.

## Install

1. Install everything under "What you need".
2. Download this repository and build the add-on, see [Build and tests](#build-and-tests). You get the file `AppRecipes.WeaponReach.asi`.
3. Close the game. Make a new folder in `modloader`, for example `modloader/Weapon Reach`, and copy `AppRecipes.WeaponReach.asi` and `AppRecipes.WeaponReach.ini` into it.
4. Start the game and load a save. Then open `AppRecipes.WeaponReach.log`, which is in the same folder. A line that starts with `1.2.0 on` means that the add-on works.

To remove the add-on, delete that folder.

I normally install my whole game with [App Recipes](https://github.com/Jorl17/app-recipes), my personal installer. You do not need it here.

## Settings

The settings are in `AppRecipes.WeaponReach.ini`:

- `Enabled`: 0 turns the add-on off.
- `Speed`: 1 is normal, 2 is twice as fast and 0.5 is half as fast.

With [Settings Menu](https://github.com/Jorl17/gtasa-settings-menu) you can change both while you play.

## How it works

**Only the picture changes.** The weapon changes at once, as in the original game, and we change only what you see. The old gun stays in his hand until the hand is at the right place on the body, and the new gun stays on the body until the hand is there. We move the arm after the animations. When you aim or shoot, the new gun is in his hand immediately.

**Weapon Change Anim** plays an animation with both hands for every change. We hide it while CJ takes a gun from his body or puts one back. For other weapons it plays as usual.

**Long guns.** [Weapons on Straps](https://libertycity.net/files/gta-san-andreas/250956-weapons-on-straps-and-in-holster-on-cj.html) shows at most two long guns, one over each shoulder, and chooses them again each time you select another weapon. We change the selected weapon that it reads only when CJ has put the old gun away, and choose the free shoulder for that gun, so the other one stays where it is. Until CJ takes the new gun, we draw it in the old place. The straps follow the skin of the arm, so [Weapons on Straps](https://libertycity.net/files/gta-san-andreas/250956-weapons-on-straps-and-in-holster-on-cj.html) reads the arm of the animation and not the one that we move.

**Two guns.** With the highest skill, CJ uses two pistols, sawn-off shotguns, micro SMGs or Tec-9s at once, but [Weapons on Straps](https://libertycity.net/files/gta-san-andreas/250956-weapons-on-straps-and-in-holster-on-cj.html) shows only one on his body. We draw the second one on the other side and move the left arm together with the right one. Pistols are at both hips, and the others cross on his back.

The movement of the arms is in `reach.h`. We make the changes in [Weapons on Straps](https://libertycity.net/files/gta-san-andreas/250956-weapons-on-straps-and-in-holster-on-cj.html) only in memory, and only in the build that is listed above. A plugin that changes our settings while the game runs, such as [Settings Menu](https://github.com/Jorl17/gtasa-settings-menu), can call the exported function `AppRecipes_ReadSettings` afterwards.

### Addresses in gta_sa.exe 1.0 US

We read, call or change these addresses:

| Address | Name in the source | What it is |
|---|---|---|
| `0x4D6870` | `GET_ANIMATION` | uint8_t *__cdecl RpAnimBlendClumpGetAssociation(void *clump, const char *name) |
| `0x53E981` | `GAME_PROCESS_CALL` | in Idle: call CGame::Process |
| `0x5E3990` | `REMOVE_WEAPON_MODEL` | void __thiscall CPed::RemoveWeaponModel(int model), -1: whichever it is |
| `0x5E3B60` | `WEAPON_SKILL` | uint8_t __thiscall CPed::GetWeaponSkill(int type) |
| `0x5E5ED0` | `ADD_WEAPON_MODEL` | void __thiscall CPed::AddWeaponModel(int model) |
| `0x600F70` | `TASK_USE_GUN` | void *__thiscall CPedIntelligence::GetTaskUseGun() |
| `0x7330A9` | `SECOND_GUN_CALL` | in RenderWeaponPedsForPC: call CWeaponInfo::GetWeaponInfo, to find out whether to draw a second gun |
| `0x734A40` | `ANIM_HIERARCHY` | void *__cdecl GetAnimHierarchyFromSkinClump(void *clump) |
| `0x743C60` | `WEAPON_INFO` | uint8_t *__cdecl CWeaponInfo::GetWeaponInfo(int type, int skill) |
| `0x7C5120` | `BONE_MATRICES` | Mat *__cdecl RpHAnimHierarchyGetMatrixArray(void *hierarchy) |
| `0x7C51A0` | `BONE_INDEX` | int __cdecl RpHAnimIDGetIndex(void *hierarchy, int bone) |
| `0x86D1B0` | `PLAYER_RENDER` | CPlayerPed::Render in the virtual table |

### Offsets in G6BackGun.asi (Weapons on Straps 0.9.1)

The offsets count from the start of the loaded file:

| Address | Name in the source | What it is |
|---|---|---|
| `0x6A10` | `STRAPS_DRAW_LIST` | draws the guns on the body |
| `0xA5E0` | `STRAPS_KIND` | returns the kind of a weapon: long, pistol and so on |
| `0xABE30` | `STRAPS_SIDES` | which shoulder each weapon uses |
| `0xABE3C` | `STRAPS_LAST_HELD` | when each weapon was selected last |
| `0xC06D8` | `STRAPS_SIZE_OF_LIST` | the number of models on the body |
| `0xC06E0` | `STRAPS_LIST` | the list of these models |
| `0x1CA1FC` | `STRAPS_PED_RENDER` | the function that [Weapons on Straps](https://libertycity.net/files/gta-san-andreas/250956-weapons-on-straps-and-in-holster-on-cj.html) calls before it draws |

## Build and tests

Put the `bin` folder of [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) in `PATH` and run this in a shell such as [Git Bash](https://git-scm.com/downloads):

    sh build.sh

`build.sh` builds the add-on, the tests and `viewer_core.dll`, the part of the viewer that is written in C.

- `test_weapon_reach.exe` uses an imitation of the game and needs no other files.
- `test_real_straps.exe <G6BackGun.asi>` checks everything that we use in your own copy of [Weapons on Straps](https://libertycity.net/files/gta-san-andreas/250956-weapons-on-straps-and-in-holster-on-cj.html).

`viewer.py` draws the movement of the arm as pictures, with the same code as the add-on. It needs 64-bit [Python 3](https://www.python.org) with [NumPy](https://github.com/numpy/numpy) and [Pillow](https://github.com/python-pillow/Pillow), and the game with guns from a mod in `modloader`:

    python viewer.py <game folder> <output.png> ak47 --anim run_armed --view back

`depth_all.sh <game folder>` prints for many changes how deep the gun is inside the body.

## Licence

GNU General Public License, version 3, see [LICENSE](LICENSE). GTA San Andreas belongs to Rockstar Games, and the other mods belong to their authors. This project has no connection to them.
