// Dash Dance: the opponent stands still and swings when you come into the reach of their attack. Be out of it as the
// attack comes and back in before they are free, on your feet. Nothing marks the reach: it is the attack's own.

#include "drill.c"
#include "dashdance_pick.h"

#define DD_CUE_MIN 10     // frames from coming in to the swing: they have to see you come
#define DD_CUE_MORE 12    //
#define DD_START 55       // you start this far away
#define DD_REACH 24       // their reach until it was seen once
#define DD_OUT 4          // this much past it is outside
#define DD_LONGEST 200    // frames a swing may take

static char *DdOptions_Attack[] = {"Forward Smash", "Down Smash", "Forward Tilt", "Up Tilt", "Down Tilt", "Jab", "Grab", "Random"};
#define DD_RANDOM DD_ATTACKS
enum DdOption
{
    DDOPT_ATTACK,
    DDOPT_CHANCES,
    DDOPT_WITHIN,
};
#define DD_CHANCE(title) DRILL_OPTION_INT(title, "Chance, next to the others.", 100, 25, "%d%%")
static EventOption DdOptions_Chances[] = { // in DdAttack's order
    DD_CHANCE("Forward Smash"),
    DD_CHANCE("Down Smash"),
    DD_CHANCE("Forward Tilt"),
    DD_CHANCE("Up Tilt"),
    DD_CHANCE("Down Tilt"),
    DD_CHANCE("Jab"),
    DD_CHANCE("Grab"),
};
static EventMenu DdMenu_Chances = {
    .name = "Random Attacks",
    .option_num = sizeof(DdOptions_Chances) / sizeof(EventOption),
    .options = &DdOptions_Chances,
};
static EventOption DdOptions_Main[] = {
    DRILL_OPTION("Attack", "Theirs.", DdOptions_Attack, 0),
    {.option_kind = OPTKIND_MENU, .menu = &DdMenu_Chances, .option_name = "Random Attacks", .desc = "What comes when Attack is Random."},
    DRILL_OPTION_INT("Back Within", "How near them is back in.", 40, 20, "%d"),
    DRILL_OPTIONS_END("Dash in so they swing, be out of reach as it comes,\nand back in before they can move.\nLeft: frames you had to punish.\nD-Pad Left: back to the start.")
};
static EventMenu DdMenu_Main = {
    .name = "Dash Dance",
    .option_num = sizeof(DdOptions_Main) / sizeof(EventOption),
    .options = &DdOptions_Main,
};

enum DdState
{
    DD_IN,     // you have to be outside first
    DD_OUTSIDE, // come in
    DD_CUED,   // you came in: they swing soon
    DD_SWING,  //
};
static int dd_state;
static int dd_cue;       // frames until they swing
static int dd_attack;    // DdOptions_Attack, this swing's
static int dd_frame;     // of the swing
static int dd_began;     // the game has them in the attack
static int dd_back;      // the frame you were back in, 0 is not yet
static int dd_struck;    // their hitbox was out
static char *dd_wrong;   // why this one cannot be right any more
static float dd_reach[DD_ATTACKS]; // of each attack, as far as it was seen

void DashDance_Start()
{
    float dir = (HSD_Randi(2) == 0) ? 1 : -1;
    Drill_Place(CPU, drill.middle.X, 0, -dir);
    Drill_Place(HMN, Drill_KeepOnFloor(drill.middle.X - (dir * DD_START), 8), 0, dir);
    dd_state = DD_IN;
    return;
}

void DashDance_Pick()
{
    int kind = Drill_Get(CPU)->kind;
    dd_attack = DdOptions_Main[DDOPT_ATTACK].option_val;
    if ((dd_attack == DD_RANDOM) || (DashDance_Can(kind, dd_attack) == 0))
    {
        int chances[DD_ATTACKS];
        for (int i = 0; i < DD_ATTACKS; i++)
            chances[i] = DdOptions_Chances[i].option_val;
        dd_attack = DashDance_Choose(chances, kind, HSD_Randi(DashDance_Whole(chances, kind)));
    }
    return;
}

float DashDance_Reach()
{
    return (dd_reach[dd_attack] > 0) ? dd_reach[dd_attack] : DD_REACH;
}

int DashDance_IsStanding(FighterData *data)
{
    return (data->phys.air_state == 0) && (data->state >= ASID_WAIT) && (data->state <= ASID_TURN);
}

void DashDance_Press(FighterData *cpu_data, float toward)
{
    switch (dd_attack)
    {
    case DD_FSMASH:
        cpu_data->cpu.cstickX = 127 * toward;
        return;
    case DD_DSMASH:
        cpu_data->cpu.cstickY = -127;
        return;
    case DD_GRAB:
        cpu_data->cpu.held = PAD_TRIGGER_Z;
        return;
    case DD_FTILT:
        cpu_data->cpu.lstickX = 50 * toward;
        break;
    case DD_UTILT:
        cpu_data->cpu.lstickY = 40;
        break;
    case DD_DTILT:
        cpu_data->cpu.lstickY = -40;
        break;
    }
    cpu_data->cpu.held = PAD_BUTTON_A;
    return;
}

