/* Tests weapon_reach.c with an imitation of the game: a ped, a skeleton and the list of Weapons on Straps. */
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
static uint8_t ped[0x800], straps[0x1CB000], infos[64][0x70], model_infos[64][0x20];
static uint8_t *player = ped, *models[64];
static float time_step = 1; static unsigned time_ms;
static int bone_ids[32], bone_count;
#define REACH_TEST
#define PLAYER player
#define TIME_STEP time_step
#define TIME_IN_MS time_ms
#define CAMERA_MATRIX camera
#define MODEL_INFO models
#define ANIM_HIERARCHY hierarchy_of
#define BONE_INDEX index_of
#define BONE_MATRICES matrices_of
#define WEAPON_INFO info_of
#define ADD_WEAPON_MODEL add_model
#define REMOVE_WEAPON_MODEL remove_model
#define TASK_USE_GUN use_gun
#define WEAPON_SKILL skill_of
#define GET_ANIMATION animation_of
#define STRAPS_MODULE() straps
#define STRAPS_KIND kind_of
#define STRAPS_MAP_ENTRY map_entry
#define STRAPS_DRAW_LIST draw_list
#include "reach.h"
static Mat bones[32], camera_matrix, *camera = &camera_matrix;
static int shooting, drawn_slot;
static void *hierarchy_of(void *clump) { return clump; }
static int index_of(void *h, int id) { (void)h; for (int i = 0; i < bone_count; i++) if (bone_ids[i] == id) return i; return -1; }
static Mat *matrices_of(void *h) { (void)h; return bones; }
static uint8_t pro_infos[64][0x70];
static uint8_t *info_of(int type, int skill) { return skill == 2 ? pro_infos[type] : infos[type]; }
static void __attribute__((thiscall)) add_model(uint8_t *p, int model) { *(int *)(p + 0x740) = model; }
static void __attribute__((thiscall)) remove_model(uint8_t *p, int model) { (void)model; *(int *)(p + 0x740) = -1; }
static void *__attribute__((thiscall)) use_gun(void *i) { (void)i; return shooting ? ped : NULL; }
static int is_pro;
static uint8_t __attribute__((thiscall)) skill_of(uint8_t *p, int weapon) { (void)p; (void)weapon; return is_pro ? 2 : 1; }
static uint8_t change_animation[0x40]; static int change_runs;
static uint8_t *animation_of(void *c, const char *name) { (void)c; return change_runs && !strcmp(name, "switch") ? change_animation : NULL; }
static int __fastcall kind_of(int weapon) { return weapon >= 22 && weapon <= 24 ? 3 : weapon == 28 || weapon == 32 ? 2 : weapon >= 25 && weapon <= 38; }
static int *__attribute__((thiscall)) map_entry(void *map, const int *key);
static void __fastcall draw_list(double *a, double *b);
#include "weapon_reach.c"

static int failed;
static void check(int ok, const char *what) { printf("%s: %s\n", ok ? "ok" : "FAILED", what); failed += !ok; }

static int *__attribute__((thiscall)) map_entry(void *map, const int *key) {
    Map *m = map;
    MapNode **link = &m->root;
    while (*link && (*link)->key != *key) link = *key < (*link)->key ? &(*link)->left : &(*link)->right;
    if (!*link) { *link = calloc(1, sizeof **link); (*link)->key = *key; m->size++; }
    return &(*link)->value;
}
static int *side_of(int weapon) { return map_entry(straps + STRAPS_SIDES, &weapon); }
static int *last_held(int weapon) { return map_entry(straps + STRAPS_LAST_HELD, &weapon); }

