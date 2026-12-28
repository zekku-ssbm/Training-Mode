// What the drills have in common: rounds that start over by themselves, the count and what the last try was (one
// box on screen), putting the fighters where a round begins, and what state the game has a fighter in. Each drill
// is an event of its own that includes this file; see zekku/DRILLS.md.
//
// D-Pad Left starts the round over in every drill. D-Pad Up and Down are left to a routine (tmdata/source/routine.c).

#include "../../../../MexTK/mex.h"
#include "../../../tmdata/source/events.h"

#define HMN 0
#define CPU 1
#define DRILL_SETTLE 30 // frames a match runs before its first round: the fighters have landed, the stage is up
#define DRILL_GXLINK 18
#define DRILL_FARGROUND 1000
#ifndef DRILL_BOX_X
#define DRILL_BOX_X 13 // beside the tip box a routine says its steps in
#endif

void Drill_CamThink(GOBJ *gobj);
void Drill_Restart(GOBJ *menu_gobj);
void Drill_ClearCount(GOBJ *menu_gobj);
void Drill_Exit(GOBJ *menu_gobj);

// The options every menu ends with
#define DRILL_OPTIONS_END(help)                                                                                           \
    {.option_kind = OPTKIND_FUNC, .option_name = "Reset Count", .desc = "Set the count to zero.",                         \
     .onOptionSelect = Drill_ClearCount},                                                                                 \
        {.option_kind = OPTKIND_FUNC, .option_name = "Help", .desc = help},                                               \
        {.option_kind = OPTKIND_FUNC, .option_name = "Exit", .desc = "Return to the Event Selection Screen.",             \
         .onOptionSelect = Drill_Exit},
#define DRILL_OPTION(title, about, values, first)                                                                         \
    {.option_kind = OPTKIND_STRING, .value_num = sizeof(values) / 4, .option_val = first, .option_name = title,           \
     .desc = about, .option_values = values}
#define DRILL_OPTION_INT(title, about, most, first, format)                                                               \
    {.option_kind = OPTKIND_INT, .value_num = most + 1, .option_val = first, .option_name = title, .desc = about,         \
     .option_values = format}

static char *Drill_OnOff[] = {"On", "Off"};
static char *Drill_Percent[] = {"%d%%"};

enum DrillPhase
{
    DRILL_SETTLING, // the match has just started
    DRILL_PLAYING,
    DRILL_OVER, // the round is judged, the next one is near
};

static struct Drill
{
    char mark[8];    // "ZKDRILL": put here as the match runs, for a program outside to find
    char *noun;      // what the count counts
    int phase;       // DrillPhase
    int timer;       // frames left of settling or over
    int frame;       // of this round
    int good;        //
    int tries;       //
    int row;         // right ones in a row
    int best;        // the longest row
    int judged;      // times a try was judged, for whoever looks from outside
    int is_hidden;   // the box is not drawn
    int floor;       // the stage's main floor: its collision line,
    Vec3 middle;     // its middle,
    Vec3 left;       // and its ends
    Vec3 right;      //
    Text *text;      //
    void (*Start)(); // the drill's own: a round begins
    void (*Play)();  // the drill's own: a frame of it
} drill;

static GXColor drill_white = {255, 255, 255, 255};
static GXColor drill_green = {141, 255, 110, 255};
static GXColor drill_red = {255, 162, 186, 255};

///////////////////////
// What a fighter is //
///////////////////////

FighterData *Drill_Get(int ply)
{
    GOBJ *fighter = Fighter_GetGObj(ply);
    return (fighter != 0) ? fighter->userdata : 0;
}

// Hit, grabbed, thrown or asleep: whatever the other one did to it
int Drill_IsHurt(FighterData *data)
{
    int state = data->state;
    return ((state >= ASID_DAMAGEHI1) && (state <= ASID_DAMAGEFLYROLL)) ||
           (state == ASID_DOWNDAMAGEU) || (state == ASID_DOWNDAMAGED) ||
           (state == ASID_FURAFURA) ||
           ((state >= ASID_CAPTUREPULLEDHI) && (state <= ASID_CAPTUREFOOT)) ||
           ((state >= ASID_THROWNF) && (state <= ASID_THROWNLWWOMEN)) ||
           ((state >= ASID_SHOULDEREDWAIT) && (state <= ASID_THROWNMEWTWOAIR)) ||
           (state == ASID_DAMAGEICE) || (state == ASID_DAMAGEICEJUMP);
}

int Drill_IsGrabbed(FighterData *data)
{
    int state = data->state;
    return ((state >= ASID_CAPTUREPULLEDHI) && (state <= ASID_CAPTUREFOOT)) ||
           ((state >= ASID_SHOULDEREDWAIT) && (state <= ASID_THROWNMEWTWOAIR));
}

