/* How CJ's right arm moves to a gun on his body and back. This file does not use the game, so the viewer runs the same code.
 *
 * Matrices are RwMatrix: the rows are the x, y and z axes and the position, each followed by one unused value.
 * In the space of the upper spine bone, x is up, y is forward and -z is to CJ's right.
 * The game draws a gun with the matrix of the right hand. The matrix of a gun on his back is therefore also the matrix that
 * the hand must have to hold it.
 *
 * With two guns, the game draws the same gun again with the matrix of the left hand, turned by half and moved a little. The left
 * arm does what the right one does at the same moment, and we compute it as a right arm in a mirror. */

#ifndef WEAPON_REACH_H
#define WEAPON_REACH_H

#include <math.h>
#include <string.h>

typedef struct { float x, y, z; } Vec;
typedef struct { Vec x; float p0; Vec y; float p1; Vec z; float p2; Vec pos; float p3; } Mat;

enum { UPPER_ARM, FOREARM, HAND, FINGERS, FINGER_TIPS, ARM_BONES };

typedef enum { REACH_NONE, REACH_PUT_AWAY, REACH_DRAW, REACH_RETURN } ReachPhase;

typedef struct {
    ReachPhase phase;
    int held;     /* the weapon to show in the hand, 0: none */
    int want;     /* the weapon CJ has selected */
    int put_away; /* in REACH_DRAW: he has just put another gun on his body */
    float time;   /* since the phase started, in seconds */
    float length; /* of the phase */
    float weight; /* 0: the arm of the animation, 1: the hand is at `goal` */
    float weight_at_start;
    Mat goal;     /* in the space of the upper spine */
    Mat goal_at_start;
} Reach;

#define REACH_TIME 0.30f
#define REACH_TIME_ON_BACK 0.20f /* from one gun on the body to the next */
#define REACH_RETURN_TIME 0.30f
/* In radians. Behind his back we let the wrist bend further than a real one, because the gun would jump to another angle in
 * the frame in which he takes it. */
#define MAX_WRIST_BEND 1.3f
#define MAX_WRIST_BEND_BEHIND 2.1f

