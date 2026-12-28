// What a fighter knocked to the ground does and how much of it is seen, as rules alone: no call of the game's in
// here, so they are tested on a PC (zekku/tests/techs_test.c).

#include "techs_frames.h"

//////////////
// Chances  //
//////////////

// Weights next to each other: 1, 1, 2 is as good as 25, 25, 50. With none set each comes as often.

static int Techs_Sum(const int *weights, int num)
{
    int all = 0;
    for (int i = 0; i < num; i++)
        all += (weights[i] > 0) ? weights[i] : 0;
    return all;
}
// How many different numbers a pick is made from
static int Techs_All(const int *weights, int num)
{
    int all = Techs_Sum(weights, num);
    return (all > 0) ? all : num;
}
// One of num. random: from 0 to Techs_All - 1
static int Techs_Pick(const int *weights, int num, int random)
{
    if (Techs_Sum(weights, num) == 0)
        return random;
    for (int i = 0; i < num; i++)
    {
        int weight = (weights[i] > 0) ? weights[i] : 0;
        if (random < weight)
            return i;
        random -= weight;
    }
    return 0;
}

// 1 or -1: the side the other one is on
static float Techs_Side(float x, float other)
{
    return (x <= other) ? 1 : -1;
}

///////////////////////
// How much is seen  //
///////////////////////

enum TechsHide
{
    TECHSHIDE_OFF,
    TECHSHIDE_ON,   // gone after the readable frame (and the extra ones)
    TECHSHIDE_ONE,  // the readable frame alone is seen
};
enum TechsGroup
{
    TECHSGROUP_NONE,
    TECHSGROUP_TECH,
    TECHSGROUP_UP,   // getting up from the back
    TECHSGROUP_DOWN, // and from the front
};

// The frame a fighter's techs (or getups) can all be told apart by. One for the group: were it another frame for
// each, the frame it goes on would tell which it is
static int Techs_Readable(int kind, int group)
{
    int most = 0;
    if ((kind < 0) || (kind >= TECHS_FIGHTERS) || (group == TECHSGROUP_NONE))
        return 0;
    if (group == TECHSGROUP_TECH)
        return techs_frames[kind].all;
    for (int i = 0; i < 4; i++)
        most = (techs_frames[kind].up[group - TECHSGROUP_UP][i] > most) ? techs_frames[kind].up[group - TECHSGROUP_UP][i] : most;
    return most;
}
// This one option's own
static int Techs_ReadableOne(int kind, int group, int option)
{
    if ((kind < 0) || (kind >= TECHS_FIGHTERS) || (group == TECHSGROUP_NONE))
        return 0;
    return (group == TECHSGROUP_TECH) ? techs_frames[kind].tech[option] : techs_frames[kind].up[group - TECHSGROUP_UP][option];
}

// Is it unseen on this frame (from 1) of a tech or getup? is_safe: nothing can hit it now
static int Techs_IsUnseen(int hide, int extra, int readable, int frame, int is_safe)
{
    if (hide == TECHSHIDE_OFF)
        return 0;
    if (hide == TECHSHIDE_ONE)
        return (frame < readable) || ((frame > readable) && is_safe);
    return (frame > readable + extra) && is_safe;
}

////////////////////////////
// When the player moved  //
////////////////////////////

#define TECHS_REACTION 8 // sooner after it than anybody reacts: a guess

typedef struct TechsMove
{
    int held;  // what was held as the tech began
    int moved; // the frame that changed on, 0 for not yet
} TechsMove;

static void Techs_Moves(TechsMove *move, int frame, int held)
{
    if (frame <= 1)
    {
        move->held = held;
        move->moved = 0;
    }
    else if ((move->moved == 0) && (held != move->held))
        move->moved = frame;
}
// Frames from the readable one to the player's move, 0 when it says nothing: he moved before he could tell, or not at all
static int Techs_Reaction(TechsMove *move, int readable)
{
    int later = move->moved - readable;
    return ((move->moved != 0) && (later >= TECHS_REACTION)) ? later : 0;
}

////////////////////////
// The game's limits  //
////////////////////////

// A press for a tech counts for 20 frames. Another one within 40 frames of it counts for nothing.
#define TECHS_LOCKOUT 40
#define TECHS_LIE 30  // frames they lie still at most (the game itself gets a fighter up after 220)
#define TECHS_SAFE 20 // frames nothing can hit a tech, the same for every fighter: the last one of them

typedef struct TechsLimit
{
    int until; // no tech before this frame
} TechsLimit;

// They teched: the press for it blocks the next. lockout: how much of that the player wants, 0 to 40
static void Techs_LimitAfterTech(TechsLimit *limit, int now, int lockout)
{
    if (limit->until < now + lockout)
        limit->until = now + lockout;
}
// They were hit out of the fall with the press for the landing just made
static void Techs_LimitEarlyPress(TechsLimit *limit, int now)
{
    limit->until = now + TECHS_LOCKOUT;
}
static int Techs_CanTech(TechsLimit *limit, int now)
{
    return now >= limit->until;
}
