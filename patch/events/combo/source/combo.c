// Combo Training: hit the CPU and keep hitting it. The event is the original's. It was assembly (ASM/training-mode/Custom
// Events, "ComboTraining") and is C here, as L-Cancel, Ledgedash and Wavedash Training became, so that its menu can have
// pages. With the options it always had it does what it did, frame for frame (cpu.c); everything new starts out off.
//
// combo_rules.h: when a combo is over, what it counts for, percent ranges, knockback. zekku/tests checks it on a PC.

#define DRILL_BOX_X 18.5 // beside this event's clock
#include "../../drills/source/drill.c"
#include "combo_rules.h"
#include "menu.c"

#define B8(data, at) (*(s8 *)((u8 *)(data) + (at)))
#define B32(data, at) (*(int *)((u8 *)(data) + (at)))
#define CB_SHIELD 0xC0           // L, as the assembly pressed it
#define ASID_COMMONLAST 340      // a fighter's own states come after it
#define CB_MIDDLEGAP 6           // from the middle, each of the two, as the event opens
#define CB_FRONT 10              // D-Pad Down puts them this far in front of you
#define CB_PLACEGAP 15           // at most this far apart on a random place
#define CB_PLACETRIES 200
#define CB_THROWN 3
#define CB_KBSPEED 0.03f  // a launch's speed is this much of its knockback

enum CbCpu // what the CPU is at
{
    CBCPU_START,  // nothing happened yet
    CBCPU_HURT,   // DI, tech, mash
    CBCPU_ACTION, // out of hitstun: what it does then
};
enum CbAction // Post Hitstun Action's values
{
    CBACT_DODGE,
    CBACT_INVINCIBLE,
    CBACT_ATTACK,
    CBACT_JUMP,
    CBACT_SHIELD,
    CBACT_RANDOM,
    CBACT_NONE,
};
typedef struct ComboStart // a start, to have the same again
{
    int is_placed; // not where the positions were saved
    Vec3 pos[2];
    int line[2];
    float facing[2];
    int percent;
    int punch; // Giant Punch's charge, -1: as saved
} ComboStart;
static struct
{
    char mark[8];     // "ZKCOMBO", for a program outside
    int cpu;          // CbCpu
    int action;       // CbAction, what Random stands for this time
    int is_acted;     // it came out on this frame
    int able;         // frames since they could act
    int hitlag;       // the whole of this hit's
    int is_sdi;       // they Smash DI this one
    int over;         // frames to the next start, 0: none is due
    int next;         // ComboNext, then
    int done;         // right ones in a row, for Repeat Until Right
    int hit_was;      // the last attack that hit them
    int hit_mine;     // and you
    int is_thrown;    // 1 in a throw, 2 once it did damage
    int thrown_left;  // frames it is still the throw: its damage comes a frame or two after they left your hands
    float percent_was;
    int shown;        // the last attack of yours that was read
    int ends;         // combos that ended, and of the last one
    int out;          // how,
    int hits;         // hits,
    int damage;       // tenths of a percent
    int is_right;     //
    Combo combo;      //
    ComboStart start; //
} cb;
static ComboMove cb_moves[CB_MOVES];
static u8 cb_known[CB_MOVES]; // 1: by the first of its hitboxes, 2: by one that hit them

static int (*Combo_Counter)(int ply) = 0x8004134c;                 // the game's own count of hits
static void (*Combo_ScoreCreate)(int is_two) = 0x802fa5bc;         // the score beside the HUD
static void (*Combo_ScoreShow)(int score) = 0x802fa2d0;            //
static float (*Combo_StickX)(FighterData *data) = 0x800a17e4;      // the CPU's stick as the game takes it
static float (*Combo_StickY)(FighterData *data) = 0x800a1874;      //
static void (*Combo_UpdateColor)(GOBJ *fighter) = 0x800c0408;      //
static int (*Combo_BestScore)(int event) = 0x8015cf5c;             // the event's record on the card
static int (*Combo_WasPlayed)(int event) = 0x8015cefc;             //
static void (*Combo_SaveScore)(int event, int score) = 0x8015cf70; //
static void (*Combo_SetPlayed)(int event) = 0x8015ceb4;            //
#define CB_SCORE (*(u16 *)(R13 + (-0x4EA8)))
#define CB_BEST (*(u16 *)(R13 + (-0x4EA6)))

