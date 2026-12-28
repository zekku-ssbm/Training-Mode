// What an event's options "Fastfall Sound", "Act Sound", "Color Overlays" and "Short Hop Indicator" do, for the
// player's fighter. The events set event_vars->cues (cues_menu.h), the rules are in cues_logic.h.

#include "cues_logic.h"

#define CUE_SFX 2       // the menu cursor's: short, and nothing else in a match sounds like it
#define CUE_TINT_ID 10  // the color animation the tint stands in the place of
#define CUE_MSG 20      // its own kind of message, so that a new one takes the old one's place

static CueMemory cue_memory;
static GXColor cue_tints[] = {
    {0, 0, 0, 0},
    {255, 40, 40, 110},
    {60, 255, 60, 120},
    {255, 225, 0, 120},
    {70, 130, 255, 130},
};

// The game's overlays of this kind move by themselves; this one is a color that stands
int Cues_IsTint(ColorOverlay *color)
{
    return (color->colanim == CUE_TINT_ID) && (color->ptr1 == 0) && (color->color_enable == 1);
}

void Cues_SetTint(ColorOverlay *color, GXColor *tint)
{
    memset(color, 0, sizeof(*color));
    color->colanim = CUE_TINT_ID;
    color->hex = *tint;
    color->color_red = tint->r;
    color->color_green = tint->g;
    color->color_blue = tint->b;
    color->color_alpha = tint->a;
    color->color_enable = 1;
    return;
}

void Cues_Tint(FighterData *data, int tint)
{
    if (tint != CUETINT_NONE)
        Cues_SetTint(&data->color[0], &cue_tints[tint]);
    else if (Cues_IsTint(&data->color[0]))
        Fighter_ColorRemove(data, 9); // (the slot is emptied, and the game's own is back in it if it has one)
    return;
}

// An item that can't be hit has the same color
void Cues_TintItem(GOBJ *item, int is_intang)
{
    ColorOverlay *color = &((ItemData *)item->userdata)->color;
    if (is_intang)
        Cues_SetTint(color, &cue_tints[CUETINT_INTANG]);
    else if (Cues_IsTint(color))
        memset(color, 0, sizeof(*color));
    return;
}

// Another moment: what was before it says nothing
void Cues_Reset()
{
    memset(&cue_memory, 0, sizeof(cue_memory));
    return;
}

void Cues_Think(GOBJ *gobj)
{
    Cues *cues = &stc_event_vars.cues;
    GOBJ *hmn = Fighter_GetGObj(0);
    if (hmn == 0)
        return;
    FighterData *data = hmn->userdata;

    CueFrame frame;
    frame.state = data->state;
    frame.in_air = data->phys.air_state;
    frame.in_hitstun = data->flags.hitstun;
    frame.is_open = data->flags.x2218_1;
    frame.is_landed = (data->stateFrame >= data->attr.normal_landing_lag) && (data->state_var.stateVar1 != 0);
    frame.is_intang = (data->hurtstatus.script != 0) || (data->hurtstatus.game != 0) ||
                      (data->hurtstatus.ledge_intang_left > 0) || (data->hurtstatus.respawn_intang_left > 0);
    frame.is_falling = (data->phys.self_vel.Y < 0);
    frame.can_fastfall = data->TM.can_fastfall_frames;

    CueSays says;
    int late = ((stc_event_vars.routine.is_on == 1) && (stc_event_vars.routine.steps[stc_event_vars.routine.step].file == -1))
                   ? routine_drill.late
                   : ROUTINE_LATE;
    Cue_Step(&cue_memory, &frame, (cues->on_time >= 0) ? cues->on_time : (late + 1), &says);
    Cue_StepHop(&cue_memory, data->state, data->TM.state_prev[0], data->TM.state_prev[1], data->state_var.stateVar1, &says);

    if ((says.can_act && cues->act_sound) || (says.can_fastfall && cues->fastfall_sound))
    {
        SFX_PlayCommon(CUE_SFX);
        cues->played++;
    }
    if (says.hop && cues->hop)
        Message_Display(CUE_MSG, data->ply, (says.hop == 2) ? MSGCOLOR_GREEN : MSGCOLOR_WHITE, (says.hop == 2) ? "Short Hop" : "Full Hop");
    if (cues->tint || Cues_IsTint(&data->color[0]))
        Cues_Tint(data, cues->tint ? says.tint : CUETINT_NONE);
    cues->hop_was = says.hop ? says.hop : cues->hop_was;
    cues->tint_now = cues->tint ? says.tint : CUETINT_NONE;

    return;
}

// An event with functions of its own starts (before its init, which sets what is on)
void Cues_Init()
{
    Cues *cues = &stc_event_vars.cues;
    memset(cues, 0, sizeof(*cues));
    char *mark = "ZxKxCxUxExSx";
    for (int i = 0; i < 6; i++)
        cues->mark[i] = mark[i * 2];
    cues->on_time = -1;
    Cues_Reset();
    GOBJ *gobj = GObj_Create(0, 7, 0);
    GObj_AddProc(gobj, Cues_Think, 17); // (the fighters are done with their frame, the messages are next)
    return;
}
