// Reads a routine's steps off memory card A. Used as the game starts (events.c) and by the Lab's character select.

#define ROUTINE_READ 0x200

// the drills' file (zekku/FORMAT.md)
#define ROUTINE_FILE "ZKROUTINE"
#define ROUTINE_FILE_MAGIC 0x5A4B4431 // ZKD1
#define ROUTINE_OPTIONS 24 // at most; the file says how many its records have room for
typedef struct RoutineDrill
{
    u8 place;
    u8 option_num;
    u16 seconds;
    u8 hmn;
    u8 hmn_costume;
    u8 cpu;
    u8 cpu_costume;
    s16 stage;
    u8 late; // frames late that are still right, where a drill counts a timing
    u8 x0b;
    int x0c;
    char event[32];
    char name[32];
    struct
    {
        char where[40];
        char value[24];
    } options[ROUTINE_OPTIONS];
} RoutineDrill;
#define ROUTINE_RECORD(options) (0x50 + ((options) * 64))
#define ROUTINE_FILE_FIRST 0x20 // where the records begin
static RoutineDrill routine_drill; // the one that is on
#define ROUTINE_VERS 1

// the start of a recording's header, as lab.h's ExportHeader has it
typedef struct RoutineHeader
{
    u16 version;
    u16 image_width;
    u16 image_height;
    u16 image_fmt;
    u8 hmn;
    u8 hmn_costume;
    u8 cpu;
    u8 cpu_costume;
    u16 stage_external;
    u16 stage_internal;
    u8 month;
    u8 day;
    u16 year;
    u8 hour;
    u8 minute;
    u8 second;
    char filename[32];
} RoutineHeader;

// (blr2 is a call out of this file, so the compiler reads is_done again each time)
void RoutineCard_Wait()
{
    while (stc_memcard_work->is_done == 0)
        blr2();
    return;
}

// A step's own name and seconds out of its file's: "ML !03,300 Combo" -> Combo, 300
void RoutineCard_Name(RoutineStep *step)
{
    char *from = step->name + sizeof(ROUTINE_MARK) - 1;
    int seconds = 0;

    while ((*from >= '0') && (*from <= '9'))
        from++;
    if (*from == ',')
    {
        for (from++; (*from >= '0') && (*from <= '9'); from++)
            seconds = (seconds * 10) + (*from - '0');
    }
    while (*from == ' ')
        from++;

    char *to = step->name;
    while (*from != 0)
        *to++ = *from++;
    *to = 0;
    step->seconds = seconds;

    return;
}

// Puts a step among the ones there, by its number
RoutineStep *RoutineCard_Insert(Routine *routine, int place)
{
    if (routine->num == ROUTINE_MAX)
        return 0;
    int at = routine->num++;
    while ((at > 0) && (place < routine->steps[at - 1].place))
    {
        routine->steps[at] = routine->steps[at - 1];
        at--;
    }
    memset(&routine->steps[at], 0, sizeof(RoutineStep));
    routine->steps[at].place = place;
    return &routine->steps[at];
}

// The event with this name: 1 and its place in the menu, else 0
int RoutineCard_FindEvent(char *name, RoutineStep *step)
{
    for (int page = 0; page <= GetPageNum(); page++)
    {
        for (int event = 0; event <= GetPageEventNum(page); event++)
        {
            // (theirs ends in a new line)
            char *theirs = GetEventName(page, event);
            int length = strlen(name);
            if ((strncmp(theirs, name, length) == 0) && ((theirs[length] == '\n') || (theirs[length] == 0)))
            {
                step->page = page;
                step->event = event;
                return 1;
            }
        }
    }
    return 0;
}

// Reads part of an open file that need not begin on one of the card's 0x200
int RoutineCard_ReadAt(CARDFileInfo *info, void *to, int at, int size)
{
    int from = at & ~(ROUTINE_READ - 1);
    int all = ((at + size + ROUTINE_READ - 1) & ~(ROUTINE_READ - 1)) - from;
    u8 *buffer = calloc(all);
    int is_read = (CARDRead(info, buffer, all, from) == CARD_RESULT_READY);
    if (is_read)
        memcpy(to, buffer + (at - from), size);
    HSD_Free(buffer);
    return is_read;
}

// (the card mounted) record n of the drills' file, or how many it has with n -1
int RoutineCard_DrillRecord(int n, RoutineDrill *drill)
{
    struct
    {
        u32 magic;
        u16 num;
        u16 size;
    } head;
    CARDFileInfo info;
    int got = 0;
    if (CARDOpen(0, ROUTINE_FILE, &info) != CARD_RESULT_READY)
        return 0;
    if (RoutineCard_ReadAt(&info, &head, 0, sizeof(head)) && (head.magic == ROUTINE_FILE_MAGIC) && (head.size >= ROUTINE_RECORD(0)) &&
        (head.size <= ROUTINE_RECORD(ROUTINE_OPTIONS)))
    {
        if (n == -1)
            got = head.num;
        else if (n < head.num)
        {
            memset(drill, 0, sizeof(RoutineDrill));
            got = RoutineCard_ReadAt(&info, drill, ROUTINE_FILE_FIRST + (n * head.size), head.size);
        }
    }
    CARDClose(&info);
    return got;
}

