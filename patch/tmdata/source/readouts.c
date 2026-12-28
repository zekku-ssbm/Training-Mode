// Two readouts whose switches were in the list with nothing behind them (OSD.Powershield, OSD.GrabBreakout in
// ASM/training-mode/Globals.s)

#define READOUT_POWERSHIELD 9
#define READOUT_GRAB 24
#define READOUT_LAST 19 // a process after the fighters moved
typedef struct Readout
{
    u16 shield; // frames since the shield was pressed
    u16 grab;   // frames held
    u16 mash;   // of them, frames the mash took more off the grab than time does
    float grip; // left of the grab, the frame before
    u8 is_hit;  // the shield was hit already
} Readout;
static Readout readouts[6];

void Readouts_Shield(FighterData *data, Readout *out, int is_on)
{
    int state = data->state;
    int is_raised = (state == ASID_GUARDON) || (state == ASID_GUARD) || (state == ASID_GUARDREFLECT);
    int is_reflect = (state == ASID_GUARDREFLECT) && (*(int *)((int)data + 0x2368) != 0);
    if ((is_raised == 0) && (state != ASID_GUARDSETOFF))
    {
        out->shield = 0;
        out->is_hit = 0;
        return;
    }
    if (out->is_hit == 0)
        out->shield++;
    if ((out->is_hit == 0) && ((state == ASID_GUARDSETOFF) || is_reflect))
    {
        out->is_hit = 1;
        // (Melee's own word on a hit taken by the shield in time: 0x221C 0x20)
        int is_power = is_reflect || ((*(u8 *)((int)data + 0x221C) & 0x20) != 0);
        if (is_on)
            Message_Display(READOUT_POWERSHIELD, data->ply, is_power ? MSGCOLOR_GREEN : MSGCOLOR_WHITE, "Powershield\nFrame: %d", out->shield);
    }
    if (is_raised && (is_reflect == 0))
        out->is_hit = 0; // (back from the stun: the next hit is late by the whole time)
    return;
}

void Readouts_Grab(FighterData *data, Readout *out, int is_on)
{
    int state = data->state;
    if ((state >= ASID_CAPTUREPULLEDHI) && (state <= ASID_CAPTUREDAMAGELW))
    {
        if ((out->grab > 0) && (out->grip - data->grab.grab_timer > 1.5))
            out->mash++;
        out->grab++;
        out->grip = data->grab.grab_timer;
        return;
    }
    if ((out->grab > 0) && is_on && ((state == ASID_CAPTURECUT) || (state == ASID_CAPTUREJUMP)))
        Message_Display(READOUT_GRAB, data->ply, MSGCOLOR_WHITE, "Grab Breakout\nFrames: %d\nMash: %d/s", out->grab, (out->mash * 60) / out->grab);
    out->grab = 0;
    out->mash = 0;
    return;
}

void Readouts_Think(GOBJ *gobj)
{
    int on = *(int *)((int)R13_PTR(MEMCARD) + 0x1F24);
    for (int i = 0; i < 6; i++)
    {
        GOBJ *fighter = Fighter_GetGObj(i);
        if (fighter == 0)
            continue;
        FighterData *data = fighter->userdata;
        if (data->flags.hitlag == 0)
        {
            Readouts_Shield(data, &readouts[i], on & (1 << READOUT_POWERSHIELD));
            Readouts_Grab(data, &readouts[i], on & (1 << READOUT_GRAB));
        }
    }
    return;
}

void Readouts_Start()
{
    memset(readouts, 0, sizeof(readouts));
    GObj_AddProc(GObj_Create(0, 7, 0), Readouts_Think, READOUT_LAST);
    return;
}