/////////////////////
// The menu's part //
/////////////////////

// The options of the percent range they are in now
EventOption *Combo_Now(FighterData *cpu_data)
{
    return cb_ranges[Combo_Range(cpu_data->dmg.percent, CbOptions_Percent[CBP_NUM].option_val + 1,
                                 CbOptions_Percent[CBP_SECOND].option_val, CbOptions_Percent[CBP_THIRD].option_val)];
}

// Which one of the menu's moves an attack is, -1 is none. (The game's numbers: 2 is a jab, 53 the first throw, 57 the
// first one out of DK's carry)
int Combo_MoveOf(int attack)
{
    if ((attack >= 2) && (attack <= 21))
        return attack - 2;
    if ((attack >= 53) && (attack <= 60))
        return CB_THROWS + ((attack - 53) & 3);
    return -1;
}

// What options say about each other: names that change, rows that do nothing now
void Combo_UpdateMenus()
{
    int num = CbOptions_Percent[CBP_NUM].option_val + 1;
    for (int i = 0; i < COMBO_RANGES; i++)
    {
        int first, last;
        int is_there = Combo_RangeEnds(i, num, CbOptions_Percent[CBP_SECOND].option_val, CbOptions_Percent[CBP_THIRD].option_val, &first, &last);
        CbOptions_Percent[CBP_RANGE1 + i].disable = (is_there == 0) || (num == 1);
        if ((num == 1) || (i >= num))
            sprintf(cb_range_name[i], " ");
        else if (is_there == 0)
            sprintf(cb_range_name[i], "No Percent");
        else if (last == COMBO_NO_END)
            sprintf(cb_range_name[i], "%d%%%% and Up", first);
        else
            sprintf(cb_range_name[i], "%d to %d%%%%", first, last);
        if (CbOptions_Percent[CBP_RANGE1 + i].disable)
            sprintf(cb_range_text[i], " ");
        else
            sprintf(cb_range_text[i], "%s, %s", cb_di_short[cb_ranges[i][CBR_DI].option_val], cb_post_short[cb_ranges[i][CBR_POST].option_val]);
    }
    cb_ranges_value = CbOptions_Ranges[num - 1];
    CbOptions_Percent[CBP_SECOND].disable = (num < 2);
    CbOptions_Percent[CBP_THIRD].disable = (num < 3);

    int is_sdi = (CB_IS(CbOptions_Defense, CBD_SDI, 3) == 0);
    int way = CbOptions_Defense[CBD_SDIWAY].option_val;
    CbOptions_Defense[CBD_SDIWAY].disable = (is_sdi == 0);
    CbOptions_Defense[CBD_SDINUM].disable = (is_sdi == 0) || (way == 0);
    CbOptions_Defense[CBD_SDIELSE].disable = (is_sdi == 0) || (way != 1);
    CbOptions_GoalPage[CBG_ROW].disable = (CB_IS(CbOptions_Main, CB_AFTER, COMBOAFTER_SAME) == 0);
    // (0 is no number of these)
    if (CbOptions_Defense[CBD_SDINUM].option_val == 0)
        CbOptions_Defense[CBD_SDINUM].option_val = 1;
    if (CbOptions_GoalPage[CBG_ROW].option_val == 0)
        CbOptions_GoalPage[CBG_ROW].option_val = 1;
    // (a routine sets options before anybody is there)
    FighterData *hmn_data = Drill_Get(HMN), *cpu_data = Drill_Get(CPU);
    CbOptions_Start[CBS_PUNCH].disable = (hmn_data != 0) && (hmn_data->kind != 3);

    int goal = CbOptions_GoalPage[CBG_GOAL].option_val;
    drill.is_hidden = (goal == 0);
    drill.noun = CbOptions_Goal[goal];
    cb_goal_value = CbOptions_Goal[goal];
    Drill_ShowCount();

    // where the move picked starts to knock down
    int move = CbOptions_Data[CBM_MOVE].option_val;
    EventOption *split = &CbOptions_Data[CBM_SPLIT];
    int percent = -1;
    if (cb_known[move] && (cpu_data != 0))
        percent = Combo_KnockdownPercent(&cb_moves[move], CbOptions_Data[CBM_STALE].option_val, cpu_data->attr.weight);
    split->disable = (percent == -1);
    split->option_val = percent;
    if (cb_known[move] == 0)
        sprintf(cb_knockdown_text, "Not Used Yet");
    else if (percent == -1)
        sprintf(cb_knockdown_text, "Never");
    else
        sprintf(cb_knockdown_text, "%d%%%%", percent);
    return;
}

