// The rules of Combo Training: when a combo begins and ends, what it counts for, which percent range answers, what
// their DI is, when a move knocks down. Nothing here calls the game or keeps anything of its own, so the same file is
// compiled on a PC for its tests (zekku/tests). sin, cos and the like come from whoever includes it.

////////////////
// The combo  //
////////////////

#define COMBO_CONTROL_FRAMES 45 // Slippi's: a punish is over once they were in control and this many frames went by
#define COMBO_FREE_FRAMES 240   // not touched for this long, wherever they are
#define COMBO_ACTED_FRAMES 30   // their action came out this many frames ago: the event's own rule since its first version

enum ComboRule // when is it over
{
    COMBORULE_ACTED,  // the original's
    COMBORULE_PUNISH, // Slippi's
    COMBORULE_TRUE,   // the frame they could act
};

enum ComboState
{
    COMBO_READY,
    COMBO_ON,
    COMBO_OVER,
};
enum ComboOut // how a combo ended
{
    COMBO_NOT,
    COMBO_VOID,    // nothing to count: a stock lost before it began, a grab they got out of
    COMBO_KO,      //
    COMBO_FELL,    // you
    COMBO_HITBACK, // they hit you and were not hit themselves
    COMBO_ESCAPED, // out, by what they did
    COMBO_DROPPED, // out, and they had done nothing yet
};
enum ComboHit
{
    COMBOHIT_NONE,
    COMBOHIT_MOVE, // a new move
    COMBOHIT_MORE, // the same one again, or a pummel
};
typedef struct ComboSeen // a frame
{
    int is_dead;
    int is_me_dead;
    int is_stunned; // hit, in tumble, held or thrown
    int is_control; // on the ground and free, Slippi's states
    int is_able;    // they could act
    int is_acted;   // their escape has begun
    int is_me_hit;  // they hit you on this frame
    int hit;        // ComboHit
    float percent;
} ComboSeen;
typedef struct Combo
{
    int state;
    int hits;
    int control; // frames since they were in control again
    int free;    // frames since they were last stunned
    int acted;   // frames since their action came out
    int is_hitback; // they hit you since they were last stunned
    float from; // their percent before it
    float percent;
} Combo;

void Combo_Begin(Combo *combo, float percent)
{
    combo->state = COMBO_READY;
    combo->hits = 0;
    combo->control = 0;
    combo->free = 0;
    combo->acted = 0;
    combo->is_hitback = 0;
    combo->from = percent;
    combo->percent = percent;
    return;
}

int Combo_End(Combo *combo, int out)
{
    combo->state = COMBO_OVER;
    if (out == COMBO_KO)
        return out;
    return (combo->hits == 0) ? COMBO_VOID : out;
}

// One frame. The first thing that is true decides. ComboOut, COMBO_NOT while nothing ended
int Combo_Step(Combo *combo, ComboSeen *seen, int rule)
{
    if (combo->state == COMBO_OVER)
        return COMBO_NOT;

    if (combo->state == COMBO_READY)
    {
        if (seen->is_dead || seen->is_me_dead)
        {
            combo->state = COMBO_OVER;
            return COMBO_VOID;
        }
        if (seen->is_stunned == 0)
        {
            combo->from = seen->percent;
            combo->percent = seen->percent;
            return COMBO_NOT;
        }
        combo->state = COMBO_ON;
    }

    if (seen->is_dead)
        return Combo_End(combo, COMBO_KO);
    combo->percent = seen->percent;
    if (seen->is_me_dead)
        return Combo_End(combo, COMBO_FELL);

    if (seen->is_stunned)
    {
        if (seen->hit == COMBOHIT_MOVE)
            combo->hits++;
        combo->control = 0;
        combo->free = 0;
        combo->acted = 0;
        combo->is_hitback = 0;
        return COMBO_NOT;
    }

    if (seen->is_acted || (combo->acted > 0))
        combo->acted++;
    if (seen->is_me_hit)
        combo->is_hitback = 1;

    int out = combo->is_hitback ? COMBO_HITBACK : (combo->acted > 0) ? COMBO_ESCAPED : COMBO_DROPPED;
    if (combo->is_hitback && (rule != COMBORULE_ACTED))
        return Combo_End(combo, out);
    if ((rule == COMBORULE_TRUE) && seen->is_able)
        return Combo_End(combo, out);
    if ((rule == COMBORULE_ACTED) && (combo->acted >= COMBO_ACTED_FRAMES))
        return Combo_End(combo, out);
    combo->free++;
    if (seen->is_control || (combo->control > 0))
        combo->control++;
    if (((rule == COMBORULE_PUNISH) && (combo->control > COMBO_CONTROL_FRAMES)) || (combo->free > COMBO_FREE_FRAMES))
        return Combo_End(combo, out);

    return COMBO_NOT;
}

