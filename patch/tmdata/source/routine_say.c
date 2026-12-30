// A step's card: its name, what to do, what the D-Pad does, and the two bars. It stands in the corner left of the percents,
// where no event draws anything, is as tall as its lines, and is made anew from what is true each frame: it is there while the
// step waits, after every reset too, and gone on the frame you play.
#define CARD_LINES 6       // up to the stocks
#define CARD_CHARS 48
#define CARD_FIT 19        // letters that go on one line
#define CARD_LEFT 7.0      // where it is, in the picture's own 640 by 528
#define CARD_WIDTH 133.0   // up to a percent of three digits: 200% begins at 144
#define CARD_FOOT 522.0    //
#define CARD_MARGIN 6.0    // on every side
#define CARD_TYPE 0.045    // the letters
#define CARD_WATCH 0.062   // what is read while something moves
#define CARD_ROWS 0.039    // the result: a name and its count on one line
#define CARD_CAPS(type) ((type) * 262.0)  // how high they are,
#define CARD_PITCH(type) ((type) * 324.0) // a line,
#define CARD_WIDE(type) ((type) * 0.66)   // and how wide: the same in all of them
#define CARD_BAR 10.0      // a bar and the room above it
#define CARD_GXLINK 20     // nobody else's: the message camera draws nothing down here
#define CARD_X(x) (((x) - 321.0) / 10.9) // in its camera's units, the messages' own
#define CARD_Y(y) ((264.0 - (y)) / 10.9)
#define CARD_NAME (4 * 60)   // frames a drill's card is up
#define CARD_UP (6 * 60)     // frames "Time's Up" is, while you play
#define CARD_DONE (10 * 60)  // and the result
#define CARD_PAGE (3 * 60)   // of more steps than fit, the next ones
#define ROUTINE_BAR_FROM 10 // frames held before its bar shows

typedef struct Card
{
    JOBJ *box[2];  // one over the other: small letters need a darker glass than a drill's count
    Text *left, *right;
    int num;       // lines on it, 0 is hidden
    int made;      // of the ones being written
    float type;    //
    u8 is_bar;     //
    u8 is_over;    // the step's time is up
    int age;       // frames played of what is up for a while only
    char lines[CARD_LINES][2][CARD_CHARS]; // as they stand there
} Card;
static Card card;
static int routine_watched; // the D-Pad button of what is being watched

void Card_BarLine(float from, float to, int color)
{
    float left = CARD_LEFT + CARD_MARGIN, width = CARD_WIDTH - (2 * CARD_MARGIN), y = CARD_Y(CARD_FOOT - CARD_MARGIN - 3);
    PRIM *gx = PRIM_NEW(2, 0x00241306, 0x00001455); // (a line of width 0x24, drawn over what is there by its alpha)
    PRIM_DRAW(gx, CARD_X(left + (width * from)), y, 0, color);
    PRIM_DRAW(gx, CARD_X(left + (width * to)), y, 0, color);
    PRIM_CLOSE();
    return;
}
// How long D-Pad Up or Down is held, and how much of the lead is left: never without the card
void Card_GX(GOBJ *gobj, int pass)
{
    Routine *routine = &stc_event_vars.routine;
    float part;
    int color;
    if ((pass != 2) || (card.num == 0) || (card.is_bar == 0))
        return;
    if ((routine_next != 0) || (routine_hold >= ROUTINE_BAR_FROM))
    {
        part = (routine_next != 0) ? 1 : ((float)routine_hold / ROUTINE_HOLD);
        color = 0xffd020ff;
    }
    else if (routine->lead_all > 0)
    {
        part = (float)routine->lead / routine->lead_all;
        color = 0xffffffff;
    }
    else
        return;
    Card_BarLine(0, part, color);
    Card_BarLine(part, 1, 0x101018ff);
    return;
}

// A match starts: what was drawn in the one before is gone with it
void Card_Start()
{
    memset(&card, 0, sizeof(card));
    return;
}
void Card_StepStart()
{
    card.is_over = 0;
    card.age = 0;
    routine_watched = 0;
    return;
}

