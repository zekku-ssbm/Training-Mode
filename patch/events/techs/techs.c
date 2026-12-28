// The opponent on the ground: which tech, which getup, and how much of them is seen. One page of options, "Tech
// Options", the same in the Lab and in Tech Chase; each includes this file. The rules are in techs_pick.h, hiding a
// fighter in hide.c.
//
// The event calls Techs_Init once, Techs_Fall and Techs_GetUp for what the opponent presses, and Techs_Update every
// frame, paused or not.

#include "techs_pick.h"
#include "hide.c"

enum TechsOption
{
    TECHSOPT_TECH,
    TECHSOPT_GETUP,
    TECHSOPT_HIDE,
    TECHSOPT_EXTRA,
    TECHSOPT_HIDEUP,
    TECHSOPT_SOUND,
    TECHSOPT_PLACE, // the four chances of a tech
    TECHSOPT_TOWARD,
    TECHSOPT_AWAY,
    TECHSOPT_MISS,
    TECHSOPT_STAND, // the four of a getup
    TECHSOPT_UPTOWARD,
    TECHSOPT_UPAWAY,
    TECHSOPT_ATTACK,
    TECHSOPT_LIE,
    TECHSOPT_LOCKOUT,
    TECHSOPT_EARLY,
};
// what they do, in the order of their chances
enum TechsTech
{
    TECH_PLACE,
    TECH_TOWARD,
    TECH_AWAY,
    TECH_MISS,
};
enum TechsGetup
{
    GETUP_STAND,
    GETUP_TOWARD,
    GETUP_AWAY,
    GETUP_ATTACK,
};

#define TECHS_MESSAGE 21 // its own kind of message, so that a new one takes the old one's place
#define TECHS_SFX 2      // the menu cursor's: short, and nothing else in a match sounds like it

void Techs_OnChange(GOBJ *menu_gobj, int value);

#ifndef TECHS_LIE_FIRST
#define TECHS_LIE_FIRST 0
#endif
#define TECHS_CHOICE(title, about, values)                                                                                \
    {.option_kind = OPTKIND_STRING, .value_num = sizeof(values) / 4, .option_name = title, .desc = about,                 \
     .option_values = values, .onOptionChange = Techs_OnChange}
#define TECHS_NUMBER(title, about, most, first, format)                                                                   \
    {.option_kind = OPTKIND_INT, .value_num = most + 1, .option_val = first, .option_name = title, .desc = about,         \
     .option_values = format, .onOptionChange = Techs_OnChange}

static char *TechsValues_Tech[] = {"Random", "Neutral", "Away", "Towards", "None"};
static char *TechsValues_Getup[] = {"Random", "Stand", "Away", "Towards", "Attack"};
static char *TechsValues_Hide[] = {"Off", "On", "One Frame"};
static char *TechsValues_OffOn[] = {"Off", "On"};
static char techs_hidden[64] = " "; // what Extra Frames comes to with this fighter

static EventOption TechsOptions[] = {
    TECHS_CHOICE("Tech Option", "Adjust what the CPU will do upon colliding\nwith the stage.", TechsValues_Tech),
    TECHS_CHOICE("Get Up Option", "Adjust what the CPU will do after missing\na tech input.", TechsValues_Getup),
    TECHS_CHOICE("Tech Invisibility", "On: gone once you can tell the tech.\nOne Frame: seen for that frame alone.", TechsValues_Hide),
    TECHS_NUMBER("Extra Frames", techs_hidden, 20, 0, "%d Frames"),
    TECHS_CHOICE("Getup Invisibility", "Getups too.", TechsValues_OffOn),
    TECHS_CHOICE("Tech Sound", "Plays once you can tell the tech.", TechsValues_OffOn),
    TECHS_NUMBER("Tech in Place", "Chance, next to the other three.", 100, 25, "%d%%"),
    TECHS_NUMBER("Tech Toward", "Chance, next to the other three.", 100, 25, "%d%%"),
    TECHS_NUMBER("Tech Away", "Chance, next to the other three.", 100, 25, "%d%%"),
    TECHS_NUMBER("Missed Tech", "Chance, next to the other three.", 100, 25, "%d%%"),
    TECHS_NUMBER("Stand", "Chance, next to the other three.", 100, 25, "%d%%"),
    TECHS_NUMBER("Roll Toward", "Chance, next to the other three.", 100, 25, "%d%%"),
    TECHS_NUMBER("Roll Away", "Chance, next to the other three.", 100, 25, "%d%%"),
    TECHS_NUMBER("Getup Attack", "Chance, next to the other three.", 100, 25, "%d%%"),
    TECHS_NUMBER("Lie Still", "Chance to wait up to 30 frames\nbefore the getup.", 100, TECHS_LIE_FIRST, "%d%%"),
    TECHS_NUMBER("Tech Lockout", "No tech this soon after their last.", TECHS_LOCKOUT, 0, "%d Frames"),
    TECHS_NUMBER("Early Press", "Hit while tumbling: chance they had\npressed and can't tech for 40 frames.", 100, 0, "%d%%"),
};
static EventMenu TechsMenu = {
    .name = "Tech Options",
    .option_num = sizeof(TechsOptions) / sizeof(EventOption),
    .options = &TechsOptions,
};