// goal: how many hits, 0 is a KO
int Combo_IsRight(int out, int hits, int goal)
{
    return (out == COMBO_KO) || ((goal > 0) && (hits >= goal));
}

///////////////////
// What is next  //
///////////////////

enum ComboAfter
{
    COMBOAFTER_NEW,
    COMBOAFTER_SAME,
    COMBOAFTER_KEEP,
};
enum ComboNext
{
    COMBONEXT_NEW,  // a new round, a new setup
    COMBONEXT_SAME, // a new round, the same setup
    COMBONEXT_KEEP, // no new round
};
// is_lost: somebody lost a stock. done: how often in a row this setup was right, need: how often it has to be
int Combo_Next(int after, int out, int is_lost, int is_right, int *done, int need)
{
    if (after == COMBOAFTER_KEEP)
        return is_lost ? COMBONEXT_NEW : COMBONEXT_KEEP;
    if (after == COMBOAFTER_NEW)
        return COMBONEXT_NEW;
    if (out == COMBO_VOID)
        return COMBONEXT_SAME;

    *done = is_right ? (*done + 1) : 0;
    if (*done < need)
        return COMBONEXT_SAME;
    *done = 0;
    return COMBONEXT_NEW;
}

////////////////////
// Percent ranges //
////////////////////

#define COMBO_RANGES 3

// Which range a percent is in: 0, 1 or 2. num: how many there are. The borders may be the wrong way round
int Combo_Range(float percent, int num, int border1, int border2)
{
    int low = border1, high = border2;
    if (num < 3)
        high = low;
    else if (border2 < border1)
    {
        low = border2;
        high = border1;
    }
    if ((num < 2) || (percent < low))
        return 0;
    return ((num > 2) && (percent >= high)) ? 2 : 1;
}

#define COMBO_NO_END 1000
// The first and last percent of a range as the screen has them. 0: the range is empty
int Combo_RangeEnds(int range, int num, int border1, int border2, int *first, int *last)
{
    int low = border1, high = border2;
    if ((num > 2) && (border2 < border1))
    {
        low = border2;
        high = border1;
    }
    *first = (range == 0) ? 0 : (range == 1) ? low : high;
    *last = (range == num - 1) ? COMBO_NO_END : (range == 0) ? low - 1 : high - 1;
    return (range < num) && (*last >= *first);
}

///////////////
// Knockback //
///////////////

#define COMBO_KNOCKDOWN 80 // the knockback that takes them off their feet
#define COMBO_PERCENT_MOST 999

// A move's damage after it was the last n that hit
float Combo_Stale(float damage, int level)
{
    float less = 0;
    for (int i = 0; (i < level) && (i < 9); i++)
        less += 0.09f - (i * 0.01f);
    return damage * (1 - less);
}

typedef struct ComboMove
{
    float damage; // not staled
    int angle;
    int growth;
    int base;
    int set; // knockback that no percent changes, 0: none
} ComboMove;

