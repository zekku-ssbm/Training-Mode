// A routine while a step plays: hold D-Pad Up for the next step, D-Pad Down for the one before. A step never ends
// by itself. Its name, what to press and that its time is up are said in the tip box. The box (RoutineBox) says to a
// program outside where the routine is, and takes its "go to step n". The event itself says when it waits for its
// player and what it does for a tap (routine->state, Load, Tap); another match goes through the character select,
// which opens the step by itself (events/lab/source/routine_css.c).

#define ROUTINE_HOLD 60          // frames held
#define ROUTINE_TAP 30           // shorter than this is a tap
#define ROUTINE_TIP (4 * 60)     // frames a step's name is up
#define ROUTINE_UP (6 * 60)      // frames "Time's Up" is, while you play

// the event mode's scenes, as the Add SSS To Event Match Scene List code leaves them
static MinorScene **stc_event_scenes = 0x803DB010;
static u8 *stc_minor_next = 0x80479D35;
static void *stc_match_decide;

static int routine_held; // the D-Pad button held
static u8 routine_hold;  // for how many frames
static u8 routine_latch; // held since the step before: nothing until it is let go
static u8 routine_said;  // the step's name was up
static u8 routine_over;  // its time is up: 1 to say, 2 said
static u8 routine_was;   // the state a frame ago

// After the match: back to the character select instead of out of event mode
void Routine_Decide(MinorScene *minor)
{
    (*stc_event_scenes)[1].minor_decide = stc_match_decide;
    *stc_minor_next = 0 + 1;
    return;
}

// A step starts
void Routine_StepStart(Routine *routine)
{
    routine_held = 0;
    routine_hold = 0;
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
    if (routine->is_on == 0)
        return;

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

    MinorScene *match = &(*stc_event_scenes)[1];
    if (match->minor_decide != Routine_Decide)
    {
        stc_match_decide = match->minor_decide;
        match->minor_decide = Routine_Decide;
    }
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

// A drill's try is over. Any event may call it (event_vars->Drill_Count), in a routine or not
void Routine_Count(int is_good)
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

// Every frame of a match, the paused ones too
void Routine_Update()
{
    Routine *routine = &stc_event_vars.routine;
    RoutineBox *box = &routine->box;

    if (routine->is_on == 0)
        return;

    // the box
    int is_menu = (Pause_CheckStatus(1) == 2);
    box->beat++;
    if (box->taken != box->answer)
        box->answer = box->taken; // (the step asked for plays its first frame)
    box->state = is_menu ? ROUTINEBOX_MENU : routine->state;
    if ((is_menu == 0) && ((routine->state == ROUTINEBOX_PLAYING) || (routine->state == ROUTINEBOX_WATCHING)))
        box->frames[routine->step]++;
    if ((routine_was == ROUTINEBOX_WAITING) && (routine->state == ROUTINEBOX_PLAYING))
        box->tries[routine->step]++;
    routine_was = routine->state;

    if (box->ask != box->taken)
    {
        int to = box->ask_step;
        box->taken = box->ask;
        if ((to != routine->step) && (to < routine->num))
        {
            Routine_Go(routine, to);
            return;
        }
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
            Routine_Go(routine, to);
        else
            SFX_PlayCommon(3);
    }

    return;
}