static int records[4][2] = {{30, 0}, {25, 0}, {22, 0}, {29, 0}};
static struct { int shown; Vec pos; } now_drawn[64], before_drawn[64]; /* on his body, by weapon, relative to the spine */
static int counter;
static int second_drawn[64]; static Mat second_at[64]; static int drawing_leather;
static Mat arm_seen;
static void draw_one(const Hanging *h) {
    if (!h->gun) return;
    if (is_pro && now_drawn[h->gun[-1]].shown == 1) {
        second_drawn[h->gun[-1]]++;
        second_at[h->gun[-1]] = (Mat){h->x, 0, h->y, 0, h->z, 0, v_add(h->pos, *(Vec *)(straps + STRAPS_ORIGIN)), 0};
        return;
    }
    now_drawn[h->gun[-1]].shown++;
    now_drawn[h->gun[-1]].pos = h->pos;
}
static void __fastcall draw_list(double *a, double *b) {
    *a = *b = 0;
    drawing_leather += straps[STRAPS_HOLSTER] || *(int *)(straps + STRAPS_SLINGS);
    for (int i = 0; i < *(int *)(straps + STRAPS_SIZE_OF_LIST); i++) draw_one((Hanging *)(straps + STRAPS_LIST) + i);
}
static Render inside;
static void __fastcall draw_ped(uint8_t *p) { (void)p; }
static void hang(Hanging *list, int *n, int i, int side) {
    Mat place = usual_place(records[i][0]);
    if (side) place = mirrored(&place);
    place.pos.x += 0.02f * i;
    place = mat_to_outer(&place, &bones[0]);
    list[(*n)++] = (Hanging){&records[i][1], NULL, place.x, place.y, place.z, v_sub(place.pos, bones[0].pos), 0};
}
/* The rules of Weapons on Straps 0.9.1: the two long guns that were selected last, on different shoulders. */
static void __fastcall straps_render(uint8_t *p) {
    Hanging *list = (Hanging *)(straps + STRAPS_LIST);
    int n = 0, selected = PED_WEAPON(p, PED_SLOT(p)), longs[4], count = 0;
    drawn_slot = PED_SLOT(p);
    inside(p);
    arm_seen = bones[3];
    counter++;
    if (selected) *last_held(selected) = counter;
    for (int i = 0; i < 4; i++) {
        int weapon = records[i][0];
        if (weapon == selected || slot_of(p, weapon) < 0) continue;
        if (kind_of(weapon) != 1) { hang(list, &n, i, 0); continue; }
        int at = count++;
        while (at && *last_held(records[longs[at - 1]][0]) < *last_held(weapon)) { longs[at] = longs[at - 1]; at--; }
        longs[at] = i;
    }
    if (count > 2) count = 2;
    if (count == 2 && *side_of(records[longs[0]][0]) == *side_of(records[longs[1]][0])) *side_of(records[longs[1]][0]) ^= 1;
    for (int i = 0; i < count; i++) hang(list, &n, longs[i], *side_of(records[longs[i]][0]));
    *(Vec *)(straps + STRAPS_ORIGIN) = bones[0].pos;
    *(int *)(straps + STRAPS_SIZE_OF_LIST) = n;
    *(uint32_t *)(straps + STRAPS_TIME) = time_ms;
    for (int i = 0; i < n; i++) draw_one(&list[i]);
}

