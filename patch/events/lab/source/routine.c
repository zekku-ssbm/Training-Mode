// A routine's step in the Lab (tmdata/source/routine.c does the rest): it waits frozen until somebody moves, and
// whoever does, on any port, plays it and every restart of it. A tap of D-Pad Down while it waits plays your own
// recording once, a tap of D-Pad Up the other line the file carries. Another step of the same fighters on the same
// stage loads in place.

#define ROUTINE_BUTTONS (HSD_BUTTON_A | HSD_BUTTON_B | HSD_BUTTON_X | HSD_BUTTON_Y | HSD_TRIGGER_Z | HSD_TRIGGER_L | HSD_TRIGGER_R)
#define ROUTINE_STICK 32   // of 80: a move
#define ROUTINE_TRIGGER 56 // of 140
#define ROUTINE_OPENING 45 // frames a match's first step runs before it waits
#define ROUTINE_RESTART 3
static u8 routine_settle;  // a few frames go by so the stage, the percents and the arrows are drawn, then the start again
static u8 routine_claimed; // the player is known for this step
static u8 routine_rested;  // ports seen with nothing pressed: a stick resting off center is nobody
static u16 routine_cpu_slot;
static u8 routine_is_kept; // the player saved a spot of his own in this step (D-Pad Right)
static u8 routine_to_kept; // and goes back to it (D-Pad Left), not to the step's start
static u8 routine_let_go;  // nothing pressed since the step started

int Routine_IsWaiting()
{
    return (event_vars->routine.is_on == 1) && (event_vars->routine.state == ROUTINEBOX_WAITING);
}

