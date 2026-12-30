// Float Cancel (Peach): an attack begun in her float lands like a plain jump, without the attack's own lag, also when
// the float is let go of during it. A good one starts low, comes out, and lands. Every attack that lands is a try.

#include "drill.c"

#define FC_ATTACK_FIRST 344 // the five aerials out of the float: neutral, forward, back, up, down
#define FC_ATTACK_LAST 348  //
#define FC_DISTANCE 24

static char *FcOptions_Opponent[] = {"Shield", "Stand"};
enum FcOption
{
    FCOPT_HEIGHT,
    FCOPT_OPPONENT,
};
static EventOption FcOptions_Main[] = {
    DRILL_OPTION_INT("Height", "Highest she may be as the attack starts.", 40, 8, "%d Units"),
    DRILL_OPTION("Opponent", "What they do.", FcOptions_Opponent, 0),
    DRILL_OPTIONS_END("Hold down and jump to float low. Attack, let go of\njump and land.\nD-Pad Left: back to the start.")
};
static EventMenu FcMenu_Main = {
    .name = "Float Cancel",
    .option_num = sizeof(FcOptions_Main) / sizeof(EventOption),
    .options = &FcOptions_Main,
};
static char *fc_names[] = {"Nair", "Fair", "Bair", "Uair", "Dair"};

static int fc_attack;    // the aerial under way: 0 to 4, -1 is none
static int fc_is_float;  // it came out of the float
static int fc_is_out;    // it had a hitbox
static float fc_height;  // she was this high above the ground as it started

void FloatCancel_Start()
{
    Drill_Place(HMN, drill.middle.X - (FC_DISTANCE / 2), 0, 1);
    Drill_Place(CPU, drill.middle.X + (FC_DISTANCE / 2), 0, -1);
    fc_attack = -1;
    return;
}

void FloatCancel_Play()
{
    FighterData *cpu_data = Drill_Get(CPU);
    FighterData *hmn_data = Drill_Get(HMN);

    if (Drill_IsDead(hmn_data))
    {
        Drill_End(30);
        return;
    }

    // the opponent takes everything where they stand
    Drill_Still(cpu_data);
    cpu_data->flags.no_reaction_always = 1;
    if (cpu_data->dmg.percent > 0)
        Drill_SetPercent(CPU, 0);
    cpu_data->shield.health = 60;
    if (FcOptions_Main[FCOPT_OPPONENT].option_val == 0)
        cpu_data->cpu.held = PAD_TRIGGER_R;

    int state = hmn_data->state;
    int is_float = (state >= FC_ATTACK_FIRST) && (state <= FC_ATTACK_LAST);
    int is_plain = (state >= ASID_ATTACKAIRN) && (state <= ASID_ATTACKAIRLW);
    if (is_float || is_plain)
    {
        // (another right after it has the same state at its start again)
        if ((fc_attack == -1) || (hmn_data->TM.state_frame == 0))
        {
            Vec3 ground;
            int line;
            fc_attack = is_float ? (state - FC_ATTACK_FIRST) : (state - ASID_ATTACKAIRN);
            fc_is_float = is_float;
            fc_is_out = 0;
            fc_height = hmn_data->phys.pos.Y - drill.middle.Y;
            if (Drill_FindGround(hmn_data->phys.pos.X, hmn_data->phys.pos.Y + 1, hmn_data->phys.pos.Y - DRILL_FARGROUND, &ground, &line))
                fc_height = hmn_data->phys.pos.Y - ground.Y;
        }
        if (Drill_HasHitbox(hmn_data))
            fc_is_out = 1;
        return;
    }

    if (fc_attack == -1)
        return;
    char *name = fc_names[fc_attack];
    int has_lag = (state >= ASID_LANDINGAIRN) && (state <= ASID_LANDINGAIRLW);
    fc_attack = -1;
    if ((state != ASID_LANDING) && (has_lag == 0))
        return; // it ended in the air

    if (fc_is_float == 0)
        Drill_Judge(0, "%s: No Float", name);
    else if (fc_is_out == 0)
        Drill_Judge(0, "%s: Landed Too Soon", name);
    else if (fc_height > FcOptions_Main[FCOPT_HEIGHT].option_val)
        Drill_Judge(0, "%s: Height %d, Too High", name, (int)fc_height);
    else
        Drill_Judge(1, "%s: Height %d", name, (int)fc_height);

    return;
}

void Event_Init(GOBJ *gobj)
{
    Drill_Init("Canceled", FloatCancel_Start, FloatCancel_Play);
    return;
}
void Event_Think(GOBJ *event)
{
    Drill_ThinkRound();
    return;
}
static EventMenu *Event_Menu = &FcMenu_Main;
