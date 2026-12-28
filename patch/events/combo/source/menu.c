// Combo Training's menu. The main page has what everyone sets; what is one step deeper starts out as the event always
// was. The original's options keep their names and values.

static char *CbOptions_DI[] = {"Random DI", "Survival DI", "Combo DI", "Slight DI Random", "Slight DI Towards", "Down and Away DI", "No DI", "Center DI"};
static char *CbOptions_Post[] = {"Airdodge/Spotdodge", "Invincible", "Attack", "Jump", "Shield", "Random", "None"};
static char *CbOptions_Tech[] = {"Random", "Missed Tech", "Tech In Place", "Tech In", "Tech Away"};
static char *CbOptions_After[] = {"Start Over", "Repeat Until Right", "Keep Going"};
static char *CbOptions_SDI[] = {"33% Chance to SDI", "66% Chance to SDI", "Always SDI", "No SDI"};
static char *CbOptions_SDIWay[] = {"With DI", "To the Ground", "Away"};
static char *CbOptions_SDIElse[] = {"With DI", "Away", "No SDI"};
static char *CbOptions_Mash[] = {"Random Mash", "Frame Perfect", "No Mash-Out"};
static char *CbOptions_Goal[] = {"None", "KO", "2 Hits", "3 Hits", "4 Hits", "5 Hits", "6 Hits", "7 Hits", "8 Hits", "9 Hits", "10 Hits"};
static char *CbOptions_Rule[] = {"After Their Action", "45 Frames in Control", "Once They Can Act"};
static char *CbOptions_Place[] = {"Saved Positions", "On Stage", "Platforms", "Anywhere"};
static char *CbOptions_Side[] = {"Saved", "Random"};
static char *CbOptions_Spread[] = {"Off", "Up to 10 More", "Up to 20 More", "Up to 40 More", "Up to 80 More"};
static char *CbOptions_Punch[] = {"Saved", "None", "Full", "Random"};
static char *CbOptions_Ranges[] = {"Off", "Two Ranges", "Three Ranges"};
static char *CbOptions_OffOn[] = {"Off", "On"};
static char *CbOptions_Move[] = {"Jab", "Jab 2", "Jab 3", "Rapid Jab", "Dash Attack", "Forward Tilt", "Up Tilt", "Down Tilt", "Forward Smash",
                                 "Up Smash", "Down Smash", "Neutral Air", "Forward Air", "Back Air", "Up Air", "Down Air", "Neutral B", "Side B",
                                 "Up B", "Down B", "Forward Throw", "Back Throw", "Up Throw", "Down Throw"};
#define CB_MOVES 24
#define CB_THROWS 20 // the throws' place among them

void Combo_ChangeFirst(GOBJ *menu_gobj, int value);
void Combo_ChangePercent(GOBJ *menu_gobj, int value);
void Combo_ChangeOption(GOBJ *menu_gobj, int value);
void Combo_ChangeGoal(GOBJ *menu_gobj, int value);
void Combo_ChangeAllMoves(GOBJ *menu_gobj, int value);
void Combo_SplitAtKnockdown(GOBJ *menu_gobj);

#define CB_CHOICE(title, about, values, first, change)                                                                    \
    {.option_kind = OPTKIND_STRING, .value_num = sizeof(values) / 4, .option_val = first, .option_name = title,           \
     .desc = about, .option_values = values, .onOptionChange = change}
#define CB_NUMBER(title, about, most, first, format, change)                                                              \
    {.option_kind = OPTKIND_INT, .value_num = most + 1, .option_val = first, .option_name = title, .desc = about,         \
     .option_values = format, .onOptionChange = change}
#define CB_PAGE(title, about, page) {.option_kind = OPTKIND_MENU, .menu = page, .option_name = title, .desc = about}
#define CB_PAGEVALUE(title, about, page, value)                                                                           \
    {.option_kind = OPTKIND_MENU, .menu = page, .option_name = title, .desc = about, .option_values = value}
