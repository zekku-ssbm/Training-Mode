// The character select with a routine on the card: finds its steps and opens the one that is on, setting what the
// player's own choice sets (for a recording, what Import > Yes sets). It opens a step only for the step's own event,
// so any other event picked in the menu is the player's. Hold B as the screen comes up to use the screen by hand.

// what a program outside looks for in a disc to know it opens routines and has a box it can read: its version is the end
#define ROUTINE_TEXT(number) #number
#define ROUTINE_MARKED(number) "MLROUTINE" ROUTINE_TEXT(number)
#define ROUTINE_BUILD ROUTINE_MARKED(ROUTINE_BOX_VERS)

#define ROUTINE_CSS_WAIT 10 // frames the character select gets to come up
static s8 *routine_onload_file = R13 + (-0x4670); // the recording the Lab opens as it starts, -1 for none
static s8 *routine_onload_slot = R13 + (-0x466F);
static EventDesc *routine_desc;  // the event whose stage was set, and what it had
static u8 routine_desc_select;
static s16 routine_desc_stage;

// Starts the match a step needs. The match before may have left the same fighter's files in memory, already used:
// they are let go first and read again (the game's own way to empty its preload table: reset, update, wait).
static void (*Preload_LetGo)() = 0x800174BC;

// The event and its stage as the menu has them, or a step's
void RoutineCSS_SetStage(RoutineStep *step)
{
    if (routine_desc != 0)
    {
        routine_desc->isSelectStage = routine_desc_select;
        routine_desc->matchData->stage = routine_desc_stage;
        routine_desc = 0;
    }
    // (an event with a stage of its own keeps it)
    if ((step != 0) && (step->stage != -1) && (GetEventDesc(step->page, step->event)->matchData->stage == -1))
    {
        routine_desc = GetEventDesc(step->page, step->event);
        routine_desc_select = routine_desc->isSelectStage;
        routine_desc_stage = routine_desc->matchData->stage;
        routine_desc->isSelectStage = 0;
        routine_desc->matchData->stage = step->stage;
    }
    return;
}

void RoutineCSS_SetPlayer(int index, int preload_index, int kind, int costume)
{
    VSMinorData *css_minorscene = *stc_css_minorscene;
    Preload *preload = Preload_GetTable();
    if (kind == 0xFF)
        return;
    css_minorscene->vs_data.match_init.playerData[index].kind = kind;
    css_minorscene->vs_data.match_init.playerData[index].costume = costume;
    preload->fighters[preload_index].kind = kind;
    preload->fighters[preload_index].costume = costume;
    return;
}

void RoutineCSS_Open(Routine *routine)
{
    RoutineStep *step = &routine->steps[routine->step];
    VSMinorData *css_minorscene = *stc_css_minorscene;
    Preload *preload = Preload_GetTable();
    EventDesc *event = GetEventDesc(step->page, step->event);

    Preload_LetGo();
    if (event->isChooseCPU)
    {
        int hmn = (*stc_css_hmnport > 0) ? 1 : 0;
        RoutineCSS_SetPlayer(hmn, hmn, step->hmn, step->hmn_costume);
        RoutineCSS_SetPlayer(1 - hmn, 1 - hmn, step->cpu, step->cpu_costume);
    }
    else
    {
        // one player's screen: whichever port it is for
        for (int i = 0; i < 4; i++)
            RoutineCSS_SetPlayer(i, 0, step->hmn, step->hmn_costume);
        // the event's own opponent and stage, let go above
        if (event->matchData->cpuKind != -1)
        {
            preload->fighters[1].kind = event->matchData->cpuKind;
            preload->fighters[1].costume = 0;
        }
    }
    int stage = (event->matchData->stage != -1) ? event->matchData->stage : step->stage;
    if (stage != -1)
    {
        css_minorscene->vs_data.match_init.stage = stage;
        preload->stage = stage;
    }
    Preload_Update();
    RoutineCSS_SetStage(step);

    *routine_onload_file = step->file;
    *routine_onload_slot = 0;
    *stc_css_exitkind = 1;
    routine->is_on = 2;

    return;
}

void RoutineCSS_Think(GOBJ *gobj)
{
    int *frames = gobj->userdata;
    HSD_Pad *pad = PadGet(*stc_css_hmnport, PADGET_MASTER);

    // by hand
    if (pad->held & HSD_BUTTON_B)
    {
        GObj_Destroy(gobj);
        return;
    }

    if (++(*frames) == ROUTINE_CSS_WAIT)
        RoutineCSS_Open(&stc_event_vars.routine);

    return;
}

// The character select of an event comes up
void RoutineCSS_Init(int page, int event)
{
    Routine *routine = &stc_event_vars.routine;

    routine->build = ROUTINE_BUILD;
    routine->is_on = 0;
    RoutineCSS_SetStage(0);
    Runs_Finish();
    RoutineCard_Read(routine);
    if (routine->num == 0)
        return;
    if (routine->step >= routine->num)
        routine->step = 0;
    RoutineStep *step = &routine->steps[routine->step];
    if ((step->file == -1) && (RoutineCard_ReadDrill(step->drill, &routine_drill) == 0))
        routine_drill.option_num = 0;
    if ((step->page != page) || (step->event != event))
        return;

    GOBJ *gobj = GObj_Create(4, 5, 0);
    GObj_AddUserData(gobj, 4, HSD_Free, calloc(32));
    GObj_AddProc(gobj, RoutineCSS_Think, 8);

    return;
}
