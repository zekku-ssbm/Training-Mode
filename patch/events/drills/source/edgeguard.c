// Edgeguard: the opponent is hit off the stage beside you, waits a little, and comes back the way the computer
// recovers. Stopped is a KO that was yours, by a hit or by holding the ledge; the stage or the ledge under them again
// is not. A KO you had no part in is nobody's try.

#include "drill.c"

#define EG_NEXT 60       // frames between rounds
#define EG_WAIT_MORE 15  // frames they drift at most before they recover
#define EG_BACK_FRAMES 3 // standing this long: they are back
#define EG_LONGEST (20 * 60)

static char *EgOptions_Side[] = {"Random", "Left", "Right"};
enum EgOption
{
    EGOPT_SIDE,
    EGOPT_KBMIN,
    EGOPT_KBMAX,
    EGOPT_ANGLEMIN,
    EGOPT_ANGLEMAX,
    EGOPT_PERCENTMIN,
    EGOPT_PERCENTMAX,
    EGOPT_HMNPERCENT,
    EGOPT_JUMP,
};
static EventOption EgOptions_Main[] = {
    DRILL_OPTION("Side", "Which side they go off.", EgOptions_Side, 0),
    DRILL_OPTION_INT("Knockback Min", "The weakest hit that sends them off.", 250, 85, "%d"),
    DRILL_OPTION_INT("Knockback Max", "The hardest hit that sends them off.", 250, 115, "%d"),
    DRILL_OPTION_INT("Angle Min", "0 is straight out, 90 is up.", 90, 40, "%d"),
    DRILL_OPTION_INT("Angle Max", "0 is straight out, 90 is up.", 90, 60, "%d"),
    DRILL_OPTION_INT("Their Percent Min", "As a round starts, at least.", 300, 60, "%d%%"),
    DRILL_OPTION_INT("Their Percent Max", "As a round starts, at most.", 300, 100, "%d%%"),
    DRILL_OPTION_INT("Your Percent", "As a round starts.", 300, 0, "%d%%"),
    DRILL_OPTION("Double Jump", "They still have it.", Drill_OnOff, 0),
    DRILL_OPTIONS_END("KO them with a hit or by holding the ledge before\nthey reach the stage or the ledge.\nD-Pad Left: new round.")
};
static EventMenu EgMenu_Main = {
    .name = "Edgeguard",
    .option_num = sizeof(EgOptions_Main) / sizeof(EventOption),
    .options = &EgOptions_Main,
};

static int eg_wait;     // frames they drift before they recover
static int eg_back;     // frames they have stood on the stage
static int eg_hits;     // yours
static int eg_was_hurt; //
static int eg_ledge;    // you held the ledge
static int eg_is_out;   // they left the stage
static float eg_dir;    // the side they went off

void Edgeguard_Start()
{
    int side = EgOptions_Main[EGOPT_SIDE].option_val;
    eg_dir = (side == 0) ? ((HSD_Randi(2) == 0) ? 1 : -1) : ((side == 1) ? -1 : 1);
    float edge = (eg_dir == 1) ? drill.right.X : drill.left.X;

    Drill_Place(HMN, edge - (eg_dir * 18), 0, eg_dir);
    Drill_Place(CPU, edge - (eg_dir * 5), 0, -eg_dir);
    Drill_SetPercent(HMN, EgOptions_Main[EGOPT_HMNPERCENT].option_val);
    Drill_SetPercent(CPU, Drill_Between(EgOptions_Main[EGOPT_PERCENTMIN].option_val, EgOptions_Main[EGOPT_PERCENTMAX].option_val));
    Drill_Launch(CPU, Drill_Between(EgOptions_Main[EGOPT_KBMIN].option_val, EgOptions_Main[EGOPT_KBMAX].option_val),
                 Drill_Between(EgOptions_Main[EGOPT_ANGLEMIN].option_val, EgOptions_Main[EGOPT_ANGLEMAX].option_val), eg_dir);

    FighterData *cpu_data = Drill_Get(CPU);
    if (EgOptions_Main[EGOPT_JUMP].option_val == 1)
        cpu_data->jump.jumps_used = cpu_data->attr.max_jumps;

    eg_wait = HSD_Randi(EG_WAIT_MORE);
    eg_back = 0;
    eg_hits = 0;
    eg_ledge = 0;
    eg_was_hurt = 1;
    eg_is_out = 0;
    return;
}

void Edgeguard_Play()
{
    FighterData *cpu_data = Drill_Get(CPU);
    FighterData *hmn_data = Drill_Get(HMN);
    int is_hurt = Drill_IsHurt(cpu_data);

    // drift back at first, then the computer plays it
    if (is_hurt || (eg_wait > 0))
    {
        Drill_Still(cpu_data);
        if (is_hurt == 0)
        {
            eg_wait--;
            cpu_data->cpu.lstickX = -127 * eg_dir;
        }
    }
    else
        Drill_Think(cpu_data);

    if (is_hurt && (eg_was_hurt == 0))
        eg_hits++;
    eg_was_hurt = is_hurt;
    if ((hmn_data->state == ASID_CLIFFCATCH) || (hmn_data->state == ASID_CLIFFWAIT))
        eg_ledge = 1;
    float x = cpu_data->phys.pos.X;
    if ((x < drill.left.X) || (x > drill.right.X))
        eg_is_out = 1;

    if (Drill_IsDead(hmn_data))
    {
        Drill_Judge(0, "You Fell");
        Drill_End(EG_NEXT);
    }
    else if (Drill_IsDead(cpu_data))
    {
        if (eg_hits > 0)
            Drill_Judge(1, "KO, %d %s", eg_hits, (eg_hits == 1) ? "Hit" : "Hits");
        else if (eg_ledge)
            Drill_Judge(1, "KO, Ledge Held");
        else
            Drill_Say(&drill_white, "They Fell");
        Drill_End(EG_NEXT);
    }
    else if ((cpu_data->state >= ASID_CLIFFCATCH) && (cpu_data->state <= ASID_CLIFFJUMPQUICK2))
    {
        Drill_Judge(0, "Back: Ledge");
        Drill_End(EG_NEXT);
    }
    else if ((cpu_data->phys.air_state == 0) && (is_hurt == 0) && (++eg_back >= EG_BACK_FRAMES))
    {
        // (a knockback too weak to get them off is no try of yours)
        if (eg_is_out)
            Drill_Judge(0, "Back: Stage");
        Drill_End(EG_NEXT);
    }
    else if (drill.frame > EG_LONGEST)
        Drill_End(1);

    return;
}

void Event_Init(GOBJ *gobj)
{
    Drill_Init("Stopped", Edgeguard_Start, Edgeguard_Play);
    return;
}
void Event_Think(GOBJ *event)
{
    Drill_ThinkRound();
    return;
}
static EventMenu *Event_Menu = &EgMenu_Main;
