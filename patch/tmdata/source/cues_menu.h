// An event's rows for tmdata/source/cues.c. Include it before the menu; a row's first value is off but where it says
// so, and Event_Init has to say it to the struct then.

void Cues_ChangeFastfall(GOBJ *menu_gobj, int value)
{
    event_vars->cues.fastfall_sound = value;
    return;
}
void Cues_ChangeAct(GOBJ *menu_gobj, int value)
{
    event_vars->cues.act_sound = value;
    return;
}
void Cues_ChangeTint(GOBJ *menu_gobj, int value)
{
    event_vars->cues.tint = value;
    return;
}
void Cues_ChangeHop(GOBJ *menu_gobj, int value)
{
    event_vars->cues.hop = value;
    return;
}
static char *CueValues_OffOn[] = {"Off", "On"};
#define CUE_ROW(title, about, first, change)                                                                              \
    {                                                                                                                     \
        .option_kind = OPTKIND_STRING, .value_num = sizeof(CueValues_OffOn) / 4, .option_val = first,                     \
        .option_name = title, .desc = about, .option_values = CueValues_OffOn, .onOptionChange = change                   \
    }
#define CUE_ROW_FASTFALL CUE_ROW("Fastfall Sound", "A sound on the first frame you can fastfall.", 0, Cues_ChangeFastfall)
#define CUE_ROW_ACT CUE_ROW("Act Sound", "A sound on the first frame you can act.", 0, Cues_ChangeAct)
#define CUE_ROW_TINT CUE_ROW("Color Overlays", "Red: can't act. Green: act now. Yellow: late.\nBlue: can't be hit.", 0, Cues_ChangeTint)
#define CUE_ROW_HOP(first) CUE_ROW("Short Hop Indicator", "Says after each jump if it was a short hop.", first, Cues_ChangeHop)