void Combo_ChangeOption(GOBJ *menu_gobj, int value)
{
    Combo_UpdateMenus();
    return;
}

// The first range and the options outside By Percent are the same three: whichever changed, the other follows
void Combo_ChangeFirst(GOBJ *menu_gobj, int value)
{
    static u16 was[CBR_NUM];
    EventOption *outside[CBR_NUM] = {&CbOptions_Main[CB_DI], &CbOptions_Main[CB_POST], &CbOptions_Defense[CBD_TECH]};
    for (int i = 0; i < CBR_NUM; i++)
    {
        EventOption *inside = &CbOptions_Range1[i];
        int now = (outside[i]->option_val != was[i]) ? outside[i]->option_val : inside->option_val;
        outside[i]->option_val = now;
        inside->option_val = now;
        was[i] = now;
    }
    Combo_UpdateMenus();
    return;
}

void Combo_ChangePercent(GOBJ *menu_gobj, int value)
{
    cb.start.percent = value;
    if ((cb.cpu == CBCPU_START) && (Drill_Get(CPU) != 0))
        Drill_SetPercent(CPU, value);
    return;
}

void Combo_ChangeGoal(GOBJ *menu_gobj, int value)
{
    Drill_ClearCount(menu_gobj);
    cb.done = 0;
    Combo_UpdateMenus();
    return;
}

void Combo_ChangeAllMoves(GOBJ *menu_gobj, int value)
{
    for (int i = 1; i <= CB_MOVES; i++)
        CbOptions_Survive[i].option_val = value;
    return;
}

void Combo_SplitAtKnockdown(GOBJ *menu_gobj)
{
    int percent = CbOptions_Data[CBM_SPLIT].option_val;
    if (CbOptions_Data[CBM_SPLIT].disable)
        return;
    if (CbOptions_Percent[CBP_NUM].option_val == 0)
        CbOptions_Percent[CBP_NUM].option_val = 1;
    CbOptions_Percent[CBP_SECOND].option_val = (percent > 300) ? 300 : percent;
    Combo_UpdateMenus();
    return;
}

#include "cpu.c"

/////////////////////
// Where it starts //
/////////////////////

CollLineInfo *Combo_Line(int line)
{
    CollLine *lines = *(CollLine **)(R13 + (-0x51E4)); // (the stage's lines as they are now, and its points)
    return lines[line].info;
}

// Can one drop through it? The stage says so of each line, however high it is (doldecomp, LINE_FLAG_PLATFORM)
int Combo_IsPlatform(int line)
{
    return ((((u8 *)Combo_Line(line))[0xE]) & 1);
}