static Mat at(float up, float forward, float right, Vec direction) {
    Mat m = {0};
    m.x = v_unit(direction); m.y = v_unit(v_cross((Vec){0.1f, 0.2f, 0.97f}, m.x)); m.z = v_cross(m.x, m.y);
    m.pos = (Vec){up, forward, -right};
    return m;
}
static void animate(void) { /* the game computes the bones again in every frame */
    Mat local[14] = {[1] = at(0.3f, 0, 0.18f, (Vec){-0.8f, 0, -0.6f}), [2] = at(0.08f, 0, 0.35f, (Vec){-0.3f, 1, 0.6f})};
    static const int ids[] = {3, 22, 23, 24, 25, 26, 5, 32, 33, 34, 35, 36, 41, 51};
    bones[0] = (Mat){{0, 0, 1}, 0, {0, 1, 0}, 0, {-1, 0, 0}, 0, {100, 200, 10}, 0};
    local[3] = local[2]; local[3].pos = v_add(local[2].pos, v_scale(local[2].x, 0.28f));
    local[4] = local[3]; local[4].pos = v_add(local[3].pos, v_scale(local[2].x, 0.08f));
    local[5] = local[4]; local[6] = at(0.45f, 0, 0, (Vec){1, 0, 0});
    for (int i = 1; i < 6; i++) local[i + 6] = in_mirror(&local[i]);
    local[12] = at(-0.45f, 0.03f, -0.1f, (Vec){-1, 0, 0}); local[13] = at(-0.45f, -0.03f, 0.1f, (Vec){-1, 0, 0});
    for (int i = 1; i < 14; i++) bones[i] = mat_to_outer(&local[i], &bones[0]);
    for (int i = 0; i < 14; i++) bone_ids[i] = ids[i];
    bone_count = 14;
}
static float to_place(int weapon) { /* from the hand to the place of a gun */
    Mat place = place_on_side(weapon, g_reach.held == weapon ? g_side_of_held : g_places[weapon].side), hand = mat_to_inner(&bones[3], &bones[0]);
    return v_length(v_sub(hand.pos, place.pos));
}
static float g_biggest_step;
static int jumps, vanished, doubled, hand_before, watch; /* guns on his body that moved, or that went somewhere else than his hand */
static void compare_guns(void) {
    int hand = 0;
    for (int i = 1; i < 47; i++) if (PED_WEAPON_MODEL(ped) == *(int *)(infos[i] + 0xC)) hand = i;
    for (int i = 0; watch && i < 64; i++) {
        if (now_drawn[i].shown > 1 || (now_drawn[i].shown && i == hand)) doubled++;
        if (before_drawn[i].shown && now_drawn[i].shown && v_length(v_sub(before_drawn[i].pos, now_drawn[i].pos)) > 0.005f) jumps++;
        if (before_drawn[i].shown && !now_drawn[i].shown && i != hand) vanished++;
    }
    hand_before = hand;
    memcpy(before_drawn, now_drawn, sizeof before_drawn);
}
static void frame(void) {
    static Vec before;
    time_ms += 20;
    update();
    animate();
    Mat animated = bones[3];
    memset(now_drawn, 0, sizeof now_drawn);
    memset(second_drawn, 0, sizeof second_drawn);
    render_hook(ped);
    if (memcmp(&animated, &arm_seen, sizeof animated)) check(0, "the straps see the arm of the animation");
    compare_guns();
    Vec hand = bones[3].pos;
    Mat once[14];
    memcpy(once, bones, sizeof once);
    memset(now_drawn, 0, sizeof now_drawn);
    memset(second_drawn, 0, sizeof second_drawn);
    render_hook(ped);
    if (memcmp(once, bones, sizeof once)) { check(0, "drawing twice moves the arm once"); }
    if (before.x != 0) { float s = v_length(v_sub(hand, before)); if (s > g_biggest_step) g_biggest_step = s; }
    before = hand;
}
static void choose(int slot) { /* CPed::SetCurrentWeapon */
    PED_SLOT(ped) = (int8_t)slot;
    int model = *(int *)(infos[PED_WEAPON(ped, slot)] + 0xC);
    PED_WEAPON_MODEL(ped) = model > 0 ? model : -1;
}
static int in_hand(int weapon) { return PED_WEAPON_MODEL(ped) == (weapon ? *(int *)(infos[weapon] + 0xC) : -1); }

