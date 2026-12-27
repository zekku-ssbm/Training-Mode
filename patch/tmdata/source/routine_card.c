// Reads a routine's steps off memory card A. Used as the game starts (events.c) and by the Lab's character select.

#define ROUTINE_READ 0x200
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

int RoutineCard_Before(char *a, char *b)
{
    for (int i = 0; i < 32; i++)
    {
        if (a[i] != b[i])
            return (u8)a[i] < (u8)b[i];
        if (a[i] == 0)
            break;
    }
    return 0;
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

// A recording's header names Zelda and Sheik as each other where it is made for the original's Import, which opens
// them the wrong way round; this one opens the fighter it is told
u8 RoutineCard_Fighter(u8 kind)
{
    return (kind == 18) ? 19 : (kind == 19) ? 18 : kind;
}

// Lists the steps on card A in name order
void RoutineCard_Read(Routine *routine)
{
    s32 memSize, sectorSize;
    int file = 0;

    routine->num = 0;

    if (CARDProbeEx(0, &memSize, &sectorSize) != CARD_RESULT_READY)
        return;

    stc_memcard_work->is_done = 0;
    if (CARDMountAsync(0, stc_memcard_work->work_area, 0, Memcard_RemovedCallback) != CARD_RESULT_READY)
        return;
    RoutineCard_Wait();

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
                    // move the later ones down and put it in its place
                    int at = routine->num;
                    while ((at > 0) && RoutineCard_Before(header->filename, routine->steps[at - 1].name))
                    {
                        routine->steps[at] = routine->steps[at - 1];
                        at--;
                    }

                    RoutineStep *step = &routine->steps[at];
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
                    routine->num++;
                }
            }
            CARDClose(&info);
        }
        HSD_Free(buffer);
    }

    for (int i = 0; i < routine->num; i++)
        RoutineCard_Name(&routine->steps[i]);

    CARDUnmount(0);
    stc_memcard_work->is_done = 0;

    return;
}