static struct Techs
{
    int tech;        // TechsTech: what they do as they land
    int getup;       // TechsGetup
    int lie;         // frames they lie there before it
    int is_new;      // the options changed: settled again
    int is_watch;    // the event's to say: a recording is watched, everything is seen
    TechsLimit limit;
    // what the opponent was on the frame before
    int state;
    int timer;
    int hitlag;
    int is_free;     // tumbling with no stun left
    int group;       // TechsGroup of what it does now
    int option;      // which of the group
    int frame;       // of it, from 1
    int is_seen;     // this one stays in view
    int kind;        // the fighter the page speaks of
    TechsMove move;
} techs = {.state = -1};

///////////////////
// The options   //
///////////////////

int Techs_Get(int option)
{
    return TechsOptions[option].option_val;
}

// What does nothing now is gray, and what the extra frames come to is said
void Techs_OnChange(GOBJ *menu_gobj, int value)
{
    int is_random = (Techs_Get(TECHSOPT_TECH) == 0);
    int chances = Techs_Get(TECHSOPT_PLACE) + Techs_Get(TECHSOPT_TOWARD) + Techs_Get(TECHSOPT_AWAY);
    int can_miss = (is_random && ((Techs_Get(TECHSOPT_MISS) != 0) || (chances == 0))) || (Techs_Get(TECHSOPT_TECH) == 4) ||
                   (Techs_Get(TECHSOPT_LOCKOUT) != 0) || (Techs_Get(TECHSOPT_EARLY) != 0);
    TechsOptions[TECHSOPT_EXTRA].disable = (Techs_Get(TECHSOPT_HIDE) != TECHSHIDE_ON);
    TechsOptions[TECHSOPT_HIDEUP].disable = (Techs_Get(TECHSOPT_HIDE) == TECHSHIDE_OFF) || (can_miss == 0);
    for (int i = TECHSOPT_PLACE; i <= TECHSOPT_MISS; i++)
        TechsOptions[i].disable = (is_random == 0);
    TechsOptions[TECHSOPT_GETUP].disable = (can_miss == 0);
    TechsOptions[TECHSOPT_LIE].disable = (can_miss == 0);
    for (int i = TECHSOPT_STAND; i <= TECHSOPT_ATTACK; i++)
        TechsOptions[i].disable = (Techs_Get(TECHSOPT_GETUP) != 0) || (can_miss == 0);

    int first = Techs_Readable(techs.kind, TECHSGROUP_TECH) + Techs_Get(TECHSOPT_EXTRA) + 1;
    if (first > TECHS_SAFE)
        sprintf(techs_hidden, "Nothing is hidden.");
    else if (first == TECHS_SAFE)
        sprintf(techs_hidden, "Hidden on frame %d.", first);
    else
        sprintf(techs_hidden, "Hidden on frames %d to %d.", first, TECHS_SAFE);
    techs.is_new = 1;
    return;
}

////////////////////
// What they do   //
////////////////////

// The page's single choice, or one by the chances
int Techs_ChooseOne(int single, int chances)
{
    // Random, Neutral / Stand, Away, Towards, None / Attack
    static u8 order[] = {0, 0, 2, 1, 3};
    int choice = Techs_Get(single);
    if (choice != 0)
        return order[choice];

    int weights[4];
    for (int i = 0; i < 4; i++)
        weights[i] = Techs_Get(chances + i);
    return Techs_Pick(weights, 4, HSD_Randi(Techs_All(weights, 4)));
}

void Techs_Choose()
{
    techs.tech = Techs_ChooseOne(TECHSOPT_TECH, TECHSOPT_PLACE);
    techs.getup = Techs_ChooseOne(TECHSOPT_GETUP, TECHSOPT_STAND);
    techs.lie = (HSD_Randi(100) < Techs_Get(TECHSOPT_LIE)) ? 1 + HSD_Randi(TECHS_LIE) : 0;
    return;
}

// In the air after a hit that knocks down, with or without stun left
int Techs_IsTumbling(int state)
{
    return ((state >= ASID_DAMAGEFLYHI) && (state <= ASID_DAMAGEFLYROLL)) || (state == ASID_DAMAGEFALL);
}