// Side by side in the middle of the stage, facing each other
void Combo_PlaceFirst()
{
    // the line the middle of each stage is on, by the stage's external number: the assembly's list
    static u16 floors[] = {0xFFFF, 0xFFFF, 0x0005, 0x0022, 0x0005, 0x0037, 0x000B, 0x0012, 0x0003, 0x0019, 0x0000, 0x0048, 0x0000, 0x0024,
                           0x0019, 0x0007, 0x000E, 0x0026, 0x0004, 0x0003, 0x0004, 0x0000, 0x0001, 0x0105, 0x00D9, 0x015B, 0x0000, 0x0064,
                           0x0004, 0x0009, 0x000B, 0x0001, 0x0001, 0x0000};
    CollVert *verts = *(CollVert **)(R13 + (-0x51E8));
    CollLineInfo *floor = Combo_Line(floors[Stage_GetExternalID()]);
    Vec2 *a = &verts[floor->vert_prev].pos_curr, *b = &verts[floor->vert_next].pos_curr;
    float x = (a->X + b->X) / 2, y = (a->Y + b->Y) / 2;
    for (int ply = 0; ply < 2; ply++)
    {
        float side = (ply == 0) ? -1 : 1;
        Vec3 pos;
        int line;
        if (Drill_FindGround(x + (CB_MIDDLEGAP * side), y + 10, y - DRILL_FARGROUND, &pos, &line))
            Drill_PlaceAt(ply, pos, line, 0, -side);
    }
    Match_CorrectCamera();
    return;
}

// Finds you a ground below this x and them one beside it, both platforms or both not. (A platform is what one can drop
// through, however high it is)
int Combo_FindPlace(float x, float gap, int place, ComboStart *start)
{
    Vec3 pos[8];
    int line[8];
    int num = 0;
    float y = Stage_GetBlastzoneTop(), bottom = Stage_GetBlastzoneBottom();
    while ((num < 8) && (y > bottom) && Drill_FindGround(x, y, bottom, &pos[num], &line[num]))
    {
        y = pos[num].Y - 1;
        if ((place == 3) || (Combo_IsPlatform(line[num]) == (place == 2)))
            num++;
    }
    if (num == 0)
        return 0;

    int i = HSD_Randi(num);
    start->pos[0] = pos[i];
    start->line[0] = line[i];
    return Drill_FindGround(x + gap, pos[i].Y + 8, pos[i].Y - 8, &start->pos[1], &start->line[1]) &&
           (Combo_IsPlatform(start->line[1]) == Combo_IsPlatform(line[i]));
}

// Makes up a new start, by the menu. The saved positions were loaded just before
void Combo_NewStart(ComboStart *start)
{
    static u8 spreads[] = {0, 10, 20, 40, 80};
    FighterData *hmn_data = Drill_Get(HMN), *cpu_data = Drill_Get(CPU);
    int place = CbOptions_Start[CBS_PLACE].option_val;
    int spread = spreads[CbOptions_Start[CBS_SPREAD].option_val];
    int punch = CbOptions_Start[CBS_PUNCH].option_val;
    float gap = cpu_data->phys.pos.X - hmn_data->phys.pos.X;
    int is_other = CB_IS(CbOptions_Start, CBS_SIDE, 1) && HSD_Randi(2);

    start->is_placed = 0;
    if (is_other)
        gap = -gap;
    if (place != 0)
    {
        gap = (gap > CB_PLACEGAP) ? CB_PLACEGAP : (gap < -CB_PLACEGAP) ? -CB_PLACEGAP : gap;
        float left = Stage_GetCameraLeft(), right = Stage_GetCameraRight();
        for (int i = 0; (i < CB_PLACETRIES) && (start->is_placed == 0); i++)
            start->is_placed = Combo_FindPlace(Drill_Between(left, right), gap, place, start);
    }
    else if (is_other)
    {
        float y = hmn_data->phys.pos.Y;
        start->pos[0] = hmn_data->phys.pos;
        start->line[0] = hmn_data->coll_data.ground_index;
        start->is_placed = Drill_FindGround(hmn_data->phys.pos.X + gap, y + 8, y - 8, &start->pos[1], &start->line[1]);
    }
    start->facing[0] = (gap > 0) ? 1 : -1;
    start->facing[1] = -start->facing[0];
    start->percent = CbOptions_Main[CB_PERCENT].option_val + ((spread > 0) ? HSD_Randi(spread + 1) : 0);
    start->punch = (punch == 0) ? -1 : (punch == 1) ? 0 : (punch == 2) ? 10 : HSD_Randi(11);
    return;
}

