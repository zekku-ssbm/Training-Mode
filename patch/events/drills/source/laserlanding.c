// Laser Landing (Fox and Falco): a shot in the air is free of lag when you land out of it, so the good one leaves the
// gun just before the ground, low enough to hit whoever stands there. Every hop with a shot is a try.

#include "drill.c"

#define LL_LASER_FOX 54   // the item's kind
#define LL_LASER_FALCO 55 //
#define LL_AIR_FIRST 344  // both fighters' neutral special in the air
#define LL_AIR_LAST 346   //
#define LL_DISTANCE 45
#define LL_SHOTS 8

static char *LlOptions_Opponent[] = {"Stand", "Crouch", "Shield"};
enum LlOption
{
    LLOPT_WITHIN,
    LLOPT_HEIGHT,
    LLOPT_OPPONENT,
};
static EventOption LlOptions_Main[] = {
    DRILL_OPTION_INT("Land Within", "Most frames from the laser to landing.", 30, 5, "%d Frames"),
    DRILL_OPTION_INT("Height", "Highest the laser may be above the ground.", 40, 14, "%d Units"),
    DRILL_OPTION("Opponent", "What they do.", LlOptions_Opponent, 0),
    DRILL_OPTIONS_END("Short hop, shoot, fast fall: land right after a low\nlaser.\nD-Pad Left: back to the start.")
};
static EventMenu LlMenu_Main = {
    .name = "Laser Landing",
    .option_num = sizeof(LlOptions_Main) / sizeof(EventOption),
    .options = &LlOptions_Main,
};

static GOBJ *ll_seen[LL_SHOTS]; // the lasers there a frame ago
static int ll_is_air;           // in the air, off a jump or a fall
static int ll_shot;             // a neutral special began in this hop
static int ll_since;            // frames since this hop's last laser, -1 is none yet
static float ll_height;         // of that laser above the ground

void LaserLanding_Start()
{
    float dir = 1;
    Drill_Place(HMN, drill.middle.X - (dir * LL_DISTANCE / 2), 0, dir);
    Drill_Place(CPU, drill.middle.X + (dir * LL_DISTANCE / 2), 0, -dir);
    ll_is_air = 0;
    ll_since = -1;
    return;
}

// A laser that was not there a frame ago, or 0
ItemData *LaserLanding_FindNew()
{
    GOBJ *now[LL_SHOTS];
    int num = 0;
    ItemData *found = 0;
    for (GOBJ *item = (*stc_gobj_list)->item; (item != 0) && (num < LL_SHOTS); item = item->next)
    {
        ItemData *data = item->userdata;
        if ((data->itemID != LL_LASER_FOX) && (data->itemID != LL_LASER_FALCO))
            continue;
        now[num++] = item;
        int is_new = 1;
        for (int i = 0; i < LL_SHOTS; i++)
        {
            if (ll_seen[i] == item)
                is_new = 0;
        }
        if (is_new)
            found = data;
    }
    for (int i = 0; i < LL_SHOTS; i++)
        ll_seen[i] = (i < num) ? now[i] : 0;
    return found;
}

void LaserLanding_Play()
{
    FighterData *cpu_data = Drill_Get(CPU);
    FighterData *hmn_data = Drill_Get(HMN);

    if (Drill_IsDead(hmn_data))
    {
        Drill_End(30);
        return;
    }

    // the opponent stays where they are and as they are
    Drill_Still(cpu_data);
    cpu_data->flags.no_reaction_always = 1;
    if (cpu_data->dmg.percent > 0)
        Drill_SetPercent(CPU, 0);
    cpu_data->shield.health = 60;
    if (LlOptions_Main[LLOPT_OPPONENT].option_val == 1)
        cpu_data->cpu.lstickY = -127;
    else if (LlOptions_Main[LLOPT_OPPONENT].option_val == 2)
        cpu_data->cpu.held = PAD_TRIGGER_R;

    ItemData *laser = LaserLanding_FindNew();
    int state = hmn_data->state;

    if (hmn_data->phys.air_state == 1)
    {
        if (ll_is_air == 0)
        {
            ll_is_air = 1;
            ll_shot = 0;
            ll_since = -1;
        }
        if ((state >= LL_AIR_FIRST) && (state <= LL_AIR_LAST))
            ll_shot = 1;
        if (ll_since >= 0)
            ll_since++;
        if (laser != 0)
        {
            Vec3 ground;
            int line;
            ll_since = 0;
            ll_height = laser->pos.Y - drill.middle.Y;
            if (Drill_FindGround(hmn_data->phys.pos.X, hmn_data->phys.pos.Y + 1, hmn_data->phys.pos.Y - DRILL_FARGROUND, &ground, &line))
                ll_height = laser->pos.Y - ground.Y;
        }
        return;
    }

    if (ll_is_air == 0)
        return;
    ll_is_air = 0;
    if (ll_shot == 0)
        return;

    // landed
    ll_since++;
    if (ll_since == 0)
        Drill_Judge(0, "No Laser");
    else if (ll_since > LlOptions_Main[LLOPT_WITHIN].option_val)
        Drill_Judge(0, "Landed in %d: Late", ll_since);
    else if (ll_height > LlOptions_Main[LLOPT_HEIGHT].option_val)
        Drill_Judge(0, "Height %d: Too High", (int)ll_height);
    else
        Drill_Judge(1, "Landed in %d, Height %d", ll_since, (int)ll_height);

    return;
}

void Event_Init(GOBJ *gobj)
{
    Drill_Init("Good", LaserLanding_Start, LaserLanding_Play);
    return;
}
void Event_Think(GOBJ *event)
{
    Drill_ThinkRound();
    return;
}
static EventMenu *Event_Menu = &LlMenu_Main;
