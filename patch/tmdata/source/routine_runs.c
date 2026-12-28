// Every try, kept on memory card A in the file MLPRACTICE (zekku/FORMAT.md, "The file of tries"): what it was, right or
// not, when, with whom and the event's own numbers, and how long each step was played. Only where that file is on the
// card and has room for tries; nothing is made here. Written in the background a moment after a try, never while the
// card is in use for something else.

#define RUNS_FILE "MLPRACTICE"
#define RUNS_MAGIC 0x4D4C5031    // MLP1
#define RUNS_RESULTS_MAGIC 0x4D4C5231 // MLR1
#define RUNS_RING_MAGIC 0x4D4C5242 // MLRB
#define RUNS_BLOCK 0x2000        // what a card writes at once
#define RUNS_RESULTS 0x100       // where in the first block
#define RUNS_RING 0x1120
#define RUNS_NEW 32              // tries waiting to be written
#define RUNS_QUIET 15            // frames after a try
#define RUNS_APART 60            // and between two writes: Dolphin puts a card on disk only after a quiet moment
#define RUNS_EVERY (10 * 60)     // frames between writes that only have time played
enum RUNS_KIND
{
    RUNS_NONE,
    RUNS_LCANCEL,
    RUNS_LEDGEDASH,
    RUNS_WAVEDASH,
    RUNS_EDGEGUARD, // no event has it now: tries in a file from before still do
    RUNS_EGGS,
    RUNS_SHINE = 7,
    RUNS_AMSAH,
    RUNS_LEDGETECH,
    RUNS_REVERSAL,
    RUNS_COMBO,
    RUNS_OOLAG,
    RUNS_FASTFALL,
    RUNS_OOHITSTUN,
    RUNS_SDI = 16,
    RUNS_POWERSHIELD,
    RUNS_TECHCHASE,
    RUNS_LASER,
    RUNS_THROW,
    RUNS_FLOATCANCEL,
    RUNS_DASHDANCE,
    RUNS_ONSHIELD,
};
typedef struct Run
{
    u64 time; // OSGetTime
    u32 seq;  // from 1, 0 is an empty place
    u32 frame;
    u8 kind; // RUNS_KIND
    u8 is_good;
    u8 fighter; // external IDs
    u8 stage;
    u8 cpu; // 0xFF is nobody
    u8 flags;
    u16 boot;
    int v0; // the event's own numbers
    s16 v1;
    s16 v2;
} Run; // 0x20
#define RUNS_A_BLOCK (RUNS_BLOCK / sizeof(Run))
typedef struct RunsRing
{
    u32 magic;
    u32 id;
    u32 next;     // the next try's seq
    u32 slot;     // and its place
    u32 capacity; // places
    u16 boots;    // times the game was started on this file
    u16 x16;
    u32 dropped; // tries there was no room to keep until a write
    u32 x1c;
} RunsRing;
typedef struct RunsRow
{
    char name[32];
    u32 tries;
    u32 goods;
    u32 x28[4];
    u32 frames;
    u32 step; // + 1
} RunsRow;
typedef struct RunsResults
{
    u32 magic;
    u32 request;
    u32 writes;
    u32 status; // 1 the game was here, 32 the player left the routine
    u32 row_num;
    u32 scene;
    u32 version;
    u8 step;
    u8 steps_done;
    u8 x1e;
    u8 x1f;
    RunsRow rows[ROUTINE_MAX];
} RunsResults;

static u8 *stc_scene_major = 0x80479D30;
static s32 (*CARD_ReadAsync)(CARDFileInfo *info, void *to, s32 size, s32 at, void *callback) = 0x80357D40;
static s32 (*CARD_WriteAsync)(CARDFileInfo *info, void *from, s32 size, s32 at, void *callback) = 0x803580F0;

enum RUNS_STATE
{
    RUNSTATE_IDLE,
    RUNSTATE_MOUNT,
    RUNSTATE_READRUNS,
    RUNSTATE_WRITERUNS,
    RUNSTATE_READHEAD,
    RUNSTATE_WRITEHEAD,
};
static u8 runs_on; // the file is there
static u8 runs_state;
static volatile u8 runs_done;    // the card is through with what it was asked
static volatile s32 runs_result; // and how it went
static u8 runs_new_num;
static u8 runs_writing; // how many of them are in this write
static u8 runs_is_dirty; // time played that is not written
static u16 runs_wait;  // frames since a try or a write
static u16 runs_apart; // since a write
static u32 runs_writes;
static RunsRing runs_ring;
static CARDFileInfo runs_file;
static Run runs_new[RUNS_NEW];
static u8 runs_space[CARD_WORKAREA_SIZE + RUNS_BLOCK + 32]; // the card's own work area, then a block. Not in a match's
                                                            // memory: a match may end under a write

#define RUNS_WORK ((void *)(((u32)runs_space + 31) & ~31))
#define RUNS_BUFFER ((u8 *)RUNS_WORK + CARD_WORKAREA_SIZE)

void Runs_Callback(s32 chan, s32 result)
{
    runs_result = result;
    runs_done = 1;
    return;
}