void Combo_BeginRound()
{
    FighterData *cpu_data = Drill_Get(CPU);
    cb.cpu = CBCPU_START;
    cb.over = 0;
    cb.is_thrown = 0;
    cb.thrown_left = 0;
    cb.hit_was = cpu_data->dmg.instancehitby;
    cb.hit_mine = Drill_Get(HMN)->dmg.instancehitby;
    cb.percent_was = cpu_data->dmg.percent;
    Combo_Begin(&cb.combo, cpu_data->dmg.percent);
    return;
}

void Combo_StartRound(int next)
{
    ComboStart *start = &cb.start;
    FighterData *hmn_data = Drill_Get(HMN);
    // (the port you play on may have been settled after the start was saved)
    int port = hmn_data->player_controller_number;
    event_vars->Savestate_Load(event_vars->savestate);
    Fighter_GetPlayerblock(HMN)->controller = port;
    Fighter_ZeroCPUInputs(Drill_Get(CPU)); // (what it pressed on this frame is no part of the save)
    if (next == COMBONEXT_NEW)
        Combo_NewStart(start);

    if (start->is_placed)
    {
        for (int ply = 0; ply < 2; ply++)
            Drill_PlaceAt(ply, start->pos[ply], start->line[ply], 0, start->facing[ply]);
        Match_CorrectCamera();
    }
    if (start->percent != (int)Drill_Get(CPU)->dmg.percent)
        Drill_SetPercent(CPU, start->percent);
    if ((start->punch != -1) && (hmn_data->kind == 3))
    {
        hmn_data->fighter_var.charVar1 = start->punch;
        if (CB_IS(CbOptions_Start, CBS_PUNCH, 3))
            event_vars->Message_Display(13, HMN, MSGCOLOR_WHITE, "Giant Punch\n%d of 10", start->punch);
    }
    Combo_BeginRound();
    return;
}

void Combo_Save()
{
    int percent = Drill_Get(CPU)->dmg.percent;
    event_vars->Savestate_Save(event_vars->savestate);
    CbOptions_Main[CB_PERCENT].option_val = percent;
    cb.start.is_placed = 0;
    cb.start.percent = percent;
    cb.done = 0;
    return;
}

// D-Pad Right saves, Left loads, Down puts them in front of you, L and the D-Pad set their percent
void Combo_Pads()
{
    FighterData *hmn_data = Drill_Get(HMN), *cpu_data = Drill_Get(CPU);
    HSD_Pad *pad = PadGet(hmn_data->player_controller_number, PADGET_ENGINE);
    int held = pad->held & 0x1FFF & ~HSD_TRIGGER_Z;
    int dpad = HSD_BUTTON_DPAD_LEFT | HSD_BUTTON_DPAD_RIGHT | HSD_BUTTON_DPAD_DOWN | HSD_BUTTON_DPAD_UP;

    if ((held & ~dpad) == 0)
    {
        if (pad->down & HSD_BUTTON_DPAD_RIGHT)
        {
            // only before a combo
            if ((cb.cpu == CBCPU_START) && (cpu_data->state == ASID_WAIT))
                Combo_Save();
        }
        else if (pad->down & HSD_BUTTON_DPAD_LEFT)
            Combo_StartRound(COMBONEXT_SAME);
    }

    if ((cb.cpu == CBCPU_START) && (pad->rapidFire & HSD_BUTTON_DPAD_DOWN) && ((held & ~HSD_BUTTON_DPAD_DOWN) == 0))
    {
        Vec3 pos;
        int line;
        float x = hmn_data->phys.pos.X + (CB_FRONT * hmn_data->facing_direction), y = hmn_data->phys.pos.Y;
        if ((hmn_data->phys.air_state == 0) && Drill_FindGround(x, y + 10, y - 10, &pos, &line))
        {
            Drill_PlaceAt(CPU, pos, line, 0, -hmn_data->facing_direction);
            Combo_Save();
            SFX_Play(0xDD);
        }
        else
            SFX_Play(0xAF);
    }

    if (held & HSD_TRIGGER_L)
    {
        int by = (pad->rapidFire & HSD_BUTTON_DPAD_RIGHT)  ? 1
                 : (pad->rapidFire & HSD_BUTTON_DPAD_LEFT) ? -1
                 : (pad->rapidFire & HSD_BUTTON_DPAD_UP)   ? 10
                 : (pad->rapidFire & HSD_BUTTON_DPAD_DOWN) ? -10
                                                           : 0;
        if (by != 0)
        {
            int percent = (int)cpu_data->dmg.percent + by;
            percent = (percent < 0) ? 0 : (percent > 999) ? 999 : percent;
            Drill_SetPercent(CPU, percent);
            CbOptions_Main[CB_PERCENT].option_val = percent;
            cb.start.percent = percent;
        }
    }
    return;
}