// The last CPU slot in use when the file carries another line (HMN slot 2 in use), else -1
int Routine_LineSlot()
{
    int last = -1;
    if ((event_vars->routine.is_on == 0) || (event_vars->routine.steps[event_vars->routine.step].file == -1) || (rec_data.hmn_inputs[1]->num == 0))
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

// The step's start itself, on the frame it is played from: the frame it was loaded on went by with nobody playing
void Routine_Start()
{
    if (routine_to_kept)
    {
        event_vars->Savestate_Load(event_vars->savestate);
        return;
    }
    event_vars->Savestate_Load(rec_state);
    Extra_Reset();
    return;
}

// Back at the start of the step
void Routine_Again()
{
    Routine *routine = &event_vars->routine;
    if ((routine->is_on == 0) || (routine->steps[routine->step].file == -1))
        return;

    if (routine->state == ROUTINEBOX_WATCHING)
    {
        LabOptions_Record[OPTREC_HMNMODE].option_val = 0;
        LabOptions_Record[OPTREC_HMNSLOT].option_val = 1;
        LabOptions_Record[OPTREC_CPUSLOT].option_val = routine_cpu_slot;
    }
    routine->state = ROUTINEBOX_LOADING;
    routine_settle = ROUTINE_RESTART;
    routine_rested = 0;
    routine_to_kept = 0;

    return;
}

void Routine_AgainKept()
{
    Routine_Again();
    routine_to_kept = routine_is_kept;
    return;
}

void Routine_Keep()
{
    routine_is_kept = event_vars->routine.is_on;
    return;
}

// D-Pad Down: what you did against what they did (the first slots). D-Pad Up: the other line, both its sides
void Routine_Watch(int button)
{
    int slot = 0;
    if (button == HSD_BUTTON_DPAD_UP)
        slot = Routine_LineSlot();
    else if (rec_data.hmn_inputs[0]->num == 0)
        slot = -1;
    if (slot == -1)
    {
        SFX_PlayCommon(3);
        return;
    }
    routine_to_kept = 0;
    routine_cpu_slot = LabOptions_Record[OPTREC_CPUSLOT].option_val;
    LabOptions_Record[OPTREC_HMNMODE].option_val = 2;
    LabOptions_Record[OPTREC_HMNSLOT].option_val = (button == HSD_BUTTON_DPAD_UP) ? 2 : 1;
    LabOptions_Record[OPTREC_CPUSLOT].option_val = slot + 1;
    event_vars->routine.state = ROUTINEBOX_WATCHING;
    Routine_Start();
    SFX_PlayCommon(1);

    return;
}

// The pause menu at its first page (Record_MemcardLoad opens the Recording page from there, and leaves it open)
void Routine_MainMenu()
{
    MenuData *menu_data = event_vars->menu_gobj->userdata;
    LabMenu_Main.state = EMSTATE_FOCUS;
    menu_data->currMenu = &LabMenu_Main;
    return;
}

// A step opens
void Routine_Open(int settle)
{
    Routine *routine = &event_vars->routine;
    routine_is_kept = 0;
    routine_claimed = 0;
    Routine_MainMenu();
    if (routine->port != 0)
        Routine_SetPort(routine->port - 1);
    routine->state = ROUTINEBOX_PLAYING;
    Routine_Again();
    routine_settle = settle;
    routine->has_line = (Routine_LineSlot() != -1);
    if (LabOptions_Record[OPTREC_CPUSLOT].option_val == 0)
        rec_data.cpu_rndm_slot = Record_GetRandomSlot(&rec_data.cpu_inputs);
    return;
}

// Another step without leaving the match
int Routine_Load(RoutineStep *from, RoutineStep *step)
{
    Routine *routine = &event_vars->routine;

    if ((step->file == -1) || (from->hmn != step->hmn) || (from->hmn_costume != step->hmn_costume) || (from->cpu != step->cpu) ||
        (from->cpu_costume != step->cpu_costume) || (from->stage != step->stage))
        return 0;

    if (routine->state == ROUTINEBOX_WATCHING)
        Routine_Again();

    Routine_MainMenu();
    Record_MemcardLoad(0, step->file);
    Routine_Open(ROUTINE_RESTART);

    return 1;
}

void Routine_Init()
{
    Routine *routine = &event_vars->routine;
    // (the Lab as a drill has no recording to wait for)
    if ((routine->is_on == 0) || (routine->steps[routine->step].file == -1))
        return;
    routine->Load = Routine_Load;
    routine->Tap = Routine_Watch;
    Routine_Open(ROUTINE_OPENING);
    return;
}

// (the D-Pad is nobody's move)
int Routine_IsMove(HSD_Pad *pad)
{
    return (pad->held & ROUTINE_BUTTONS) || (abs(pad->stickX) >= ROUTINE_STICK) || (abs(pad->stickY) >= ROUTINE_STICK) ||
           (abs(pad->substickX) >= ROUTINE_STICK) || (abs(pad->substickY) >= ROUTINE_STICK) ||
           (pad->triggerLeft >= ROUTINE_TRIGGER) || (pad->triggerRight >= ROUTINE_TRIGGER);
}

// Your game was being watched: from here on it is played. They go on with what they did in it
void Routine_TakeOver(int port)
{
    if ((routine_claimed == 0) && (port != stc_hmn_controller))
        Routine_SetPort(port);
    routine_claimed = 1;
    LabOptions_Record[OPTREC_HMNMODE].option_val = 0;
    if (routine_cpu_slot == 0)
    {
        LabOptions_Record[OPTREC_CPUSLOT].option_val = 0;
        rec_data.cpu_rndm_slot = 0;
    }
    extra_taken = 1;
    event_vars->routine.state = ROUTINEBOX_PLAYING;
    return;
}

void Routine_Think()
{
    Routine *routine = &event_vars->routine;

    if (routine->is_on == 0)
        return;
    if (routine->steps[routine->step].file == -1)
    {
        // the Lab as a drill: whoever pressed first plays it (tmdata/source/routine.c), and the Lab has to know
        if ((routine->port != 0) && (routine->port - 1 != stc_hmn_controller))
            Routine_SetPort(routine->port - 1);
        return;
    }

    if ((routine->state == ROUTINEBOX_LOADING) && (--routine_settle == 0))
    {
        Routine_Start();
        routine->state = ROUTINEBOX_WAITING;
    }

    // not with the pause menu up
    if (Pause_CheckStatus(1) == 2)
        return;

    // a move takes over while your own game still plays up to the moment, and anywhere in it while you watch it
    routine->lead = (routine->state == ROUTINEBOX_PLAYING) ? Extra_LeadLeft(event_vars->game_timer - rec_state->frame) : 0;
    routine->lead_all = Extra_GetLead();
    if ((routine->state == ROUTINEBOX_PLAYING) && (Extra_GetLead() != 0))
    {
        if (Routine_IsMove(PadGet(stc_hmn_controller, PADGET_MASTER)) == 0)
            routine_let_go = 1;
        else if (routine_let_go)
            extra_taken = 1;
    }
    if ((routine->state == ROUTINEBOX_WATCHING) && (LabOptions_Record[OPTREC_HMNSLOT].option_val == 1))
    {
        for (int i = 0; i < 4; i++)
        {
            HSD_Pad *pad = PadGet(i, PADGET_MASTER);
            if ((pad->status != 0) || (routine_claimed && (i != stc_hmn_controller)))
                continue;
            if (Routine_IsMove(pad) == 0)
                routine_rested |= 1 << i;
            else if (routine_rested & (1 << i))
            {
                Routine_TakeOver(i);
                break;
            }
        }
    }
    if (routine->state != ROUTINEBOX_WAITING)
        return;

    for (int i = 0; i < 4; i++)
    {
        HSD_Pad *pad = PadGet(i, PADGET_MASTER);
        if ((pad->status != 0) || (routine_claimed && (i != stc_hmn_controller)))
            continue;

        if (Routine_IsMove(pad) == 0)
            routine_rested |= 1 << i;
        else if (routine_rested & (1 << i))
        {
            if ((routine_claimed == 0) && (i != stc_hmn_controller))
                Routine_SetPort(i);
            routine_claimed = 1;
            routine->state = ROUTINEBOX_PLAYING;
            routine_let_go = 0; // (the move that started it takes nothing over)
            Routine_Start();
            break;
        }
    }

    return;
}
