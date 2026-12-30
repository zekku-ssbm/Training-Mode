// A routine while a step plays: hold D-Pad Up for the next step, D-Pad Down for the one before. A step never ends
// by itself. Its name, what to press and that its time is up are said in the tip box. The box (RoutineBox) says to a
// program outside where the routine is, and takes its "go to step n". The event itself says when it waits for its
// player and what it does for a tap (routine->state, Load, Tap); another match goes through the character select,
// which opens the step by itself (events/lab/source/routine_css.c).

#include "routine_shield.h"

#define ROUTINE_HOLD 60          // frames held
#define ROUTINE_TAP 30           // shorter than this is a tap
#define ROUTINE_TIP (4 * 60)     // frames a step's name is up
#define ROUTINE_UP (6 * 60)      // frames "Time's Up" is, while you play

// the event mode's scenes, as the Add SSS To Event Match Scene List code leaves them
static MinorScene **stc_event_scenes = 0x803DB010;
static u8 *stc_minor_next = 0x80479D35;
static void (*stc_match_decide)(MinorScene *minor);

static int routine_held; // the D-Pad button held
static u8 routine_hold;  // for how many frames
static u8 routine_next;  // the step to go to (+ 1) once the card is through with the tries it is writing
static u8 routine_latch; // held since the step before: nothing until it is let go
static u8 routine_said;  // the step's name was up
static u8 routine_over;  // its time is up: 1 to say, 2 said
static u8 routine_was;   // the state a frame ago
static u8 routine_first;   // the match's first frame
static u8 routine_claimed; // a drill's player is known
static u16 routine_old_was;
static u8 routine_powershield;
static u8 routine_old_open; // a try is under way
static u8 routine_old;     // what a try is in an event from before the C ones (ROUTINE_OLD, below)
static u16 routine_old_best;
static ShieldTry routine_shield; // Attack On Shield's
#define ROUTINEOLD_NONE 0
#define ROUTINE_OLDREST 30

// After a step's match: back to the character select, which opens the step that is on - the next one, or the same again
// when the event ended by itself (its time was up). Left by the pause menu, it is the player's: out, as always
static u8 routine_left; // the pause menu was up on the match's last frame
static u8 routine_gone; // the match ends for another step
void Routine_OldEnd();
void Routine_BarGX(GOBJ *gobj, int pass);
// All that was drawn is done. A match's memory goes to the next one as it ends, and the graphics may still be at its last
// frames (its first ones, where a step was left as it opened): the shadows they copy into that memory wiped the next match's
// fighters when they came late.
// Melee's own picture first: its callback for "done" stops the game when it is told of any other. Slippi's Dolphin says "done"
// to the game at once, however far behind its graphics are; it waits for them only where the command processor's fill level
// is written: 0, as it stands once all is drawn (nothing, on a GameCube)
#define CP_FILL_HIGH (*(volatile u16 *)0xCC000032)
static int (*HSD_VIGetDrawDoneWaitingFlag)() = 0x80375E60;
static void (*VIWaitForRetrace)() = 0x8034F314;
static void *(*GXSetDrawDoneCallback)(void *callback) = 0x8033CF08;
void Routine_WaitDrawn()
{
    while (HSD_VIGetDrawDoneWaitingFlag() != 0)
        VIWaitForRetrace();
    void *callback = GXSetDrawDoneCallback(0);
    GXSetDrawDone();
    GXWaitDrawDone();
    GXSetDrawDoneCallback(callback);
    CP_FILL_HIGH = 0;
    return;
}
void Routine_Decide(MinorScene *minor)
{
    (*stc_event_scenes)[1].minor_decide = stc_match_decide;
    if ((routine_left == 0) && (routine_gone == 0))
        Routine_OldEnd();
    Runs_Finish();
    Routine_WaitDrawn();
    if ((routine_left == 1) || (stc_event_vars.routine.is_on == 0))
        stc_match_decide(minor);
    else
        *stc_minor_next = 0 + 1;
    return;
}

