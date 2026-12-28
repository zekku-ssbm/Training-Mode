// Which attack comes next in Dash Dance. Plain C, tried on a PC (zekku/test/dashdance_test.c).

#ifndef DASHDANCE_PICK_H
#define DASHDANCE_PICK_H

enum DdAttack // as in the option "Attack"
{
    DD_FSMASH,
    DD_DSMASH,
    DD_FTILT,
    DD_UTILT,
    DD_DTILT,
    DD_JAB,
    DD_GRAB,
    DD_ATTACKS,
};

// Samus, Link and Young Link grab with a line that is no hitbox of theirs: how far it goes can't be read
int DashDance_Can(int kind, int attack)
{
    return (attack != DD_GRAB) || ((kind != 6) && (kind != 13) && (kind != 20));
}

// An attack's part of the whole: its chance, next to the others', which need not add up to 100. All 0 is as often each
int DashDance_Part(int *chances, int kind, int attack)
{
    int i;
    if (DashDance_Can(kind, attack) == 0)
        return 0;
    for (i = 0; i < DD_ATTACKS; i++)
    {
        if (DashDance_Can(kind, i) && (chances[i] > 0))
            return chances[attack];
    }
    return 1;
}

int DashDance_Whole(int *chances, int kind)
{
    int all = 0, i;
    for (i = 0; i < DD_ATTACKS; i++)
        all += DashDance_Part(chances, kind, i);
    return all;
}

// roll: from 0 to one under the whole
int DashDance_Choose(int *chances, int kind, int roll)
{
    int i;
    for (i = 0; i < DD_ATTACKS - 1; i++)
    {
        roll -= DashDance_Part(chances, kind, i);
        if (roll < 0)
            break;
    }
    return i;
}

#endif
