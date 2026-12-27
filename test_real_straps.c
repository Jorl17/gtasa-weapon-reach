/* Checks what weapon_reach.c uses of the real G6BackGun.asi. We load it without running it: test_real_straps <path of the asi> */
#include <stdio.h>
#include <stdint.h>
#include "weapon_reach.c"

static int failed;
static void check(int ok, const char *what) { printf("%s: %s\n", ok ? "ok" : "FAILED", what); failed += !ok; }

int main(int argc, char **argv) {
    if (argc < 2) return 1;
    strcpy(g_log, "test_real_straps.log");
    g_straps = (uint8_t *)LoadLibraryExA(argv[1], NULL, DONT_RESOLVE_DLL_REFERENCES);
    check(g_straps && find_straps(), "the build we know");
    if (!g_straps) return 1;
    static const int KINDS[LAST_GUN + 1] = {[22] = 3, 3, 3, 1, 1, 1, 2, 1, 1, 1, 2, 1, 1, 1, 1, 1, 1};
    printf("   kinds:");
    for (int weapon = FIRST_GUN; weapon <= LAST_GUN; weapon++) printf(" %d=%d", weapon, ((GetKind)STRAPS_KIND)(weapon));
    printf("\n");
    for (int weapon = FIRST_GUN; weapon <= LAST_GUN; weapon++)
        if ((KINDS[weapon] == 1) != is_long(weapon)) printf("   %d is of another kind than we thought\n", weapon);
    check(is_long(25) && is_long(29) && is_long(30) && !is_long(22), "long guns and pistols");
    Map *sides = (Map *)(g_straps + STRAPS_SIDES);
    static MapNode root = {.key = 29, .value = 0}, right = {.parent = &root, .key = 30, .value = 1};
    root.right = &right;
    sides->root = &root;
    int key = 30, *entry = ((GetMapEntry)STRAPS_MAP_ENTRY)(sides, &key);
    check(entry == &right.value, "the entry of the map");
    check(find_in_map(STRAPS_SIDES, 30) == &right && !find_in_map(STRAPS_SIDES, 25), "our search in the map");
    static const uint8_t DRAW[] = {0x55, 0x89, 0xE5, 0x53, 0x57, 0x56, 0x83, 0xE4, 0xF0};
    check(!memcmp(STRAPS_DRAW_LIST, DRAW, sizeof DRAW), "the start of the function that draws the list");
    printf("%d failed\n", failed);
    return failed;
}