// The on-screen displays, which are no event's option but a set of bits on the card: "OSDs > Act OoLag" = "On". Names as
// their own menu has them (Toggle UI), bits as in Globals.s; says: the message each puts up, for the counting
typedef struct RoutineDisplay
{
    char *name;
    int bit;
    char *says;
    int kind; // RUNS_KIND
} RoutineDisplay;
static RoutineDisplay routine_displays[] = {
    {"Wavedash Info", 0, 0},
    {"L-Cancel", 1, 0},
    {"Missed Tech", 2, 0},
    {"Act OoS Frame", 3, "Act OoShield\nFrame", RUNS_REVERSAL},
    {"Dashback", 5, 0},
    {"Shield Drop", 6, 0},
    {"Powershield Frame", 9, 0},
    {"SDI Inputs", 10, 0},
    {"Act OoLag", 16, "Act OoWait\nFrame", RUNS_OOLAG},
    {"Act OoJump", 18, 0},
    {"Fastfall Timing", 20, "Fastfall\nFrame", RUNS_FASTFALL},
    {"Ledgedash Info", 26, 0},
    {"Act OoHitstun", 28, "Act OoHitstun\nFrame", RUNS_OOHITSTUN},
};
#define ROUTINE_LATE 2 // frames late that are still right in free practice
static char *routine_says; // what the drill's display says as a try is over
#define ROUTINE_OSDS "OSDs > "
void Routine_SetDisplay(char *name, char *value)
{
    int *bits = *(int *)(R13 + (-0x77C0)) + 0x1F24;
    for (int i = 0; i < sizeof(routine_displays) / sizeof(RoutineDisplay); i++)
    {
        RoutineDisplay *display = &routine_displays[i];
        if (strcmp(display->name, name) != 0)
            continue;
        if (strcmp(value, "On") == 0)
        {
            *bits |= (1 << display->bit);
            routine_says = display->says;
        }
        else
            *bits &= ~(1 << display->bit);
    }
    return;
}

// A display's message, where the drill has one on: a try, right on the first frames
void Routine_CountMessage(int ply, char *format, int number)
{
    if ((ply != 0) || (*stc_scene_major != 43))
        return;
    int is_drill = (stc_event_vars.routine.is_on == 1) && (stc_event_vars.routine.steps[stc_event_vars.routine.step].file == -1);
    Memcard *memcard = R13_PTR(MEMCARD);
    EventDesc *event = GetEventDesc(memcard->TM_EventPage, memcard->EventBackup.event);
    int late = number - 1;
    if ((stc_event_vars.routine.is_on == 1) && (is_drill == 0))
        return;
    int is_good = (late <= (is_drill ? routine_drill.late : ROUTINE_LATE));
    for (int i = 0; i < sizeof(routine_displays) / sizeof(RoutineDisplay); i++)
    {
        RoutineDisplay *display = &routine_displays[i];
        if ((display->says == 0) || (strncmp(format, display->says, strlen(display->says)) != 0))
            continue;
        // (out of shield is Reversal Training's, the others are the Lab's, and none is a recording's)
        if ((event != ((display->kind == RUNS_REVERSAL) ? &Reversal : &Lab)) && ((is_drill == 0) || (display->says != routine_says)))
            continue;
        if (is_drill && (display->says == routine_says))
            Routine_Tally(is_good);
        if (display->kind == RUNS_REVERSAL)
        {
            // (which move came out)
            GOBJ *hmn = Fighter_GetGObj(0);
            Runs_Add(RUNS_REVERSAL, is_good, late, (hmn != 0) ? ((FighterData *)hmn->userdata)->state : -1, 0);
        }
        else
            Runs_Add(display->kind, is_good, number, late, 0);
    }
    return;
}

// The option of this name on a page somewhere within a menu: one that was moved to a page is found by who names it as before
EventOption *Routine_FindOnPages(EventMenu *menu, char *where, int length)
{
    for (int i = 0; i < menu->option_num; i++)
    {
        EventMenu *page = (menu->options[i].option_kind == OPTKIND_MENU) ? menu->options[i].menu : 0;
        for (int j = 0; (page != 0) && (j < page->option_num); j++)
        {
            char *name = page->options[j].option_name;
            if ((name != 0) && (strncmp(name, where, length) == 0) && (name[length] == 0))
                return &page->options[j];
        }
        EventOption *option = (page != 0) ? Routine_FindOnPages(page, where, length) : 0;
        if (option != 0)
            return option;
    }
    return 0;
}