// The game's own sum (doldecomp, ftColl_80079AB0). p: the percent before the hit without its fraction, and the damage
float Combo_KnockbackAt(ComboMove *move, float p, float weight)
{
    float w = weight * 0.01f;
    float d = (int)move->damage;
    if (move->set != 0)
    {
        p = 10;
        d = move->set;
    }
    float kb = (0.1f * p) + (0.05f * (d * p));
    kb = (2 - ((w * 2) / (1 + w))) * kb;
    return (0.01f * move->growth * ((1.4f * kb) + 18)) + move->base;
}

// percent: before the hit
float Combo_Knockback(ComboMove *move, float percent, int stale, float weight)
{
    return Combo_KnockbackAt(move, (int)percent + Combo_Stale(move->damage, stale), weight);
}

// The lowest percent before the hit from which it knocks down. -1: none
int Combo_KnockdownPercent(ComboMove *move, int stale, float weight)
{
    int low = 0, high = COMBO_PERCENT_MOST;
    if (Combo_Knockback(move, high, stale, weight) < COMBO_KNOCKDOWN)
        return -1;
    while (low < high)
    {
        int middle = (low + high) / 2;
        if (Combo_Knockback(move, middle, stale, weight) < COMBO_KNOCKDOWN)
            low = middle + 1;
        else
            high = middle;
    }
    return low;
}

//////////////
// Their DI //
//////////////

#define COMBO_SDI_REACH 6          // units a smash DI goes
#define COMBO_SLIDE_REACH 10       // how near an edge is near

enum ComboDI // the event's own, in its order, then the new one
{
    COMBODI_RANDOM,
    COMBODI_SURVIVAL,
    COMBODI_COMBO,
    COMBODI_SLIGHT,
    COMBODI_SLIGHTTOWARDS,
    COMBODI_DOWNAWAY,
    COMBODI_NONE,
    COMBODI_CENTER, // toward the stage's middle
};
typedef struct ComboStick
{
    float x;
    float y;
} ComboStick;

// The stick at a right angle to a launch, the way that carries them to side (1 right, -1 left). A flat launch has no
// such way: then up or down
ComboStick Combo_Across(float vel_x, float vel_y, float side, int is_flat_up, float much)
{
    ComboStick stick = {0, 0};
    float long2 = (vel_x * vel_x) + (vel_y * vel_y);
    if (long2 <= 0)
        return stick;
    float angle = atan2(vel_y, vel_x);
    float x = -sin(angle), y = cos(angle);
    int is_other;
    if ((x < 0.05f) && (x > -0.05f))
        is_other = (y > 0) != (is_flat_up != 0);
    else
        is_other = ((x * side) < 0);
    stick.x = (is_other ? -x : x) * much;
    stick.y = (is_other ? -y : y) * much;
    return stick;
}

// Can a smash DI put them on the ground? gap: how far down it is, below 0 is none there. tries: as many as they do
int Combo_IsGroundNear(float gap, int tries, int hitlag)
{
    if (tries > hitlag)
        tries = hitlag;
    return (gap >= 0) && (gap <= tries * COMBO_SDI_REACH);
}

// Is this a frame to smash DI on? The tries are spread over the hitlag. frame: from 0, the first of it
int Combo_IsSDIFrame(int frame, int tries, int hitlag)
{
    if ((tries <= 0) || (frame >= hitlag))
        return 0;
    if (tries >= hitlag)
        return 1;
    return ((frame + 1) * tries) / hitlag > (frame * tries) / hitlag;
}

/////////////////////////
// What Slippi goes by //
/////////////////////////

int Combo_IsStunned(int state)
{
    return ((state >= 0x4B) && (state <= 0x5B)) || (state == 0x26) || (state == 0xB9) || (state == 0xC1) ||
           ((state >= 0xDF) && (state <= 0xE8)) ||
           (((state >= 0x10A) && (state <= 0x130)) && (state != 0x125)) ||
           ((state >= 0x147) && (state <= 0x152));
}

int Combo_IsControl(int state)
{
    return ((state >= 0x0E) && (state <= 0x18)) || ((state >= 0x27) && (state <= 0x29)) ||
           ((state > 0x2C) && (state <= 0x40)) || (state == 0xD4);
}
