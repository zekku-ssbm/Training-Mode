// combo_rules.h compiled for a PC: what combo.py calls
#include <math.h>
#include "../../patch/events/combo/source/combo_rules.h"

#define OUT __declspec(dllexport)
#ifndef _WIN32
#undef OUT
#define OUT
#endif

// Plays frames until one ends the combo: how it ended, and at which frame
OUT int host_combo(ComboSeen *seen, int num, float percent, int rule, int *at, Combo *combo)
{
    Combo_Begin(combo, percent);
    for (int i = 0; i < num; i++)
    {
        int out = Combo_Step(combo, &seen[i], rule);
        if (out != COMBO_NOT)
        {
            *at = i;
            return out;
        }
    }
    *at = num;
    return COMBO_NOT;
}
OUT int host_right(int out, int hits, int goal) { return Combo_IsRight(out, hits, goal); }
OUT int host_next(int after, int out, int is_lost, int is_right, int *done, int need) { return Combo_Next(after, out, is_lost, is_right, done, need); }
OUT int host_range(float percent, int num, int a, int b) { return Combo_Range(percent, num, a, b); }
OUT int host_ends(int range, int num, int a, int b, int *first, int *last) { return Combo_RangeEnds(range, num, a, b, first, last); }
OUT float host_stale(float damage, int level) { return Combo_Stale(damage, level); }
OUT float host_kb(ComboMove *move, float percent, int stale, float weight) { return Combo_Knockback(move, percent, stale, weight); }
OUT int host_knockdown(ComboMove *move, int stale, float weight) { return Combo_KnockdownPercent(move, stale, weight); }
OUT void host_across(float x, float y, float side, int is_flat_up, float much, ComboStick *stick) { *stick = Combo_Across(x, y, side, is_flat_up, much); }
OUT int host_ground(float gap, int tries, int hitlag) { return Combo_IsGroundNear(gap, tries, hitlag); }
OUT int host_sdi(int frame, int tries, int hitlag) { return Combo_IsSDIFrame(frame, tries, hitlag); }
OUT int host_stunned(int state) { return Combo_IsStunned(state); }
OUT int host_control(int state) { return Combo_IsControl(state); }