///////////////
// The combo //
///////////////

void Combo_ReadHitbox(ftHit *hit, ComboMove *move)
{
    move->damage = hit->dmg;
    move->angle = hit->angle;
    move->growth = hit->kb_growth;
    move->base = hit->kb;
    move->set = hit->wdsk;
    return;
}

void Combo_KnowMove(int index, ComboMove *move, int known)
{
    ComboMove *was = &cb_moves[index];
    int is_new = (cb_known[index] == 0) || (was->damage != move->damage) || (was->angle != move->angle) || (was->growth != move->growth) ||
                 (was->base != move->base) || (was->set != move->set);
    *was = *move;
    cb_known[index] = known;
    if (is_new)
        Combo_UpdateMenus();
    if (CB_IS(CbOptions_Data, CBM_SHOW, 1) && (is_new || (known == 1)))
        event_vars->Message_Display(15, HMN, MSGCOLOR_WHITE, "%s %d%%%%, Angle %d\nGrowth %d, %s %d", CbOptions_Move[index], (int)move->damage,
                                    move->angle, move->growth, (move->set != 0) ? "Set" : "Base", (move->set != 0) ? move->set : move->base);
    return;
}

// What your moves are made of, read as their hitboxes come out
void Combo_ReadMoves(FighterData *hmn_data)
{
    int index = Combo_MoveOf(hmn_data->attack_kind);
    if ((index == -1) || (cb.shown == hmn_data->moveID) || (cb_known[index] == 2))
        return;
    ftHit *hit = 0;
    if (index >= CB_THROWS)
        hit = &hmn_data->throw_hitbox[0];
    for (int i = 0; (i < 4) && (hit == 0); i++)
    {
        if (hmn_data->hitbox[i].active != 0)
            hit = &hmn_data->hitbox[i];
    }
    if ((hit == 0) || (hit->dmg <= 0))
        return;
    ComboMove move;
    cb.shown = hmn_data->moveID;
    Combo_ReadHitbox(hit, &move);
    Combo_KnowMove(index, &move, 1);
    return;
}

// They were hit: by which of your hitboxes? The one whose knockback they have. (The first is not always the one: a
// sword's tip)
void Combo_ReadHit(FighterData *cpu_data, FighterData *hmn_data, float percent_was)
{
    int index = Combo_MoveOf(hmn_data->attack_kind);
    Vec3 *speed = &cpu_data->phys.kb_vel;
    float knockback = (speed->X * speed->X) + (speed->Y * speed->Y);
    if ((index == -1) || (index >= CB_THROWS) || (knockback == 0))
        return;

    ComboMove best;
    float best_off = -1;
    float p = (int)percent_was + (cpu_data->dmg.percent - percent_was);
    for (int i = 0; i < 4; i++)
    {
        ComboMove move;
        if (hmn_data->hitbox[i].active == 0)
            continue;
        Combo_ReadHitbox(&hmn_data->hitbox[i], &move);
        float off = Combo_KnockbackAt(&move, p, cpu_data->attr.weight) * CB_KBSPEED;
        off = Drill_Abs((off * off) - knockback);
        if ((best_off < 0) || (off < best_off))
        {
            best = move;
            best_off = off;
        }
    }
    if (best_off >= 0)
        Combo_KnowMove(index, &best, 2);
    return;
}

