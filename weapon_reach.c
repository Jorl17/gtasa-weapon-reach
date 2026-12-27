/* AppRecipes.WeaponReach.asi 1.2.0: CJ takes his guns from his body and puts them back, in GTA San Andreas 1.0 US.
 *
 * Weapons on Straps draws the guns CJ carries. When the player selects another weapon, the game changes it at once, and we
 * only change what is visible: the old gun stays in his hand until the hand is at its place on his body, and the new gun
 * stays on his body until the hand is there. We move the right arm after the animations, so this works while he stands, walks
 * or runs. When the player aims or shoots, the new gun is in his hand at once.
 *
 * Weapon Change Anim plays an animation of both hands for every change. We hide it while CJ takes a gun from his body or puts
 * one back, and it is unchanged for the other weapons.
 *
 * Weapons on Straps shows at most two long guns, one over each shoulder, and chooses them and their shoulders again when the
 * selected slot changes. We therefore change the slot it reads once per move, when CJ has put the old gun away, and choose the
 * free shoulder for that gun, so the other one stays where it is. From then until CJ takes the new gun, we draw the new gun
 * where it hung. The straps follow the skin, so we let Weapons on Straps read the arm of the animation, not the one we move.
 *
 * With the highest skill, CJ holds two pistols, sawn-off shotguns, micro SMGs or Tec-9s. The game draws the second one in his left
 * hand, and Weapons on Straps shows only one on his body. We draw the second one on the other side of his body, and move the
 * left arm together with the right one. The pistols are at both hips, and the others cross on his back.
 *
 * The settings are in AppRecipes.WeaponReach.ini. Call AppRecipes_ReadSettings after changing them while the game runs.
 * AppRecipes.WeaponReach.log contains the place of each gun and the first changes. */

#include <windows.h>
#include "plugin_log.h"
#include "reach.h"
#include <stdint.h>
#include <stdlib.h>

#ifndef REACH_TEST
#define GAME_PROCESS_CALL 0x53E981u  /* in Idle: call CGame::Process */
#define PLAYER_RENDER 0x86D1B0u      /* CPlayerPed::Render in the virtual table */
#define PLAYER (*(uint8_t **)0xB7CD98u)
#define TIME_STEP (*(float *)0xB7CB5Cu) /* 1 is 1/50 of a second */
#define TIME_IN_MS (*(uint32_t *)0xB7CB4Cu)
#define CAMERA_MATRIX (*(Mat **)0xB6F03Cu)
#define MODEL_INFO ((uint8_t **)0xA9B0C8u)
#define ANIM_HIERARCHY 0x734A40u     /* void *__cdecl GetAnimHierarchyFromSkinClump(void *clump) */
#define BONE_INDEX 0x7C51A0u         /* int __cdecl RpHAnimIDGetIndex(void *hierarchy, int bone) */
#define BONE_MATRICES 0x7C5120u      /* Mat *__cdecl RpHAnimHierarchyGetMatrixArray(void *hierarchy) */
#define WEAPON_INFO 0x743C60u        /* uint8_t *__cdecl CWeaponInfo::GetWeaponInfo(int type, int skill) */
#define ADD_WEAPON_MODEL 0x5E5ED0u   /* void __thiscall CPed::AddWeaponModel(int model) */
#define REMOVE_WEAPON_MODEL 0x5E3990u /* void __thiscall CPed::RemoveWeaponModel(int model), -1: whichever it is */
#define TASK_USE_GUN 0x600F70u       /* void *__thiscall CPedIntelligence::GetTaskUseGun() */
#define GET_ANIMATION 0x4D6870u      /* uint8_t *__cdecl RpAnimBlendClumpGetAssociation(void *clump, const char *name) */
#define WEAPON_SKILL 0x5E3B60u       /* uint8_t __thiscall CPed::GetWeaponSkill(int type) */
/* In RenderWeaponPedsForPC: call CWeaponInfo::GetWeaponInfo, to see whether the ped in ebx has a second gun. */
#define SECOND_GUN_CALL 0x7330A9u
#define STRAPS_MODULE() ((uint8_t *)GetModuleHandleA("G6BackGun.asi"))
#define STRAPS_KIND (g_straps + 0xA5E0)       /* int __fastcall kind(int weapon) */
#define STRAPS_MAP_ENTRY (g_straps + 0x20BB0) /* int *__thiscall std::map<int, int>::operator[](const int *key) */
#define STRAPS_DRAW_LIST (g_straps + 0x6A10)  /* void __fastcall draw(double *time, double *time) */
#endif