// An option of an event from before the C ones, by the title of its window and one of the choices in it. Its menu is an
// object of its own: how many choices each window has, all their names one after another, and which is on
static u8 routine_is_old;    // this match's event is one
static u8 routine_old_unset; // frames the event has left to come up and take its options
int Routine_IsRAM(void *at)
{
    return ((u32)at >= 0x80000000) && ((u32)at < 0x81800000);
}
char *Routine_NextName(char *name)
{
    return name + ((strlen(name) + 4) & ~3);
}
int Routine_SetOldOption(char *where, char *value)
{
    GOBJ **gobj_list = R13_PTR(GOBJLIST);
    for (GOBJ *gobj = gobj_list[0]; gobj != 0; gobj = gobj->next)
    {
        u8 **data = gobj->userdata;
        if ((gobj->entity_class != 6) || (Routine_IsRAM(data) == 0) || (Routine_IsRAM(data[0]) == 0) || (Routine_IsRAM(data[1]) == 0))
            continue;
        u8 *counts = data[0]; // the last window's number, then each one's last choice
        char *name = data[1];
        for (int i = 0; (counts[0] < 8) && (i <= counts[0]); i++)
        {
            int is_it = (strcmp(name, where) == 0);
            name = Routine_NextName(name);
            for (int j = 0; j <= counts[1 + i]; j++)
            {
                if (is_it && (strcmp(name, value) == 0))
                {
                    ((u8 *)data)[0x8 + 0x2 + i] = j;
                    return 1;
                }
                name = Routine_NextName(name);
            }
        }
    }
    return 0;
}

// A row of a menu by its name, or by the name of the page it goes to (such a row may say more)
EventOption *Routine_FindRow(EventMenu *menu, char *name, int length)
{
    EventOption *found = 0;
    for (int i = 0; i < menu->option_num; i++)
    {
        EventOption *option = &menu->options[i];
        char *page = (option->menu != 0) ? option->menu->name : 0;
        if ((page != 0) && (found == 0) && (strncmp(page, name, length) == 0) && (page[length] == 0))
            found = option;
        if ((option->option_name != 0) && (strncmp(option->option_name, name, length) == 0) && (option->option_name[length] == 0))
            found = option;
    }
    return found;
}

// Sets an option as the event's own menu does: "CPU Options > Shield" = "On", or a number for one that counts
void Routine_SetOption(char *where, char *value)
{
    if (strncmp(where, ROUTINE_OSDS, sizeof(ROUTINE_OSDS) - 1) == 0)
    {
        Routine_SetDisplay(where + sizeof(ROUTINE_OSDS) - 1, value);
        return;
    }

    // (an event from before the C ones has another menu: Routine_SetOldOption)
    if (routine_is_old)
        return;
    EventMenu *menu = (stc_event_vars.evFunction.menu_start != 0) ? *stc_event_vars.evFunction.menu_start : 0;
    while (menu != 0)
    {
        // the name up to " > ", which goes into that menu
        int length = 0;
        while ((where[length] != 0) && (strncmp(&where[length], " > ", 3) != 0))
            length++;

        EventOption *option = Routine_FindRow(menu, where, length);
        // a folder may be left out of the way to a page: "Range 2 > Tech Option"
        for (int i = 0; (i < menu->option_num) && (option == 0) && (where[length] != 0); i++)
        {
            if (menu->options[i].menu != 0)
                option = Routine_FindRow(menu->options[i].menu, where, length);
        }
        if (option == 0)
            option = Routine_FindOnPages(menu, where, length);
        if (option == 0)
            return;

        if (where[length] != 0)
        {
            where += length + 3;
            menu = option->menu;
            continue;
        }

        int to = -1;
        if (option->option_kind == OPTKIND_STRING)
        {
            for (int i = 0; i < option->value_num; i++)
            {
                if (strcmp(((char **)option->option_values)[i], value) == 0)
                    to = i;
            }
        }
        else if (option->option_kind == OPTKIND_INT)
        {
            to = 0;
            for (char *digit = value; (*digit >= '0') && (*digit <= '9'); digit++)
                to = (to * 10) + (*digit - '0');
        }
        if ((to >= 0) && (to != option->option_val))
        {
            option->option_val = to;
            if (option->onOptionChange != 0)
                option->onOptionChange(stc_event_vars.menu_gobj, to);
        }
        return;
    }
    return;
}

