// Escape a Throw: the opponent grabs you and throws you some way, then comes after you. You escape when you held the
// throw off its angle, did something (a jump, an attack, an air dodge, a tech) soon after you could, and were not hit.

#include "drill.c"

#define ET_NEXT 45           // frames between rounds
#define ET_REACH 9           // they grab from this near,
#define ET_REACH_WIDE 20     // or from here when they come no nearer: two bodies hold each other off, a wide one's sooner
#define ET_HELD_OFF 6        // frames of that
#define ET_HOLD_MIN 6        // frames they hold you before the throw
#define ET_HOLD_MORE 30      //
#define ET_SAFE 20           // frames after you got out in which a hit is still the follow-up
#define ET_DI_MOST 18        // degrees: the most a throw can be bent
#define ET_KIND_DK 3         // his forward throw is a carry
#define ET_LONGEST (15 * 60) //

static char *EtOptions_DI[] = {"Either Way", "Away", "In"};
enum EtOption
{
    ETOPT_FORWARD,
    ETOPT_BACK,
    ETOPT_UP,
    ETOPT_DOWN,
    ETOPT_PERCENT,
    ETOPT_NEED,
    ETOPT_DI,
    ETOPT_WITHIN,
    ETOPT_FOLLOW,
};
static EventOption EtOptions_Main[] = {
    DRILL_OPTION("Forward Throw", "They may use it.", Drill_OnOff, 0),
    DRILL_OPTION("Back Throw", "They may use it.", Drill_OnOff, 0),
    DRILL_OPTION("Up Throw", "They may use it.", Drill_OnOff, 0),
    DRILL_OPTION("Down Throw", "They may use it.", Drill_OnOff, 0),
    DRILL_OPTION_INT("Your Percent", "As a round starts.", 200, 40, "%d%%"),
    DRILL_OPTION_INT("DI Needed", "Degrees your DI turns the throw. 18 is the most.", ET_DI_MOST, 9, "%d Degrees"),
    DRILL_OPTION("DI", "Which way your DI goes.", EtOptions_DI, 0),
    DRILL_OPTION_INT("Act Within", "Frames to act once you can.", 60, 10, "%d Frames"),
    DRILL_OPTION("Follow-Up", "They come after you and attack.", Drill_OnOff, 0),
    DRILL_OPTIONS_END("DI the throw, then jump, attack, air dodge or tech\nas soon as you can, before they hit you.\nD-Pad Left: new round.")
};
static EventMenu EtMenu_Main = {
    .name = "Escape a Throw",
    .option_num = sizeof(EtOptions_Main) / sizeof(EventOption),
    .options = &EtOptions_Main,
};

enum EtState
{
    ET_STANDING, // they walk up and grab
    ET_HELD,     // grabbed, then thrown
    ET_FLYING,   // you were let go of, and cannot act yet
    ET_OUT,      // you acted: is it over?
};
static int et_state;
static int et_wait;      // frames before they do the next thing
static float et_near;    // as they walk up: the nearest they came
static int et_held_off;  // frames since they came nearer
static int et_throw;     // EtOption, the throw they picked
static float et_angle;   // the throw goes this way, degrees from straight away of them, 90 is up
static int et_di;        // degrees you turned it
static int et_is_away;   // away from them
static int et_can;       // frames you could have acted
static int et_out;       // frames since you did
static int et_was_hit;   //

void EscapeThrow_Start()
{
    float dir = (HSD_Randi(2) == 0) ? 1 : -1;
    Drill_Place(HMN, drill.middle.X, 0, dir);
    Drill_Place(CPU, drill.middle.X + (dir * 14), 0, -dir);
    Drill_SetPercent(HMN, EtOptions_Main[ETOPT_PERCENT].option_val);

    int on[4], num = 0;
    for (int i = ETOPT_FORWARD; i <= ETOPT_DOWN; i++)
    {
        if ((EtOptions_Main[i].option_val == 0) && !((i == ETOPT_FORWARD) && (Drill_Get(CPU)->kind == ET_KIND_DK)))
            on[num++] = i;
    }
    et_throw = (num > 0) ? on[HSD_Randi(num)] : ETOPT_DOWN;

    et_state = ET_STANDING;
    et_wait = 20 + HSD_Randi(30);
    et_near = ET_REACH_WIDE;
    et_held_off = 0;
    et_can = 0;
    et_out = 0;
    return;
}