int Techs_FindGround(FighterData *data, float down)
{
    Vec3 pos, slope;
    int line, kind;
    float y = data->phys.pos.Y;
    // (under its middle, or a little beside it: the very end of a platform holds a fighter, too)
    for (int i = -1; i <= 1; i++)
    {
        float x = data->phys.pos.X + (i * 2);
        if (GrColl_RaycastGround(&pos, &line, &kind, &slope, -1, -1, -1, 0, x, y + 8, x, y - down, 0))
            return 1;
    }
    return 0;
}

// While they fall. The tech itself is a trigger press the game looks for as they touch the ground: it alone decides
// whether one is possible there
void Techs_Fall(FighterData *data, FighterData *other)
{
    if (Techs_IsTumbling(data->state) == 0)
        return;

    int is_tech = (techs.tech != TECH_MISS) && (data->flags.hitlag == 0) && Techs_CanTech(&techs.limit, event_vars->game_timer);
    data->input.timer_LR = is_tech ? 0 : -1;
    data->input.sinceRapidLR = -1;

    // the stick only as they reach the ground, or they would drift the way they mean to roll, which nobody does with
    // stun left (a tumbling fighter's own position may be some way below its feet)
    float speed = data->phys.self_vel.Y + data->phys.kb_vel.Y;
    if (is_tech && (techs.tech != TECH_PLACE) && ((data->flags.hitstun == 1) || ((speed < 0) && Techs_FindGround(data, 1 - (speed * 2)))))
    {
        float side = Techs_Side(data->phys.pos.X, other->phys.pos.X);
        data->cpu.lstickX = 127 * side * ((techs.tech == TECH_TOWARD) ? 1 : -1);
        // held since before, not flicked: a flick would shake them out of the fall
        data->input.lstick_x = data->cpu.lstickX * 0.0078125;
        data->input.timer_lstick_tilt_x = 5;
        data->input.timer_lstick_smash_x = -1;
    }
    return;
}

// While they lie there
void Techs_GetUp(FighterData *data, FighterData *other)
{
    if ((data->state != ASID_DOWNWAITU) && (data->state != ASID_DOWNWAITD))
        return;

    float side = Techs_Side(data->phys.pos.X, other->phys.pos.X);
    if (techs.lie > 0)
        techs.lie--;
    else if (techs.getup == GETUP_STAND)
        data->cpu.lstickY = 127;
    else if (techs.getup == GETUP_ATTACK)
        data->cpu.held = PAD_BUTTON_A;
    else
        data->cpu.lstickX = 127 * side * ((techs.getup == GETUP_TOWARD) ? 1 : -1);
    return;
}

///////////////////////
// How much is seen  //
///////////////////////

// Which tech or getup an action is
int Techs_GetGroup(int state, int *option)
{
    static u8 ups[] = {ASID_DOWNSTANDU, ASID_DOWNFOWARDU, ASID_DOWNBACKU, ASID_DOWNATTACKU,
                       ASID_DOWNSTANDD, ASID_DOWNFOWARDD, ASID_DOWNBACKD, ASID_DOWNATTACKD};
    if ((state >= ASID_PASSIVE) && (state <= ASID_PASSIVESTANDB))
    {
        *option = state - ASID_PASSIVE;
        return TECHSGROUP_TECH;
    }
    for (int i = 0; i < 8; i++)
    {
        if (state == ups[i])
        {
            *option = i % 4;
            return TECHSGROUP_UP + (i / 4);
        }
    }
    return TECHSGROUP_NONE;
}

// What the player holds, coarse: a stick at rest that trembles is no move
int Techs_GetHeld(FighterData *data)
{
    int x = (data->input.lstick_x > 0.3) - (data->input.lstick_x < -0.3);
    int y = (data->input.lstick_y > 0.3) - (data->input.lstick_y < -0.3);
    int buttons = data->input.held & ~(PAD_BUTTON_DPAD_LEFT | PAD_BUTTON_DPAD_RIGHT | PAD_BUTTON_DPAD_UP | PAD_BUTTON_DPAD_DOWN | PAD_BUTTON_START);
    return (buttons << 4) | ((x + 1) << 2) | (y + 1);
}

// A tech or getup is over
void Techs_Say()
{
    int readable = Techs_ReadableOne(techs.kind, techs.group, techs.option);
    int later = Techs_Reaction(&techs.move, readable);
    if (later != 0)
        event_vars->Message_Display(TECHS_MESSAGE, 0, 0, "Readable: Frame %d\nYou Moved: %d Later", readable, later);
    return;
}

void Techs_ShowAll()
{
    for (int i = 0; i < 2; i++)
    {
        GOBJ *fighter = Fighter_GetSubcharGObj(1, i);
        if (fighter != 0)
            Hide_Set(fighter, 0, 0);
    }
    return;
}