#define CB_MENU(title, page_options) {.name = title, .option_num = sizeof(page_options) / sizeof(EventOption), .options = &page_options}

// By Percent: what they do in a range. The first range is what the main page has
enum CbRangeOption
{
    CBR_DI,
    CBR_POST,
    CBR_TECH,
    CBR_NUM,
};
#define CB_RANGE                                                                                                           \
    {                                                                                                                      \
        CB_CHOICE("DI Behavior", "Their DI when they are hit or thrown.", CbOptions_DI, 0, Combo_ChangeFirst),             \
        CB_CHOICE("Post Hitstun Action", "What they do once they can act.", CbOptions_Post, 0, Combo_ChangeFirst),         \
        CB_CHOICE("Tech Option", "What they do as they land.", CbOptions_Tech, 0, Combo_ChangeFirst),                      \
    }
static EventOption CbOptions_Range1[] = CB_RANGE;
static EventOption CbOptions_Range2[] = CB_RANGE;
static EventOption CbOptions_Range3[] = CB_RANGE;
static EventMenu CbMenu_Range1 = CB_MENU("Range 1", CbOptions_Range1);
static EventMenu CbMenu_Range2 = CB_MENU("Range 2", CbOptions_Range2);
static EventMenu CbMenu_Range3 = CB_MENU("Range 3", CbOptions_Range3);
static EventOption *cb_ranges[] = {CbOptions_Range1, CbOptions_Range2, CbOptions_Range3};
// what the rows that lead to a page, or do something, say is set there (events.c shows it as the value)
static char *cb_di_short[] = {"Random", "Survival", "Combo", "Slight", "Slight In", "Down Away", "None", "Center"};
static char *cb_post_short[] = {"Dodge", "Invincible", "Attack", "Jump", "Shield", "Random", "None"};
static char cb_range_name[COMBO_RANGES][24] = {" ", " ", " "}; // "40 to 79%"
static char cb_range_text[COMBO_RANGES][32] = {" ", " ", " "}; // "Combo, Jump"
static char *cb_range_value[COMBO_RANGES] = {cb_range_text[0], cb_range_text[1], cb_range_text[2]};
static char cb_knockdown_text[24] = " ";
static char *cb_knockdown_value = cb_knockdown_text;
static char *cb_ranges_value = " ";
static char *cb_goal_value = " ";

enum CbMoveOption
{
    CBM_MOVE,
    CBM_STALE,
    CBM_SPLIT,
    CBM_SHOW,
    CBM_SHOWDI,
};
static EventOption CbOptions_Data[] = {
    // (without the throws, the last four: they knock down at any percent)
    {.option_kind = OPTKIND_STRING, .value_num = CB_THROWS, .option_val = 6, .option_name = "Move",
     .desc = "A move of yours. Use it once to have it read.", .option_values = CbOptions_Move, .onOptionChange = Combo_ChangeOption},
    CB_NUMBER("Stale Level", "How many times in a row it was used before.", 9, 0, "%d", Combo_ChangeOption),
    {.option_kind = OPTKIND_FUNC, .option_name = "Knocks Down At", .desc = "A: Range 2 begins here.", .option_values = &cb_knockdown_value,
     .onOptionSelect = Combo_SplitAtKnockdown},
    CB_CHOICE("Show Moves", "Damage, angle and knockback of each move you use.", CbOptions_OffOn, 0, 0),
    CB_CHOICE("Show Their DI", "Say it at every hit.", CbOptions_OffOn, 0, 0),
};
static EventMenu CbMenu_Data = CB_MENU("Knockdown Percent", CbOptions_Data);