/* CPed */
#define PED_CLUMP(ped) (*(void **)((ped) + 0x18))
#define PED_FLAGS(ped) (*(uint32_t *)((ped) + 0x46C))
#define PED_STANDING 0x1u
#define PED_IN_VEHICLE 0x100u
#define PED_INTELLIGENCE(ped) (*(void **)((ped) + 0x47C))
#define PED_HEALTH(ped) (*(float *)((ped) + 0x540))
#define PED_WEAPON(ped, slot) (*(int *)((ped) + 0x5A0 + 0x1C * (slot)))
#define PED_SLOT(ped) (*(int8_t *)((ped) + 0x718))
#define PED_WEAPON_MODEL(ped) (*(int *)((ped) + 0x740))
#define WEAPON_SLOTS 13

/* CWeaponInfo */
#define INFO_FLAGS(info) (*(uint32_t *)((info) + 0x18))
#define INFO_SIZE 0x70
#define TWO_GUNS 0x800u

/* CAnimBlendAssociation */
#define ANIMATION_BLEND(animation) (*(float *)((animation) + 0x18))
#define ANIMATION_BLEND_CHANGE(animation) (*(float *)((animation) + 0x1C)) /* negative: the game removes it at 0 */

/* Weapons on Straps 0.9.1 */
#define STRAPS_BUILD 0x5AB06769u
#define STRAPS_SIZE_OF_LIST 0xC06D8u /* int: how many models are drawn */
#define STRAPS_LIST 0xC06E0u         /* Hanging[10] */
#define STRAPS_ORIGIN 0x1CA428u      /* Vec: the positions in the list are relative to it */
#define STRAPS_TIME 0x1CA400u        /* the game time of the last frame with guns on the body */
#define STRAPS_ENABLED 0xABC28u      /* int */
#define STRAPS_SHOWN 0xABC76u        /* uint8_t for each weapon from 22 to 38 */
#define STRAPS_LONG_GUNS 0xABC2Cu    /* int */
#define STRAPS_HEAVY_GUNS 0xABC30u   /* int, for the weapons from 35 to 39 */
#define STRAPS_SIDES 0xABE30u        /* Map: weapon to shoulder, 0 or 1 */
#define STRAPS_LAST_HELD 0xABE3Cu    /* Map: weapon to the number of the last frame in which it was selected */
#define STRAPS_PED_RENDER 0x1CA1FCu  /* Render: the function that it replaced, called before it draws */
#define KIND_LONG 1
#define KIND_PISTOL 3
#define STRAPS_SLINGS 0xC0938u       /* int: how many slings are drawn after the guns */
#define STRAPS_HOLSTER 0x1CA19Cu     /* uint8_t: the holster is drawn after them */

typedef struct {
    const int *gun;  /* the record of the gun, with the number of the weapon just before it, or NULL for a strap */
    void *part;
    Vec x, y, z, pos;
    uint32_t is_custom;
} Hanging;
_Static_assert(sizeof(Hanging) == 0x3C, "the layout of the list");

typedef struct MapNode { struct MapNode *left, *right, *parent; uint32_t is_black; int key, value; } MapNode;
typedef struct { MapNode *first, *root; uint32_t size; } Map;

#define FIRST_GUN 22
#define LAST_GUN 38
#define SPINE_BONE 3
#define HEAD_BONE 5
#define LEFT_THIGH 41
#define RIGHT_THIGH 51
enum { RIGHT, LEFT, ARMS };
static const int ARM[ARMS][ARM_BONES] = {{22, 23, 24, 25, 26}, {32, 33, 34, 35, 36}};

typedef void(__cdecl *Function)(void);
typedef void(__fastcall *Render)(uint8_t *ped);
typedef int(__fastcall *GetKind)(int weapon);
typedef int *(__attribute__((thiscall)) *GetMapEntry)(void *map, const int *key);
typedef void(__fastcall *DrawList)(double *time, double *longest);
typedef void(__attribute__((thiscall)) *ChangeModel)(uint8_t *ped, int model);
typedef void *(__attribute__((thiscall)) *GetTask)(void *intelligence);
typedef void *(__cdecl *GetHierarchy)(void *clump);
typedef int(__cdecl *GetBoneIndex)(void *hierarchy, int bone);
typedef Mat *(__cdecl *GetMatrices)(void *hierarchy);
typedef uint8_t *(__cdecl *GetWeaponInfo)(int type, int skill);
typedef uint8_t(__attribute__((thiscall)) *GetSkill)(uint8_t *ped, int weapon);
typedef uint8_t *(__cdecl *GetAnimation)(void *clump, const char *name);