// The drill's options, once its event is there. Read off the card before the match (routine_css.c): a match has no
// memory for the card but the Lab's
void Routine_SetOptions()
{
    Routine *routine = &stc_event_vars.routine;
    RoutineStep *step = &routine->steps[routine->step];
    if ((routine->is_on == 0) || (step->file != -1))
        return;
    for (int i = 0; (i < routine_drill.option_num) && (i < ROUTINE_OPTIONS); i++)
        Routine_SetOption(routine_drill.options[i].where, routine_drill.options[i].value);
    return;
}

// A step starts
void Routine_StepStart(Routine *routine)
{
    routine_held = 0;
    routine_hold = 0;
    routine_next = 0;
    routine_latch = 1;
    routine_said = 0;
    routine_over = 0;
    routine_was = ROUTINEBOX_LOADING;
    routine->box.step = routine->step;
    return;
}

// Any event's match starts (before its own init)
void Routine_MatchStart()
{
    Routine *routine = &stc_event_vars.routine;

    // the character select says 2 as it opens a step: any other match is not the routine's
    routine->is_on = (routine->is_on == 2) ? 1 : 0;
    routine->Load = 0;
    routine->Tap = 0;
    routine->state = ROUTINEBOX_PLAYING;
    routine->has_line = 0;
    routine_says = 0;
    routine_left = 0;
    routine_gone = 0;
    routine_old = ROUTINEOLD_NONE;
    routine_is_old = 0;
    routine_first = 1;

    // the match goes back to the step however it ends, but by the pause menu
    MinorScene *match = &(*stc_event_scenes)[1];
    if (match->minor_decide != Routine_Decide)
    {
        stc_match_decide = match->minor_decide;
        match->minor_decide = Routine_Decide;
    }
    routine->lead = 0;
    if (routine->is_on == 0)
        return;
    routine_claimed = 0;
    GOBJ *bar = GObj_Create(0, 7, 0);
    GObj_AddGXLink(bar, Routine_BarGX, MSG_GXLINK, MSG_GXPRI + 3); // (over the name box and its text)

    RoutineBox *box = &routine->box;
    if (box->self != box)
    {
        memset(box, 0, sizeof(*box));
        char *magic = "MxLxRxOxUxBxOxX";
        for (int i = 0; i < 8; i++)
            box->magic[i] = magic[i * 2];
        box->version = ROUTINE_BOX_VERS;
        box->num = routine->num;
        box->self = box;
    }
    Routine_StepStart(routine);

    return;
}

void Routine_Go(Routine *routine, int to)
{
    RoutineBox *box = &routine->box;

    RoutineStep *from = &routine->steps[routine->step];

    routine->step = to;
    box->moves++;
    box->state = ROUTINEBOX_LOADING;
    SFX_PlayCommon(1);

    // the same fighters on the same stage load in place, but not from under the pause menu
    if ((routine->Load != 0) && (Pause_CheckStatus(1) != 2) && (routine->Load(from, &routine->steps[to]) == 1))
    {
        Tip_Destroy();
        Routine_StepStart(routine);
        return;
    }

    // the event the next character select is for
    Memcard *memcard = R13_PTR(MEMCARD);
    memcard->TM_EventPage = routine->steps[to].page;
    memcard->EventBackup.event = routine->steps[to].event;

    routine_left = 0;
    routine_gone = 1;
    routine_old_best = 0;
    HSD_Update *update = HSD_UPDATE;
    update->pause_develop = 0;
    Match *current = MATCH;
    current->state = 3;
    Match_EndVS();

    return;
}

void Routine_Say(Routine *routine)
{
    RoutineStep *step = &routine->steps[routine->step];
    char *next = (routine->step + 1 < routine->num) ? routine->steps[routine->step + 1].name : 0;
    int is_waiting = (routine->state == ROUTINEBOX_WAITING);

    if ((routine_over == 0) && (step->seconds > 0) && (routine->box.frames[routine->step] >= step->seconds * 60))
    {
        routine_over = 1;
        Tip_Destroy();
    }

    if ((routine_over == 1) || ((routine_over == 2) && is_waiting && (stc_tipmgr.gobj == 0)))
    {
        int up = (next != 0) ? Tip_Display(ROUTINE_UP, "Time's Up\nHold D-Up: %s", next)
                             : Tip_Display(ROUTINE_UP, "Routine Done");
        if (up == 1)
            routine_over = 2;
    }
    else if ((routine_over == 0) && (routine_said == 0) && (routine->state != ROUTINEBOX_LOADING))
    {
        int up;
        if (routine->state != ROUTINEBOX_WAITING)
            up = (next != 0) ? Tip_Display(ROUTINE_TIP, "%s\nNext: %s", step->name, next) : Tip_Display(ROUTINE_TIP, "%s", step->name);
        else if (routine->has_line)
            up = Tip_Display(ROUTINE_TIP, "%s\nMove to start\nD-Down: Watch your game\nD-Up: Watch Phillip", step->name);
        else
            up = Tip_Display(ROUTINE_TIP, "%s\nMove to start\nD-Down: Watch your game", step->name);
        if (up == 1)
            routine_said = 1;
    }

    // it stays for as long as the step waits, and goes soon after the first move
    if (is_waiting && (stc_tipmgr.gobj != 0) && (stc_tipmgr.state == 1) && (stc_tipmgr.lifetime < 60))
        stc_tipmgr.lifetime = 60;

    return;
}