void Combo_Look(ComboSeen *seen, FighterData *cpu_data, FighterData *hmn_data)
{
    int state = cpu_data->state;
    seen->is_dead = cpu_data->flags.dead;
    seen->is_me_dead = hmn_data->flags.dead;
    seen->is_control = Combo_IsControl(state);

    // Slippi goes by the state they are in, and a hit's lasts longer than its hitstun. The other two ask whether they can
    // act: the event's own by what the CPU is at, a true combo by the hitstun
    int rule = CbOptions_GoalPage[CBG_RULE].option_val;
    int is_hit = ((state >= ASID_DAMAGEHI1) && (state <= ASID_DAMAGEFLYROLL)) || (state == ASID_DAMAGEFALL);
    int is_free = is_hit && (cpu_data->flags.hitstun == 0) && (cpu_data->flags.hitlag == 0);
    seen->is_stunned = Combo_IsStunned(state);
    if (rule == COMBORULE_ACTED)
        seen->is_stunned = (cb.cpu == CBCPU_HURT);
    else if ((rule == COMBORULE_TRUE) && is_free)
        seen->is_stunned = 0;
    seen->is_able = is_free || Combo_IsOut(cpu_data) || seen->is_control;
    seen->is_acted = cb.is_acted;
    seen->percent = cpu_data->dmg.percent;

    // a pummel is no hit of its own, nor is the same attack again. A throw is one, though its number may be the pummel's
    int is_more = (cpu_data->dmg.instancehitby == cb.hit_was) || (state == ASID_CAPTUREDAMAGEHI) || (state == ASID_CAPTUREDAMAGELW);
    int is_thrown = Combo_IsThrown(state);
    if (is_thrown && (cb.is_thrown == 0))
        cb.is_thrown = 1;
    if (cb.is_thrown != 0)
        is_more = (cb.is_thrown == 2);
    seen->hit = (seen->percent <= cb.percent_was) ? COMBOHIT_NONE : is_more ? COMBOHIT_MORE : COMBOHIT_MOVE;
    if (is_thrown)
        cb.thrown_left = CB_THROWN;
    else if ((cb.thrown_left > 0) && (--cb.thrown_left == 0))
        cb.is_thrown = 0;
    if ((cb.is_thrown != 0) && (seen->hit != COMBOHIT_NONE))
        cb.is_thrown = 2;
    if (seen->hit != COMBOHIT_NONE)
        Combo_ReadHit(cpu_data, hmn_data, cb.percent_was);
    cb.percent_was = seen->percent;
    cb.hit_was = cpu_data->dmg.instancehitby;

    seen->is_me_hit = (hmn_data->dmg.instancehitby != cb.hit_mine) && Drill_IsHurt(hmn_data);
    cb.hit_mine = hmn_data->dmg.instancehitby;
    return;
}

void Combo_Judge(int out, int is_right)
{
    static char *outs[] = {"", "", "KO", "You Fell", "Hit Back", "Escaped", "Dropped"};
    cb.out = out;
    cb.hits = cb.combo.hits;
    cb.damage = (cb.combo.percent - cb.combo.from) * 10;
    cb.is_right = is_right;
    cb.ends++;
    if (out == COMBO_VOID)
        return;
    if (CB_IS(CbOptions_GoalPage, CBG_GOAL, 0))
        event_vars->Drill_Try(out == COMBO_KO, cb.combo.hits, 0, 0); // (as the event's tries were told before)
    else
        Drill_Judge(is_right, "%d Hit%s, %d%%%%: %s", cb.combo.hits, (cb.combo.hits == 1) ? "" : "s",
                    (int)cb.combo.percent - (int)cb.combo.from, outs[out]);
    return;
}