// (card A mounted, by RoutineCard_Read) is there a file for them?
void Runs_Find()
{
    CARDFileInfo info;
    if (runs_on || (CARDOpen(0, RUNS_FILE, &info) != CARD_RESULT_READY))
        return;
    if (RoutineCard_ReadAt(&info, &runs_ring, RUNS_RING, sizeof(runs_ring)) && (runs_ring.magic == RUNS_RING_MAGIC) &&
        (runs_ring.capacity >= RUNS_A_BLOCK) && (runs_ring.next > 0) && (runs_ring.slot < runs_ring.capacity))
    {
        runs_on = 1;
        runs_ring.boots++;
        runs_is_dirty = 1;
    }
    CARDClose(&info);
    return;
}

int Runs_Kind(EventDesc *event)
{
    static struct
    {
        EventDesc *event;
        int kind;
    } kinds[] = {
        {&LCancel, RUNS_LCANCEL},
        {&Ledgedash, RUNS_LEDGEDASH},
        {&Wavedash, RUNS_WAVEDASH},
        {&Eggs, RUNS_EGGS},
        {&Multishine, RUNS_SHINE},
        {&AmsahTech, RUNS_AMSAH},
        {&Ledgetech, RUNS_LEDGETECH},
        {&Reversal, RUNS_REVERSAL},
        {&Combo, RUNS_COMBO},
        {&SDI, RUNS_SDI},
        {&Powershield, RUNS_POWERSHIELD},
        {&TechChase, RUNS_TECHCHASE},
        {&LaserLanding, RUNS_LASER},
        {&EscapeThrow, RUNS_THROW},
        {&FloatCancel, RUNS_FLOATCANCEL},
        {&DashDance, RUNS_DASHDANCE},
        {&AttackOnShield, RUNS_ONSHIELD},
    };
    for (int i = 0; i < sizeof(kinds) / sizeof(kinds[0]); i++)
    {
        if (kinds[i].event == event)
            return kinds[i].kind;
    }
    return RUNS_NONE;
}

void Runs_Add(int kind, int is_good, int v0, int v1, int v2)
{
    if ((runs_on == 0) || (kind == RUNS_NONE))
        return;
    if (runs_new_num == RUNS_NEW)
    {
        runs_ring.dropped++;
        return;
    }
    Run *run = &runs_new[runs_new_num++];
    GOBJ *cpu = Fighter_GetGObj(1);
    memset(run, 0, sizeof(Run));
    run->time = OSGetTime();
    run->frame = stc_event_vars.game_timer;
    run->kind = kind;
    run->is_good = (is_good != 0);
    run->fighter = Fighter_GetExternalID(0);
    run->stage = Stage_GetExternalID();
    run->cpu = (cpu != 0) ? Fighter_GetExternalID(1) : 0xFF;
    run->boot = runs_ring.boots;
    run->v0 = v0;
    run->v1 = v1;
    run->v2 = v2;
    if (runs_new_num == 1)
        runs_wait = 0; // (the first that waits: more of them do not put it off)
    return;
}

// The first block as it is on the card, with what is new
int Runs_FillHead()
{
    u8 *block = RUNS_BUFFER;
    RunsResults *results = block + RUNS_RESULTS;
    RunsRing *ring = block + RUNS_RING;
    Routine *routine = &stc_event_vars.routine;
    if ((*(u32 *)block != RUNS_MAGIC) || (ring->magic != RUNS_RING_MAGIC) || (ring->id != runs_ring.id))
        return 0;
    memcpy(ring, &runs_ring, sizeof(runs_ring));

    if (results->magic != RUNS_RESULTS_MAGIC)
        memset(results, 0, sizeof(RunsResults));
    results->magic = RUNS_RESULTS_MAGIC;
    results->request = *(u32 *)(block + 4);
    results->writes = ++runs_writes;
    results->status = 1 | ((routine->is_on == 0) ? 32 : 0);
    results->scene = (stc_scene_major[0] << 8) | stc_scene_major[3];
    results->version = 7;
    results->step = routine->step;
    if (routine->box.self == &routine->box)
    {
        results->row_num = routine->num;
        for (int i = 0; i < routine->num; i++)
        {
            RunsRow *row = &results->rows[i];
            memcpy(row->name, routine->steps[i].name, sizeof(row->name));
            row->tries = (routine->steps[i].file == -1) ? routine->box.tries[i] : 0;
            row->goods = routine->box.goods[i];
            row->frames = routine->box.frames[i];
            row->step = i + 1;
        }
    }
    return 1;
}

void Runs_Stop()
{
    CARDUnmount(0);
    runs_state = RUNSTATE_IDLE;
    runs_wait = 0;
    runs_apart = 0;
    return;
}

void Runs_Ask(int state, s32 asked)
{
    if (asked == CARD_RESULT_READY)
        runs_state = state;
    else
    {
        CARDClose(&runs_file);
        Runs_Stop();
    }
    return;
}