// An event from before the C ones has no functions of its own here: the routine's go on the game's frame directly
void Routine_OldFrame()
{
    // its options, once it has made its menu
    if (routine_old_unset > 0)
    {
        int is_set = 1;
        for (int i = 0; (i < routine_drill.option_num) && (i < ROUTINE_OPTIONS); i++)
        {
            char *where = routine_drill.options[i].where;
            if (strncmp(where, ROUTINE_OSDS, sizeof(ROUTINE_OSDS) - 1) != 0)
                is_set &= Routine_SetOldOption(where, routine_drill.options[i].value);
        }
        routine_old_unset = is_set ? 0 : (routine_old_unset - 1);
    }
    Routine_Update();
    return;
}
void Routine_OldEventStart()
{
    Memcard *memcard = R13_PTR(MEMCARD);
    if ((*stc_scene_major != 43) ||
        (GetEventDesc(memcard->TM_EventPage, memcard->EventBackup.event)->eventFile != 0))
        return;
    Routine_MatchStart();
    EventDesc *event = GetEventDesc(memcard->TM_EventPage, memcard->EventBackup.event);
    routine_old = Routine_OldKind(event);
    routine_powershield = (event == &Powershield);
    routine_old_was = 0;
    routine_old_open = 0;
    routine_is_old = 1;
    routine_old_unset = 0;
    memset(&routine_shield, 0, sizeof(routine_shield));
    if (stc_event_vars.routine.is_on == 1)
    {
        if (event == &Reversal)
            Routine_SetDisplay("Act OoS Frame", "On");
        Routine_SetOptions();
        if (stc_event_vars.routine.steps[stc_event_vars.routine.step].file == -1)
            routine_old_unset = ROUTINE_OLDREST;
    }
    HSD_Update *update = HSD_UPDATE;
    update->onFrame = Routine_OldFrame;
    return;
}

// The box's count of a try
void Routine_Tally(int is_good)
{
    Routine *routine = &stc_event_vars.routine;
    if (routine->is_on == 0)
        return;
    if (routine->box.tries[routine->step] < 0xFFFF)
        routine->box.tries[routine->step]++;
    if (is_good && (routine->box.goods[routine->step] < 0xFFFF))
        routine->box.goods[routine->step]++;
    return;
}

// A try is over. Any event may call it (event_vars->Drill_Try), in a routine or not, with numbers of its own for the
// file of tries
void Routine_Try(int is_good, int v0, int v1, int v2)
{
    Memcard *memcard = R13_PTR(MEMCARD);
    if (*stc_scene_major != 43)
        return;
    Routine_Tally(is_good);
    Runs_Add(Runs_Kind(GetEventDesc(memcard->TM_EventPage, memcard->EventBackup.event)), is_good, v0, v1, v2);
    return;
}
void Routine_Count(int is_good)
{
    Routine_Try(is_good, 0, 0, 0);
    return;
}

// The events from before the C ones count nothing for a routine themselves: what a try is in each, told by the fighters
enum ROUTINE_OLD
{
    ROUTINEOLD_ROW = 1, // every hit that meets you: right when the event's own score, what was right in a row, goes up
    ROUTINEOLD_TECH,  // every hit you take: right when you tech it
    ROUTINEOLD_SHIELD, // every hit of yours on their shield: right when their answer doesn't get you (routine_shield.h)
    ROUTINEOLD_RUN,   // the event's own time: right when it beats the ones before it in this step
};

