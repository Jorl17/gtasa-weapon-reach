/* The arm movement as a DLL for viewer.py. */
#include "reach.h"
__declspec(dllexport) void step(Reach *r, int want, const Mat *held, const Mat *wanted, float seconds) {
    reach_step(r, want, held, wanted, seconds);
}
__declspec(dllexport) void apply(Mat *bones, const Mat *spine, const Mat *goal, float weight) {
    reach_apply(bones, spine, goal, weight);
}
__declspec(dllexport) void follow(Reach *left, const Reach *right, const Mat *held, const Mat *wanted, float seconds) {
    reach_follow(left, right, held, wanted, seconds);
}
__declspec(dllexport) void apply_left(Mat *bones, const Mat *spine, const Mat *goal, float weight) {
    reach_apply_left(bones, spine, goal, weight);
}
__declspec(dllexport) void second(const Mat *gun, const Vec *point, const Vec *normal, Mat *out) { *out = second_gun(gun, *point, *normal); }
__declspec(dllexport) void second_on_back(const Mat *gun, const float *behind, Mat *out) { *out = second_gun_on_back(gun, *behind); }
__declspec(dllexport) void share(Mat *gun, const Mat *second, Mat *out) { *out = share_guns(gun, *second); }
__declspec(dllexport) void gun_in_hand(const Mat *hand, Mat *out) { *out = gun_in_left_hand(hand); }
