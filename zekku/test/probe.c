// Test builds only (build.py with TM_PROBE=1): plays a script of inputs and settings that a program outside wrote, one
// frame at a time, and keeps what it asked for of every frame. faults.py beside it is that program.
// It lives in memory a GameCube does not have and Dolphin does, past what the disc asks for (its file table is at 0x818296E0), so the game's own is as in the build a player gets.

#define PROBE_ADDR 0x81900000
#define PROBE_CMDS 2048
#define PROBE_FIELDS 300
#define PROBE_ROWS 1500
#define PROBE_WORDS 301

enum PROBE_OP
{
    PROBE_PAD,    // who: the controller; a: buttons, b: the sticks' four signed bytes, c: the triggers' two bytes
    PROBE_POKE,   // who: a base (below); a: from there, b: the value, c: its bytes
    PROBE_OPTION, // a: the menu (+ 0x100 * the row in it, from 1, of a page within), b: its row, c: the value
    PROBE_SAVE,
    PROBE_LOAD,
    PROBE_PLACE, // who: a fighter; a, b: x and y (floats), c: facing, d: 1 to stand there
    PROBE_CALL,  // a: a function, b, c, d: what it takes (0xF0F0F000 + n: fighter n's gobj)
    PROBE_SAY,   // a readout. a: its kind, b: its queue, c: a number
};
enum PROBE_BASE
{
    PROBE_FT, // 0 to 3: the player, his partner, the opponent, their partner
    PROBE_ABS = 4,
    PROBE_EVENT, // the event's own data
    PROBE_ITEM,  // the newest item's
};
typedef struct ProbeCmd
{
    s16 at;
    u8 op;
    u8 who;
    int a, b, c, d;
} ProbeCmd;
typedef struct ProbeField
{
    u8 base, x1;
    u16 size; // 1, 2 or 4 bytes
    int at;
} ProbeField;
typedef struct Probe
{
    char mark[8];
    int go;    // the script to play, counted up outside
    int done;  // the last one played out
    int tick;  // of the script
    int matches;
    int beat;
    int cmd_num, cmd_next, field_num, length, row_num;
    int menu_num;
    EventMenu *menus[16];
    int x[32];
    ProbeCmd cmds[PROBE_CMDS];
    ProbeField fields[PROBE_FIELDS];
    int rows[PROBE_ROWS][PROBE_WORDS]; // the tick, then the fields
} Probe;
typedef struct ProbePad
{
    int is_on, buttons, before;
    s8 stick[4];
    u8 trigger[2];
} ProbePad;

static ProbePad probe_pads[4];
static int probe_playing; // the script under way
static int (*probe_pause)();
static u8 *probe_padlib = 0x804C1F78;

GOBJ *Probe_Fighter(int slot)
{
    return Fighter_GetSubcharGObj(slot >> 1, slot & 1);
}
void *Probe_Base(int base)
{
    if (base == PROBE_ABS)
        return 0;
    if (base == PROBE_EVENT)
        return (stc_event_vars.event_gobj != 0) ? stc_event_vars.event_gobj->userdata : -1;
    GOBJ *fighter = (base == PROBE_ITEM) ? (*stc_gobj_list)->item : Probe_Fighter(base);
    return (fighter == 0) ? -1 : fighter->userdata;
}

