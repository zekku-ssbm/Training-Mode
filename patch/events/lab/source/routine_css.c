// The Lab's character select with a routine on the card: finds its steps and opens the next one,
// setting what Import > Yes sets. Hold B as the screen comes up to use the screen by hand.

// what zekku looks for in a disc to know it opens routines
#define ROUTINE_BUILD "MLROUTINE1"

#define ROUTINE_WAIT 10 // frames the character select gets to come up

int RoutineCSS_Before(char *a, char *b)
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

// Lists the steps on card A in name order
void RoutineCSS_Read(Routine *routine)
{
    s32 memSize, sectorSize;
    int file = 0;

    routine->num = 0;

    if (CARDProbeEx(0, &memSize, &sectorSize) != CARD_RESULT_READY)
        return;

    stc_memcard_work->is_done = 0;
    if (CARDMountAsync(0, stc_memcard_work->work_area, 0, Memcard_RemovedCallback) != CARD_RESULT_READY)
        return;
    Memcard_Wait();

    stc_memcard_work->is_done = 0;
    if (CARDCheckAsync(0, Memcard_RemovedCallback) == CARD_RESULT_READY)
    {
        Memcard_Wait();

        void *buffer = calloc(CARD_READ_SIZE);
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

            if (CARDRead(&info, buffer, CARD_READ_SIZE, 0x1E00) == CARD_RESULT_READY)
            {
                Memcard_Deobfuscate(buffer, CARD_READ_SIZE);
                ExportHeader *header = buffer + 0x90;

                if ((header->metadata.version == REC_VERS) &&
                    (strncmp(ROUTINE_MARK, header->metadata.filename, sizeof(ROUTINE_MARK) - 1) == 0) &&
                    (routine->num < ROUTINE_MAX) && (this_file < 128))
                {
                    // move the later ones down and put it in its place
                    int at = routine->num;
                    while ((at > 0) && RoutineCSS_Before(header->metadata.filename, routine->steps[at - 1].name))
                    {
                        routine->steps[at] = routine->steps[at - 1];
                        at--;
                    }

                    RoutineStep *step = &routine->steps[at];
                    step->file = this_file;
                    step->hmn = header->metadata.hmn;
                    step->hmn_costume = header->metadata.hmn_costume;
                    step->cpu = header->metadata.cpu;
                    step->cpu_costume = header->metadata.cpu_costume;
                    step->stage = header->metadata.stage_external;
                    memcpy(step->name, header->metadata.filename, sizeof(step->name));
                    step->name[sizeof(step->name) - 1] = 0;
                    routine->num++;
                }
            }
            CARDClose(&info);
        }
        HSD_Free(buffer);
    }

    CARDUnmount(0);
    stc_memcard_work->is_done = 0;

    return;
}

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
    RoutineCSS_Read(routine);
    if (routine->num == 0)
        return;
    if (routine->step >= routine->num)
        routine->step = 0;

    GOBJ *gobj = GObj_Create(4, 5, 0);
    GObj_AddUserData(gobj, 4, HSD_Free, calloc(32));
    GObj_AddProc(gobj, RoutineCSS_Think, 8);

    return;
}