typedef struct {
    Mat on_side[2]; /* in the space of the upper spine, for each shoulder. Guns that are not long use the first one. */
    int known[2];
    int side;       /* the last one */
    uint32_t frame; /* the last one in which it was on his body */
    Hanging drawn;  /* the entry in the list of Weapons on Straps in that frame */
} Place;
static Place g_places[256]; /* by weapon */
static int g_planned_held, g_planned_want, g_side_of_held; /* the shoulder for the gun he puts away */
static int g_extra, g_extra_for; /* the gun that we draw on his body, and the selected weapon when we decided that */
static Reach g_reach, g_left; /* the right hand, which decides, and the left one */
static uint8_t *g_ped, *g_straps;
static uint32_t g_frame;
static int g_active; /* the model in his hand can be another one than the game expects */
static float g_in_air;
static Mat g_arm_before[ARMS][ARM_BONES], g_arm_after[ARMS][ARM_BONES]; /* the arms of the animation and our last result */
static int g_arm_moved;                                     /* during a call of Render */
static int g_enabled = 1;
static float g_speed = 1;
static Render g_render, g_render_inside; /* the function that ours replaced in the virtual table and inside Weapons on Straps */
static char g_ini[MAX_PATH], g_log[MAX_PATH];

static void log_line(const char *format, ...) {
    va_list args;
    va_start(args, format);
    plugin_log_v(g_log, format, args);
    va_end(args);
}

/* Return the matrices of CJ's bones and the hierarchy to look them up in. */
static Mat *bones_of(uint8_t *ped, void **hierarchy) {
    void *clump = PED_CLUMP(ped);
    *hierarchy = clump ? ((GetHierarchy)ANIM_HIERARCHY)(clump) : NULL;
    return *hierarchy ? ((GetMatrices)BONE_MATRICES)(*hierarchy) : NULL;
}
static Mat *bone(Mat *bones, void *hierarchy, int id) {
    int index = ((GetBoneIndex)BONE_INDEX)(hierarchy, id);
    return index < 0 ? NULL : &bones[index];
}

/* Return whether CJ has two guns when he carries this weapon. */
static int has_second(uint8_t *ped, int weapon) {
    if (weapon < FIRST_GUN || weapon > 32) return 0; /* only these have a skill */
    uint8_t *info = ((GetWeaponInfo)WEAPON_INFO)(weapon, ((GetSkill)WEAPON_SKILL)(ped, weapon));
    return info && (INFO_FLAGS(info) & TWO_GUNS);
}

static int slot_of(uint8_t *ped, int weapon) {
    for (int slot = 0; slot < WEAPON_SLOTS; slot++)
        if (PED_WEAPON(ped, slot) == weapon) return slot;
    return -1;
}

static int is_long(int weapon) { return weapon > 0 && ((GetKind)STRAPS_KIND)(weapon) == KIND_LONG; }

/* Return whether Weapons on Straps is set to show this weapon when CJ carries it. */
static int can_hang(int weapon) {
    if (weapon < FIRST_GUN || weapon > LAST_GUN || !g_straps[STRAPS_SHOWN + weapon]) return 0;
    return !is_long(weapon) || *(int *)(g_straps + (weapon >= 35 ? STRAPS_HEAVY_GUNS : STRAPS_LONG_GUNS));
}

static const MapNode *find_in_map(uint32_t map, int key) {
    const MapNode *node = ((const Map *)(g_straps + map))->root;
    while (node && node->key != key) node = key < node->key ? node->left : node->right;
    return node;
}

/* Where we expect a gun that we have not seen on his body yet: a pistol at his right hip, and the others on his back. */
static Mat usual_place(int weapon) {
    Mat place = {0};
    if (weapon <= 24) {
        place.x = (Vec){-0.98f, 0.19f, 0};
        place.z = (Vec){0.19f, 0.98f, 0};
        place.pos = (Vec){-0.18f, 0, -0.20f};
    } else {
        place.x = (Vec){0.96f, 0, 0.27f};
        place.z = (Vec){-0.27f, 0, 0.96f};
        place.pos = (Vec){-0.09f, -0.16f, -0.05f};
    }
    place.y = v_cross(place.z, place.x);
    return place;
}

/* The same place over the other shoulder. */
static Mat mirrored(const Mat *place) {
    Mat other = *place;
    other.x.z = -place->x.z;
    other.pos.z = -place->pos.z;
    other.z = (Vec){-place->z.x, -place->z.y, place->z.z};
    other.y = v_cross(other.z, other.x);
    return other;
}

static Mat place_on_side(int weapon, int side) {
    const Place *place = &g_places[weapon];
    if (place->known[side]) return place->on_side[side];
    if (place->known[!side]) return mirrored(&place->on_side[!side]);
    return usual_place(weapon);
}