// Every frame, once the fighters are where they will be drawn
void Techs_Last(GOBJ *gobj)
{
    GOBJ *cpu = Fighter_GetGObj(1);
    GOBJ *hmn = Fighter_GetGObj(0);
    if ((cpu == 0) || (hmn == 0))
        return;
    FighterData *data = cpu->userdata;
    int now = event_vars->game_timer;
    int is_next = (now == techs.timer + 1); // else another moment was loaded, or the match has just begun
    int was = techs.state;
    if (is_next == 0)
        techs.limit.until = 0;

    if (techs.kind != data->kind)
    {
        techs.kind = data->kind;
        Techs_OnChange(0, 0);
    }

    // a hit, a new fall, a moment loaded: what they do as they land is settled
    int is_hit = (data->flags.hitlag == 1) && ((techs.hitlag == 0) || (is_next == 0));
    if (is_hit || techs.is_new || (is_next == 0) || (Techs_IsTumbling(data->state) && (Techs_IsTumbling(was) == 0)))
    {
        techs.is_new = 0;
        if (is_hit && is_next && techs.is_free && (HSD_Randi(100) < Techs_Get(TECHSOPT_EARLY)))
            Techs_LimitEarlyPress(&techs.limit, now);
        Techs_Choose();
    }
    techs.hitlag = data->flags.hitlag;
    techs.is_free = Techs_IsTumbling(data->state) && (data->flags.hitstun == 0);

    // which tech or getup, and which frame of it
    int option = 0;
    int group = Techs_GetGroup(data->state, &option);
    if ((techs.group != TECHSGROUP_NONE) && ((group != techs.group) || (option != techs.option)) && is_next && (techs.is_seen == 0) &&
        Techs_Get(TECHSOPT_HIDE) && ((techs.group == TECHSGROUP_TECH) || Techs_Get(TECHSOPT_HIDEUP)))
        Techs_Say();
    if ((data->state != was) || (is_next == 0))
    {
        techs.frame = 0;
        techs.is_seen = (is_next == 0); // (its beginning was not seen)
        if ((group == TECHSGROUP_TECH) && is_next)
            Techs_LimitAfterTech(&techs.limit, now, Techs_Get(TECHSOPT_LOCKOUT));
    }
    techs.frame++;
    techs.group = group;
    techs.option = option;
    techs.state = data->state;
    techs.timer = now;

    int hide = Techs_Get(TECHSOPT_HIDE);
    int is_unseen = 0;
    int is_held = 0; // the camera would turn after a roll from its first frame on
    if (group != TECHSGROUP_NONE)
    {
        int readable = Techs_Readable(data->kind, group);
        if ((group == TECHSGROUP_TECH) || Techs_Get(TECHSOPT_HIDEUP))
        {
            is_unseen = Techs_IsUnseen(hide, Techs_Get(TECHSOPT_EXTRA), readable, techs.frame, data->hurtstatus.script != 0);
            is_held = (hide != TECHSHIDE_OFF) && ((techs.frame <= readable) || (data->hurtstatus.script != 0));
        }
        if (Techs_Get(TECHSOPT_SOUND) && (techs.frame == readable) && (techs.is_watch == 0))
            SFX_PlayCommon(TECHS_SFX);
        Techs_Moves(&techs.move, techs.frame, Techs_GetHeld(hmn->userdata));
    }
    // One Frame: the fall is unseen as well, where there is ground to land on
    else if ((hide == TECHSHIDE_ONE) && Techs_IsTumbling(data->state) && (data->flags.hitlag == 0))
        is_unseen = (data->phys.self_vel.Y + data->phys.kb_vel.Y < 0) && Techs_FindGround(data, 1000);

    if (techs.is_seen || techs.is_watch || (data->flags.dead == 1))
    {
        is_unseen = 0;
        is_held = 0;
    }

    for (int i = 0; i < 2; i++)
    {
        GOBJ *fighter = Fighter_GetSubcharGObj(1, i);
        if (fighter == 0)
            continue;
        // the second climber goes with the first, unless you have hit her
        FighterData *one = fighter->userdata;
        int is_with = (i == 0) || (one->flags.hitstun == 0);
        Hide_Set(fighter, is_unseen && is_with, is_held && is_with);
        if ((is_unseen == 0) && (Techs_GetGroup(one->state, &option) || Techs_IsTumbling(one->state)))
            one->flags.invisible = 0; // (a moment that was saved with it unseen)
    }
    return;
}

// The pause menu shows what is there, and what was going on as it opened stays in view
void Techs_Update()
{
    if ((Pause_CheckStatus(1) == 2) && (techs.is_seen == 0))
    {
        techs.is_seen = 1;
        Techs_ShowAll();
    }
    return;
}

void Techs_Init()
{
    techs.state = -1;
    techs.kind = -1;
    Techs_OnChange(0, 0);
    GObj_AddProc(GObj_Create(0, HIDE_PLINK, 0), Techs_Last, HIDE_PRI);
    return;
}