void Combo_Watch(FighterData *cpu_data, FighterData *hmn_data)
{
    ComboSeen seen;
    Combo_Look(&seen, cpu_data, hmn_data);
    int out = Combo_Step(&cb.combo, &seen, CbOptions_GoalPage[CBG_RULE].option_val);
    if (out == COMBO_NOT)
        return;

    int goal = CbOptions_GoalPage[CBG_GOAL].option_val; // 1 is a KO, 2 that many hits
    int is_right = Combo_IsRight(out, cb.combo.hits, (goal < 2) ? 0 : goal);
    Combo_Judge(out, is_right);
    cb.next = Combo_Next(CbOptions_Main[CB_AFTER].option_val, out, seen.is_dead || seen.is_me_dead, is_right, &cb.done,
                         CbOptions_GoalPage[CBG_ROW].option_val);
    cb.over = CbOptions_GoalPage[CBG_WAIT].option_val;
    if (cb.next == COMBONEXT_KEEP)
        Combo_BeginRound();
    else if (cb.over == 0)
        Combo_StartRound(cb.next);
    return;
}

///////////////
// The event //
///////////////

// The most hits of this visit is the event's record on the card
void Combo_MatchEnd()
{
    u8 *memcard = R13_PTR(MEMCARD);
    if (*(memcard + 0x53B) & 0x40)
        return;
    int event = *(u8 *)(0x8045abf0 + 5);
    if (Combo_WasPlayed(event) && (CB_BEST <= Combo_BestScore(event)))
        return;
    Combo_SaveScore(event, CB_BEST);
    Combo_SetPlayed(event);
    return;
}

void Event_Init(GOBJ *gobj)
{
    Drill_Init("", 0, 0);
    drill.is_hidden = 1;
    cb.shown = -1;
    event_vars->is_plain_save = 1; // (as this event always saved and loaded: nothing heard, the clock runs on)
    char *mark = "ZxKxCxOxMxBxOx";
    for (int i = 0; i < 7; i++)
        cb.mark[i] = mark[i * 2];

    // the displays this event turns on, unless the player said to leave them alone
    u8 *memcard = R13_PTR(MEMCARD);
    if (*(memcard + 0x1F2A) != 1)
        *(int *)(memcard + 0x1F24) |= 0x01010020;

    Combo_ScoreCreate(0);
    CB_SCORE = 0;
    CB_BEST = 0;
    *(void **)(0x8046b6a0 + 0x2518) = Combo_MatchEnd;
    return;
}

void Event_Think(GOBJ *event)
{
    GOBJ *cpu = Fighter_GetGObj(CPU);
    FighterData *cpu_data = Drill_Get(CPU), *hmn_data = Drill_Get(HMN);

    Fighter_ZeroCPUInputs(cpu_data);
    cpu_data->cpu.ai = 15;
    if (drill.phase == DRILL_SETTLING)
    {
        // (on the first frames nobody is there yet)
        if ((cpu_data->flags.sleep == 1) || (hmn_data->flags.sleep == 1))
            return;
        Drill_FindStage();
        Combo_PlaceFirst();
        event_vars->Savestate_Save(event_vars->savestate);
        if (event_vars->savestate->is_exist == 0)
            return;
        drill.phase = DRILL_PLAYING;
        Combo_ScoreShow(CB_SCORE);
        Combo_ChangeFirst(0, 0);
        Combo_StartRound(COMBONEXT_NEW);
    }

    CB_SCORE = Combo_Counter(HMN);
    if (CB_SCORE > CB_BEST)
        CB_BEST = CB_SCORE;
    if (CB_SCORE > 0)
        Combo_ScoreShow(CB_SCORE);

    Combo_Pads();
    ftCommonData *common = *stc_ftcommon;
    for (GOBJ *fighter = ((GOBJ **)R13_PTR(GOBJLIST))[8]; fighter != 0; fighter = fighter->next)
        ((FighterData *)fighter->userdata)->shield.health = *(float *)((u8 *)common + 0x260);

    Combo_ReadMoves(hmn_data);
    cb.is_acted = 0;
    if (cb.over > 0)
    {
        if (--cb.over == 0)
            Combo_StartRound(cb.next);
        return;
    }
    Combo_ThinkCPU(cpu, cpu_data, hmn_data);
    Combo_Watch(cpu_data, hmn_data);
    Combo_UpdateColor(cpu);
    return;
}
static EventMenu *Event_Menu = &CbMenu_Main;