/* Return the place of the second gun on the other side of his body. Both places are in the space of the upper spine. */
static int second_place(uint8_t *ped, int weapon, const Mat *first, Mat *second) {
    void *hierarchy;
    Mat *bones = bones_of(ped, &hierarchy), *spine = bones ? bone(bones, hierarchy, SPINE_BONE) : NULL;
    if (!spine) return 0;
    if (((GetKind)STRAPS_KIND)(weapon) == KIND_PISTOL) {
        /* The holster moves with the hips, and he turns them against his shoulders when he runs. */
        Mat *left = bone(bones, hierarchy, LEFT_THIGH), *right = bone(bones, hierarchy, RIGHT_THIGH);
        if (!left || !right) return 0;
        Vec point = to_inner(v_sub(v_scale(v_add(left->pos, right->pos), 0.5f), spine->pos), spine);
        *second = second_gun(first, point, v_unit(to_inner(v_sub(left->pos, right->pos), spine)));
        return 1;
    }
    /* The second one is behind the first, and behind a long gun that hangs there too. */
    float behind = 0.055f;
    for (int slot = 0; slot < WEAPON_SLOTS; slot++) {
        int other = PED_WEAPON(ped, slot);
        if (other != weapon && other >= FIRST_GUN && other <= LAST_GUN && is_long(other) && g_frame - g_places[other].frame < 4) behind = 0.10f;
    }
    *second = second_gun_on_back(first, behind);
    return 1;
}

/* Return what the left hand must be to hold its gun on his body, or NULL. `first` becomes the gun for the right hand. */
static const Mat *left_goal(uint8_t *ped, int weapon, Mat *first, Mat *goal) {
    Mat second;
    if (!first || !has_second(ped, weapon) || !second_place(ped, weapon, first, &second)) return NULL;
    *goal = share_guns(first, second);
    return goal;
}

/* Weapons on Straps shows the two long guns that were selected last. When both have the same shoulder, it moves the older one
 * to the other. We give the gun that CJ puts away the shoulder that the other gun does not use. */
static void plan_side(uint8_t *ped, int held, int want) {
    if (held == g_planned_held && want == g_planned_want) return;
    g_planned_held = held;
    g_planned_want = want;
    g_side_of_held = 0;
    if (held < FIRST_GUN || held > LAST_GUN || !is_long(held)) return;
    int other = 0, last = -1;
    for (int slot = 0; slot < WEAPON_SLOTS; slot++) {
        int weapon = PED_WEAPON(ped, slot);
        if (weapon == held || weapon == want || !can_hang(weapon) || !is_long(weapon)) continue;
        const MapNode *node = find_in_map(STRAPS_LAST_HELD, weapon);
        if (node && node->value > last) { last = node->value; other = weapon; }
    }
    const MapNode *side = find_in_map(STRAPS_SIDES, other ? other : held);
    if (!side) { g_side_of_held = g_places[held].side; return; }
    g_side_of_held = other ? !side->value : side->value != 0;
    if (other) *((GetMapEntry)STRAPS_MAP_ENTRY)(g_straps + STRAPS_SIDES, &held) = g_side_of_held;
}

/* Return where CJ puts the gun in his hand, or NULL. */
static const Mat *place_to_put(uint8_t *ped, int weapon) {
    static Mat place;
    if (!can_hang(weapon) || slot_of(ped, weapon) < 0) return NULL;
    place = place_on_side(weapon, g_side_of_held);
    return &place;
}

static int hangs_now(int weapon) {
    const Place *place = &g_places[weapon];
    return (place->known[0] || place->known[1]) && g_frame - place->frame < 4;
}

/* Return where CJ takes a gun from, or NULL. With three long guns, one of them is not shown. He takes that one from his back
 * too, because otherwise it would appear in his hand. */
static const Mat *place_to_take(uint8_t *ped, int weapon) {
    static Mat place;
    if (!can_hang(weapon) || slot_of(ped, weapon) < 0) return NULL;
    if (g_reach.phase != REACH_DRAW && !is_long(weapon) && !hangs_now(weapon)) return NULL;
    place = place_on_side(weapon, g_places[weapon].side);
    return &place;
}

/* A gun must not move by itself while CJ changes weapons. */
static void log_jump(int weapon, int side, const Mat *place) {
    static int logged;
    if (logged >= 40 || g_reach.phase == REACH_NONE) return;
    if (weapon == g_planned_held && !hangs_now(weapon)) {
        Mat expected = place_on_side(weapon, g_side_of_held);
        logged++;
        log_line("Weapon %d is on his body again, %.1f cm from where he put it.", weapon,
                 100 * v_length(v_sub(place->pos, expected.pos)));
    } else if (hangs_now(weapon) && side != g_places[weapon].side) {
        logged++;
        log_line("Weapon %d went to the other shoulder.", weapon);
    }
}

