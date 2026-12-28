// The picking of patch/events/drills/source/dashdance_pick.h, tried on a PC:
//   gcc -Wall -o dashdance_test zekku/test/dashdance_test.c && ./dashdance_test
#include <stdio.h>
#include "../../patch/events/drills/source/dashdance_pick.h"

static int bad, done;

// Every roll of the whole: each attack comes exactly as often as its chance, whatever the others are
static void Exactly(int *chances, int kind)
{
    int want[DD_ATTACKS], got[DD_ATTACKS] = {0}, all = 0;
    for (int i = 0; i < DD_ATTACKS; i++)
        all += want[i] = DashDance_Can(kind, i) ? chances[i] : 0;
    if (all == 0)
        for (int i = 0; i < DD_ATTACKS; i++)
            all += want[i] = DashDance_Can(kind, i);
    done++;
    if (DashDance_Whole(chances, kind) != all)
        bad++, printf("kind %d: the whole is %d, not %d\n", kind, DashDance_Whole(chances, kind), all);
    for (int roll = 0; roll < all; roll++)
    {
        int a = DashDance_Choose(chances, kind, roll);
        done++;
        if ((a < 0) || (a >= DD_ATTACKS))
        {
            bad++, printf("kind %d roll %d: attack %d\n", kind, roll, a);
            return;
        }
        got[a]++;
    }
    for (int i = 0; i < DD_ATTACKS; i++)
        if (got[i] != want[i])
            bad++, printf("kind %d attack %d came %d times of %d, not %d\n", kind, i, got[i], all, want[i]);
}

int main()
{
    int kinds[] = {1, 6, 13, 18, 20, 22};
    for (int k = 0; k < 6; k++)
    {
        Exactly((int[DD_ATTACKS]){25, 25, 25, 25, 25, 25, 25}, kinds[k]);
        Exactly((int[DD_ATTACKS]){0, 0, 0, 0, 0, 0, 0}, kinds[k]);
        Exactly((int[DD_ATTACKS]){0, 0, 100, 0, 0, 0, 0}, kinds[k]);
        Exactly((int[DD_ATTACKS]){0, 0, 0, 0, 0, 0, 100}, kinds[k]); // (only grabs, for one who can't: any of the rest)
        Exactly((int[DD_ATTACKS]){1, 0, 0, 0, 0, 0, 100}, kinds[k]);
        Exactly((int[DD_ATTACKS]){100, 100, 100, 100, 100, 100, 100}, kinds[k]);
    }
    unsigned r = 7;
    for (int n = 0; n < 2000; n++)
    {
        int chances[DD_ATTACKS];
        for (int i = 0; i < DD_ATTACKS; i++)
        {
            r = r * 1103515245u + 12345u;
            chances[i] = (r >> 16) % 3 ? (r >> 18) % 101 : 0;
        }
        Exactly(chances, kinds[n % 6]);
    }
    printf("%d checks, %d wrong\n", done, bad);
    return bad != 0;
}