Text *Card_NewText(int canvas, int align, float x)
{
    Text *text = Text_CreateText(2, canvas);
    text->kerning = 1;
    text->align = align;
    text->use_aspect = 1;
    text->trans.X = CARD_X(x);
    text->hidden = 1;
    for (int i = 0; i < CARD_LINES; i++)
        Text_AddSubtext(text, 0, i * CARD_PITCH(1) / 10.9, " ");
    return text;
}
void Card_Make()
{
    GOBJ *cam_gobj = GObj_Create(19, 20, 0);
    COBJ *cam_cobj = COBJ_LoadDescSetScissor(stc_event_vars.menu_assets->hud_cobjdesc);
    GObj_AddObject(cam_gobj, R13_U8(-0x3E55), cam_cobj);
    GOBJ_InitCamera(cam_gobj, CObjThink_Common, 7);
    cam_gobj->cobj_links = 1 << CARD_GXLINK;

    for (int i = 0; i < 2; i++)
    {
        GOBJ *gobj = GObj_Create(0, 7, 0);
        JOBJ *bar, *box = JOBJ_LoadJoint(stc_event_vars.menu_assets->message);
        GObj_AddObject(gobj, R13_U8(-0x3E55), box);
        GObj_AddGXLink(gobj, GXLink_Common, CARD_GXLINK, MSG_GXPRI);
        JOBJ_GetChild(box, &bar, 4, -1);
        bar->trans.X = 0; // (a message's time left: none)
        card.box[i] = box;
    }
    GOBJ *bars = GObj_Create(0, 7, 0);
    GObj_AddGXLink(bars, Card_GX, CARD_GXLINK, MSG_GXPRI + 3); // (over the card and its text)
    int canvas = Text_CreateCanvas(2, bars, 14, 15, 0, CARD_GXLINK, MSGTEXT_GXPRI, 19);
    card.left = Card_NewText(canvas, 0, CARD_LEFT + CARD_MARGIN);
    card.right = Card_NewText(canvas, 2, CARD_LEFT + CARD_WIDTH - CARD_MARGIN);
    return;
}

void Card_Hide()
{
    if (card.num == 0)
        return;
    card.num = 0;
    card.is_bar = 0;
    card.left->hidden = 1;
    card.right->hidden = 1;
    for (int i = 0; i < 2; i++)
        JOBJ_SetFlagsAll(card.box[i], JOBJ_HIDDEN);
    return;
}

// The lines, one after the other, then Card_Show with the size of its letters and how much room the right ones take
void Card_Line(char *right, char *left, ...)
{
    char made[2][128];
    va_list args;
    if (card.made >= CARD_LINES)
        return;
    va_start(args, left);
    vsprintf(made[0], left, args);
    va_end(args);
    strcpy(made[1], right);
    for (int i = 0; i < 2; i++)
    {
        made[i][CARD_CHARS - 1] = 0;
        if (strcmp(made[i], card.lines[card.made][i]) == 0)
            continue;
        strcpy(card.lines[card.made][i], made[i]);
        Text_SetText((i == 0) ? card.left : card.right, card.made, (made[i][0] == 0) ? " " : "%s", made[i]);
    }
    card.made++;
    return;
}
void Card_Show(int is_bar, float type, float counts)
{
    if (card.made == 0)
    {
        Card_Hide();
        return;
    }
    int num = card.made;
    while (card.made < CARD_LINES)
        Card_Line("", "");
    if ((num == card.num) && (is_bar == card.is_bar) && (type == card.type))
        return;
    float height = (2 * CARD_MARGIN) + ((num - 1) * CARD_PITCH(type)) + CARD_CAPS(type) + (is_bar ? CARD_BAR : 0);
    float top = CARD_FOOT - height;
    for (int i = 0; i < 2; i++)
    {
        JOBJ *box = card.box[i];
        box->scale.X = CARD_WIDTH / 43.5;
        box->scale.Y = height / 18.3;
        box->scale.Z = 3;
        box->trans.X = CARD_X(CARD_LEFT + (CARD_WIDTH / 2));
        box->trans.Y = CARD_Y(top + (height / 2));
        JOBJ_ClearFlagsAll(box, JOBJ_HIDDEN);
        JOBJ_SetMtxDirtySub(box);
    }
    Text *texts[2] = {card.left, card.right};
    for (int i = 0; i < 2; i++)
    {
        texts[i]->scale.X = CARD_WIDE(type);
        texts[i]->scale.Y = type;
        texts[i]->trans.Y = -CARD_Y(top + CARD_MARGIN - (type * 44));
        texts[i]->aspect.X = (CARD_WIDTH - (2 * CARD_MARGIN) - counts) / 10.9 / CARD_WIDE(type);
    }
    card.left->hidden = card.right->hidden = 0;
    card.num = num;
    card.is_bar = is_bar;
    card.type = type;
    return;
}

