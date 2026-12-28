// The rules in patch/events/techs/techs_pick.h, on a PC:
// gcc -std=gnu99 -Wall -o t techs_test.c && ./t
#include <stdio.h>
#include <stdlib.h>
#include "../../patch/events/techs/techs_pick.h"

#define PICKS 100000
static int fails, checks;

static void Check(int is_right, const char *what)
{
    checks++;
    if (is_right == 0)
    {
        fails++;
        printf("wrong: %s\n", what);
    }
}

// every number the game can draw, once each: the shares are exact
static void Exact(const int *weights, int num)
{
    int got[8] = {0}, sum = 0;
    int all = Techs_All(weights, num);
    for (int r = 0; r < all; r++)
    {
        int pick = Techs_Pick(weights, num, r);
        Check((pick >= 0) && (pick < num), "a pick is one of them");
        got[pick]++;
    }
    for (int i = 0; i < num; i++)
        sum += (weights[i] > 0) ? weights[i] : 0;
    for (int i = 0; i < num; i++)
        Check(got[i] == ((sum == 0) ? 1 : (weights[i] > 0) ? weights[i] : 0), "each as often as its weight");
}

// PICKS drawn as the game draws them (the top half of a 32-bit seed, times all): within five standard deviations
static unsigned int seed = 1;
static int Randi(int most)
{
    seed = (seed * 214013) + 2531011;
    return (int)(((seed >> 16) * (unsigned int)most) >> 16);
}
static void Drawn(const int *weights, int num)
{
    int got[8] = {0}, sum = 0;
    for (int n = 0; n < PICKS; n++)
        got[Techs_Pick(weights, num, Randi(Techs_All(weights, num)))]++;
    for (int i = 0; i < num; i++)
        sum += weights[i];
    for (int i = 0; i < num; i++)
    {
        double share = (sum == 0) ? 1.0 / num : (double)weights[i] / sum;
        double off = got[i] - (PICKS * share);
        printf("%6.2f%%/%6.2f%%", 100.0 * got[i] / PICKS, 100 * share);
        Check(off * off <= (25 * PICKS * share * (1 - share)) + 1e-6, "drawn as often as asked");
    }
    printf("\n");
}

static void Seen()
{
    for (int kind = 0; kind < TECHS_FIGHTERS; kind++)
    {
        int all = Techs_Readable(kind, TECHSGROUP_TECH);
        for (int i = 0; i < 3; i++)
        {
            int one = Techs_ReadableOne(kind, TECHSGROUP_TECH, i);
            Check((one >= 1) && (one <= all) && (all < TECHS_SAFE), "a readable frame within the tech, none later than the group's");
        }
        for (int group = TECHSGROUP_UP; group <= TECHSGROUP_DOWN; group++)
        {
            for (int i = 0; i < 4; i++)
                Check((Techs_ReadableOne(kind, group, i) >= 1) && (Techs_ReadableOne(kind, group, i) <= Techs_Readable(kind, group)), "a getup's too");
        }
        for (int extra = 0; extra <= 20; extra++)
        {
            // the picture of when it is seen, frame by frame, is one and the same whichever tech it is:
            // it comes from the fighter, the options and the frame alone
            int seen = 0, gone = 0, back = 0;
            for (int frame = 1; frame <= 40; frame++)
            {
                int is_unseen = Techs_IsUnseen(TECHSHIDE_ON, extra, all, frame, frame <= TECHS_SAFE);
                Check(Techs_IsUnseen(TECHSHIDE_OFF, extra, all, frame, frame <= TECHS_SAFE) == 0, "off is off");
                if (is_unseen == 0 && gone == 0)
                    seen++;
                else if (is_unseen)
                    gone++;
                else
                    back++;
            }
            int first = (all + extra < TECHS_SAFE) ? all + extra : 40;
            Check(seen == first, "seen up to the readable frame and the extra ones");
            Check(gone == ((all + extra < TECHS_SAFE) ? TECHS_SAFE - all - extra : 0), "gone until it can be hit");
            Check(seen + gone + back == 40, "back for good");
        }
        int one = 0;
        for (int frame = 1; frame <= TECHS_SAFE; frame++)
        {
            if (Techs_IsUnseen(TECHSHIDE_ONE, 0, all, frame, 1) == 0)
                one += (frame == all) ? 1 : 100;
        }
        Check(one == 1, "One Frame is one frame, the readable one");
        Check(Techs_IsUnseen(TECHSHIDE_ONE, 0, all, TECHS_SAFE + 1, 0) == 0, "and it is back as it can be hit");
    }
    Check(Techs_Readable(-1, TECHSGROUP_TECH) + Techs_Readable(99, TECHSGROUP_TECH) + Techs_Readable(1, TECHSGROUP_NONE) == 0, "no such fighter");
}

static void Moved()
{
    TechsMove move;
    for (int at = 2; at <= 45; at++)
    {
        for (int frame = 1; frame <= 40; frame++)
            Techs_Moves(&move, frame, (frame >= at) ? 5 : 3);
        int later = Techs_Reaction(&move, 6);
        Check(later == (((at <= 40) && (at >= 14)) ? at - 6 : 0), "the first change after the readable frame, none if it was a guess");
    }
}

static void Limits()
{
    for (int lockout = 0; lockout <= 40; lockout++)
    {
        TechsLimit limit = {0};
        Check(Techs_CanTech(&limit, 100), "the first one can be teched");
        Techs_LimitAfterTech(&limit, 100, lockout);
        for (int now = 100; now < 160; now++)
            Check(Techs_CanTech(&limit, now) == (now >= 100 + lockout), "none for so long after a tech");
        Techs_LimitEarlyPress(&limit, 200);
        Techs_LimitAfterTech(&limit, 200, lockout);
        Check((Techs_CanTech(&limit, 239) == 0) && Techs_CanTech(&limit, 240), "a press too early blocks 40 frames");
    }
}

int main()
{
    int sets[][8] = {{25, 25, 25, 25}, {0, 0, 0, 0}, {100, 0, 0, 0}, {0, 0, 0, 100}, {40, 10, 20, 30}, {1, 1, 2, 0}, {100, 100, 100, 1}, {3, 0, 0, 97}};
    for (int i = 0; i < sizeof(sets) / sizeof(sets[0]); i++)
    {
        Exact(sets[i], 4);
        Drawn(sets[i], 4);
    }
    int getups[] = {20, 30, 25, 15, 10};
    Exact(getups, 5);
    Drawn(getups, 5);
    for (int n = 0; n < 2000; n++)
    {
        int any[8], num = 1 + rand() % 8;
        for (int i = 0; i < num; i++)
            any[i] = (rand() % 3 == 0) ? 0 : rand() % 101;
        Exact(any, num);
    }
    Seen();
    Moved();
    Limits();
    Check((Techs_Side(-5, 5) == 1) && (Techs_Side(5, -5) == -1), "toward is where the other one stands");
    printf("%d checks, %d wrong\n", checks, fails);
    return fails != 0;
}