int Routine_OldKind(EventDesc *event)
{
    if ((event == &SDI) || (event == &Powershield))
        return ROUTINEOLD_ROW;
    if ((event == &AmsahTech) || (event == &Ledgetech))
        return ROUTINEOLD_TECH;
    if (event == &AttackOnShield)
        return ROUTINEOLD_SHIELD;
    if ((event == &Eggs) || (event == &Multishine))
        return ROUTINEOLD_RUN;
    return ROUTINEOLD_NONE;
}

// Grabbed, held or thrown
int Routine_IsGrabbed(int state)
{
    return ((state >= ASID_CAPTUREPULLEDHI) && (state <= ASID_CAPTUREFOOT)) ||
           ((state >= ASID_THROWNF) && (state <= ASID_THROWNLWWOMEN)) ||
           ((state >= ASID_SHOULDEREDWAIT) && (state <= ASID_THROWNMEWTWOAIR));
}
int Routine_IsHit(int state)
{
    return ((state >= ASID_DAMAGEHI1) && (state <= ASID_DAMAGEFLYROLL)) || (state == ASID_DOWNDAMAGEU) ||
           (state == ASID_DOWNDAMAGED) || (state == ASID_FURAFURA) || (state == ASID_DAMAGEICE) || (state == ASID_DAMAGEICEJUMP);
}

void Routine_OldShield(int you)
{
    static int answer; // the state they answered with
    int is_yours = 0;
    int is_attack = 0;
    GOBJ *cpu = Fighter_GetGObj(1);
    if (cpu == 0)
        return;
    int they = ((FighterData *)cpu->userdata)->state;

    // (a second fighter's too, as Ice Climbers have)
    for (int i = 0; i < 2; i++)
    {
        GOBJ *mine = Fighter_GetSubcharGObj(0, i);
        GOBJ *theirs = Fighter_GetSubcharGObj(1, i);
        if ((mine != 0) && (((FighterData *)mine->userdata)->flags.sleep == 0) && (((FighterData *)mine->userdata)->dmg.hitlag_frames > 0))
            is_yours = 1;
        for (int j = 0; (theirs != 0) && (j < 4); j++)
            is_attack |= (((FighterData *)theirs->userdata)->hitbox[j].active != 0);
    }

    int is = SHIELDTHEY_ANSWER;
    if (they == ASID_GUARDSETOFF)
        is = SHIELDTHEY_STUN;
    else if ((they == ASID_WAIT) || ((they >= ASID_GUARDON) && (they <= ASID_GUARDREFLECT)))
        is = SHIELDTHEY_UP;
    else if (Routine_IsHit(they) || Routine_IsGrabbed(they))
        is = SHIELDTHEY_HIT;
    else if (they <= ASID_REBIRTHWAIT)
        is = SHIELDTHEY_GONE;
    else if (routine_shield.has_answered == 0)
        answer = they;

    int end = Shield_Step(&routine_shield, is, is_yours, is_attack, Routine_IsGrabbed(you), Routine_IsHit(you));
    if ((end != SHIELDEND_NONE) && (end != SHIELDEND_NOTRY))
        Routine_Try((end == SHIELDEND_YOURS) || (end == SHIELDEND_SAFE), end, answer, 0);
    return;
}