static void remember_places(uint8_t *ped) {
    void *hierarchy;
    Mat *bones = bones_of(ped, &hierarchy), *spine = bones ? bone(bones, hierarchy, SPINE_BONE) : NULL;
    int count = *(int *)(g_straps + STRAPS_SIZE_OF_LIST);
    if (!spine || *(uint32_t *)(g_straps + STRAPS_TIME) != TIME_IN_MS || count < 0 || count > 10) return;
    const Hanging *list = (const Hanging *)(g_straps + STRAPS_LIST);
    const Vec *origin = (const Vec *)(g_straps + STRAPS_ORIGIN);
    for (int i = 0; i < count; i++) {
        if (!list[i].gun) continue;
        int weapon = list[i].gun[-1];
        if (weapon < FIRST_GUN || weapon > 255) continue;
        Mat world = {list[i].x, 0, list[i].y, 0, list[i].z, 0, v_add(list[i].pos, *origin), 0};
        Mat place = mat_to_inner(&world, spine);
        if (v_length(place.pos) > 1.5f) continue;
        const MapNode *node = is_long(weapon) ? find_in_map(STRAPS_SIDES, weapon) : NULL;
        int side = node && node->value;
        Place *known = &g_places[weapon];
        if (!known->known[side])
            log_line("Weapon %d hangs at up %.2f, forward %.2f, right %.2f, shoulder %d. The barrel points up %.2f, forward %.2f, right %.2f.",
                     weapon, place.pos.x, place.pos.y, -place.pos.z, side, place.x.x, place.x.y, -place.x.z);
        log_jump(weapon, side, &place);
        known->on_side[side] = place;
        known->known[side] = 1;
        known->side = side;
        known->frame = g_frame;
        known->drawn = list[i];
    }
}

static void show_model(uint8_t *ped, int weapon) {
    uint8_t *info = weapon > 0 ? ((GetWeaponInfo)WEAPON_INFO)(weapon, 1) : NULL;
    int model = info ? *(int *)(info + 0xC) : -1;
    if (model > 0 && (!MODEL_INFO[model] || !*(void **)(MODEL_INFO[model] + 0x1C))) model = -1; /* not in memory */
    if (model <= 0) model = -1;
    if (PED_WEAPON_MODEL(ped) == model) return;
    ((ChangeModel)REMOVE_WEAPON_MODEL)(ped, -1);
    if (model > 0) ((ChangeModel)ADD_WEAPON_MODEL)(ped, model);
}

/* Return why the arm must stay as the game has it, or NULL. */
static const char *reason_not_to_reach(uint8_t *ped, float seconds) {
    void *hierarchy;
    if (!g_enabled) return "off";
    if (!*(int *)(g_straps + STRAPS_ENABLED)) return "the guns on the body are off";
    if (PED_FLAGS(ped) & PED_IN_VEHICLE) return "in a vehicle";
    if (PED_HEALTH(ped) <= 0) return "dead";
    g_in_air = PED_FLAGS(ped) & PED_STANDING ? 0 : g_in_air + seconds;
    if (g_in_air > 0.25f) return "not on the ground";
    if (PED_INTELLIGENCE(ped) && ((GetTask)TASK_USE_GUN)(PED_INTELLIGENCE(ped))) return "aiming or shooting";
    Mat *bones = bones_of(ped, &hierarchy);
    Mat *spine = bones ? bone(bones, hierarchy, SPINE_BONE) : NULL, *head = bones ? bone(bones, hierarchy, HEAD_BONE) : NULL;
    if (!spine || !head) return "no skeleton";
    if (spine->x.z < 0.4f) return "not upright";
    if (CAMERA_MATRIX && v_length(v_sub(CAMERA_MATRIX->pos, head->pos)) < 0.45f) return "first person";
    return NULL;
}

/* Once hidden, the animation stays hidden until it ends. It still runs, because the script that started it waits for the end. */
static void hide_change_animation(uint8_t *ped) {
    static const char *const NAMES[] = {"switch", "switchL"};
    static int hiding;
    int running = 0;
    if (g_reach.phase != REACH_NONE) hiding = 1;
    if (!hiding || !PED_CLUMP(ped)) return;
    for (int i = 0; i < 2; i++) {
        uint8_t *animation = ((GetAnimation)GET_ANIMATION)(PED_CLUMP(ped), NAMES[i]);
        if (!animation) continue;
        running = 1;
        ANIMATION_BLEND(animation) = 0;
        if (ANIMATION_BLEND_CHANGE(animation) > 0) ANIMATION_BLEND_CHANGE(animation) = 0;
    }
    if (!running && g_reach.phase == REACH_NONE) hiding = 0;
}

static void forget(uint8_t *ped) {
    memset(g_places, 0, sizeof g_places);
    memset(&g_reach, 0, sizeof g_reach);
    memset(&g_left, 0, sizeof g_left);
    g_reach.held = g_reach.want = PED_WEAPON(ped, PED_SLOT(ped));
    g_planned_held = g_planned_want = -1;
    g_extra = g_extra_for = 0;
    g_ped = ped;
    g_active = 0;
    g_in_air = 0;
}

