// A routine in the Lab: hold D-Pad Up for the next step, D-Pad Down for the one before. A step never ends by
// itself. The same fighters on the same stage load in place; anything else goes through the character select,
// which opens the step by itself (routine_css.c).

#define ROUTINE_HOLD 60          // frames held
#define ROUTINE_TIP (4 * 60)     // frames a step's name is up

// the event mode's scenes, as the Add SSS To Event Match Scene List code leaves them
static MinorScene **stc_event_scenes = 0x803DB010;
static u8 *stc_minor_next = 0x80479D35;
static void *stc_match_decide;

// a step waits frozen until somebody moves; whoever does, on any port, plays it and every restart of it
#define ROUTINE_BUTTONS (HSD_BUTTON_A | HSD_BUTTON_B | HSD_BUTTON_X | HSD_BUTTON_Y | HSD_TRIGGER_Z | HSD_TRIGGER_L | HSD_TRIGGER_R)
#define ROUTINE_STICK 32   // of 80: a move
#define ROUTINE_TRIGGER 56 // of 140
enum ROUTINE_STATE
{
    ROUTINE_PLAY,
    ROUTINE_SETTLE, // a few frames go by so the stage, the percents and the arrows are drawn, then the start again
    ROUTINE_WAIT,
    ROUTINE_WATCH, // the other line the file carries (HMN slot 2 and the last CPU slot) plays once
};
static u8 routine_state;
#define ROUTINE_OPENING 45 // frames a match's first step runs before it waits
#define ROUTINE_RESTART 3
static u8 routine_settle;
static u8 routine_claimed; // the player is known for this step
static u8 routine_rested;  // ports seen with nothing pressed: a stick resting off center is nobody
static u8 routine_hold;
static int routine_held;
static u8 routine_said;
static u16 routine_cpu_slot;

// After the match: back to the character select instead of out of event mode. Runs while this file is still loaded.
void Routine_Decide(MinorScene *minor)
{
    (*stc_event_scenes)[1].minor_decide = stc_match_decide;
    *stc_minor_next = 0 + 1;
    return;
}

int Routine_IsWaiting()
{
    return routine_state == ROUTINE_WAIT;
}

// The last CPU slot in use when the file carries another line (HMN slot 2 in use), else -1
int Routine_LineSlot()
{
    int last = -1;
    if ((event_vars->routine.is_on == 0) || (rec_data.hmn_inputs[1]->num == 0))
        return -1;
    for (int i = 1; i < REC_SLOTS; i++)
    {
        if (rec_data.cpu_inputs[i]->num != 0)
            last = i;
    }
    return last;
}

// Is it the slot a random pick must leave out?
int Routine_IsLineSlot(RecInputData **input_data, int slot)
{
    return (input_data == rec_data.cpu_inputs) && (slot == Routine_LineSlot());
}

void Routine_SetPort(int port)
{
    // the CPU's recording goes through a port of its own, one with no controller where there is one
    int cpu = -1;
    for (int i = 3; i >= 0; i--)
    {
        if ((i != port) && ((cpu == -1) || (PadGet(i, PADGET_MASTER)->status != 0)))
            cpu = i;
    }

    stc_hmn_controller = port;
    stc_cpu_controller = cpu;
    Savestate *states[] = {rec_state, event_vars->savestate};
    for (int i = 0; i < 2; i++)
    {
        states[i]->ft_state[0].player_block.controller = port;
        states[i]->ft_state[1].player_block.controller = cpu;
    }
    Fighter_GetPlayerblock(0)->controller = port;
    Fighter_GetPlayerblock(1)->controller = cpu;
    event_vars->routine.port = port + 1;

    return;
}

// Back at the start of the step
void Routine_Again()
{
    if (event_vars->routine.is_on == 0)
        return;

    if (routine_state == ROUTINE_WATCH)
    {
        LabOptions_Record[OPTREC_HMNMODE].option_val = 0;
        LabOptions_Record[OPTREC_HMNSLOT].option_val = 1;
        LabOptions_Record[OPTREC_CPUSLOT].option_val = routine_cpu_slot;
    }
    routine_state = ROUTINE_SETTLE;
    routine_settle = ROUTINE_RESTART;
    routine_rested = 0;

    return;
}