int main(void) {
    strcpy(g_log, "test_weapon_reach.log");
    strcpy(g_ini, "none.ini");
    static struct { IMAGE_DOS_HEADER dos; IMAGE_NT_HEADERS32 nt; } header;
    header.dos.e_lfanew = offsetof(__typeof__(header), nt); header.nt.FileHeader.TimeDateStamp = STRAPS_BUILD;
    memcpy(straps, &header, sizeof header);
    check(find_straps(), "Weapons on Straps");
    *(int *)(straps + STRAPS_ENABLED) = 1;
    memset(straps + STRAPS_SHOWN + 22, 1, 17);
    for (int i = 0; i < 64; i++) { models[i] = model_infos[i]; *(void **)(model_infos[i] + 0x1C) = ped; }
    for (int i = 1; i < 47; i++) *(int *)(infos[i] + 0xC) = i + 10;
    PED_CLUMP(ped) = ped; PED_INTELLIGENCE(ped) = ped; PED_FLAGS(ped) = PED_STANDING; PED_HEALTH(ped) = 100;
    PED_WEAPON(ped, 2) = 22; PED_WEAPON(ped, 3) = 25; PED_WEAPON(ped, 5) = 30; PED_WEAPON(ped, 10) = 14;
    g_render = straps_render;
    g_render_inside = draw_ped;
    inside = render_inside_hook;
    *(int *)(straps + STRAPS_LONG_GUNS) = *(int *)(straps + STRAPS_HEAVY_GUNS) = 1;
    choose(0);
    for (int i = 0; i < 5; i++) frame();
    check(in_hand(0) && g_reach.phase == REACH_NONE, "nothing happens without a change");
    check(hangs_now(30) && hangs_now(25) && hangs_now(22), "we know where the guns hang");

    float nearest = 9; int frames = 0, early = 0;
    g_biggest_step = 0;
    choose(5);
    do {
        frame(); frames++;
        if (to_place(30) < nearest) nearest = to_place(30);
        if (in_hand(30) && nearest > 0.03f) early = 1;
        if (!in_hand(30) && PED_WEAPON(ped, drawn_slot) == 30) check(0, "the gun is on his back until he has it");
    } while (g_reach.phase != REACH_NONE && frames < 200);
    printf("   nearest %.3f m, %d frames, biggest step %.3f m\n", nearest, frames, g_biggest_step);
    check(nearest < 0.03f && !early && in_hand(30), "fists to AK-47: the hand takes it from his back");
    check(frames > 20 && frames < 45, "it takes about 0.6 s");
    check(g_biggest_step < 0.12f, "the hand does not jump");

    float old = 9, new = 9; int empty = 0; frames = 0;
    choose(3);
    do {
        frame(); frames++;
        if (in_hand(30) && to_place(30) < old) old = to_place(30);
        if (in_hand(0)) { empty++; if (to_place(25) < new) new = to_place(25); if (before_drawn[25].shown != 1 || before_drawn[30].shown != 1) check(0, "both guns are on his body"); }
    } while (g_reach.phase != REACH_NONE && frames < 200);
    printf("   old %.3f m, new %.3f m, %d frames, empty hand %d\n", old, new, frames, empty);
    check(old < 0.06f && new < 0.06f && in_hand(25), "AK-47 to shotgun: put away, then take");

    choose(5); for (int i = 0; i < 6; i++) frame();
    check(in_hand(25), "the shotgun is still in his hand");
    shooting = 1; frame();
    check(in_hand(30), "shooting: the new gun is there at once");
    for (int i = 0; i < 10; i++) frame();
    check(g_reach.phase == REACH_NONE, "the arm is free soon");
    shooting = 0; frame();

    choose(3); for (int i = 0; i < 6; i++) frame();
    choose(2); for (int i = 0; i < 6; i++) frame();
    choose(5); for (int i = 0; i < 80; i++) frame();
    check(in_hand(30) && g_reach.phase == REACH_NONE && !g_active, "scrolling back to the gun in his hand");

    choose(10); for (int i = 0; i < 60; i++) frame();
    check(in_hand(14), "a weapon that is not on his body");
    choose(0); frame();
    check(in_hand(0) && g_reach.phase == REACH_NONE, "to fists at once");

    choose(2); for (int i = 0; i < 4; i++) frame();
    PED_FLAGS(ped) |= PED_IN_VEHICLE; frame();
    check(in_hand(22), "in a car: at once");
    PED_FLAGS(ped) &= ~PED_IN_VEHICLE;
    for (int i = 0; i < 20; i++) frame();
    choose(5); for (int i = 0; i < 4; i++) frame();
    PED_WEAPON(ped, 2) = 0; for (int i = 0; i < 60; i++) frame();
    check(in_hand(30), "the old gun is gone while he puts it away");
    g_enabled = 0; choose(3); frame();
    check(in_hand(25), "disabled");
    g_enabled = 1; time_step = 0; choose(5); for (int i = 0; i < 10; i++) frame();
    check(!in_hand(30), "paused: nothing moves");
    time_step = 1; for (int i = 0; i < 60; i++) frame();
    check(in_hand(30) && PED_SLOT(ped) == 5, "after the pause");
    change_runs = 1; ANIMATION_BLEND_CHANGE(change_animation) = 4; ANIMATION_BLEND(change_animation) = 0.5f;
    choose(3); for (int i = 0; i < 80; i++) { frame(); ANIMATION_BLEND(change_animation) += 0.02f * ANIMATION_BLEND_CHANGE(change_animation); }
    check(ANIMATION_BLEND(change_animation) == 0, "the other change animation is hidden until it ends");
    ANIMATION_BLEND_CHANGE(change_animation) = -4; frame();
    check(ANIMATION_BLEND_CHANGE(change_animation) == -4, "the game can still remove it");
    change_runs = 0; choose(10); for (int i = 0; i < 60; i++) frame();
    choose(0); frame(); change_runs = 1; ANIMATION_BLEND(change_animation) = 0.5f; frame(); choose(10); frame();
    check(ANIMATION_BLEND(change_animation) == 0.5f, "it plays for weapons that are not on his body");

    /* Three long guns and a pistol, in every order. One long gun can only be out of sight when he has none in his hand. */
    change_runs = 0;
    PED_WEAPON(ped, 2) = 22; PED_WEAPON(ped, 4) = 29;
    static const int SLOTS[] = {0, 2, 3, 4, 5};
    choose(0); for (int i = 0; i < 80; i++) frame();
    int bad_jumps = 0, bad_doubles = 0, long_swaps = 0, long_vanished = 0, not_there = 0;
    float farthest = 0;
    unsigned seed = 7;
    for (int swap = 0; swap < 400; swap++) {
        int from = PED_WEAPON(ped, PED_SLOT(ped)), slot = SLOTS[(seed = seed * 1103515245u + 12345u) / 65536 % 5];
        int to = PED_WEAPON(ped, slot), was_shown = to && before_drawn[to].shown;
        if (from == to) continue;
        jumps = vanished = doubled = 0; watch = 1;
        choose(slot);
        for (int i = 0; i < 70; i++) {
            int in_hand_before = hand_before;
            frame();
            /* The gun that he puts away is on his body where the hand was. */
            if (in_hand_before == from && from && hand_before != from && now_drawn[from].shown) {
                float d = to_place(from);
                if (d > farthest) farthest = d;
            } else if (in_hand_before == from && hand_before != from && kind_of(from)) not_there++;
        }
        bad_jumps += jumps; bad_doubles += doubled;
        if (kind_of(from) == 1 && kind_of(to) == 1 && was_shown) { long_swaps++; long_vanished += vanished; }
        if (!in_hand(to)) check(0, "the right gun is in his hand");
    }
    printf("   %d jumps, %d drawn twice, %d of %d swaps of long guns lost one, %d not on his body, at most %.3f m from the hand\n",
           bad_jumps, bad_doubles, long_vanished, long_swaps, not_there, farthest);
    check(!bad_jumps, "no gun on his body moves during a swap");
    check(!bad_doubles, "no gun is drawn twice");
    check(!long_vanished && long_swaps > 20, "no gun vanishes between two long guns");
    check(!not_there && farthest < 0.06f, "a gun he puts away stays where he put it");
    /* Two guns: a pistol (22) and a Tec-9 (32). The AK-47 stays a single gun. */
    watch = 0; is_pro = 1;
    memcpy(pro_infos, infos, sizeof infos);
    INFO_FLAGS(pro_infos[22]) = INFO_FLAGS(pro_infos[32]) = TWO_GUNS;
    records[3][0] = 32; PED_WEAPON(ped, 4) = 32; PED_WEAPON(ped, 2) = 22;
    straps[STRAPS_HOLSTER] = 1; *(int *)(straps + STRAPS_SLINGS) = 2; drawing_leather = 0;
    choose(0); for (int i = 0; i < 80; i++) frame();
    check(second_drawn[22] == 1 && second_drawn[32] == 1 && !second_drawn[30], "two pistols and two Tec-9s on his body, one AK-47");
    check(!drawing_leather && straps[STRAPS_HOLSTER] == 1 && *(int *)(straps + STRAPS_SLINGS) == 2, "the leather is not drawn again");
    Vec first_pistol = now_drawn[22].pos, second_pistol = v_sub(second_at[22].pos, bones[0].pos);
    check(first_pistol.x * second_pistol.x < 0 && fabsf(first_pistol.z - second_pistol.z) < 0.05f, "one pistol at each hip, at the same height");
    static const int ORDER[] = {2, 4, 5, 2, 0, 4, 2, 5, 4, 0, 2, 0};
    for (int k = 0; k < 12; k++) {
        int from = PED_WEAPON(ped, PED_SLOT(ped)), to = PED_WEAPON(ped, ORDER[k]), wrong = 0;
        float put = 9, take = 9, step = 0, left_moved = 0; Vec old = {0, 0, 0};
        choose(ORDER[k]);
        for (int i = 0; i < 70; i++) {
            int held_before = g_reach.held;
            Mat place_to = second_at[to];
            frame();
            Mat gun = gun_in_left_hand(&bones[9]);
            int two_in_hand = (INFO_FLAGS(info_of_shown_gun(to, 2, ped)) & TWO_GUNS) != 0;
            if (two_in_hand != has_second(ped, g_reach.held) && g_active) wrong++;
            if (has_second(ped, from) && second_drawn[from] && held_before == from) put = v_length(v_sub(gun.pos, second_at[from].pos));
            if (has_second(ped, to) && held_before != to && g_reach.held == to) take = v_length(v_sub(gun.pos, place_to.pos));
            if (has_second(ped, from) && second_drawn[from] && g_reach.held == from) wrong++;
            if (i) step = fmaxf(step, v_length(v_sub(bones[9].pos, old)));
            old = bones[9].pos;
            left_moved = fmaxf(left_moved, g_left.weight);
        }
        printf("   %d to %d: second gun put away %.3f m, taken %.3f m from its place, biggest step %.3f m\n", from, to, has_second(ped, from) ? put : 0,
               has_second(ped, to) ? take : 0, step);
        if (has_second(ped, from)) check(put < 0.06f, "the left hand puts the second gun away at its place");
        if (has_second(ped, to)) check(take < 0.06f, "the left hand takes the second gun from its place");
        if (!has_second(ped, from) && !has_second(ped, to)) check(left_moved == 0, "the left arm stays with one gun");
        check(!wrong && step < 0.14f && g_left.phase == REACH_NONE && g_left.weight == 0, "no gun twice, no jump, and the left arm is free again");
    }
    choose(5); for (int i = 0; i < 70; i++) frame();
    Mat left_before[5]; memcpy(left_before, &bones[7], sizeof left_before);
    is_pro = 0; choose(2); for (int i = 0; i < 15; i++) { frame(); if (g_left.weight || second_drawn[22]) check(0, "with less skill, nothing changes"); }
    check(!memcmp(left_before, &bones[7], sizeof left_before), "with less skill, the left arm is that of the animation");
    printf("%d failed\n", failed);
    return failed;
}