int Drill_IsThrown(FighterData *data)
{
    return ((data->state >= ASID_THROWNF) && (data->state <= ASID_THROWNLWWOMEN)) ||
           ((data->state >= ASID_THROWNFF) && (data->state <= ASID_THROWNFLW));
}

// On the ground after a fall: a tech, lying there, or getting up from it
int Drill_IsDown(FighterData *data)
{
    int state = data->state;
    return ((state >= ASID_DOWNBOUNDU) && (state <= ASID_PASSIVESTANDB)) &&
           (state != ASID_DOWNDAMAGEU) && (state != ASID_DOWNDAMAGED);
}

int Drill_IsDead(FighterData *data)
{
    return (data->flags.dead == 1) || (data->state <= ASID_REBIRTHWAIT);
}

// Can it be hit? Neither its move nor the game (a ledge, a respawn) says no
int Drill_IsOpen(FighterData *data)
{
    return (data->hurtstatus.script == 0) && (data->hurtstatus.game == 0);
}

int Drill_HasHitbox(FighterData *data)
{
    for (int i = 0; i < 4; i++)
    {
        if (data->hitbox[i].active != 0)
            return 1;
    }
    return 0;
}

// 1 or -1: which way the other one is
float Drill_Toward(FighterData *from, FighterData *to)
{
    return (from->phys.pos.X <= to->phys.pos.X) ? 1 : -1;
}

float Drill_Abs(float x)
{
    return (x < 0) ? -x : x;
}

///////////////////////////
// Where a round begins  //
///////////////////////////

int Drill_FindGround(float x, float from_y, float to_y, Vec3 *pos, int *line)
{
    int kind;
    Vec3 slope;
    return GrColl_RaycastGround(pos, line, &kind, &slope, -1, -1, -1, 0, x, from_y, x, to_y, 0);
}

void Drill_FindStage()
{
    FighterData *hmn_data = Drill_Get(HMN);

    // most stages have their main floor at the middle; the rest: where the player stands
    if (Drill_FindGround(0, 6, 6 - DRILL_FARGROUND, &drill.middle, &drill.floor) == 0)
    {
        drill.middle = hmn_data->phys.pos;
        drill.floor = hmn_data->coll_data.ground_index;
    }
    GrColl_GetLedgeLeft(drill.floor, &drill.left);
    GrColl_GetLedgeRight(drill.floor, &drill.right);
    drill.middle.X = (drill.left.X + drill.right.X) / 2;

    return;
}

// A place on the main floor, no nearer than margin to its ends
float Drill_KeepOnFloor(float x, float margin)
{
    if (x < drill.left.X + margin)
        x = drill.left.X + margin;
    if (x > drill.right.X - margin)
        x = drill.right.X - margin;
    return x;
}

// Puts a player's fighters somewhere: on a line of the stage (y 0) or above it, falling
void Drill_PlaceAt(int ply, Vec3 pos, int line, float y, float facing)
{
    pos.Y += y;
    pos.Z = 0;

    for (int i = 0; i < 2; i++)
    {
        GOBJ *fighter = Fighter_GetSubcharGObj(ply, i);
        if (fighter == 0)
            continue;
        FighterData *data = fighter->userdata;
        if ((data->flags.sleep == 1) || (data->flags.dead == 1))
            continue;

        data->phys.pos = pos;
        data->facing_direction = facing;
        Fighter_KillAllVelocity(fighter);
        if (y == 0)
        {
            data->coll_data.ground_index = line;
            data->phys.air_state = 0;
            Fighter_EnterWait(fighter);
        }
        else
        {
            Fighter_SetAirborne(data);
            Fighter_EnterDamageFall(fighter);
        }

        // they did not come here from anywhere: a ground they were on or fell to a frame ago is no part of it, or they
        // stand in the floor for some frames (Battlefield)
        CollData *coll = &data->coll_data;
        coll->topN_Curr = data->phys.pos;
        coll->topN_CurrCorrect = data->phys.pos;
        coll->topN_Prev = data->phys.pos;
        coll->topN_Proj = data->phys.pos;
        coll->coll_test = *stc_colltest;
        ((JOBJ *)fighter->hsd_object)->trans = data->phys.pos;
        if (y != 0)
            Coll_ECBCurrToPrev(coll);
        data->cb.Coll(fighter);
        if (y == 0)
        {
            Fighter_SetGrounded(data);
            data->phys.pos = pos;
            coll->topN_Curr = pos;
        }

        Fighter_UpdateCameraBox(fighter);
        data->cameraBox->boundleft_curr = data->cameraBox->boundleft_proj;
        data->cameraBox->boundright_curr = data->cameraBox->boundright_proj;

        // (Nana follows from where Popo is now)
        Fighter_CPUInitialize(data, Fighter_GetCPUKind(ply), 9, 0);
        if (data->flags.ms == 1)
        {
            ftCommonData *common = *stc_ftcommon;
            data->phys.pos.Z = -common->ms_zjostle_max;
        }
    }

    return;
}