static inline Vec v_add(Vec a, Vec b) { return (Vec){a.x + b.x, a.y + b.y, a.z + b.z}; }
static inline Vec v_sub(Vec a, Vec b) { return (Vec){a.x - b.x, a.y - b.y, a.z - b.z}; }
static inline Vec v_scale(Vec a, float s) { return (Vec){a.x * s, a.y * s, a.z * s}; }
static inline float v_dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline Vec v_cross(Vec a, Vec b) {
    return (Vec){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
static inline float v_length(Vec a) { return sqrtf(v_dot(a, a)); }
static inline Vec v_unit(Vec a) {
    float n = v_length(a);
    return n > 1e-6f ? v_scale(a, 1 / n) : (Vec){1, 0, 0};
}
static inline Vec v_mix(Vec a, Vec b, float t) { return v_add(v_scale(a, 1 - t), v_scale(b, t)); }
static inline float clampf(float v, float low, float high) { return v < low ? low : v > high ? high : v; }
static inline float smooth(float t) { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }

/* Turn a direction or a point from the space of `m` to the space around it, and back. */
static inline Vec to_outer(Vec v, const Mat *m) {
    return v_add(v_add(v_scale(m->x, v.x), v_scale(m->y, v.y)), v_scale(m->z, v.z));
}
static inline Vec to_inner(Vec v, const Mat *m) { return (Vec){v_dot(v, m->x), v_dot(v, m->y), v_dot(v, m->z)}; }

static inline Mat mat_to_outer(const Mat *a, const Mat *m) {
    Mat r = {to_outer(a->x, m), a->p0, to_outer(a->y, m), a->p1, to_outer(a->z, m), a->p2, v_add(to_outer(a->pos, m), m->pos), a->p3};
    return r;
}
static inline Mat mat_to_inner(const Mat *a, const Mat *m) {
    Mat r = {to_inner(a->x, m), a->p0, to_inner(a->y, m), a->p1, to_inner(a->z, m), a->p2, to_inner(v_sub(a->pos, m->pos), m), a->p3};
    return r;
}

static inline Vec turn(Vec v, Vec axis, float angle) {
    float c = cosf(angle), s = sinf(angle);
    return v_add(v_add(v_scale(v, c), v_scale(v_cross(axis, v), s)), v_scale(axis, v_dot(axis, v) * (1 - c)));
}
/* Turn the axes of `m` and leave its position. */
static inline void turn_axes(Mat *m, Vec axis, float angle) {
    m->x = turn(m->x, axis, angle);
    m->y = turn(m->y, axis, angle);
    m->z = turn(m->z, axis, angle);
}
static inline float angle_between(Vec a, Vec b) { return acosf(clampf(v_dot(v_unit(a), v_unit(b)), -1, 1)); }

/* The shortest turn from one direction to another. */
static inline Vec turn_between(Vec from, Vec to, float *angle) {
    Vec axis = v_cross(from, to);
    *angle = angle_between(from, to);
    if (v_length(axis) > 1e-5f) return v_unit(axis);
    return v_unit(v_cross(from, fabsf(from.x) < 0.9f * v_length(from) ? (Vec){1, 0, 0} : (Vec){0, 1, 0}));
}

/* The axis and the angle that turn the axes of `a` into those of `b`. */
static inline Vec turn_of(const Mat *a, const Mat *b, float *angle) {
    Vec axis = v_scale(v_add(v_add(v_cross(a->x, b->x), v_cross(a->y, b->y)), v_cross(a->z, b->z)), 0.5f);
    float s = v_length(axis), c = (v_dot(a->x, b->x) + v_dot(a->y, b->y) + v_dot(a->z, b->z) - 1) / 2;
    *angle = atan2f(s, c);
    if (s > 1e-3f) return v_scale(axis, 1 / s);
    if (c > 0) return (Vec){1, 0, 0};
    /* Half a turn: the axis is the middle between one axis before and after it. */
    Vec best = v_add(a->x, b->x), y = v_add(a->y, b->y), z = v_add(a->z, b->z);
    if (v_length(y) > v_length(best)) best = y;
    if (v_length(z) > v_length(best)) best = z;
    return v_unit(best);
}
static inline Mat mix_axes(const Mat *a, const Mat *b, float t) {
    float angle;
    Vec axis = turn_of(a, b, &angle);
    Mat r = *a;
    turn_axes(&r, axis, angle * t);
    return r;
}

/* The path of the hand between two points in the space of the upper spine. It goes around the right side of the body: we mix
 * the angle around the spine, the distance from it and the height, and keep the hand outside an ellipse around the body. */
static inline Vec path_around_body(Vec from, Vec to, float t) {
    float a0 = atan2f(from.y, -from.z), a1 = atan2f(to.y, -to.z);
    float r0 = hypotf(from.y, from.z), r1 = hypotf(to.y, to.z);
    float angle = a0 + (a1 - a0) * t, radius = r0 + (r1 - r0) * t;
    float body = 1 / sqrtf(powf(cosf(angle) / 0.31f, 2) + powf(sinf(angle) / 0.23f, 2));
    float between = sinf(3.14159265f * clampf(t, 0, 1));
    if (radius < body) radius += (body - radius) * between;
    return (Vec){from.x + (to.x - from.x) * t, sinf(angle) * radius, -cosf(angle) * radius};
}

/* Move the arm so that the hand is at `goal` when `weight` is 1. `bones` has the matrices of the animation in the world, and
 * `spine` is the upper spine in the world. */
static inline void reach_apply(Mat bones[ARM_BONES], const Mat *spine, const Mat *goal, float weight) {
    if (weight <= 0.001f) return;
    Mat before[ARM_BONES];
    memcpy(before, bones, sizeof before);
    Vec shoulder = bones[UPPER_ARM].pos;
    float upper = v_length(v_sub(bones[FOREARM].pos, shoulder)), lower = v_length(v_sub(bones[HAND].pos, bones[FOREARM].pos));

    Mat hand_before = mat_to_inner(&before[HAND], spine);
    Vec target = path_around_body(hand_before.pos, goal->pos, weight);
    target = v_add(to_outer(target, spine), spine->pos);
    Vec reach = v_sub(target, shoulder);
    float distance = clampf(v_length(reach), fabsf(upper - lower) + 0.02f, (upper + lower) * 0.985f);
    Vec along = v_unit(reach);

    /* The elbow is where the animation has it, and further out and back the closer the hand is to a gun behind him. */
    Vec elbow_before = v_sub(before[FOREARM].pos, v_scale(v_add(shoulder, before[HAND].pos), 0.5f));
    Vec elbow_reaching = to_outer((Vec){-0.15f, -0.6f, -0.8f}, spine);
    Vec pole = v_add(v_scale(v_unit(elbow_before), 1 - weight), v_scale(elbow_reaching, weight));
    pole = v_sub(pole, v_scale(along, v_dot(pole, along)));
    pole = v_unit(pole);
    float cosine = clampf((upper * upper + distance * distance - lower * lower) / (2 * upper * distance), -1, 1);
    Vec elbow = v_add(shoulder, v_add(v_scale(along, upper * cosine), v_scale(pole, upper * sqrtf(1 - cosine * cosine))));
    Vec wrist = v_add(shoulder, v_scale(along, distance));

    float angle;
    Vec axis = turn_between(v_sub(before[FOREARM].pos, shoulder), v_sub(elbow, shoulder), &angle);
    turn_axes(&bones[UPPER_ARM], axis, angle);
    for (int i = FOREARM; i < ARM_BONES; i++) turn_axes(&bones[i], axis, angle);
    Vec forearm = turn(v_sub(before[HAND].pos, before[FOREARM].pos), axis, angle);
    axis = turn_between(forearm, v_sub(wrist, elbow), &angle);
    for (int i = FOREARM; i < ARM_BONES; i++) turn_axes(&bones[i], axis, angle);
    bones[FOREARM].pos = elbow;

    /* The hand turns to the grip of the gun, as far as a wrist can bend. */
    Vec forward = v_unit(v_sub(wrist, elbow));
    Mat goal_in_world = mat_to_outer(goal, spine);
    /* Halfway, he has the gun beside him with the barrel forward, and up unless the gun hangs with the barrel down. A direct
     * turn between the two ends would swing the gun through his body. */
    Mat beside = {0};
    beside.x = v_unit(goal->x.x < 0 ? (Vec){-0.35f, 0.93f, -0.1f} : (Vec){0.80f, 0.55f, -0.25f});
    beside.y = v_unit(v_cross(goal->x.x < 0 ? (Vec){1, 0, 0} : (Vec){0.55f, -0.8f, 0}, beside.x));
    beside.z = v_cross(beside.x, beside.y);
    Mat beside_in_world = mat_to_outer(&beside, spine);
    Mat hand = weight < 0.5f ? mix_axes(&bones[HAND], &beside_in_world, smooth(weight * 2))
                             : mix_axes(&beside_in_world, &goal_in_world, smooth(weight * 2 - 1));
    axis = turn_between(hand.x, forward, &angle);
    float natural = angle_between(before[HAND].x, v_sub(before[HAND].pos, before[FOREARM].pos));
    float limit = MAX_WRIST_BEND + (MAX_WRIST_BEND_BEHIND - MAX_WRIST_BEND) * smooth(weight * 2);
    if (limit < natural) limit = natural;
    if (angle > limit) turn_axes(&hand, axis, angle - limit);
    hand.pos = wrist;

    /* Half of the twist of the hand is in the forearm. */
    Vec y = v_sub(bones[HAND].y, v_scale(forward, v_dot(bones[HAND].y, forward)));
    Vec turned = v_sub(hand.y, v_scale(forward, v_dot(hand.y, forward)));
    if (v_length(y) > 0.2f && v_length(turned) > 0.2f) {
        float twist = angle_between(y, turned);
        if (v_dot(v_cross(y, turned), forward) < 0) twist = -twist;
        turn_axes(&bones[FOREARM], forward, twist * 0.5f);
    }
    for (int i = FINGERS; i < ARM_BONES; i++) {
        Mat in_hand = mat_to_inner(&before[i], &before[HAND]);
        bones[i] = mat_to_outer(&in_hand, &hand);
    }
    bones[HAND] = hand;
}

/* A bone, a hand or its goal in the mirror, in the space of the upper spine. The z axis is turned around once more, because a
 * mirrored matrix would be left-handed. The left hand of the skeleton and the right one are related in the same way. */
static inline Mat in_mirror(const Mat *m) {
    Mat r = *m;
    r.x.z = -m->x.z;
    r.y.z = -m->y.z;
    r.z = (Vec){-m->z.x, -m->z.y, m->z.z};
    r.pos.z = -m->pos.z;
    return r;
}

/* The same as reach_apply for the left arm. `goal` is a matrix of the left hand. */
static inline void reach_apply_left(Mat bones[ARM_BONES], const Mat *spine, const Mat *goal, float weight) {
    Mat arm[ARM_BONES], mirrored_goal = in_mirror(goal);
    if (weight <= 0.001f) return;
    for (int i = 0; i < ARM_BONES; i++) {
        Mat inner = mat_to_inner(&bones[i], spine);
        inner = in_mirror(&inner);
        arm[i] = mat_to_outer(&inner, spine);
    }
    reach_apply(arm, spine, &mirrored_goal, weight);
    for (int i = 0; i < ARM_BONES; i++) {
        Mat inner = mat_to_inner(&arm[i], spine);
        inner = in_mirror(&inner);
        bones[i] = mat_to_outer(&inner, spine);
    }
}

/* The game turns the second gun by half around the x axis of the left hand and moves it by this in the space of the gun. */
static const Vec LEFT_GUN_OFFSET = {0.04f, -0.05f, 0};
static inline Mat left_hand_for(const Mat *gun) {
    Mat hand = *gun;
    hand.y = v_scale(gun->y, -1);
    hand.z = v_scale(gun->z, -1);
    hand.pos = v_sub(gun->pos, to_outer(LEFT_GUN_OFFSET, gun));
    return hand;
}
static inline Mat gun_in_left_hand(const Mat *hand) {
    Mat gun = *hand;
    gun.y = v_scale(hand->y, -1);
    gun.z = v_scale(hand->z, -1);
    gun.pos = v_add(hand->pos, to_outer(LEFT_GUN_OFFSET, &gun));
    return gun;
}

/* The second gun on the other side of a plane through `point`. A gun is the same on both of its sides, and its middle is
 * GUN_MIDDLE from its origin. */
#define GUN_MIDDLE 0.027f
static inline Vec v_reflect(Vec v, Vec normal) { return v_sub(v, v_scale(normal, 2 * v_dot(v, normal))); }
static inline Mat second_gun(const Mat *gun, Vec point, Vec normal) {
    Mat r = *gun;
    r.x = v_reflect(gun->x, normal);
    r.z = v_reflect(gun->z, normal);
    r.y = v_cross(r.z, r.x);
    r.pos = v_add(point, v_reflect(v_sub(gun->pos, point), normal));
    r.pos = v_sub(r.pos, v_scale(r.y, 2 * GUN_MIDDLE));
    return r;
}

/* The second of two guns that cross on his back, in the space of the upper spine. The grips are apart, so that each hand stays on
 * its side, and the barrels cross because each one points to the other side. The second gun is `behind` the first one. */
#define BETWEEN_GRIPS 0.16f
static inline Mat second_gun_on_back(const Mat *gun, float behind) {
    Mat r = second_gun(gun, (Vec){0, 0, 0}, (Vec){0, 0, 1});
    float side = gun->x.z >= 0 ? 1 : -1, apart = side * (r.pos.z - gun->pos.z);
    if (apart < BETWEEN_GRIPS) r.pos.z += side * (BETWEEN_GRIPS - apart);
    r.pos.y -= behind;
    return r;
}

/* Return what the left hand must be to hold one of two guns on his body. The two are the same, so the right hand gets the one on
 * the right: `gun` becomes the second one when that is on the right. */
static inline Mat share_guns(Mat *gun, Mat second) {
    if (gun->pos.z > second.pos.z) { Mat other = second; second = *gun; *gun = other; }
    return left_hand_for(&second);
}

/* Two guns of one kind, in the world, and the plane between the two sides of his body. App Recipes Weapon Reach has the function
 * AppRecipes_SecondGuns, and App Recipes Strap Models draws the leather of the second gun with it. */
typedef struct { int weapon, is_pistol; Mat first, second; Vec point, normal; } SecondGun;
typedef int(__cdecl *GetSecondGuns)(SecondGun *out, int most);

static inline void reach_start(Reach *r, ReachPhase phase, float length) {
    r->phase = phase;
    r->time = 0;
    r->length = length;
    r->weight_at_start = r->weight;
    r->goal_at_start = r->goal;
    if (phase != REACH_DRAW) r->put_away = 0;
}

/* Move the goal and the weight of the hand to `t`, from 0 to 1, of the phase. */
static inline void reach_move(Reach *r, const Mat *place, float t) {
    if (!place) { r->weight = r->weight_at_start * (1 - t); return; }
    /* From one gun to the next, the hand moves along the back. From the front, it goes to the new place directly. */
    if (r->weight_at_start < 0.05f) {
        r->goal = *place;
    } else {
        r->goal = mix_axes(&r->goal_at_start, place, t);
        r->goal.pos = v_mix(r->goal_at_start.pos, place->pos, t);
    }
    r->weight = r->weight_at_start + (1 - r->weight_at_start) * t;
}

/* Choose what the hand does next. A weapon that is not on the body changes at once. */
static inline void reach_next(Reach *r, const Mat *place_of_held, const Mat *place_of_want) {
    float length = r->weight > 0.5f ? REACH_TIME_ON_BACK : REACH_TIME;
    if (r->held != r->want && r->held && place_of_held) {
        reach_start(r, REACH_PUT_AWAY, length);
    } else if (r->held != r->want && place_of_want) {
        r->held = 0;
        reach_start(r, REACH_DRAW, length);
    } else {
        r->held = r->want;
        reach_start(r, r->weight > 0 ? REACH_RETURN : REACH_NONE, REACH_RETURN_TIME);
    }
}

/* Advance by `seconds`. The places are where the guns hang on the body, in the space of the upper spine, or NULL. */
static inline void reach_step(Reach *r, int want, const Mat *place_of_held, const Mat *place_of_want, float seconds) {
    if (want != r->want || (r->phase == REACH_NONE && r->held != want)) {
        r->want = want;
        reach_next(r, place_of_held, place_of_want);
    }
    if (r->phase == REACH_NONE) return;
    r->time += seconds;
    float t = smooth(r->time / r->length);
    const Mat *place = r->phase == REACH_PUT_AWAY ? place_of_held : r->phase == REACH_DRAW ? place_of_want : NULL;
    reach_move(r, place, t);
    if (r->time < r->length) return;
    if (r->phase == REACH_PUT_AWAY) {
        r->held = 0;
        r->put_away = 1;
        if (place_of_want || !r->want) reach_next(r, NULL, place_of_want);
        else reach_next(r, NULL, NULL);
    } else if (r->phase == REACH_DRAW) {
        r->held = r->want;
        reach_next(r, NULL, NULL);
    } else {
        r->phase = REACH_NONE;
        r->weight = 0;
    }
}

/* Advance the left hand after reach_step for the right one. The goals are for the second gun of the weapon in the hand and of the
 * selected one, NULL without a second gun. Both hands arrive at the same time. */
static inline void reach_follow(Reach *left, const Reach *right, const Mat *goal_of_held, const Mat *goal_of_want, float seconds) {
    const Mat *place = right->phase == REACH_PUT_AWAY ? goal_of_held : right->phase == REACH_DRAW ? goal_of_want : NULL;
    ReachPhase phase = place ? right->phase : left->weight > 0 ? REACH_RETURN : REACH_NONE;
    if (phase != left->phase || (place && left->want != right->want)) {
        /* A step can end in the middle of a phase of the right hand, so the left one has the time that is left. */
        reach_start(left, phase, place ? right->length - right->time : fminf(REACH_RETURN_TIME, right->length > 0 ? right->length : REACH_RETURN_TIME));
        left->want = right->want;
    }
    if (left->phase == REACH_NONE) { left->weight = 0; return; }
    left->time += seconds;
    reach_move(left, place, left->length > 1e-4f ? smooth(left->time / left->length) : 1);
    if (left->phase == REACH_RETURN && left->time >= left->length) { left->phase = REACH_NONE; left->weight = 0; }
}

/* Show the selected weapon at once and let the arm go back quickly. */
static inline void reach_cancel(Reach *r, int want) {
    if (r->phase == REACH_RETURN && r->length < REACH_RETURN_TIME) { r->held = r->want = want; return; }
    r->held = r->want = want;
    reach_start(r, r->weight > 0 ? REACH_RETURN : REACH_NONE, 0.1f);
}

#endif