void Routine_Watch()
{
    int slot = Routine_LineSlot();
    if (slot == -1)
    {
        SFX_PlayCommon(3);
        return;
    }
    routine_cpu_slot = LabOptions_Record[OPTREC_CPUSLOT].option_val;
    LabOptions_Record[OPTREC_HMNMODE].option_val = 2;
    LabOptions_Record[OPTREC_HMNSLOT].option_val = 2;
    LabOptions_Record[OPTREC_CPUSLOT].option_val = slot + 1;
    routine_state = ROUTINE_WATCH;
    SFX_PlayCommon(1);

    return;
}

// A step opens
void Routine_Init()
{
    routine_hold = 0;
    routine_said = 0;
    routine_claimed = 0;
    routine_state = ROUTINE_PLAY;
    if (event_vars->routine.is_on == 1)
    {
        if (event_vars->routine.port != 0)
            Routine_SetPort(event_vars->routine.port - 1);
        Routine_Again();
        routine_settle = ROUTINE_OPENING;
    }
    return;
}

void Routine_Go(int to)
{
    Routine *routine = &event_vars->routine;
    RoutineStep *from = &routine->steps[routine->step];
    RoutineStep *step = &routine->steps[to];

    routine->step = to;
    if (routine_state == ROUTINE_WATCH)
        Routine_Again();
    routine_state = ROUTINE_PLAY;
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
        Routine_Init();
    }
    else
    {
        MinorScene *match = &(*stc_event_scenes)[1];
        stc_match_decide = match->minor_decide;
        match->minor_decide = Routine_Decide;
        HSD_Update *update = HSD_UPDATE;
        update->pause_develop = 0;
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
        if (event_vars->Tip_Display(ROUTINE_TIP, "%s", name))
            routine_said = 1;
    }

    if ((routine_state == ROUTINE_SETTLE) && (--routine_settle == 0))
    {
        event_vars->Savestate_Load(rec_state);
        routine_state = ROUTINE_WAIT;
    }

    // not with the pause menu up
    if (Pause_CheckStatus(1) == 2)
    {
        routine_hold = 0;
        return;
    }

    int held = 0;
    for (int i = 0; i < 4; i++)
    {
        HSD_Pad *pad = PadGet(i, PADGET_MASTER);
        if ((pad->status != 0) || (routine_claimed && (i != stc_hmn_controller)))
            continue;

        int buttons = pad->held & 0x1FFF;
        int moved = (buttons & ROUTINE_BUTTONS) || (abs(pad->stickX) >= ROUTINE_STICK) || (abs(pad->stickY) >= ROUTINE_STICK) ||
                    (abs(pad->substickX) >= ROUTINE_STICK) || (abs(pad->substickY) >= ROUTINE_STICK) ||
                    (pad->triggerLeft >= ROUTINE_TRIGGER) || (pad->triggerRight >= ROUTINE_TRIGGER);

        // the D-Pad is nobody's move
        if ((buttons == HSD_BUTTON_DPAD_UP) || (buttons == HSD_BUTTON_DPAD_DOWN))
            held = buttons;

        if (moved == 0)
            routine_rested |= 1 << i;
        else if ((routine_state == ROUTINE_WAIT) && (routine_rested & (1 << i)))
        {
            if ((routine_claimed == 0) && (i != stc_hmn_controller))
                Routine_SetPort(i);
            routine_claimed = 1;
            routine_state = ROUTINE_PLAY;
            break;
        }
    }

    // a tap of D-Pad Up before you move: the other line, once
    if ((held == 0) && (routine_held == HSD_BUTTON_DPAD_UP) && (routine_hold > 0) && (routine_hold < ROUTINE_HOLD / 2) &&
        (routine_state == ROUTINE_WAIT))
        Routine_Watch();

    if (held != routine_held)
        routine_hold = 0;
    routine_held = held;
    if (held == 0)
        return;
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
