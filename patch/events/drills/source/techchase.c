// Tech Chase: the opponent goes up in front of you, comes down and techs in place, rolls either way, or misses the
// tech and gets up some way (techs/techs.c: the same as in the Lab). A landing is covered when you hit or grab them
// before they are free again. After a hit that sends them up they land once more, and that is the next one, until they
// get away.

#include "drill.c"
#define TECHS_LIE_FIRST 100 // they lie there for a while each time
#include "../../techs/techs.c"

#define TC_DROP_MIN 20     // frames before they go up
#define TC_DROP_MORE 30    //
#define TC_KNOCKBACK 84    // just over what knocks down
#define TC_NEXT 45         // frames between rounds
#define TC_FREE_FRAMES 3   // free this long: they got away

static char *TcOptions_Distance[] = {"Random", "Near", "Far"};
static char *TcOptions_After[] = {"Next Landing", "New Round"};
enum TcOption
{
    TCOPT_TECHS,
    TCOPT_DISTANCE,
    TCOPT_PERCENT,
    TCOPT_AFTER,
};
static EventOption TcOptions_Main[] = {
    {.option_kind = OPTKIND_MENU, .menu = &TechsMenu, .option_name = "Tech Options", .desc = "Techs, getups, and Tech Invisibility."},
    DRILL_OPTION("Distance", "How far from you they land.", TcOptions_Distance, 0),
    DRILL_OPTION_INT("Their Percent", "As a round starts.", 200, 40, "%d%%"),
    DRILL_OPTION("After a Hit", "Next Landing: the chase goes on.\nNew Round: it starts over.", TcOptions_After, 0),
    DRILL_OPTIONS_END("Hit or grab them before they can move.\nFrame: counted from their tech or getup.\nEarly: you attacked before they could be hit.\nD-Pad Left: new round.")
};
static EventMenu TcMenu_Main = {
    .name = "Tech Chase",
    .option_num = sizeof(TcOptions_Main) / sizeof(EventOption),
    .options = &TcOptions_Main,
};

enum TcState
{
    TC_WAITING, // for the fall
    TC_AIR,     // they are in the air, or you have them
    TC_LANDED,  // they chose: cover it
};
static int tc_state;
static int tc_drop;     // frames until they go up
static int tc_frames;   // since they landed, or since they began to get up
static int tc_early;    // you attacked while they could not be hit
static int tc_free;     // frames they have been free
static char *tc_name;   // of what they did

static float tc_angle;  // they go up at

void TechChase_Start()
{
    float low = 52, high = 88;
    int distance = TcOptions_Main[TCOPT_DISTANCE].option_val;
    if (distance == 1)
        low = 80;
    else if (distance == 2)
        high = 60;
    tc_angle = Drill_Between(low, high);

    float dir = (HSD_Randi(2) == 0) ? 1 : -1;
    Drill_Place(HMN, drill.middle.X - (dir * 20), 0, dir);
    Drill_Place(CPU, drill.middle.X - (dir * 8), 0, -dir);
    Drill_SetPercent(CPU, TcOptions_Main[TCOPT_PERCENT].option_val);

    tc_state = TC_WAITING;
    tc_drop = TC_DROP_MIN + HSD_Randi(TC_DROP_MORE);
    return;
}

// Which landing the game has them in
void TechChase_Name(FighterData *cpu_data, FighterData *hmn_data)
{
    switch (cpu_data->state)
    {
    case ASID_PASSIVE:
        tc_name = "Tech in Place";
        break;
    case ASID_PASSIVESTANDF:
    case ASID_PASSIVESTANDB:
        tc_name = (techs.tech == TECH_TOWARD) ? "Tech Toward" : "Tech Away";
        break;
    case ASID_DOWNSTANDU:
    case ASID_DOWNSTANDD:
        tc_name = "Stand";
        break;
    case ASID_DOWNATTACKU:
    case ASID_DOWNATTACKD:
        tc_name = "Getup Attack";
        break;
    case ASID_DOWNFOWARDU:
    case ASID_DOWNFOWARDD:
    case ASID_DOWNBACKU:
    case ASID_DOWNBACKD:
        tc_name = (techs.getup == GETUP_TOWARD) ? "Roll Toward" : "Roll Away";
        break;
    default:
        tc_name = "Missed Tech";
        break;
    }
    return;
}

void TechChase_Landed(FighterData *cpu_data, FighterData *hmn_data)
{
    tc_state = TC_LANDED;
    tc_frames = 0;
    tc_early = 0;
    TechChase_Name(cpu_data, hmn_data);
    return;
}

void TechChase_Play()
{
    FighterData *cpu_data = Drill_Get(CPU);
    FighterData *hmn_data = Drill_Get(HMN);

    Drill_Still(cpu_data);

    if (tc_state == TC_WAITING)
    {
        // (hit already: that was the start)
        if (Drill_IsHurt(cpu_data))
        {
            tc_state = TC_AIR;
            return;
        }
        if (--tc_drop > 0)
            return;
        Drill_Launch(CPU, TC_KNOCKBACK, tc_angle, -Drill_Toward(cpu_data, hmn_data));
        tc_state = TC_AIR;
        return;
    }

    if (Drill_IsDead(cpu_data) || Drill_IsDead(hmn_data))
    {
        Drill_End(TC_NEXT);
        return;
    }

    Techs_Fall(cpu_data, hmn_data);
    Techs_GetUp(cpu_data, hmn_data);

    int is_down = Drill_IsDown(cpu_data);
    int is_hurt = Drill_IsHurt(cpu_data);

    if (tc_state == TC_LANDED)
    {
        if (is_hurt)
        {
            Drill_Judge(1, "%s: Frame %d", tc_name, tc_frames);
            tc_state = TC_AIR;
            tc_free = 0;
            if (TcOptions_Main[TCOPT_AFTER].option_val == 1)
                Drill_End(TC_NEXT);
            return;
        }
        if (is_down == 0)
        {
            Drill_Judge(0, "%s: %s", tc_name, tc_early ? "Early" : "Late");
            Drill_End(TC_NEXT);
            return;
        }

        // getting up is a new choice of theirs, with frames of its own
        char *was = tc_name;
        TechChase_Name(cpu_data, hmn_data);
        if (was != tc_name)
        {
            tc_frames = 0;
            tc_early = 0;
        }
        tc_frames++;
        if ((Drill_IsOpen(cpu_data) == 0) && Drill_HasHitbox(hmn_data))
            tc_early = 1;
        return;
    }

    // in the air, held by you, or hit where they stood
    if (is_down)
        TechChase_Landed(cpu_data, hmn_data);
    else if (is_hurt || (cpu_data->state == ASID_DAMAGEFALL))
        tc_free = 0;
    else if (++tc_free >= TC_FREE_FRAMES)
        Drill_End(TC_NEXT);

    return;
}

void Event_Init(GOBJ *gobj)
{
    Drill_Init("Covered", TechChase_Start, TechChase_Play);
    Techs_Init();
    return;
}
void Event_Think(GOBJ *event)
{
    Drill_ThinkRound();
    return;
}
void Event_Update()
{
    Techs_Update();
    return;
}
static EventMenu *Event_Menu = &TcMenu_Main;