void Runs_ReadHead()
{
    runs_done = 0;
    Runs_Ask(RUNSTATE_READHEAD, CARD_ReadAsync(&runs_file, RUNS_BUFFER, RUNS_BLOCK, 0, Runs_Callback));
    return;
}

void Runs_Begin()
{
    s32 memSize, sectorSize;
    runs_wait = 0;
    if (CARDProbeEx(0, &memSize, &sectorSize) != CARD_RESULT_READY)
        return;
    runs_done = 0;
    if (CARDMountAsync(0, RUNS_WORK, 0, Runs_Callback) == CARD_RESULT_READY)
        runs_state = RUNSTATE_MOUNT;
    return;
}

// The next part of a write, once the card is through with the last
void Runs_Next()
{
    int place = RUNS_BLOCK * (1 + (runs_ring.slot / RUNS_A_BLOCK));
    if (runs_done == 0)
        return;
    if (runs_result != CARD_RESULT_READY)
    {
        if (runs_state != RUNSTATE_MOUNT)
            CARDClose(&runs_file);
        Runs_Stop();
        return;
    }
    switch (runs_state)
    {
    case (RUNSTATE_MOUNT):
    {
        if (CARDOpen(0, RUNS_FILE, &runs_file) != CARD_RESULT_READY)
        {
            runs_on = 0;
            Runs_Stop();
        }
        else if (runs_new_num == 0)
            Runs_ReadHead();
        else
        {
            runs_done = 0;
            Runs_Ask(RUNSTATE_READRUNS, CARD_ReadAsync(&runs_file, RUNS_BUFFER, RUNS_BLOCK, place, Runs_Callback));
        }
        break;
    }
    case (RUNSTATE_READRUNS):
    {
        // (what does not fit in this block waits for the next write)
        Run *runs = RUNS_BUFFER;
        int at = runs_ring.slot % RUNS_A_BLOCK;
        runs_writing = 0;
        while ((runs_writing < runs_new_num) && (at + runs_writing < RUNS_A_BLOCK))
        {
            Run *run = &runs[at + runs_writing];
            *run = runs_new[runs_writing];
            run->seq = runs_ring.next + runs_writing;
            runs_writing++;
        }
        runs_done = 0;
        Runs_Ask(RUNSTATE_WRITERUNS, CARD_WriteAsync(&runs_file, RUNS_BUFFER, RUNS_BLOCK, place, Runs_Callback));
        break;
    }
    case (RUNSTATE_WRITERUNS):
    {
        runs_ring.next += runs_writing;
        runs_ring.slot = (runs_ring.slot + runs_writing) % runs_ring.capacity;
        runs_new_num -= runs_writing;
        for (int i = 0; i < runs_new_num; i++)
            runs_new[i] = runs_new[runs_writing + i];
        Runs_ReadHead();
        break;
    }
    case (RUNSTATE_READHEAD):
    {
        runs_done = 0;
        if (Runs_FillHead())
        {
            runs_is_dirty = 0;
            Runs_Ask(RUNSTATE_WRITEHEAD, CARD_WriteAsync(&runs_file, RUNS_BUFFER, RUNS_BLOCK, 0, Runs_Callback));
        }
        else
        {
            runs_on = 0;
            CARDClose(&runs_file);
            Runs_Stop();
        }
        break;
    }
    case (RUNSTATE_WRITEHEAD):
    {
        CARDClose(&runs_file);
        Runs_Stop();
        break;
    }
    }
    return;
}

int Runs_IsBusy()
{
    return runs_state != RUNSTATE_IDLE;
}

// Every frame of a match. The pause menu's first frame writes what there is (the player may leave from it), and then
// nothing is written while it is up: the Lab uses the card from there
void Runs_Update(int is_playing, int is_menu)
{
    static u8 runs_was_menu;
    int is_first = is_menu && (runs_was_menu == 0);
    runs_was_menu = is_menu;
    if (runs_on == 0)
        return;
    if (is_playing)
        runs_is_dirty = 1;
    if (Runs_IsBusy())
    {
        Runs_Next();
        return;
    }
    if (runs_wait < 0xFFFF)
        runs_wait++;
    if (runs_apart < 0xFFFF)
        runs_apart++;
    if (is_menu && (is_first == 0))
        return;
    if ((runs_new_num > 0) ? (is_first || (((runs_wait >= RUNS_QUIET) || (runs_new_num >= RUNS_NEW / 2)) && (runs_apart >= RUNS_APART)))
                           : (runs_is_dirty && (is_first || (runs_wait >= RUNS_EVERY))))
        Runs_Begin();
    return;
}

// Before anything else uses the card or a scene ends: the write under way is finished, and what is left is written
void Runs_Finish()
{
    int again = 3; // (a card that takes nothing is let be)
    if (runs_on == 0)
        return;
    while (Runs_IsBusy() || ((again > 0) && ((runs_new_num > 0) || runs_is_dirty)))
    {
        if (Runs_IsBusy() == 0)
        {
            again--;
            Runs_Begin();
            if (Runs_IsBusy() == 0)
                return;
        }
        while (runs_done == 0)
            blr2();
        Runs_Next();
    }
    return;
}
