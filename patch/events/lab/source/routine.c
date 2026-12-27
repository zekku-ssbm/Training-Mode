// A routine in the Lab: hold D-Pad Up for the next step, D-Pad Down for the one before. A step never ends by
// itself. The same fighters on the same stage load in place; anything else goes through the character select,
// which opens the step by itself (routine_css.c).

#define ROUTINE_HOLD 60          // frames held
#define ROUTINE_TIP (4 * 60)     // frames a step's name is up

// the event mode's scenes, as the Add SSS To Event Match Scene List code leaves them
static MinorScene **stc_event_scenes = 0x803DB010;
static u8 *stc_minor_next = 0x80479D35;
static void *stc_match_decide;

static u8 routine_hold;
static u8 routine_said;

// After the match: back to the character select instead of out of event mode. Runs while this file is still loaded.
void Routine_Decide(MinorScene *minor)
{
    (*stc_event_scenes)[1].minor_decide = stc_match_decide;
    *stc_minor_next = 0 + 1;
    return;
}

void Routine_Init()
{
    routine_hold = 0;
    routine_said = 0;
    return;
}

void Routine_Go(int to)
{
    Routine *routine = &event_vars->routine;
    RoutineStep *from = &routine->steps[routine->step];
    RoutineStep *step = &routine->steps[to];

    routine->step = to;
    routine_said = 0;
    SFX_PlayCommon(1);

    if ((from->hmn == step->hmn) && (from->hmn_costume == step->hmn_costume) &&
        (from->cpu == step->cpu) && (from->cpu_costume == step->cpu_costume) && (from->stage == step->stage))
    {
        // Record_MemcardLoad opens the Recording menu from the main one
        MenuData *menu_data = event_vars->menu_gobj->userdata;
        LabMenu_Main.state = EMSTATE_FOCUS;
        menu_data->currMenu = &LabMenu_Main;

        event_vars->Tip_Destroy();
        Record_MemcardLoad(0, step->file);
    }
    else
    {
        MinorScene *match = &(*stc_event_scenes)[1];
        stc_match_decide = match->minor_decide;
        match->minor_decide = Routine_Decide;
        Lab_Exit(0);
    }

    return;
}

void Routine_Think()
{
    Routine *routine = &event_vars->routine;

    if (routine->is_on == 0)
        return;

    // the step's name, without the mark and its number
    if (routine_said == 0)
    {
        char *name = routine->steps[routine->step].name + sizeof(ROUTINE_MARK) - 1;
        while ((*name >= '0') && (*name <= '9'))
            name++;
        while (*name == ' ')
            name++;
        if (event_vars->Tip_Display(ROUTINE_TIP, "Step %d/%d\n%s", routine->step + 1, routine->num, name))
            routine_said = 1;
    }

    // held by itself
    int held = PadGet(stc_hmn_controller, PADGET_MASTER)->held & 0x1FFF;
    if ((held != HSD_BUTTON_DPAD_UP) && (held != HSD_BUTTON_DPAD_DOWN))
    {
        routine_hold = 0;
        return;
    }
    if (routine_hold <= ROUTINE_HOLD)
        routine_hold++;
    if (routine_hold == ROUTINE_HOLD)
    {
        int to = routine->step + ((held == HSD_BUTTON_DPAD_UP) ? 1 : -1);
        if ((to >= 0) && (to < routine->num))
            Routine_Go(to);
        else
            SFX_PlayCommon(3);
    }

    return;
}