static void update(void) {
    static int logged;
    uint8_t *ped = PLAYER;
    float seconds = clampf(TIME_STEP * 0.02f, 0, 0.1f);
    g_frame++;
    if (!ped) { g_ped = NULL; return; }
    if ((uint8_t)PED_SLOT(ped) >= WEAPON_SLOTS) return;
    if (ped != g_ped) forget(ped);

    int want = PED_WEAPON(ped, PED_SLOT(ped)), changed = want != g_reach.want;
    const char *reason = reason_not_to_reach(ped, seconds);
    if (reason) {
        if (changed || g_reach.held != want) {
            if (logged < 40 && ++logged) log_line("Weapon %d is in his hand at once: %s.", want, reason);
            reach_cancel(&g_reach, want);
        }
        /* The arm goes back to the animation. */
        reach_step(&g_reach, want, NULL, NULL, seconds);
        reach_follow(&g_left, &g_reach, NULL, NULL, seconds);
    } else {
        if (g_reach.held && g_reach.held != want) plan_side(ped, g_reach.held, want);
        const Mat *to_put = place_to_put(ped, g_reach.held), *to_take = place_to_take(ped, want);
        if (changed && logged < 40 && ++logged)
            log_line("Weapon %d to %d: %s, %s.", g_reach.held, want, to_put ? "put the first away" : "nothing to put away",
                     !to_take ? "the second is not on his body" : hangs_now(want) ? "take the second from his body"
                                                                               : "take the second, which is not shown");
        Mat put, take, left_put, left_take; /* place_to_put and place_to_take return the same memory again */
        if (to_put) { put = *to_put; to_put = &put; }
        if (to_take) { take = *to_take; to_take = &take; }
        const Mat *left_from = left_goal(ped, g_reach.held, to_put ? &put : NULL, &left_put), *left_to = left_goal(ped, want, to_take ? &take : NULL, &left_take);
        reach_step(&g_reach, want, to_put, to_take, seconds * g_speed);
        /* The left hand comes from the front, while the right one is at his back already. */
        if (g_reach.phase == REACH_DRAW && g_reach.time == 0 && left_to && g_left.weight < 0.5f) g_reach.length = REACH_TIME;
        reach_follow(&g_left, &g_reach, left_from, left_to, seconds * g_speed);
    }
    if (g_reach.phase == REACH_NONE) g_planned_held = g_planned_want = -1;
    if (g_reach.phase != REACH_DRAW || !g_reach.put_away) {
        g_extra = g_extra_for = 0;
    } else if (g_extra_for != want) {
        g_extra_for = want;
        g_extra = hangs_now(want) ? want : 0;
    }
    hide_change_animation(ped);
    if (g_reach.held != want) g_active = 1;
    if (!g_active) return;
    show_model(ped, g_reach.held);
    if (g_reach.held == want) g_active = 0;
}

static void move_arms(uint8_t *ped) {
    void *hierarchy;
    Mat *bones = bones_of(ped, &hierarchy), *arms[ARMS][ARM_BONES], now[ARMS][ARM_BONES];
    Mat *spine = bones ? bone(bones, hierarchy, SPINE_BONE) : NULL;
    if (!spine) return;
    for (int side = 0; side < ARMS; side++) {
        for (int i = 0; i < ARM_BONES; i++) {
            arms[side][i] = bone(bones, hierarchy, ARM[side][i]);
            if (!arms[side][i]) return;
            now[side][i] = *arms[side][i];
        }
    }
    /* The player is drawn more than once per frame, for example for shadows. The bones still have our result then. */
    g_arm_moved = 1;
    if (!memcmp(now, g_arm_after, sizeof now)) return;
    memcpy(g_arm_before, now, sizeof now);
    if (g_reach.phase != REACH_NONE) reach_apply(now[RIGHT], spine, &g_reach.goal, g_reach.weight);
    if (g_left.phase != REACH_NONE) reach_apply_left(now[LEFT], spine, &g_left.goal, g_left.weight);
    for (int side = 0; side < ARMS; side++)
        for (int i = 0; i < ARM_BONES; i++) *arms[side][i] = now[side][i];
    memcpy(g_arm_after, now, sizeof now);
}

static void set_arms(uint8_t *ped, Mat from[ARMS][ARM_BONES]) {
    void *hierarchy;
    Mat *bones = bones_of(ped, &hierarchy);
    for (int side = 0; bones && side < ARMS; side++) {
        for (int i = 0; i < ARM_BONES; i++) {
            Mat *to = bone(bones, hierarchy, ARM[side][i]);
            if (to) *to = from[side][i];
        }
    }
}

/* Weapons on Straps calls this to draw CJ, and draws the guns and the straps after it. */
static void __fastcall render_inside_hook(uint8_t *ped) {
    g_render_inside(ped);
    if (g_arm_moved && ped == g_ped) set_arms(ped, g_arm_before);
}