void Probe_WritePads(int kind)
{
    for (int i = 0; i < 4; i++)
    {
        ProbePad *from = &probe_pads[i];
        if (from->is_on == 0)
            continue;
        HSD_Pad *pad = PadGet(i, kind);
        pad->status = 0;
        pad->held = from->buttons;
        pad->heldPrev = from->before;
        pad->down = from->buttons & ~from->before;
        pad->up = from->before & ~from->buttons;
        pad->stickX = from->stick[0];
        pad->stickY = from->stick[1];
        pad->substickX = from->stick[2];
        pad->substickY = from->stick[3];
        pad->fstickX = from->stick[0] / 80.0;
        pad->fstickY = from->stick[1] / 80.0;
        pad->fsubstickX = from->stick[2] / 80.0;
        pad->fsubstickY = from->stick[3] / 80.0;
        pad->triggerLeft = from->trigger[0];
        pad->triggerRight = from->trigger[1];
        pad->ftriggerLeft = (from->trigger[0] >= 140) ? 1 : from->trigger[0] / 140.0;
        pad->ftriggerRight = (from->trigger[1] >= 140) ? 1 : from->trigger[1] / 140.0;

        // what the controller sent, for the controller fixes
        u8 *queue = *(u8 **)(probe_padlib + 8);
        int entry = (probe_padlib[1] + probe_padlib[0] - 1) % probe_padlib[0];
        u8 *raw = &queue[(entry * 0x30) + (i * 0xC)];
        *(u16 *)raw = from->buttons & 0x1FFF;
        memcpy(raw + 2, from->stick, 4);
        raw[6] = from->trigger[0];
        raw[7] = from->trigger[1];
        raw[0xA] = 0;
    }
    return;
}

void Probe_Place(GOBJ *fighter, float x, float y, int facing, int is_ground)
{
    if (fighter == 0)
        return;
    FighterData *data = fighter->userdata;
    Vec3 pos = {x, y, 0};
    int line = -1, kind;
    Vec3 unk;
    if (is_ground && (GrColl_RaycastGround(&pos, &line, &kind, &unk, -1, -1, -1, 0, x, y + 5, x, y - 10, 0) == 0))
        return;
    data->phys.pos = pos;
    data->facing_direction = facing;
    Fighter_KillAllVelocity(fighter);
    if (is_ground)
    {
        data->coll_data.ground_index = line;
        data->phys.air_state = 0;
        Fighter_EnterWait(fighter);
    }
    else
    {
        data->phys.air_state = 1;
        Fighter_EnterFall(fighter);
    }
    data->coll_data.topN_Curr = data->phys.pos;
    Coll_ECBCurrToPrev(&data->coll_data);
    data->cb.Coll(fighter);
    Fighter_CPUInitialize(data, Fighter_GetCPUKind(data->ply), Fighter_GetCPULevel(data->ply), 0);
    return;
}

int Probe_Arg(int arg)
{
    return ((arg & 0xFFFFFF00) == 0xF0F0F000) ? (int)Probe_Fighter(arg & 3) : arg;
}

void Probe_Run(ProbeCmd *cmd)
{
    switch (cmd->op)
    {
    case PROBE_PAD:
    {
        ProbePad *pad = &probe_pads[cmd->who];
        pad->is_on = 1;
        pad->buttons = cmd->a;
        memcpy(pad->stick, &cmd->b, 4);
        pad->trigger[0] = cmd->c >> 8;
        pad->trigger[1] = cmd->c;
        break;
    }
    case PROBE_POKE:
    {
        int base = Probe_Base(cmd->who);
        if (base == -1)
            break;
        if (cmd->c == 1)
            *(u8 *)(base + cmd->a) = cmd->b;
        else if (cmd->c == 2)
            *(u16 *)(base + cmd->a) = cmd->b;
        else
            *(int *)(base + cmd->a) = cmd->b;
        break;
    }
    case PROBE_OPTION:
    {
        EventMenu *menu = *stc_event_vars.evFunction.menu_start;
        if (cmd->a >= 0)
            menu = menu->options[cmd->a & 0xFF].menu;
        if (cmd->a >= 0x100)
            menu = menu->options[(cmd->a >> 8) - 1].menu;
        EventOption *option = &menu->options[cmd->b];
        if (cmd->c == -1) // pressed, not changed
        {
            option->onOptionSelect(stc_event_vars.menu_gobj);
            break;
        }
        option->option_val = cmd->c;
        if (option->onOptionChange != 0)
            option->onOptionChange(stc_event_vars.menu_gobj, cmd->c);
        break;
    }
    case PROBE_SAVE:
        Savestate_Save(stc_savestate);
        break;
    case PROBE_LOAD:
        Savestate_Load(stc_savestate);
        break;
    case PROBE_PLACE:
        Probe_Place(Probe_Fighter(cmd->who), *(float *)&cmd->a, *(float *)&cmd->b, cmd->c, cmd->d);
        break;
    case PROBE_SAY:
        Message_Display(cmd->a, cmd->b, 0, "Readout\n%d", cmd->c);
        break;
    case PROBE_CALL:
    {
        int (*call)(int, int, int) = cmd->a;
        ((Probe *)PROBE_ADDR)->x[0] = call(Probe_Arg(cmd->b), Probe_Arg(cmd->c), Probe_Arg(cmd->d));
        break;
    }
    }
    return;
}

