#!/bin/sh
# Builds AppRecipes.WeaponReach.asi, its test and the DLL of the viewer. The compilers of llvm-mingw must be in PATH.
set -e
cd "$(dirname "$0")"
i686-w64-mingw32-clang -O2 -Wall -Wextra -Werror -shared -static -s -o AppRecipes.WeaponReach.asi weapon_reach.c
i686-w64-mingw32-clang -O1 -Wall -Wextra -static -o test_weapon_reach.exe test_weapon_reach.c
i686-w64-mingw32-clang -O1 -Wall -Wextra -static -o test_real_straps.exe test_real_straps.c
x86_64-w64-mingw32-clang -O2 -Wall -Wextra -shared -static -o viewer_core.dll viewer_core.c