static int (*Playerblock_GetKills)(int ply, int of) = 0x80034F24;
void Routine_OldThink()
{
    u16 score = *(u16 *)(R13 + (-0x4EA8));
    GOBJ *hmn = Fighter_GetGObj(0);
    if (hmn == 0)
        return;
    int state = ((FighterData *)hmn->userdata)->state;
    int is_dead = (state <= ASID_REBIRTHWAIT);

    switch (routine_old)
    {
    case (ROUTINEOLD_ROW):
    {
        // Powershield Training's own score waits for a flag that nothing sets. A shot sent back is yours from then on
        static u8 shots_were;
        int shots = 0;
        GOBJ **gobj_list = R13_PTR(GOBJLIST);
        for (GOBJ *item = gobj_list[9]; item != 0; item = item->next)
            shots += ((void *)((ItemData *)item->userdata)->fighter == hmn);
        if (routine_powershield && (state == ASID_GUARDREFLECT) && (shots > shots_were))
            *(int *)((u8 *)hmn->userdata + 0x2368) = 1;
        shots_were = shots;

        static u8 rest;    // frames until another hit is another try
        static u8 was_hit; // the last frame
        int is_hit = ((state >= ASID_DAMAGEHI1) && (state <= ASID_DAMAGEFLYROLL)) || (state == ASID_GUARDSETOFF);
        if (routine_first)
            rest = was_hit = 0;
        if (rest > 0)
            rest--;
        if ((routine_first == 0) && (score > routine_old_was))
        {
            Routine_Try(1, score, 0, 0);
            routine_old_open = 0;
            rest = ROUTINE_OLDREST;
        }
        else if (is_hit && (was_hit == 0) && (rest == 0))
            routine_old_open = ROUTINE_OLDREST;
        else if ((routine_old_open > 0) && (--routine_old_open == 0))
        {
            // (its score did not go up in time)
            Routine_Count(0);
            rest = ROUTINE_OLDREST;
        }
        was_hit = is_hit;
        routine_old_was = score;
        break;
    }
    case (ROUTINEOLD_TECH):
    {
        int is_hit = (state >= ASID_DAMAGEHI1) && (state <= ASID_DAMAGEFLYROLL);
        int is_tech = (state >= ASID_PASSIVE) && (state <= ASID_PASSIVECEIL);
        if (routine_old_open && (is_tech || is_dead || (is_hit == 0)))
        {
            // (tumbling on is the same try)
            if (is_tech || is_dead || (state != ASID_DAMAGEFALL))
            {
                Routine_Count(is_tech);
                routine_old_open = 0;
            }
        }
        else if (is_hit)
            routine_old_open = 1;
        break;
    }
    case (ROUTINEOLD_SHIELD):
    {
        Routine_OldShield(state);
        break;
    }
    case (ROUTINEOLD_RUN):
    {
        routine_old_was = Playerblock_GetKills(0, 5);
        break;
    }
    }
    routine_first = 0;

    return;
}

// The match ends by itself: a run is over
void Routine_OldEnd()
{
    if (routine_old == ROUTINEOLD_RUN)
    {
        Routine_Try((routine_old_was > 0) && (routine_old_was >= routine_old_best), routine_old_was, routine_old_best, 0);
        if (routine_old_was > routine_old_best)
            routine_old_best = routine_old_was;
    }
    return;
}

// Two bars at the foot of the name box: how long D-Pad Up or Down is held, and how much of the lead is left. (Lines as
// wide as a bar: what the display code draws)
#define ROUTINE_BAR_LEFT -22.0
#define ROUTINE_BAR_WIDTH 18.2
#define ROUTINE_BAR_Y 11.7
#define ROUTINE_BAR_FROM 10 // frames held before it shows
void Routine_BarLine(float from, float to, int color)
{
    PRIM *gx = PRIM_NEW(2, 0x00381306, 0x00001455); // (a line of width 0x38, drawn over what is there by its alpha)
    PRIM_DRAW(gx, ROUTINE_BAR_LEFT + (ROUTINE_BAR_WIDTH * from), ROUTINE_BAR_Y, 0, color);
    PRIM_DRAW(gx, ROUTINE_BAR_LEFT + (ROUTINE_BAR_WIDTH * to), ROUTINE_BAR_Y, 0, color);
    PRIM_CLOSE();
    return;
}
void Routine_BarGX(GOBJ *gobj, int pass)
{
    Routine *routine = &stc_event_vars.routine;
    float part;
    int color;
    if ((pass != 2) || (routine->is_on == 0))
        return;
    if ((routine_next != 0) || ((routine_held != 0) && (routine_hold >= ROUTINE_BAR_FROM)))
    {
        part = (routine_next != 0) ? 1 : ((float)routine_hold / ROUTINE_HOLD);
        color = 0xffd020ff;
    }
    else if ((routine->lead > 0) && (routine->lead_all > 0))
    {
        part = (float)routine->lead / routine->lead_all;
        color = 0xffffffff;
    }
    else
        return;
    Routine_BarLine(0, part, color);
    Routine_BarLine(part, 1, 0x101018ff);
    return;
}