// The same on the main floor
void Drill_Place(int ply, float x, float y, float facing)
{
    Vec3 pos;
    int line;
    if (Drill_FindGround(x, drill.middle.Y + 8, drill.middle.Y - 40, &pos, &line) == 0)
    {
        pos = drill.middle;
        pos.X = x;
        line = drill.floor;
    }
    Drill_PlaceAt(ply, pos, line, y, facing);
    return;
}

void Drill_SetPercent(int ply, int percent)
{
    for (int i = 0; i < 2; i++)
    {
        GOBJ *fighter = Fighter_GetSubcharGObj(ply, i);
        if (fighter == 0)
            continue;
        FighterData *data = fighter->userdata;
        data->dmg.percent = percent;
    }
    Fighter_SetHUDDamage(ply, percent);
    return;
}

// Sends a fighter off as a hit of this knockback and angle does, with its hitstun: the game's own way
void Drill_Launch(int ply, float knockback, float angle, float dir)
{
    for (int i = 0; i < 2; i++)
    {
        GOBJ *fighter = Fighter_GetSubcharGObj(ply, i);
        if (fighter == 0)
            continue;
        FighterData *data = fighter->userdata;
        if ((data->flags.sleep == 1) || (data->flags.dead == 1))
            continue;
        data->dmg.force_applied = knockback;
        data->dmg.kb_angle = angle;
        data->dmg.direction = -dir;
        data->dmg.damaged_hurtbox = 1;
        data->dmg.dealt = 0; // a plain hit: no fire, no ice
        data->dmg.percent_temp = 0;
        Fighter_EnterDamageState(fighter, -1, -dir);
    }
    return;
}

float Drill_Between(float low, float high)
{
    if (high < low)
        high = low;
    return low + (HSD_Randf() * (high - low));
}

/////////////////////////////////
// The opponent, without an AI //
/////////////////////////////////

// Nothing pressed, and it decides nothing by itself. Said every frame, then what it is to press
void Drill_Still(FighterData *data)
{
    data->cpu.ai = 15;
    Fighter_ZeroCPUInputs(data);
    return;
}

// The computer plays it
void Drill_Think(FighterData *data)
{
    data->cpu.ai = 0;
    return;
}

/////////////////
// The count   //
/////////////////

void Drill_ShowCount()
{
    Text_SetText(drill.text, 0, "%s %d/%d", drill.noun, drill.good, drill.tries);
    Text_SetText(drill.text, 1, "In a Row %d  Best %d", drill.row, drill.best);
    return;
}

// The last line, what the last try was: white, or green and red for right and wrong
void Drill_Say(GXColor *color, char *what)
{
    Text_SetText(drill.text, 2, what);
    Text_SetColor(drill.text, 2, color);
    return;
}

// A try is over
void Drill_Judge(int is_good, char *format, ...)
{
    char what[64];
    va_list args;
    va_start(args, format);
    vsprintf(what, format, args);
    va_end(args);

    drill.tries++;
    drill.judged++;
    if (is_good)
    {
        drill.good++;
        drill.row++;
        if (drill.row > drill.best)
            drill.best = drill.row;
        SFX_PlayRaw(303, 255, 128, 20, 3);
    }
    else
    {
        drill.row = 0;
        SFX_PlayCommon(3);
    }
    Drill_ShowCount();
    Drill_Say(is_good ? &drill_green : &drill_red, what);

    // the first number of what was said goes with it into the file of tries
    int number = 0;
    for (char *at = format; *at != 0; at++)
    {
        if ((at[0] == '%') && (at[1] == 'd'))
        {
            va_start(args, format);
            number = va_arg(args, int);
            va_end(args);
            break;
        }
        else if (at[0] == '%')
            break;
    }
    event_vars->Drill_Try(is_good, number, drill.row, 0);

    return;
}

// The round ends, the next one starts by itself
void Drill_End(int frames)
{
    drill.phase = DRILL_OVER;
    drill.timer = frames;
    return;
}

void Drill_ClearCount(GOBJ *menu_gobj)
{
    drill.good = 0;
    drill.tries = 0;
    drill.row = 0;
    drill.best = 0;
    Drill_ShowCount();
    Drill_Say(&drill_white, " ");
    return;
}

////////////////
// The screen //
////////////////

