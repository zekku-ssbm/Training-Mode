// What a try is in Attack On Shield (patch/tmdata/source/routine_shield.h), on a PC:
// gcc -std=gnu99 -Wall -o t shield_test.c && ./t
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../patch/tmdata/source/routine_shield.h"

static int fails, checks;

// A round, a letter a frame. S shield, T shieldstun, H stun and your fighter in its hit's freeze, A they answer,
// X with a hitbox out, Y you hit them, O gone; g and h: you are grabbed, hit (t: both were hit)
static void Case(const char *name, const char *round, const char *ends)
{
    ShieldTry try;
    char got[64];
    int num = 0;
    memset(&try, 0, sizeof(try));
    for (int i = 0; round[i]; i++)
    {
        char c = round[i];
        int they = (c == 'S') ? SHIELDTHEY_UP : ((c == 'T') || (c == 'H')) ? SHIELDTHEY_STUN
                 : ((c == 'Y') || (c == 't')) ? SHIELDTHEY_HIT : (c == 'O') ? SHIELDTHEY_GONE : SHIELDTHEY_ANSWER;
        int end = Shield_Step(&try, they, c == 'H', (c == 'X') || (c == 'g') || (c == 'h'), c == 'g', (c == 'h') || (c == 't'));
        if (end != SHIELDEND_NONE)
            got[num++] = "-GHYS."[end];
    }
    got[num] = 0;
    checks++;
    if (strcmp(got, ends) != 0)
    {
        fails++;
        printf("%s: %s gives \"%s\", not \"%s\"\n", name, round, got, ends);
    }
}

// Any rounds, said a second way: cut at the hits, each piece judged as a whole
static void Any(int num)
{
    srand(5);
    for (int n = 0; n < num; n++)
    {
        char round[600], ends[64];
        int at = 0, e = 0, is_on = 0;
        for (int i = rand() % 4; i > 0; i--)
            round[at++] = 'S';
        for (int hits = 1 + rand() % 6; hits > 0; hits--)
        {
            int is_shot = (rand() % 4 == 0);
            for (int i = 1 + rand() % 4; i > 0; i--)
                round[at++] = is_shot ? 'T' : 'H';
            is_on |= (is_shot == 0);
            for (int i = rand() % 6; i > 0; i--)
                round[at++] = 'T';
            if (rand() % 5 == 0)
                continue; // hit again before it was over
            int held = rand() % 3;
            for (int i = held; i > 0; i--)
                round[at++] = 'S';
            int is_attack = rand() % 3, how = rand() % 6;
            for (int i = 1 + rand() % 5; i > 0; i--)
                round[at++] = 'A';
            if (is_attack)
                round[at++] = 'X';
            char last = (how == 0) ? 'g' : (how == 1) ? 'h' : (how == 2) ? 'Y' : (how == 3) ? 't' : 0;
            if (last)
                round[at++] = last;
            char end = (how == 0) ? 'G' : ((how == 1) || (how == 3)) ? 'H' : (how == 2) ? 'Y' : is_attack ? 'S' : '.';
            for (int i = (rand() % 3) ? 1 + rand() % 20 : 0; i > 0; i--)
                round[at++] = 'S';
            if (last && (round[at - 1] != 'S'))
                round[at++] = 'S';
            if (is_on)
                ends[e++] = end;
            is_on = 0;
        }
        // (one still open: they answer nothing)
        for (int i = 0; i < SHIELD_QUIET; i++)
            round[at++] = 'S';
        if (is_on)
            ends[e++] = '.';
        round[at] = ends[e] = 0;
        Case("any", round, ends);
        if (fails > 5)
            return;
    }
}

int main()
{
    Case("grabbed", "SSHHTTAAg", "G");
    Case("hit", "SSHHTTAAh", "H");
    Case("both hit", "SSHHTTAAt", "H");
    Case("safe", "SSHHTTAAXXAAS", "S");
    Case("back in the shield at once", "SSHHTTAXSSHHTTAXS", "SS");
    Case("and hit on that very frame", "SSHHTTAXHHTTAAg", "SG");
    Case("your hit beats it", "SSHHTTAAY", "Y");
    Case("poked", "SSHHTTY", "Y");
    Case("spotdodge", "SSHHTTAAAAS", ".");
    Case("spotdodge, caught", "SSHHTTAAAY", "Y");
    Case("two hits, one try", "SHHTTHHTTAXS", "S");
    Case("a grab first", "SSSY", "");
    Case("a shot alone", "SSTTTTAXS", "");
    Case("a shot in a try", "SHHTTTTTAXS", "S");
    Case("hit with no try", "SSSh", "");
    Case("they fell", "SHHTTAO", ".");
    Case("nothing", "SSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSS", "");
    Case("no answer", "HTSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSS", ".");
    Any(200000);
    printf("%d checks, %d failed\n", checks, fails);
    return fails != 0;
}