// Whoever presses first plays a drill, on any port (a recording's step has its own: events/lab/source/routine.c)
void Routine_FindPlayer(Routine *routine)
{
    if ((routine->steps[routine->step].file != -1) || routine_claimed)
        return;
    int port = -1;
    for (int i = 0; i < 4; i++)
    {
        HSD_Pad *pad = PadGet(i, PADGET_MASTER);
        if ((pad->status == 0) && ((pad->held & 0x1F70) || (abs(pad->stickX) > 40) || (abs(pad->stickY) > 40)))
            port = i;
    }
    if (port == -1)
        return;
    routine_claimed = 1;
    routine->port = port + 1;
    GOBJ *fighter = Fighter_GetGObj(0);
    if (fighter == 0)
        return;
    FighterData *fighter_data = fighter->userdata;
    Fighter_GetPlayerblock(0)->controller = port;
    fighter_data->player_controller_number = port;
    return;
}

// Every frame of a match, the paused ones too
void Routine_Update()
{
    Routine *routine = &stc_event_vars.routine;
    RoutineBox *box = &routine->box;
    int is_menu = (Pause_CheckStatus(1) == 2);
    if (routine_old != ROUTINEOLD_NONE)
        Routine_OldThink();
    if ((routine->is_on == 0) || (routine->state != ROUTINEBOX_LOADING))
        Runs_Update((routine->is_on == 1) && (is_menu == 0) && (routine->state != ROUTINEBOX_WAITING), is_menu);
    if (routine->is_on == 0)
        return;

    // the box
    routine_left = is_menu && (routine_gone == 0);
    Routine_FindPlayer(routine);
    box->beat++;
    if ((box->taken != box->answer) && (routine_next == 0))
        box->answer = box->taken; // (the step asked for plays its first frame)
    box->state = is_menu ? ROUTINEBOX_MENU : routine->state;
    if ((is_menu == 0) && ((routine->state == ROUTINEBOX_PLAYING) || (routine->state == ROUTINEBOX_WATCHING)))
        box->frames[routine->step]++;
    if ((routine_was == ROUTINEBOX_WAITING) && (routine->state == ROUTINEBOX_PLAYING))
        box->tries[routine->step]++;
    if ((routine_was == ROUTINEBOX_WATCHING) && (routine->state == ROUTINEBOX_PLAYING))
        box->tries[routine->step]++; // (taken over)
    routine_was = routine->state;

    // another step, asked for from outside or by the D-Pad, below. It reads the card, so a write under way ends first
    // (where tries come one after another, as under fire, that was most of the time)
    if (box->ask != box->taken)
    {
        int to = box->ask_step;
        box->taken = box->ask;
        if ((to != routine->step) && (to < routine->num))
            routine_next = to + 1;
    }
    if (routine_next != 0)
    {
        if (Runs_IsBusy() == 0)
        {
            int to = routine_next - 1;
            routine_next = 0;
            Routine_Go(routine, to);
        }
        return;
    }

    // the tip box moves on while the step waits frozen for its player
    HSD_Update *update = HSD_UPDATE;
    if (update->pause_develop == 1)
        Tip_Think(0);

    // not with the pause menu up
    if (is_menu)
    {
        routine_hold = 0;
        return;
    }

    Routine_Say(routine);

    // the player's D-Pad; anybody's while the step waits for whoever plays it (the CPU's recording goes through a
    // pad of its own as it plays)
    int mine = (routine->port != 0) ? (routine->port - 1) : *stc_css_hmnport;
    int held = 0;
    for (int i = 0; i < 4; i++)
    {
        HSD_Pad *pad = PadGet(i, PADGET_MASTER);
        if ((pad->status != 0) || ((i != mine) && (routine->state != ROUTINEBOX_WAITING)))
            continue;
        int buttons = pad->held & 0x1FFF;
        if ((buttons == HSD_BUTTON_DPAD_UP) || (buttons == HSD_BUTTON_DPAD_DOWN))
            held = buttons;
    }

    if (routine_latch == 1)
    {
        routine_latch = (held != 0);
        return;
    }

    // a tap before you move: the event's
    if ((held == 0) && (routine_held != 0) && (routine_hold < ROUTINE_TAP) && (routine->state == ROUTINEBOX_WAITING) &&
        (routine->Tap != 0))
        routine->Tap(routine_held);

    if (held != routine_held)
        routine_hold = 0;
    routine_held = held;
    if (held == 0)
        return;
    if (++routine_hold == ROUTINE_HOLD)
    {
        int to = routine->step + ((held == HSD_BUTTON_DPAD_UP) ? 1 : -1);
        routine_latch = 1;
        routine_held = 0;
        if ((to >= 0) && (to < routine->num))
            routine_next = to + 1;
        else
            SFX_PlayCommon(3);
    }

    return;
}
