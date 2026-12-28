// The rules of cues.c, without a call into the game: what a frame of a fighter means. Plain C, so that it also builds
// and is tried on a PC (zekku/test/cues_test.c).

#ifndef CUES_LOGIC_H
#define CUES_LOGIC_H

enum CueAct
{
    CUE_UNKNOWN, // a fighter's own move, an item, dead: nothing is said of it
    CUE_LOCKED,  // no action of yours comes out
    CUE_FREE,
};

enum CueTint
{
    CUETINT_NONE,
    CUETINT_LOCKED, // can't act
    CUETINT_NOW,    // can act, on time
    CUETINT_LATE,   // could have acted by now
    CUETINT_INTANG, // can't be hit
};

#define CUE_LATE_MOST 30 // frames past the time to act that are still told

typedef struct CueFrame // a fighter, as a frame ends
{
    int state;       // Melee's action state
    int in_air;      //
    int in_hitstun;  //
    int is_open;     // the move may be cut short from here on
    int is_landed;   // a plain landing's lag is over
    int is_intang;   // neither its move nor the ledge lets it be hit
    int is_falling;  // vertical speed under 0
    int can_fastfall; // frames a fastfall was possible in this action state, 0 is not yet
} CueFrame;

typedef struct CueMemory
{
    int was;         // CueAct a frame ago
    int since;       // frames since he could act and did not, 0 is none
    int freed_in;    // the action state that began in
    int fell;        // this fall had its sound
    int hop;         // 1 full, 2 short: the jump squat's, while it lasts
} CueMemory;

typedef struct CueSays
{
    int can_act;      // this is the first frame to act on
    int can_fastfall; // this is the first frame to fastfall on
    int hop;          // a jump left the ground: 1 full, 2 short
    int tint;         // CueTint
} CueSays;

static int Cue_IsIn(int state, int from, int to)
{
    return (state >= from) && (state <= to);
}

int Cue_Act(CueFrame *f)
{
    int s = f->state;
    if (Cue_IsIn(s, 0x0E, 0x22)) // standing, walking, dashing, running, jumps and falls
        return CUE_FREE;
    if (Cue_IsIn(s, 0x23, 0x25)) // helpless
        return CUE_LOCKED;
    if (Cue_IsIn(s, 0x26, 0x29)) // tumbling, crouching
        return CUE_FREE;
    if (s == 0x2A) // a plain landing
        return f->is_landed ? CUE_FREE : CUE_LOCKED;
    if (s == 0x2B) // out of an airdodge or helpless
        return CUE_LOCKED;
    if (Cue_IsIn(s, 0x2C, 0x45)) // attacks
        return f->is_open ? CUE_FREE : CUE_LOCKED;
    if (Cue_IsIn(s, 0x46, 0x4A)) // landings of aerials
        return CUE_LOCKED;
    if (Cue_IsIn(s, 0x4B, 0x5B)) // hit
        return f->in_hitstun ? CUE_LOCKED : CUE_FREE;
    if ((s == 0xB2) || (s == 0xB3)) // shield
        return CUE_FREE;
    if (s == 0xB5) // a hit on it
        return CUE_LOCKED;
    if ((s == 0xB8) || (s == 0xC0)) // lying there
        return CUE_FREE;
    if (Cue_IsIn(s, 0xB7, 0xD7)) // down, getups, techs, a broken shield, grabbing
        return CUE_LOCKED;
    if (s == 0xD8) // holding
        return CUE_FREE;
    if (Cue_IsIn(s, 0xD9, 0xF3)) // pummel, throws, held, rolls, dodges, clanks, thrown
        return CUE_LOCKED;
    if (Cue_IsIn(s, 0xF4, 0xF6)) // through a platform, teetering
        return CUE_FREE;
    if (s == 0xFC) // catching the ledge
        return CUE_LOCKED;
    if (s == 0xFD) // on it
        return CUE_FREE;
    if (Cue_IsIn(s, 0xFE, 0x109)) // off it, taunts
        return CUE_LOCKED;
    return CUE_UNKNOWN;
}

// Still where the wait to act began: nothing was done with it. (An attack that may be cut short runs out into standing)
int Cue_IsIdle(CueFrame *f, CueMemory *m)
{
    int s = f->state;
    return (s == m->freed_in) || (s == 0x0E) || (s == 0x2A) || Cue_IsIn(s, 0x1D, 0x22);
}

// The next frame of a fighter. on_time: frames to act in that are not late yet
void Cue_Step(CueMemory *m, CueFrame *f, int on_time, CueSays *says)
{
    int act = Cue_Act(f);
    says->can_act = (act == CUE_FREE) && (m->was == CUE_LOCKED);
    if (says->can_act)
    {
        m->since = 1;
        m->freed_in = f->state;
    }
    else if ((act != CUE_FREE) || (m->since == 0) || (Cue_IsIdle(f, m) == 0))
        m->since = 0;
    else
        m->since++;
    m->was = act;

    // one sound a fall: another action in the middle of it starts the game's own count again
    if ((f->in_air == 0) || (f->is_falling == 0))
        m->fell = 0;
    says->can_fastfall = (m->fell == 0) && f->in_air && f->is_falling && (f->can_fastfall > 0);
    if (says->can_fastfall)
        m->fell = 1;

    int is_hanging = (f->state == 0xFD);
    if (f->is_intang)
        says->tint = ((m->since > 0) && (f->in_air == 0) && (is_hanging == 0)) ? CUETINT_NOW : CUETINT_INTANG;
    else if (act == CUE_LOCKED)
        says->tint = CUETINT_LOCKED;
    else if ((m->since == 0) || is_hanging || (m->since > on_time + CUE_LATE_MOST))
        says->tint = CUETINT_NONE;
    else
        says->tint = (m->since <= on_time) ? CUETINT_NOW : CUETINT_LATE;

    return;
}

// The jump squat says which jump it will be until its last frame. is_short: let go of so far
void Cue_StepHop(CueMemory *m, int state, int came_from, int came_from2, int is_short, CueSays *says)
{
    says->hop = 0;
    if (state == 0x18)
    {
        m->hop = is_short ? 2 : 1;
        return;
    }
    // (an airdodge or attack on the first frame in the air has the jump behind it)
    int is_jump = (state == 0x19) || (state == 0x1A) ||
                  (((came_from == 0x19) || (came_from == 0x1A)) && (came_from2 == 0x18));
    if ((m->hop != 0) && is_jump)
        says->hop = m->hop;
    m->hop = 0;
    return;
}

#endif