// A tick is a frame shown, also while the game stands still
void Probe_Tick()
{
    Probe *probe = PROBE_ADDR;
    probe->beat++;
    if (probe->go == probe->done)
    {
        memset(probe_pads, 0, sizeof(probe_pads));
        probe->tick = -1;
        probe->cmd_next = 0;
        return;
    }
    if (probe_playing != probe->go)
    {
        memset(probe_pads, 0, sizeof(probe_pads));
        probe_playing = probe->go;
        probe->tick = -1;
        probe->cmd_next = 0;
        probe->row_num = 0;
    }
    probe->tick++;
    for (int i = 0; i < 4; i++)
        probe_pads[i].before = probe_pads[i].buttons;
    while ((probe->cmd_next < probe->cmd_num) && (probe->cmds[probe->cmd_next].at <= probe->tick))
        Probe_Run(&probe->cmds[probe->cmd_next++]);
    if (probe->tick >= probe->length)
        probe->done = probe->go;
    return;
}
int Probe_CheckPause()
{
    Probe_Tick();
    Probe_WritePads(PADGET_MASTER); // (the engine's copy is made from it, after the frame advance took its button off)
    return (probe_pause != 0) ? probe_pause() : 0;
}

void Probe_First(GOBJ *gobj)
{
    HSD_Update *update = HSD_UPDATE;
    if (update->checkPause != Probe_CheckPause)
    {
        probe_pause = update->checkPause;
        update->checkPause = Probe_CheckPause;
    }
    return;
}

void Probe_Last(GOBJ *gobj)
{
    Probe *probe = PROBE_ADDR;
    if ((probe->tick < 0) || (probe->row_num >= PROBE_ROWS))
        return;
    int *row = probe->rows[probe->row_num];
    row[0] = probe->tick;
    for (int i = 0; i < probe->field_num; i++)
    {
        ProbeField *field = &probe->fields[i];
        int base = Probe_Base(field->base);
        if (base == -1)
            row[1 + i] = 0;
        else if (field->size == 1)
            row[1 + i] = *(u8 *)(base + field->at);
        else if (field->size == 2)
            row[1 + i] = *(u16 *)(base + field->at);
        else
            row[1 + i] = *(int *)(base + field->at);
    }
    probe->row_num++;
    return;
}

// The readouts shown so far, and the last one
void Probe_Message(int kind, int queue, char *format, int number)
{
    int *x = ((Probe *)PROBE_ADDR)->x;
    x[2]++;
    x[3] = kind;
    x[4] = queue;
    x[5] = number;
    strncpy(&x[16], format, 63);
    return;
}

void Probe_Start()
{
    Probe *probe = PROBE_ADDR;
    char *mark = "ZKPROBE1";
    if (memcmp(probe->mark, mark, 8) != 0)
    {
        memset(probe, 0, sizeof(Probe) - sizeof(probe->rows));
        memcpy(probe->mark, mark, 8);
    }
    probe->matches++;
    probe->done = probe->go;
    probe->tick = -1;
    probe->x[1] = &stc_event_vars;
    memset(probe_pads, 0, sizeof(probe_pads));
    GOBJ *gobj = GObj_Create(0, 7, 0);
    GObj_AddProc(gobj, Probe_First, 0);
    GObj_AddProc(gobj, Probe_Last, 21);
    return;
}