void RoutineCard_ReadDrills(Routine *routine)
{
    int num = RoutineCard_DrillRecord(-1, 0);
    RoutineDrill *drill = calloc(sizeof(RoutineDrill));
    for (int i = 0; (i < num) && (i < ROUTINE_MAX); i++)
    {
        RoutineStep found;
        if ((RoutineCard_DrillRecord(i, drill) == 0) || (RoutineCard_FindEvent(drill->event, &found) == 0))
            continue;
        RoutineStep *step = RoutineCard_Insert(routine, drill->place);
        if (step == 0)
            break;
        step->file = -1;
        step->drill = i;
        step->page = found.page;
        step->event = found.event;
        step->hmn = drill->hmn;
        step->hmn_costume = drill->hmn_costume;
        step->cpu = drill->cpu;
        step->cpu_costume = drill->cpu_costume;
        step->stage = drill->stage;
        step->seconds = drill->seconds;
        memcpy(step->name, drill->name, sizeof(step->name));
        step->name[sizeof(step->name) - 1] = 0;
    }
    HSD_Free(drill);
    return;
}

// A recording's header names Zelda and Sheik as each other where it is made for the original's Import, which opens
// them the wrong way round; this one opens the fighter it is told
u8 RoutineCard_Fighter(u8 kind)
{
    return (kind == 18) ? 19 : (kind == 19) ? 18 : kind;
}

int RoutineCard_Mount()
{
    s32 memSize, sectorSize;
    if (CARDProbeEx(0, &memSize, &sectorSize) != CARD_RESULT_READY)
        return 0;
    stc_memcard_work->is_done = 0;
    if (CARDMountAsync(0, stc_memcard_work->work_area, 0, Memcard_RemovedCallback) != CARD_RESULT_READY)
        return 0;
    RoutineCard_Wait();
    return 1;
}

// One drill, options and all: 1 when it is there
int RoutineCard_ReadDrill(int n, RoutineDrill *drill)
{
    if (RoutineCard_Mount() == 0)
        return 0;
    stc_memcard_work->is_done = 0;
    int got = 0;
    if (CARDCheckAsync(0, Memcard_RemovedCallback) == CARD_RESULT_READY)
    {
        RoutineCard_Wait();
        got = RoutineCard_DrillRecord(n, drill);
    }
    CARDUnmount(0);
    stc_memcard_work->is_done = 0;
    return got;
}

// Lists the steps on card A by their numbers
void RoutineCard_Read(Routine *routine)
{
    int file = 0;

    routine->num = 0;
    if (RoutineCard_Mount() == 0)
        return;

    stc_memcard_work->is_done = 0;
    if (CARDCheckAsync(0, Memcard_RemovedCallback) == CARD_RESULT_READY)
    {
        RoutineCard_Wait();

        void *buffer = calloc(ROUTINE_READ);
        for (int i = 0; i < CARD_MAX_FILE; i++)
        {
            CARDStat stat;
            CARDFileInfo info;
            char file_name[33];

            if (CARDGetStatus(0, i, &stat) != CARD_RESULT_READY)
                continue;
            if ((strncmp(os_info->company, stat.company, sizeof(os_info->company)) != 0) ||
                (strncmp(os_info->gameName, stat.gameName, sizeof(os_info->gameName)) != 0) ||
                (strncmp("TMREC", stat.fileName, 5) != 0))
                continue;

            // counted whether it is a step or not: Record_MemcardLoad counts every recording
            int this_file = file++;

            memcpy(file_name, stat.fileName, 32);
            file_name[32] = 0;
            if (CARDOpen(0, file_name, &info) != CARD_RESULT_READY)
                continue;

            if (CARDRead(&info, buffer, ROUTINE_READ, 0x1E00) == CARD_RESULT_READY)
            {
                Memcard_Deobfuscate(buffer, ROUTINE_READ);
                RoutineHeader *header = buffer + 0x90;

                if ((header->version == ROUTINE_VERS) &&
                    (strncmp(ROUTINE_MARK, header->filename, sizeof(ROUTINE_MARK) - 1) == 0) &&
                    (routine->num < ROUTINE_MAX) && (this_file < 128))
                {
                    int place = 0;
                    for (char *digit = &header->filename[sizeof(ROUTINE_MARK) - 1]; (*digit >= '0') && (*digit <= '9'); digit++)
                        place = (place * 10) + (*digit - '0');
                    RoutineStep *step = RoutineCard_Insert(routine, place);
                    step->file = this_file;
                    step->page = 1; // the Training Lab
                    step->event = 0;
                    step->hmn = RoutineCard_Fighter(header->hmn);
                    step->hmn_costume = header->hmn_costume;
                    step->cpu = RoutineCard_Fighter(header->cpu);
                    step->cpu_costume = header->cpu_costume;
                    step->stage = header->stage_external;
                    memcpy(step->name, header->filename, sizeof(step->name));
                    step->name[sizeof(step->name) - 1] = 0;
                    RoutineCard_Name(step);
                }
            }
            CARDClose(&info);
        }
        HSD_Free(buffer);
        RoutineCard_ReadDrills(routine);
        Runs_Find();
    }

    CARDUnmount(0);
    stc_memcard_work->is_done = 0;

    return;
}