/* Draw a gun with the function of Weapons on Straps. `place` is in the space of the upper spine. */
static void draw_on_body(const Hanging *gun, const Mat *place, const Mat *spine) {
    int *count = (int *)(g_straps + STRAPS_SIZE_OF_LIST), old_count = *count;
    int *slings = (int *)(g_straps + STRAPS_SLINGS), old_slings = *slings;
    uint8_t *holster = g_straps + STRAPS_HOLSTER, old_holster = *holster;
    Hanging *list = (Hanging *)(g_straps + STRAPS_LIST), old_first = list[0];
    Mat world = mat_to_outer(place, spine);
    double time, longest;
    list[0] = *gun;
    list[0].x = world.x;
    list[0].y = world.y;
    list[0].z = world.z;
    list[0].pos = v_sub(world.pos, *(const Vec *)(g_straps + STRAPS_ORIGIN));
    *count = 1;
    *slings = *holster = 0; /* the leather is drawn already */
    ((DrawList)STRAPS_DRAW_LIST)(&time, &longest);
    list[0] = old_first;
    *count = old_count;
    *slings = old_slings;
    *holster = old_holster;
}

/* Draw the gun that CJ is about to take where it hung in the last frame, and the second one of each gun on his body. */
static void draw_more_guns(uint8_t *ped) {
    static int logged[LAST_GUN + 1];
    void *hierarchy;
    Mat *bones = bones_of(ped, &hierarchy), *spine = bones ? bone(bones, hierarchy, SPINE_BONE) : NULL, second;
    if (!spine || *(uint32_t *)(g_straps + STRAPS_TIME) != TIME_IN_MS) return;
    for (int slot = 0; slot < WEAPON_SLOTS; slot++) {
        int weapon = PED_WEAPON(ped, slot);
        if (weapon < FIRST_GUN || weapon > LAST_GUN) continue;
        const Place *place = &g_places[weapon];
        if (!place->drawn.gun || place->drawn.gun[-1] != weapon) continue;
        if (weapon == g_extra) draw_on_body(&place->drawn, &place->on_side[place->side], spine);
        else if (place->frame != g_frame) continue;
        if (!has_second(ped, weapon) || !second_place(ped, weapon, &place->on_side[place->side], &second)) continue;
        draw_on_body(&place->drawn, &second, spine);
        if (!logged[weapon]++)
            log_line("Weapon %d: the second one hangs at up %.2f, forward %.2f, right %.2f.", weapon, second.pos.x, second.pos.y, -second.pos.z);
    }
}

/* Weapons on Straps draws only the leather of the first gun. App Recipes Strap Models calls this to draw it for the second one.
 * Return the first and the second gun in the world, and the plane between them. */
__declspec(dllexport) int __cdecl AppRecipes_SecondGuns(SecondGun *out, int most) {
    void *hierarchy;
    uint8_t *ped = g_ped;
    if (!ped || ped != PLAYER || !g_straps) return 0;
    Mat *bones = bones_of(ped, &hierarchy), *spine = bones ? bone(bones, hierarchy, SPINE_BONE) : NULL, second;
    int count = 0;
    for (int slot = 0; spine && slot < WEAPON_SLOTS && count < most; slot++) {
        int weapon = PED_WEAPON(ped, slot);
        if (weapon < FIRST_GUN || weapon > LAST_GUN) continue;
        const Place *place = &g_places[weapon];
        if (!place->known[place->side] || !has_second(ped, weapon) || !second_place(ped, weapon, &place->on_side[place->side], &second)) continue;
        SecondGun *gun = &out[count++];
        gun->weapon = weapon;
        gun->is_pistol = ((GetKind)STRAPS_KIND)(weapon) == KIND_PISTOL;
        gun->first = mat_to_outer(&place->on_side[place->side], spine);
        gun->second = mat_to_outer(&second, spine);
        gun->point = spine->pos;
        gun->normal = spine->z;
        if (gun->is_pistol) {
            const Mat *left = bone(bones, hierarchy, LEFT_THIGH), *right = bone(bones, hierarchy, RIGHT_THIGH);
            gun->point = v_scale(v_add(left->pos, right->pos), 0.5f);
            gun->normal = v_unit(v_sub(left->pos, right->pos));
        }
    }
    return count;
}

/* The game asks for the selected weapon whether there is a second gun, and we can still show another one in his hands. */
__attribute__((used)) static uint8_t *__cdecl info_of_shown_gun(int weapon, int skill, uint8_t *ped) {
    static uint8_t shown[INFO_SIZE];
    static int logged;
    uint8_t *info = ((GetWeaponInfo)WEAPON_INFO)(weapon, skill);
    if (!info || ped != g_ped || !g_active) return info;
    memcpy(shown, info, sizeof shown);
    INFO_FLAGS(shown) = (INFO_FLAGS(info) & ~TWO_GUNS) | (has_second(ped, g_reach.held) ? TWO_GUNS : 0);
    if (!logged++) log_line("The second gun follows the left hand.");
    return shown;
}

/* Weapons on Straps draws every gun except the selected one. During the call, the selected one is the gun in his hand, or the
 * one he is about to take when he has just put another one away. */
