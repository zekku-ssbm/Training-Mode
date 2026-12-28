// The rules of patch/tmdata/source/cues_logic.h, tried on a PC:
//   gcc -Wall -o cues_test zekku/test/cues_test.c && ./cues_test
#include <stdio.h>
#include <string.h>
#include "../../patch/tmdata/source/cues_logic.h"

static int bad, done;
#define IS(got, want)                                                                 \
    do                                                                                \
    {                                                                                 \
        int g_ = (got), w_ = (want);                                                  \
        done++;                                                                       \
        if (g_ != w_)                                                                 \
            bad++, printf("line %d: %s is %d, not %d\n", __LINE__, #got, g_, w_);     \
    } while (0)

enum
{
    WAIT = 0x0E,
    DASH = 0x14,
    KNEEBEND = 0x18,
    JUMPF = 0x19,
    JUMPAIR = 0x1B,
    FALL = 0x1D,
    TUMBLE = 0x26,
    LANDING = 0x2A,
    AIRDODGE_LAND = 0x2B,
    JAB = 0x2C,
    UPSMASH = 0x3F,
    NAIR = 0x41,
    NAIR_LAND = 0x46,
    HIT = 0x4B,
    HIT_FLY = 0x58,
    SHIELD = 0xB3,
    SHIELD_HIT = 0xB5,
    GRAB = 0xD4,
    ROLL = 0xE9,
    AIRDODGE = 0xEC,
    CATCH_LEDGE = 0xFC,
    HANG = 0xFD,
    OWN = 341,
};

static CueMemory m;
static CueSays s;

static CueFrame F(int state)
{
    CueFrame f;
    memset(&f, 0, sizeof f);
    f.state = state;
    return f;
}
static void Step(CueFrame f, int on_time) { Cue_Step(&m, &f, on_time, &s); }
static void Clear() { memset(&m, 0, sizeof m); }

static void Landing()
{
    // nair, its landing, standing: one sound, on the first frame of standing; three green, then yellow, then nothing
    Clear();
    CueFrame f = F(NAIR);
    f.in_air = 1;
    Step(f, 3);
    IS(s.can_act, 0);
    IS(s.tint, CUETINT_LOCKED);
    for (int i = 0; i < 7; i++)
    {
        Step(F(NAIR_LAND), 3);
        IS(s.can_act, 0);
        IS(s.tint, CUETINT_LOCKED);
    }
    for (int i = 1; i <= 40; i++)
    {
        Step(F(WAIT), 3);
        IS(s.can_act, i == 1);
        IS(s.tint, (i <= 3) ? CUETINT_NOW : (i <= 3 + CUE_LATE_MOST) ? CUETINT_LATE : CUETINT_NONE);
    }
    // acted at once: no color after it, and none when he stands again
    Clear();
    Step(F(NAIR_LAND), 3);
    Step(F(WAIT), 3);
    IS(s.tint, CUETINT_NOW);
    Step(F(DASH), 3);
    IS(s.tint, CUETINT_NONE);
    Step(F(WAIT), 3);
    IS(s.tint, CUETINT_NONE);
    IS(s.can_act, 0);
    // acted on the very frame: the lag ends in a dash
    Clear();
    Step(F(NAIR_LAND), 3);
    Step(F(DASH), 3);
    IS(s.can_act, 1);
    // a plain landing is over inside its own action state
    Clear();
    for (int i = 1; i <= 8; i++)
    {
        f = F(LANDING);
        f.is_landed = (i >= 4);
        Step(f, 3);
        IS(s.can_act, i == 4);
    }
    Step(F(WAIT), 3);
    IS(s.can_act, 0);
    IS(s.tint, CUETINT_LATE);
}

static void Attack()
{
    // an attack that may be cut short: the sound is there, not at its end
    Clear();
    for (int i = 1; i <= 20; i++)
    {
        CueFrame f = F(JAB);
        f.is_open = (i >= 15);
        Step(f, 3);
        IS(s.can_act, i == 15);
    }
    Step(F(WAIT), 3);
    IS(s.can_act, 0);
}

static void Hitstun()
{
    Clear();
    CueFrame f = F(HIT_FLY);
    f.in_air = f.in_hitstun = 1;
    for (int i = 0; i < 30; i++)
    {
        Step(f, 3);
        IS(s.can_act, 0);
        IS(s.tint, CUETINT_LOCKED);
    }
    f.state = TUMBLE;
    f.in_hitstun = 0;
    Step(f, 3);
    IS(s.can_act, 1);
    Step(f, 3);
    IS(s.can_act, 0);
    // on the ground: the same action goes on
    Clear();
    f = F(HIT);
    f.in_hitstun = 1;
    Step(f, 3);
    f.in_hitstun = 0;
    Step(f, 3);
    IS(s.can_act, 1);
    // hit again before he could act
    Clear();
    f.in_hitstun = 1;
    Step(f, 3);
    Step(f, 3);
    IS(s.can_act, 0);
    // a hit on the shield
    Clear();
    Step(F(SHIELD), 3);
    Step(F(SHIELD_HIT), 3);
    IS(s.tint, CUETINT_LOCKED);
    Step(F(SHIELD), 3);
    IS(s.can_act, 1);
}

static void Own()
{
    // a fighter's own move is not known: no color, and its end is not told
    Clear();
    Step(F(NAIR_LAND), 3);
    Step(F(OWN), 3);
    IS(s.tint, CUETINT_NONE);
    Step(F(WAIT), 3);
    IS(s.can_act, 0);
}

static void Fastfall()
{
    Clear();
    CueFrame f = F(JUMPF);
    f.in_air = 1;
    int sounds = 0;
    for (int i = 0; i < 20; i++)
    {
        Step(f, 3);
        sounds += s.can_fastfall;
    }
    IS(sounds, 0);
    f.is_falling = 1; // down as this frame ends: the next one can fastfall
    Step(f, 3);
    IS(s.can_fastfall, 0);
    f.can_fastfall = 1;
    Step(f, 3);
    IS(s.can_fastfall, 1);
    f.can_fastfall = 2;
    Step(f, 3);
    IS(s.can_fastfall, 0);
    // an aerial in the same fall: the game counts from 0 again, the sound does not come again
    f.state = NAIR;
    f.can_fastfall = 0;
    Step(f, 3);
    f.can_fastfall = 1;
    Step(f, 3);
    IS(s.can_fastfall, 0);
    // up again with the double jump, and down
    f.state = JUMPAIR;
    f.is_falling = 0;
    f.can_fastfall = 0;
    Step(f, 3);
    f.is_falling = 1;
    f.can_fastfall = 1;
    Step(f, 3);
    IS(s.can_fastfall, 1);
    // on the ground a count that is left over says nothing
    f = F(WAIT);
    f.is_falling = 1;
    f.can_fastfall = 9;
    Step(f, 3);
    IS(s.can_fastfall, 0);
}

static void Ledge()
{
    // a ledgedash with time left: blue all along, green once he stands, yellow once he can be hit
    Clear();
    CueFrame f = F(CATCH_LEDGE);
    f.is_intang = f.in_air = 1;
    Step(f, 0);
    IS(s.tint, CUETINT_INTANG);
    f.state = HANG;
    Step(f, 0);
    IS(s.tint, CUETINT_INTANG);
    f.state = FALL;
    Step(f, 0);
    f.state = AIRDODGE;
    Step(f, 0);
    IS(s.tint, CUETINT_INTANG);
    f.state = AIRDODGE_LAND;
    f.in_air = 0;
    Step(f, 0);
    IS(s.tint, CUETINT_INTANG);
    f.state = WAIT;
    Step(f, 0);
    IS(s.tint, CUETINT_NOW);
    f.is_intang = 0;
    Step(f, 0);
    IS(s.tint, CUETINT_LATE);
    // too slow: red in the lag, never green
    Clear();
    Step(F(AIRDODGE_LAND), 0);
    IS(s.tint, CUETINT_LOCKED);
    Step(F(WAIT), 0);
    IS(s.tint, CUETINT_LATE);
    // hanging on after it ran out: nothing
    Clear();
    Step(F(CATCH_LEDGE), 0);
    Step(F(HANG), 0);
    IS(s.tint, CUETINT_NONE);
    // a roll can't be hit
    f = F(ROLL);
    f.is_intang = 1;
    Step(f, 3);
    IS(s.tint, CUETINT_INTANG);
}

static void Hops()
{
    for (int is_short = 0; is_short < 2; is_short++)
        for (int back = 0; back < 2; back++)
            for (int at_once = 0; at_once < 2; at_once++)
            {
                Clear();
                for (int i = 0; i < 3; i++)
                {
                    // (let go of on the last frame of the squat still counts)
                    Cue_StepHop(&m, KNEEBEND, WAIT, WAIT, is_short && (i == 2), &s);
                    IS(s.hop, 0);
                }
                if (at_once)
                    Cue_StepHop(&m, AIRDODGE, JUMPF + back, KNEEBEND, 0, &s);
                else
                    Cue_StepHop(&m, JUMPF + back, KNEEBEND, WAIT, 0, &s);
                IS(s.hop, 1 + is_short);
                Cue_StepHop(&m, JUMPF + back, KNEEBEND, WAIT, 0, &s);
                IS(s.hop, 0);
            }
    // out of the squat with an up smash, a grab, an up special or a hit: no jump
    int others[] = {UPSMASH, GRAB, OWN, HIT};
    for (int i = 0; i < 4; i++)
    {
        Clear();
        Cue_StepHop(&m, KNEEBEND, WAIT, WAIT, 1, &s);
        Cue_StepHop(&m, others[i], KNEEBEND, WAIT, 1, &s);
        IS(s.hop, 0);
        Cue_StepHop(&m, JUMPF, others[i], KNEEBEND, 0, &s);
        IS(s.hop, 0);
    }
}

static unsigned Pick(unsigned n)
{
    static unsigned r = 1;
    r = r * 1103515245u + 12345u;
    return (r >> 16) % n;
}

// Any order of states: a sound to act only out of a lock, a fastfall's once between two rises, red only where locked
static void Any()
{
    Clear();
    int locked = 0, risen = 1;
    for (int i = 0; i < 200000; i++)
    {
        CueFrame f = F(Pick(380));
        f.in_air = Pick(2);
        f.in_hitstun = Pick(2);
        f.is_open = Pick(2);
        f.is_landed = Pick(2);
        f.is_intang = Pick(4) == 0;
        f.is_falling = Pick(4) != 0;
        f.can_fastfall = Pick(3);
        if ((f.in_air == 0) || (f.is_falling == 0))
            risen = 1;
        Step(f, 3);
        int act = Cue_Act(&f);
        IS(s.can_act, (act == CUE_FREE) && locked);
        IS(s.can_fastfall, risen && f.in_air && f.is_falling && (f.can_fastfall > 0));
        IS(s.tint == CUETINT_LOCKED, (act == CUE_LOCKED) && (f.is_intang == 0));
        if (s.tint == CUETINT_INTANG)
            IS(f.is_intang, 1);
        locked = (act == CUE_LOCKED);
        if (s.can_fastfall)
            risen = 0;
    }
}

int main()
{
    Landing();
    Attack();
    Hitstun();
    Own();
    Fastfall();
    Ledge();
    Hops();
    Any();
    printf("%d checks, %d wrong\n", done, bad);
    return bad != 0;
}