enum CbPercentOption
{
    CBP_NUM,
    CBP_SECOND,
    CBP_THIRD,
    CBP_KNOCKDOWN,
    CBP_RANGE1,
    CBP_RANGE2,
    CBP_RANGE3,
};
static EventOption CbOptions_Percent[] = {
    CB_CHOICE("Ranges", "They change what they do at a percent.", CbOptions_Ranges, 0, Combo_ChangeOption),
    CB_NUMBER("Range 2 From", "Where Range 2 begins.", 300, 40, "%d%%", Combo_ChangeOption),
    CB_NUMBER("Range 3 From", "Where Range 3 begins.", 300, 80, "%d%%", Combo_ChangeOption),
    CB_PAGE("Knockdown Percent", "Where a move of yours starts to knock them down.", &CbMenu_Data),
    CB_PAGEVALUE(cb_range_name[0], "What they do in this range.", &CbMenu_Range1, &cb_range_value[0]),
    CB_PAGEVALUE(cb_range_name[1], "What they do in this range.", &CbMenu_Range2, &cb_range_value[1]),
    CB_PAGEVALUE(cb_range_name[2], "What they do in this range.", &CbMenu_Range3, &cb_range_value[2]),
};
static EventMenu CbMenu_Percent = CB_MENU("By Percent", CbOptions_Percent);

enum CbGoalOption
{
    CBG_GOAL,
    CBG_ROW,
    CBG_RULE,
    CBG_WAIT,
};
static EventOption CbOptions_GoalPage[] = {
    CB_CHOICE("Goal", "A combo that reaches it is right. A KO always is.", CbOptions_Goal, 0, Combo_ChangeGoal),
    CB_NUMBER("In a Row", "Repeat Until Right: how many times in a row.", 10, 1, "%d", Combo_ChangeOption),
    CB_CHOICE("Combo Ends", "After Their Action: 30 frames after it.\n45 Frames in Control: as Slippi counts punishes.", CbOptions_Rule, 0, 0),
    CB_NUMBER("Start Over After", "Frames from the end of a combo to the next.", 180, 0, "%d Frames", 0),
    {.option_kind = OPTKIND_FUNC, .option_name = "Reset Count", .desc = "Set the count to zero.", .onOptionSelect = Drill_ClearCount},
};
static EventMenu CbMenu_Goal = CB_MENU("Goal", CbOptions_GoalPage);

enum CbStartOption
{
    CBS_PLACE,
    CBS_SIDE,
    CBS_SPREAD,
    CBS_PUNCH,
};
static EventOption CbOptions_Start[] = {
    CB_CHOICE("Place", "D-Pad Right saves positions, Left loads them,\nDown moves the CPU in front of you.", CbOptions_Place, 0, 0),
    CB_CHOICE("CPU Side", "Which side of you the CPU is on.", CbOptions_Side, 0, 0),
    CB_CHOICE("Random Percent", "Each start adds to CPU Percent.", CbOptions_Spread, 0, 0),
    CB_CHOICE("Giant Punch", "Your charge as Donkey Kong.", CbOptions_Punch, 0, 0),
};
static EventMenu CbMenu_Start = CB_MENU("Start", CbOptions_Start);

#define CB_SURVIVE(title) CB_CHOICE(title, "They use Survival DI against this move.", CbOptions_OffOn, 0, 0)
static EventOption CbOptions_Survive[] = {
    CB_CHOICE("All Moves", "Every move below.", CbOptions_OffOn, 0, Combo_ChangeAllMoves),
    CB_SURVIVE("Jab"),
    CB_SURVIVE("Jab 2"),
    CB_SURVIVE("Jab 3"),
    CB_SURVIVE("Rapid Jab"),
    CB_SURVIVE("Dash Attack"),
    CB_SURVIVE("Forward Tilt"),
    CB_SURVIVE("Up Tilt"),
    CB_SURVIVE("Down Tilt"),
    CB_SURVIVE("Forward Smash"),
    CB_SURVIVE("Up Smash"),
    CB_SURVIVE("Down Smash"),
    CB_SURVIVE("Neutral Air"),
    CB_SURVIVE("Forward Air"),
    CB_SURVIVE("Back Air"),
    CB_SURVIVE("Up Air"),
    CB_SURVIVE("Down Air"),
    CB_SURVIVE("Neutral B"),
    CB_SURVIVE("Side B"),
    CB_SURVIVE("Up B"),
    CB_SURVIVE("Down B"),
    CB_SURVIVE("Forward Throw"),
    CB_SURVIVE("Back Throw"),
    CB_SURVIVE("Up Throw"),
    CB_SURVIVE("Down Throw"),
};
static EventMenu CbMenu_Survive = CB_MENU("Survival DI Moves", CbOptions_Survive);