static void __fastcall render_hook(uint8_t *ped) {
    if (ped != g_ped || ped != PLAYER) { g_render(ped); return; }
    int8_t slot = PED_SLOT(ped);
    g_arm_moved = 0;
    if ((g_reach.weight > 0 && g_reach.phase != REACH_NONE) || g_left.weight > 0) move_arms(ped);
    if (g_active) {
        int weapon = g_reach.held ? g_reach.held : g_reach.put_away ? g_reach.want : 0;
        int shown = weapon ? slot_of(ped, weapon) : 0;
        if (shown >= 0) PED_SLOT(ped) = (int8_t)shown;
    }
    g_render(ped);
    PED_SLOT(ped) = slot;
    remember_places(ped);
    draw_more_guns(ped);
    /* The game draws the gun in his hand later, with the matrix of the hand. */
    if (g_arm_moved) set_arms(ped, g_arm_after);
    g_arm_moved = 0;
}

__declspec(dllexport) void __cdecl AppRecipes_ReadSettings(void) {
    char text[32];
    g_enabled = GetPrivateProfileIntA("Reach", "Enabled", 1, g_ini) != 0;
    GetPrivateProfileStringA("Reach", "Speed", "1", text, sizeof text, g_ini);
    g_speed = clampf((float)atof(text), 0.3f, 3);
}

/* Return whether Weapons on Straps is loaded and is the build we know. */
static int find_straps(void) {
    uint8_t *module = STRAPS_MODULE();
    if (!module) { log_line("Weapons on Straps is not loaded: off."); return 0; }
    const IMAGE_NT_HEADERS32 *nt = (const IMAGE_NT_HEADERS32 *)(module + ((const IMAGE_DOS_HEADER *)module)->e_lfanew);
    if (nt->FileHeader.TimeDateStamp != STRAPS_BUILD) { log_line("Weapons on Straps is another build: off."); return 0; }
    g_straps = module;
    return 1;
}

#ifndef REACH_TEST
static Function g_game_process;
static void *replace_call(uintptr_t at, void *target);

/* The ped is in ebx at this call. */
__attribute__((naked)) static void second_gun_hook(void) {
    __asm__("pushl %ebx\n pushl 12(%esp)\n pushl 12(%esp)\n call _info_of_shown_gun\n addl $12, %esp\n ret");
}

/* We replace CPlayerPed::Render in the first frame, after every plugin has loaded, so our function is called before the one
 * of Weapons on Straps. */
static void start(void) {
    DWORD protection;
    void **entry = (void **)PLAYER_RENDER;
    if (!find_straps() || !VirtualProtect(entry, sizeof *entry, PAGE_EXECUTE_READWRITE, &protection)) return;
    g_render = (Render)*entry;
    *entry = (void *)render_hook;
    VirtualProtect(entry, sizeof *entry, protection, &protection);
    Render *inside = (Render *)(g_straps + STRAPS_PED_RENDER);
    if (*inside) {
        g_render_inside = *inside;
        *inside = render_inside_hook;
    } else {
        log_line("Weapons on Straps has not replaced Render: the straps follow the arm we move.");
    }
    if (replace_call(SECOND_GUN_CALL, (void *)second_gun_hook) != (void *)WEAPON_INFO)
        log_line("Another mod asks for the second gun too, or replaces it.");
    log_line("1.2.0 on: %s, speed %.2f.", g_enabled ? "enabled" : "disabled", g_speed);
}

static void game_process_hook(void) {
    static int started;
    g_game_process();
    if (!started) { started = 1; start(); }
    if (g_render) update();
}

/* Replace the target of the call instruction at `at`. Return the old target, or NULL if there is no call there. */
static void *replace_call(uintptr_t at, void *target) {
    uint8_t *code = (uint8_t *)at;
    DWORD protection;
    if (code[0] != 0xE8 || !VirtualProtect(code, 5, PAGE_EXECUTE_READWRITE, &protection)) return NULL;
    int32_t *offset = (int32_t *)(code + 1);
    void *old_target = code + 5 + *offset;
    *offset = (int32_t)((uint8_t *)target - (code + 5));
    VirtualProtect(code, 5, protection, &protection);
    FlushInstructionCache(GetCurrentProcess(), code, 5);
    return old_target;
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(self);
        DWORD n = GetModuleFileNameA(self, g_ini, MAX_PATH);
        char *dot = strrchr(g_ini, '.');
        if (!n || n >= MAX_PATH || !dot) return TRUE;
        strcpy(dot, ".ini");
        strcpy(g_log, g_ini);
        strcpy(strrchr(g_log, '.'), ".log");
        AppRecipes_ReadSettings();
        g_game_process = (Function)replace_call(GAME_PROCESS_CALL, (void *)game_process_hook);
        if (!g_game_process) log_line("The call to CGame::Process is not where we expect it: off.");
    }
    return TRUE;
}
#endif