float EscapeThrow_Angle(float x, float y)
{
    return atan2(y, x) / M_1DEGREE;
}

// The frame you leave their hands: how far from the throw's own angle are you going?
void EscapeThrow_Release(FighterData *cpu_data, FighterData *hmn_data)
{
    float x = hmn_data->phys.kb_vel.X, y = hmn_data->phys.kb_vel.Y;
    float gone = EscapeThrow_Angle(Drill_Abs(x), y);
    if (et_angle > 90)
        et_angle = 180 - et_angle; // thrown behind them: seen from that side
    float turned = gone - et_angle;
    et_di = Drill_Abs(turned) + 0.5;
    // lower is further from them, whichever side it is
    et_is_away = (turned < 0);
    return;
}

void EscapeThrow_Press(FighterData *cpu_data, FighterData *hmn_data)
{
    int state = cpu_data->state;
    float dir = Drill_Toward(cpu_data, hmn_data);
    float x = Drill_Abs(hmn_data->phys.pos.X - cpu_data->phys.pos.X);
    float y = hmn_data->phys.pos.Y - cpu_data->phys.pos.Y;

    Drill_Still(cpu_data);
    if (et_state == ET_STANDING)
    {
        if (et_wait > 0)
        {
            et_wait--;
            return;
        }
        // walking and no nearer for it, though you stand there: held off (pushed apart a third of a unit every other frame)
        int is_walk = (state >= ASID_WALKSLOW) && (state <= ASID_WALKFAST);
        int is_stand = (hmn_data->phys.air_state == 0) && (Drill_Abs(hmn_data->phys.self_vel.X) < 0.05);
        if (is_walk && is_stand && (x < ET_REACH_WIDE) && (x > et_near - 0.2) && (x < et_near + 1))
            et_held_off++;
        else
        {
            et_near = x;
            et_held_off = 0;
        }
        if ((x > ET_REACH) && (et_held_off < ET_HELD_OFF) && (state != ASID_CATCH))
            cpu_data->cpu.lstickX = 60 * dir;
        else if ((hmn_data->phys.air_state == 0) && (state != ASID_CATCH) && (cpu_data->input.held == 0))
            cpu_data->cpu.held = PAD_TRIGGER_Z;
    }
    else if (et_state == ET_HELD)
    {
        if (state != ASID_CATCHWAIT)
            return;
        if (et_wait > 0)
        {
            et_wait--;
            return;
        }
        if (et_throw == ETOPT_UP)
            cpu_data->cpu.lstickY = 127;
        else if (et_throw == ETOPT_DOWN)
            cpu_data->cpu.lstickY = -127;
        else
            cpu_data->cpu.lstickX = 127 * cpu_data->facing_direction * ((et_throw == ETOPT_FORWARD) ? 1 : -1);
    }
    else if (EtOptions_Main[ETOPT_FOLLOW].option_val == 0)
    {
        // after you: under you, up to you, and an attack within reach
        int is_ground = (cpu_data->phys.air_state == 0);
        int is_free = is_ground ? ((state >= ASID_WAIT) && (state <= ASID_RUNBRAKE)) : ((state >= ASID_JUMPF) && (state <= ASID_FALLAERIALB));
        if (x > 5)
            cpu_data->cpu.lstickX = 127 * dir;
        if (is_free == 0)
            return;
        if (is_ground && (x < 25) && (y > 12) && (y < 60))
            cpu_data->cpu.held = PAD_BUTTON_X;
        else if ((x < 14) && (Drill_Abs(y) < 16) && (cpu_data->input.held == 0))
        {
            cpu_data->cpu.held = PAD_BUTTON_A;
            if ((is_ground == 0) && (y > 6))
            {
                cpu_data->cpu.lstickX = 0;
                cpu_data->cpu.lstickY = 127;
            }
        }
    }

    return;
}