enum CbDefenseOption
{
    CBD_TECH,
    CBD_SDI,
    CBD_SDIWAY,
    CBD_SDINUM,
    CBD_SDIELSE,
    CBD_SLIDE,
    CBD_SURVIVE,
    CBD_MASH,
    CBD_DELAY,
};
static EventOption CbOptions_Defense[] = {
    CB_CHOICE("Tech Option", "What they do as they land.", CbOptions_Tech, 0, Combo_ChangeFirst),
    CB_CHOICE("SDI Behavior", "How often they Smash DI a hit.", CbOptions_SDI, 0, Combo_ChangeOption),
    CB_CHOICE("SDI Direction", "Where they Smash DI.", CbOptions_SDIWay, 0, Combo_ChangeOption),
    CB_NUMBER("SDI Inputs", "Smash DIs in a hit. Hitlag has room for no more\nthan its frames.", 7, 2, "%d", Combo_ChangeOption),
    CB_CHOICE("If No Ground", "When no ground is near enough to Smash DI to.", CbOptions_SDIElse, 0, 0),
    CB_CHOICE("Slide-Off DI", "At an edge they DI off it when a hit\ndoes not knock them down.", CbOptions_OffOn, 0, 0),
    CB_PAGE("Survival DI Moves", "Moves they always use Survival DI against.", &CbMenu_Survive),
    CB_CHOICE("Grab Mash-Out", "How they get out of a grab.", CbOptions_Mash, 0, 0),
    CB_NUMBER("Action Delay", "Frames they wait before their action.", 60, 0, "%d Frames", 0),
};
static EventMenu CbMenu_Defense = CB_MENU("Defense", CbOptions_Defense);

enum CbOption
{
    CB_PERCENT,
    CB_DI,
    CB_POST,
    CB_AFTER,
    CB_BYPERCENT,
    CB_GOAL,
    CB_START,
    CB_DEFENSE,
    CB_EXIT,
};
static EventOption CbOptions_Main[] = {
    CB_NUMBER("CPU Percent", "As a combo starts. L + D-Pad changes it too.", 999, 0, "%d%%", Combo_ChangePercent),
    CB_CHOICE("DI Behavior", "Their DI when they are hit or thrown.", CbOptions_DI, 0, Combo_ChangeFirst),
    CB_CHOICE("Post Hitstun Action", "What they do once they can act.", CbOptions_Post, 0, Combo_ChangeFirst),
    CB_CHOICE("After a Combo", "Repeat Until Right: the same start until\nyou reach the goal.", CbOptions_After, 0, Combo_ChangeOption),
    CB_PAGEVALUE("By Percent", "They do something else from a percent on.", &CbMenu_Percent, &cb_ranges_value),
    CB_PAGEVALUE("Goal", "Hits or a KO, and the count.", &CbMenu_Goal, &cb_goal_value),
    CB_PAGE("Start", "Place, side and percent.", &CbMenu_Start),
    CB_PAGE("Defense", "Tech, Smash DI, grabs.", &CbMenu_Defense),
    {.option_kind = OPTKIND_FUNC, .option_name = "Exit", .desc = "Return to the Event Selection Screen.", .onOptionSelect = Drill_Exit},
};
static EventMenu CbMenu_Main = CB_MENU("Combo Training", CbOptions_Main);

#define CB_IS(options, option, value) (options[option].option_val == (value))