// What one of our drills wants, in a sentence
void Card_Drill(EventDesc *event)
{
    static struct
    {
        EventDesc *event;
        char *lines[3];
    } drills[] = {
        {&TechChase, {"Hit or grab", "them before", "they can move."}},
        {&LaserLanding, {"Land right after", "a low laser.", 0}},
        {&EscapeThrow, {"DI the throw", "and act before", "they hit you."}},
        {&FloatCancel, {"Attack out of", "a low float", "and land."}},
    };
    for (int i = 0; i < 4; i++)
    {
        for (int j = 0; (drills[i].event == event) && (j < 3) && (drills[i].lines[j] != 0); j++)
            Card_Line("", drills[i].lines[j]);
    }
    return;
}

// Two things on one line, or on two where they are too long for it
void Card_Pair(char *first, char *second)
{
    if (strlen(first) + 1 + strlen(second) <= CARD_FIT)
        Card_Line("", "%s %s", first, second);
    else
    {
        Card_Line("", "%s", first);
        Card_Line("", "%s", second);
    }
    return;
}
void Card_Name(Routine *routine)
{
    RoutineStep *step = &routine->steps[routine->step];
    char number[16];
    if (routine->num <= 1)
    {
        Card_Line("", "%s", step->name);
        return;
    }
    sprintf(number, "%d of %d", routine->step + 1, routine->num);
    Card_Pair(number, step->name);
    return;
}

// The result: a step's count of tries that were right. A moment has only how often it was started
void Card_Result(Routine *routine)
{
    RoutineBox *box = &routine->box;
    int rows = CARD_LINES - 1, pages = (routine->num + rows - 1) / rows;
    int from = ((box->beat / CARD_PAGE) % pages) * rows;
    Card_Line("", "Routine Done");
    for (int i = from; (i < routine->num) && (i < from + rows); i++)
    {
        char count[24];
        if (routine->steps[i].file == -1)
            sprintf(count, (box->tries[i] == 0) ? "-" : "%d/%d", box->goods[i], box->tries[i]);
        else
            sprintf(count, (box->tries[i] == 1) ? "1 Try" : "%d Tries", box->tries[i]);
        Card_Line(count, "%s", routine->steps[i].name);
    }
    return;
}

void Routine_Say(Routine *routine)
{
    RoutineStep *step = &routine->steps[routine->step];
    char *next = (routine->step + 1 < routine->num) ? routine->steps[routine->step + 1].name : 0;
    int is_waiting = (routine->state == ROUTINEBOX_WAITING), is_bar = 0;
    float type = CARD_TYPE, counts = 0;

    if (card.left == 0)
        Card_Make();
    if ((card.is_over == 0) && (step->seconds > 0) && (routine->box.frames[routine->step] >= step->seconds * 60))
    {
        card.is_over = 1;
        card.age = 0;
    }
    if (is_waiting == 0)
        card.age++;

    card.made = 0;
    int to = routine->step + ((routine_held == HSD_BUTTON_DPAD_UP) ? 1 : -1);
    if (routine->state == ROUTINEBOX_LOADING)
        ;
    else if ((routine_held != 0) && (routine_hold >= ROUTINE_BAR_FROM) && (to >= 0) && (to < routine->num))
    {
        Card_Line("", (to > routine->step) ? "Hold D-Up:" : "Hold D-Down:");
        Card_Line("", "%s", routine->steps[to].name);
        is_bar = 1;
    }
    else if (routine->state == ROUTINEBOX_WATCHING)
    {
        Card_Line("", (routine_watched == HSD_BUTTON_DPAD_UP) ? "Phillip" : "Your Game");
        type = CARD_WATCH;
    }
    else if ((is_waiting == 0) && (routine->lead > 0) && (routine->lead_all > 0))
    {
        Card_Name(routine);
        is_bar = 1;
    }
    else if (card.is_over && (is_waiting || (card.age < ((next != 0) ? CARD_UP : CARD_DONE))))
    {
        if (next != 0)
        {
            Card_Line("", "Time's Up");
            Card_Line("", "Hold D-Up:");
            Card_Line("", "%s", next);
        }
        else
        {
            Card_Result(routine);
            type = CARD_ROWS;
            counts = 26;
        }
    }
    else if (is_waiting)
    {
        Card_Name(routine);
        Card_Line("", "Move to start");
        Card_Pair("D-Down:", "Watch your game");
        if (routine->has_line)
            Card_Pair("D-Up:", "Watch Phillip");
    }
    else if ((step->file == -1) && (card.is_over == 0) && (card.age < CARD_NAME))
    {
        Card_Name(routine);
        Card_Drill(GetEventDesc(step->page, step->event));
        if (next != 0)
            Card_Pair("Next:", next);
    }
    Card_Show(is_bar, type, counts);
    return;
}