void EscapeThrow_Play()
{
    FighterData *cpu_data = Drill_Get(CPU);
    FighterData *hmn_data = Drill_Get(HMN);
    int state = hmn_data->state;

    if (Drill_IsDead(cpu_data) || (drill.frame > ET_LONGEST))
    {
        Drill_End(ET_NEXT);
        return;
    }
    EscapeThrow_Press(cpu_data, hmn_data);

    if (et_state == ET_STANDING)
    {
        if (Drill_IsGrabbed(hmn_data))
        {
            et_state = ET_HELD;
            et_wait = ET_HOLD_MIN + HSD_Randi(ET_HOLD_MORE);
        }
        return;
    }

    if (et_state == ET_HELD)
    {
        if (Drill_IsThrown(hmn_data))
        {
            // as long as you are in their hands: the throw as they do it
            et_angle = cpu_data->throw_hitbox[0].angle;
            return;
        }
        if (Drill_IsGrabbed(hmn_data) || (hmn_data->flags.hitlag == 1))
            return;
        if (Drill_IsHurt(hmn_data) == 0)
        {
            // you broke out, or they lost you: another one
            Drill_End(ET_NEXT);
            return;
        }
        if ((hmn_data->phys.kb_vel.X == 0) && (hmn_data->phys.kb_vel.Y == 0))
            return;
        EscapeThrow_Release(cpu_data, hmn_data);
        et_state = ET_FLYING;
        et_was_hit = hmn_data->dmg.instancehitby;
        return;
    }

    // hit again?
    if (Drill_IsGrabbed(hmn_data) || (hmn_data->dmg.instancehitby != et_was_hit))
    {
        Drill_Judge(0, "DI %d: Hit", et_di);
        Drill_End(ET_NEXT);
        return;
    }
    if (Drill_IsDead(hmn_data) || ((et_state == ET_FLYING) && (state >= ASID_DOWNBOUNDU) && (state <= ASID_DOWNSPOTD)))
    {
        Drill_Judge(0, "DI %d: %s", et_di, Drill_IsDead(hmn_data) ? "KO" : "Missed Tech");
        Drill_End(ET_NEXT);
        return;
    }

    if (et_state == ET_FLYING)
    {
        if (hmn_data->flags.hitstun == 1)
            return;
        et_can++;
        if (Drill_IsHurt(hmn_data) || (state == ASID_DAMAGEFALL))
        {
            if (et_can <= EtOptions_Main[ETOPT_WITHIN].option_val)
                return;
            Drill_Judge(0, "DI %d: Late", et_di);
            Drill_End(ET_NEXT);
            return;
        }
        et_state = ET_OUT;
    }

    if (++et_out < ET_SAFE)
        return;
    int way = EtOptions_Main[ETOPT_DI].option_val;
    char *name = (et_di == 0) ? "" : (et_is_away ? " Away" : " In");
    if (et_di < EtOptions_Main[ETOPT_NEED].option_val)
        Drill_Judge(0, "DI %d%s: Not Enough", et_di, name);
    else if ((way != 0) && (et_is_away != (way == 1)))
        Drill_Judge(0, "DI %d%s: Wrong Way", et_di, name);
    else
        Drill_Judge(1, "DI %d%s  Out in %d", et_di, name, et_can);
    Drill_End(ET_NEXT);

    return;
}

void Event_Init(GOBJ *gobj)
{
    Drill_Init("Escaped", EscapeThrow_Start, EscapeThrow_Play);
    return;
}
void Event_Think(GOBJ *event)
{
    Drill_ThinkRound();
    return;
}
static EventMenu *Event_Menu = &EtMenu_Main;
