// The Lab's character select with a routine on the card: finds its steps and opens the next one,
// setting what Import > Yes sets. Hold B as the screen comes up to use the screen by hand.

// what zekku looks for in a disc to know it opens routines
#define ROUTINE_BUILD "MLROUTINE1"

#include "../../../tmdata/source/routine_card.c"

#define ROUTINE_WAIT 10 // frames the character select gets to come up

// Starts the match a step needs. The match before may have left the same fighter's files in memory, already used:
// they are let go first and read again (the game's own way to empty its preload table: reset, update, wait).
static void (*Preload_LetGo)() = 0x800174BC;

void RoutineCSS_Open(RoutineStep *step)
{
    VSMinorData *css_minorscene = *stc_css_minorscene;
    Preload *preload = Preload_GetTable();
    int hmn_index = (*stc_css_hmnport > 0) ? 1 : 0;
    int cpu_index = 1 - hmn_index;

    Preload_LetGo();

    css_minorscene->vs_data.match_init.playerData[hmn_index].kind = step->hmn;
    css_minorscene->vs_data.match_init.playerData[hmn_index].costume = step->hmn_costume;
    preload->fighters[hmn_index].kind = step->hmn;
    preload->fighters[hmn_index].costume = step->hmn_costume;
    css_minorscene->vs_data.match_init.playerData[cpu_index].kind = step->cpu;
    css_minorscene->vs_data.match_init.playerData[cpu_index].costume = step->cpu_costume;
    preload->fighters[cpu_index].kind = step->cpu;
    preload->fighters[cpu_index].costume = step->cpu_costume;
    css_minorscene->vs_data.match_init.stage = step->stage;
    preload->stage = step->stage;
    Preload_Update();

    EventDesc *(*GetEventDesc)(int page, int event) = RTOC_PTR(TM_DATA + (24 * 4));
    EventDesc *event_desc = GetEventDesc(1, 0);
    event_desc->isSelectStage = 0;
    event_desc->matchData->stage = step->stage;
    *onload_fileno = step->file;
    *onload_slot = 0;

    *stc_css_exitkind = 1;

    return;
}

void RoutineCSS_Think(GOBJ *gobj)
{
    int *frames = gobj->userdata;
    Routine *routine = &(*event_vars_ptr)->routine;
    HSD_Pad *pad = PadGet(*stc_css_hmnport, PADGET_MASTER);

    // by hand
    if ((pad->held & HSD_BUTTON_B) || (import_data.menu_gobj != 0))
    {
        GObj_Destroy(gobj);
        return;
    }

    (*frames)++;
    if (*frames == ROUTINE_WAIT)
    {
        RoutineCSS_Open(&routine->steps[routine->step]);
        routine->is_on = 1;
    }

    return;
}

void RoutineCSS_Init()
{
    Routine *routine = &(*event_vars_ptr)->routine;

    routine->build = ROUTINE_BUILD;
    routine->is_on = 0;
    RoutineCard_Read(routine);
    if (routine->num == 0)
        return;
    if (routine->step >= routine->num)
        routine->step = 0;

    GOBJ *gobj = GObj_Create(4, 5, 0);
    GObj_AddUserData(gobj, 4, HSD_Free, calloc(32));
    GObj_AddProc(gobj, RoutineCSS_Think, 8);

    return;
}