void Drill_CamThink(GOBJ *gobj)
{
    // not over the menu
    if ((Pause_CheckStatus(1) != 2) && (drill.is_hidden == 0))
        CObjThink_Common(gobj);
    return;
}

// The box is the base's own message box, there all the time
void Drill_CreateBox()
{
    GOBJ *cam_gobj = GObj_Create(19, 20, 0);
    COBJ *cam_cobj = COBJ_LoadDescSetScissor(event_vars->menu_assets->hud_cobjdesc);
    GObj_AddObject(cam_gobj, R13_U8(-0x3E55), cam_cobj);
    GOBJ_InitCamera(cam_gobj, Drill_CamThink, 7);
    cam_gobj->cobj_links = 1 << DRILL_GXLINK;

    GOBJ *box_gobj = GObj_Create(0, 0, 0);
    JOBJ *box = JOBJ_LoadJoint(event_vars->menu_assets->message);
    GObj_AddObject(box_gobj, R13_U8(-0x3E55), box);
    GObj_AddGXLink(box_gobj, GXLink_Common, DRILL_GXLINK, 80);
    box->scale.X = 4.6;
    box->scale.Y = 3.6;
    box->scale.Z = 3;
    box->trans.X = DRILL_BOX_X;
    box->trans.Y = 17;
    JOBJ *bar;
    JOBJ_GetChild(box, &bar, 4, -1);
    bar->trans.X = 0; // (a message's time left: none)
    JOBJ_SetMtxDirtySub(box);

    int canvas = Text_CreateCanvas(2, box_gobj, 14, 15, 0, DRILL_GXLINK, 81, 19);
    Text *text = Text_CreateText(2, canvas);
    text->kerning = 1;
    text->align = 1;
    text->use_aspect = 1;
    text->scale.X = 0.045;
    text->scale.Y = 0.045;
    text->aspect.X = 390;
    text->trans.X = box->trans.X;
    text->trans.Y = -box->trans.Y - 0.9;
    for (int i = 0; i < 3; i++)
        Text_AddSubtext(text, 0, (i - 1) * 30, " ");
    drill.text = text;

    return;
}

////////////
// Rounds //
////////////

// Every round begins from the same saved start, whatever happened in the one before (a KO, a held item, a grab)
void Drill_Round()
{
    // (the port you play on may have been settled after the start was saved)
    int port = Drill_Get(HMN)->player_controller_number;
    event_vars->Savestate_Load(event_vars->savestate);
    Fighter_GetPlayerblock(HMN)->controller = port;
    drill.phase = DRILL_PLAYING;
    drill.frame = 0;
    drill.Start();
    Match_CorrectCamera();
    return;
}

void Drill_Restart(GOBJ *menu_gobj)
{
    if (drill.phase != DRILL_SETTLING)
        Drill_Round();
    return;
}

void Drill_Exit(GOBJ *menu_gobj)
{
    Match *match = MATCH;
    match->state = 3;
    Match_EndVS();
    HSD_Update *update = HSD_UPDATE;
    update->pause_develop = 0;
    return;
}

void Drill_Init(char *noun, void *Start, void *Play)
{
    event_vars = *event_vars_ptr;
    char *mark = "ZxKxDxRxIxLxLx";
    for (int i = 0; i < 7; i++)
        drill.mark[i] = mark[i * 2];
    drill.noun = noun;
    drill.Start = Start;
    drill.Play = Play;
    drill.phase = DRILL_SETTLING;
    drill.timer = DRILL_SETTLE;
    Drill_CreateBox();
    Drill_ShowCount();
    return;
}

void Drill_ThinkRound()
{
    FighterData *hmn_data = Drill_Get(HMN);
    FighterData *cpu_data = Drill_Get(CPU);

    if (drill.phase == DRILL_SETTLING)
    {
        if (cpu_data != 0)
            Drill_Still(cpu_data);
        if (drill.timer > 0)
            drill.timer--;
        if ((drill.timer > 0) || (hmn_data->phys.air_state != 0) || ((cpu_data != 0) && (cpu_data->phys.air_state != 0)))
            return;
        Drill_FindStage();
        event_vars->Savestate_Save(event_vars->savestate);
        if (event_vars->savestate->is_exist == 1)
            Drill_Round();
        return;
    }

    HSD_Pad *pad = PadGet(hmn_data->player_controller_number, PADGET_ENGINE);
    if (pad->down & HSD_BUTTON_DPAD_LEFT)
    {
        Drill_Round();
        return;
    }

    drill.frame++;
    if (drill.phase == DRILL_OVER)
    {
        if (cpu_data != 0)
            Drill_Still(cpu_data);
        if (--drill.timer <= 0)
            Drill_Round();
        return;
    }
    drill.Play();

    return;
}