// The attack's hitboxes this frame: how far from them do they go?
void DashDance_See(FighterData *cpu_data)
{
    for (int i = 0; i < 4; i++)
    {
        ftHit *hit = &cpu_data->hitbox[i];
        if (hit->active == 0)
            continue;
        dd_struck = 1;
        float reach = Drill_Abs(hit->pos.X - cpu_data->phys.pos.X) + hit->size;
        if (reach > dd_reach[dd_attack])
            dd_reach[dd_attack] = reach;
    }
    return;
}

void DashDance_Over()
{
    if (dd_wrong != 0)
        Drill_Judge(0, dd_wrong);
    else if (dd_struck == 0)
        Drill_Say(&drill_white, " "); // (nothing came of it)
    else if (dd_back == 0)
        Drill_Judge(0, "Too Far");
    else
        Drill_Judge(1, "Back In, %d Left", dd_frame - dd_back);
    dd_state = DD_IN;
    DashDance_Pick();
    return;
}

void DashDance_Play()
{
    FighterData *cpu_data = Drill_Get(CPU);
    FighterData *hmn_data = Drill_Get(HMN);

    if (Drill_IsDead(hmn_data))
    {
        Drill_End(30);
        return;
    }

    // nothing moves them
    Drill_Still(cpu_data);
    cpu_data->flags.no_reaction_always = 1;
    cpu_data->flags.nudge_disable = 1;
    cpu_data->grab.vuln = 0x1FF;
    if (cpu_data->dmg.percent > 0)
        Drill_SetPercent(CPU, 0);

    float distance = Drill_Abs(hmn_data->phys.pos.X - cpu_data->phys.pos.X);
    float toward = Drill_Toward(cpu_data, hmn_data);
    int state = hmn_data->state;
    int is_out = (distance > DashDance_Reach() + DD_OUT);

    if (dd_state != DD_SWING)
    {
        // they look at you
        if ((cpu_data->facing_direction != toward) && (cpu_data->state == ASID_WAIT))
            cpu_data->cpu.lstickX = 40 * toward;

        if (Drill_IsHurt(hmn_data) || (state == ASID_DAMAGEFALL) || Drill_IsDown(hmn_data))
            dd_state = DD_IN;
        else if (dd_state == DD_IN)
        {
            if (hmn_data->dmg.percent > 0)
                Drill_SetPercent(HMN, 0);
            if (is_out)
                dd_state = DD_OUTSIDE;
        }
        else if (dd_state == DD_OUTSIDE)
        {
            if (is_out == 0)
            {
                dd_state = DD_CUED;
                dd_cue = DD_CUE_MIN + HSD_Randi(DD_CUE_MORE);
            }
        }
        else if ((--dd_cue <= 0) && DashDance_IsStanding(cpu_data))
        {
            // (all but a smash go the way they look)
            if ((dd_attack > DD_DSMASH) && (cpu_data->facing_direction != toward))
                return;
            DashDance_Press(cpu_data, toward);
            dd_state = DD_SWING;
            dd_frame = 0;
            dd_began = 0;
            dd_back = 0;
            dd_struck = 0;
            dd_wrong = 0;
        }
        return;
    }

    dd_frame++;
    int is_free = DashDance_IsStanding(cpu_data);
    if (is_free == 0)
        dd_began = 1;
    DashDance_See(cpu_data);

    if (Drill_IsGrabbed(hmn_data) || Drill_IsThrown(hmn_data))
    {
        Drill_Judge(0, "Grabbed");
        DashDance_Pick();
        Drill_End(40);
        return;
    }
    if (Drill_IsHurt(hmn_data))
        dd_wrong = "Hit"; // (more than being too close, which it was a frame before)
    else if (dd_wrong == 0)
    {
        if (state == ASID_GUARDSETOFF)
            dd_wrong = "Shielded";
        else if ((state >= ASID_ESCAPEF) && (state <= ASID_ESCAPE))
            dd_wrong = "Rolled";
        else if (Drill_HasHitbox(cpu_data) && (distance < DashDance_Reach()))
            dd_wrong = "Too Close";
    }

    // back in: once the attack has come and gone
    if (dd_struck && (Drill_HasHitbox(cpu_data) == 0) && (dd_back == 0) && (hmn_data->phys.air_state == 0) &&
        (distance <= DdOptions_Main[DDOPT_WITHIN].option_val))
        dd_back = dd_frame;

    if ((is_free && (dd_began || (dd_frame > 10))) || (dd_frame > DD_LONGEST))
        DashDance_Over();

    return;
}

void Event_Init(GOBJ *gobj)
{
    Drill_Init("Good", DashDance_Start, DashDance_Play);
    DashDance_Pick();
    return;
}
void Event_Think(GOBJ *event)
{
    Drill_ThinkRound();
    return;
}
static EventMenu *Event_Menu = &DdMenu_Main;
