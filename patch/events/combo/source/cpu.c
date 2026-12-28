// What the CPU does in Combo Training. This follows the event's assembly step by step (ComboTrainingThink), random numbers
// in the same order, so that with its own options it plays as it always did; what is new is marked.

// 1 or -1: away from you
int Combo_Away(FighterData *cpu_data, FighterData *hmn_data)
{
    return (hmn_data->phys.pos.X - cpu_data->phys.pos.X > 0) ? -1 : 1;
}

// In your hands on the way out of them, DK's throws out of his carry too: DI goes by the throw's angle
int Combo_IsThrown(int state)
{
    return ((state >= ASID_THROWNF) && (state <= ASID_THROWNLWWOMEN)) || ((state >= ASID_THROWNFF) && (state <= ASID_THROWNFLW));
}

int Combo_IsHeld(int state)
{
    return ((state >= ASID_SHOULDEREDWAIT) && (state <= ASID_SHOULDEREDTURN)) ||
           ((state >= ASID_CAPTUREKOOPA) && (state <= ASID_CAPTUREWAITKOOPA)) ||
           ((state >= ASID_CAPTUREKOOPAAIR) && (state <= ASID_CAPTUREWAITKOOPAAIR)) ||
           ((state >= ASID_CAPTUREPULLEDHI) && (state <= ASID_CAPTUREFOOT));
}

int Combo_IsLanded(FighterData *data)
{
    return (data->state == ASID_LANDING) && (data->stateFrame >= data->attr.normal_landing_lag);
}

// Free again
int Combo_IsOut(FighterData *cpu_data)
{
    int state = cpu_data->state;
    return (state == ASID_WAIT) || (state == ASID_FALL) || (state == ASID_JUMPAERIALF) || (state == ASID_JUMPAERIALB) ||
           (state == ASID_CLIFFWAIT) || (state == ASID_OTTOTTO) || Combo_IsLanded(cpu_data) || ((cpu_data->kind == 0xF) && (state == 0x155));
}

int Combo_RandomSide(int value)
{
    return (HSD_Randi(2) == 0) ? value : -value;
}

// The way a throw goes, 1 or -1. DK's back throw out of his carry goes behind him; every other thrower has turned around
int Combo_ThrowSide(FighterData *cpu_data, FighterData *hmn_data)
{
    return ((hmn_data->facing_direction > 0) ? 1 : -1) * ((cpu_data->state == ASID_THROWNFB) ? -1 : 1);
}

// The stick at a right angle to where they go: by the angle of the throw they are in, or of the hit
void Combo_DIStick(int kind, FighterData *cpu_data, FighterData *hmn_data)
{
    cpu_data->cpu.lstickX = 0;
    cpu_data->cpu.lstickY = 0;
    if (kind == COMBODI_RANDOM)
    {
        static u8 picks[] = {255, COMBODI_COMBO, COMBODI_SURVIVAL, COMBODI_SLIGHT, COMBODI_DOWNAWAY, COMBODI_NONE};
        kind = picks[HSD_Randi(6)];
    }

    int is_thrown = Combo_IsThrown(cpu_data->state);
    int throw_side = Combo_ThrowSide(cpu_data, hmn_data);
    // (over DK's shoulder where they are says nothing)
    int away = (cpu_data->state >= ASID_THROWNFF) && is_thrown ? throw_side : Combo_Away(cpu_data, hmn_data);
    int angle = is_thrown ? hmn_data->throw_hitbox[0].angle : cpu_data->dmg.kb_angle;
    switch (kind)
    {
    case (255): // any stick
        cpu_data->cpu.lstickX = Combo_RandomSide(36 + HSD_Randi(91));
        cpu_data->cpu.lstickY = Combo_RandomSide(36 + HSD_Randi(91));
        break;
    case (COMBODI_SLIGHT):
        cpu_data->cpu.lstickX = Combo_RandomSide(36 + HSD_Randi(30));
        cpu_data->cpu.lstickY = Combo_RandomSide(36 + HSD_Randi(30));
        break;
    case (COMBODI_SLIGHTTOWARDS):
        cpu_data->cpu.lstickX = (86 + HSD_Randi(19)) * -throw_side;
        break;
    case (COMBODI_SURVIVAL):
    case (COMBODI_COMBO):
    {
        int is_back = (angle >= 90) && (angle < 269); // (361 is the game's word for "it depends": forward)
        int across = (angle == 361) ? 45 : angle;
        across += ((kind == COMBODI_SURVIVAL) == is_back) ? -90 : 90;
        int x = cos(across * M_1DEGREE) * 127;
        int y = sin(across * M_1DEGREE) * 127;
        if (abs(x) < 36)
            x = 0;
        if (abs(y) < 36)
            y = 0;
        if ((cpu_data->state == ASID_THROWNB) || (cpu_data->state == ASID_THROWNFB))
            // a back throw goes behind where you faced as it began, which is how they face
            x = abs(x) * ((cpu_data->facing_direction > 0) ? 1 : -1) * ((kind == COMBODI_SURVIVAL) ? 1 : -1);
        else if ((kind == COMBODI_COMBO) && is_thrown)
            x = abs(x) * throw_side * (is_back ? -1 : 1);
        else
            x *= away;
        cpu_data->cpu.lstickX = x;
        cpu_data->cpu.lstickY = y;
        break;
    }
    case (COMBODI_DOWNAWAY):
        cpu_data->cpu.lstickX = 89 * away;
        cpu_data->cpu.lstickY = -89;
        cpu_data->cpu.cstickY = -127;
        break;
    case (COMBODI_CENTER): // new
    {
        float dir = is_thrown ? throw_side : away;
        float launch = ((angle == 361) ? 45 : angle) * M_1DEGREE;
        ComboStick stick = Combo_Across(cos(launch) * dir, sin(launch), (cpu_data->phys.pos.X < drill.middle.X) ? 1 : -1, 1, 127);
        cpu_data->cpu.lstickX = stick.x;
        cpu_data->cpu.lstickY = stick.y;
        break;
    }
    }

    if (CB_IS(CbOptions_Data, CBM_SHOWDI, 1) && cpu_data->flags.hitlag)
        event_vars->Message_Display(14, CPU, MSGCOLOR_WHITE, "%s", (kind == 255) ? CbOptions_DI[0] : CbOptions_DI[kind]);
    return;
}

// New. A move of yours that they always use Survival DI against?
int Combo_IsSurvived(FighterData *hmn_data)
{
    int move = Combo_MoveOf(hmn_data->attack_kind);
    return (move != -1) && CB_IS(CbOptions_Survive, move + 1, 1);
}

// New. Hit on the ground beside an edge and not knocked down: DI off it, C-Stick down. 1: done
int Combo_SlideOff(FighterData *cpu_data)
{
    Vec3 ground, left, right;
    int line;
    float x = cpu_data->phys.pos.X, y = cpu_data->phys.pos.Y;
    if (CB_IS(CbOptions_Defense, CBD_SLIDE, 0) || (cpu_data->state >= ASID_DAMAGEFLYHI))
        return 0; // (from there on a hit knocks down)
    // (the hit may have lifted them already: the ground is looked for)
    if (Drill_FindGround(x, y + 5, y - 5, &ground, &line) == 0)
        return 0;
    GrColl_GetLedgeLeft(line, &left);
    GrColl_GetLedgeRight(line, &right);
    float to_left = x - left.X, to_right = right.X - x;
    float side = (to_left < to_right) ? -1 : 1;
    if (((side < 0) ? to_left : to_right) > COMBO_SLIDE_REACH)
        return 0;
    ComboStick stick = Combo_Across(cpu_data->phys.kb_vel.X, cpu_data->phys.kb_vel.Y, side, 0, 127);
    cpu_data->cpu.lstickX = stick.x;
    cpu_data->cpu.lstickY = stick.y;
    cpu_data->cpu.cstickX = 0;
    cpu_data->cpu.cstickY = -127;
    if (CB_IS(CbOptions_Data, CBM_SHOWDI, 1))
        event_vars->Message_Display(14, CPU, MSGCOLOR_WHITE, "Slide-Off DI");
    return 1;
}

// The game takes the stick for held since the last frame: no Smash DI by it
void Combo_HoldStick(FighterData *cpu_data)
{
    cpu_data->input.lstick_x = Combo_StickX(cpu_data);
    cpu_data->input.lstick_y = Combo_StickY(cpu_data);
    return;
}

// New. In hitlag, all but its last frame: Smash DI to the ground, or away. (With DI: only by the DI's own push)
void Combo_SmashDI(FighterData *cpu_data, FighterData *hmn_data)
{
    int way = CbOptions_Defense[CBD_SDIWAY].option_val;
    if (way == 0)
        return;
    int left = cpu_data->dmg.hitlag_frames;
    if (left > cb.hitlag)
    {
        // a hit's first frame
        static u8 chances[] = {1, 2, 3, 0};
        cb.hitlag = left;
        cb.is_sdi = HSD_Randi(3) < chances[CbOptions_Defense[CBD_SDI].option_val];
    }
    if (cb.is_sdi == 0)
        return;

    int tries = CbOptions_Defense[CBD_SDINUM].option_val;
    int to_x = 0, to_y = 0;
    if (way == 1)
    {
        Vec3 ground;
        int line;
        float y = cpu_data->phys.pos.Y;
        if ((cpu_data->phys.air_state == 1) && Drill_FindGround(cpu_data->phys.pos.X, y + 1, y - 100, &ground, &line) &&
            Combo_IsGroundNear(Drill_Abs(y - ground.Y), tries, cb.hitlag - 1))
            to_y = -127;
        else if (CB_IS(CbOptions_Defense, CBD_SDIELSE, 1))
            way = 2;
    }
    if (way == 2)
        to_x = 127 * Combo_Away(cpu_data, hmn_data);
    if (((to_x == 0) && (to_y == 0)) || (Combo_IsSDIFrame(cb.hitlag - left, tries, cb.hitlag - 1) == 0))
        return;
    cpu_data->cpu.lstickX = to_x;
    cpu_data->cpu.lstickY = to_y;
    cpu_data->input.lstick_x = 0;
    cpu_data->input.lstick_y = 0;
    return;
}

void Combo_Tech(FighterData *cpu_data, FighterData *hmn_data)
{
    int kind = Combo_Now(cpu_data)[CBR_TECH].option_val;
    int is_lag = cpu_data->flags.hitlag; // (a direction would spoil the DI)

    if (kind == 0)
    {
        cpu_data->input.timer_LR = 1;
        cpu_data->input.sinceRapidLR = -1;
        if (is_lag)
            return;
        int roll = HSD_Randi(4);
        if (roll != 3)
        {
            cpu_data->cpu.lstickX = (roll == 0) ? 0 : (roll == 1) ? -127 : 127;
            if (roll == 0)
                cpu_data->cpu.lstickY = 0;
            return;
        }
        kind = 1;
    }
    if (kind == 1)
    {
        cpu_data->cpu.held = 0;
        cpu_data->input.timer_LR = -1;
        cpu_data->input.sinceRapidLR = 0;
        return;
    }

    cpu_data->cpu.held = CB_SHIELD;
    cpu_data->input.timer_LR = 0;
    cpu_data->input.sinceRapidLR = -1;
    if (is_lag == 0)
        cpu_data->cpu.lstickX = (kind == 2) ? 0 : 127 * Combo_Away(cpu_data, hmn_data) * ((kind == 3) ? -1 : 1);
    return;
}

void Combo_Mash(FighterData *cpu_data)
{
    int kind = CbOptions_Defense[CBD_MASH].option_val;
    int roll = (kind == 0) ? HSD_Randi(10) : (kind == 1) ? 9 : 0; // 8 a button, 9 the stick too
    if (roll <= 7)
        return;
    if (roll == 9)
    {
        cpu_data->cpu.lstickX = 127;
        B8(cpu_data, 0x1A50) = -1; // (the stick was pushed on this very frame)
    }
    cpu_data->cpu.held = PAD_BUTTON_A;
    cpu_data->input.held = 0;
    return;
}

void Combo_Invincible(GOBJ *cpu)
{
    Fighter_ApplyIntang(cpu, 30);
    Combo_UpdateColor(cpu);
    cb.is_acted = 1;
    return;
}

// New. Off the stage with nothing left to do: back as the computer would
void Combo_Recover(FighterData *cpu_data)
{
    Vec3 ground;
    int line;
    if ((cpu_data->state == ASID_CLIFFWAIT) ||
        ((cpu_data->phys.air_state == 1) &&
         (Drill_FindGround(cpu_data->phys.pos.X, cpu_data->phys.pos.Y + 5, Stage_GetBlastzoneBottom(), &ground, &line) == 0)))
        Drill_Think(cpu_data);
    return;
}

// Which attack gets this fighter out, on the ground and in the air, by the game's internal number: the assembly's list
enum CbAttack
{
    CBA_A,
    CBA_FORWARD,
    CBA_BACK,
    CBA_DOWN,
    CBA_UP,
    CBA_DOWNSMASH,
    CBA_UPB,
    CBA_DOWNB,
};
static u8 cb_attacks[] = {0x00, 0x70, 0x04, 0x66, 0x02, 0x66, 0x00, 0x00, 0x30, 0x00, 0x03, 0x03, 0x04, 0x66, 0x00, 0x73,
                          0x30, 0x00, 0x01, 0x52, 0x00, 0x00, 0x70, 0x00, 0x66, 0x04, 0x00, 0xFF};

void Combo_Attack(GOBJ *cpu, FighterData *cpu_data, FighterData *hmn_data)
{
    int kind = cb_attacks[cpu_data->kind];
    int away = Combo_Away(cpu_data, hmn_data);
    int state = cpu_data->state;
    kind = (cpu_data->phys.air_state == 0) ? (kind >> 4) : (kind & 15);
    cpu_data->input.held = 0;
    if (kind <= CBA_UP)
        cpu_data->cpu.held = PAD_BUTTON_A;
    switch (kind)
    {
    case (CBA_FORWARD):
        cpu_data->cpu.lstickX = -away * 60;
        break;
    case (CBA_BACK):
        cpu_data->cpu.lstickX = away * 60;
        break;
    case (CBA_DOWN): // (the stick goes up for this one too, as it always did)
    case (CBA_UP):
        cpu_data->cpu.lstickY = 60;
        break;
    case (CBA_DOWNSMASH):
        cpu_data->cpu.cstickY = -127;
        break;
    case (CBA_UPB):
        cpu_data->cpu.lstickY = 127;
        cpu_data->cpu.held = PAD_BUTTON_B;
        break;
    case (CBA_DOWNB):
        cpu_data->cpu.lstickY = -127;
        cpu_data->cpu.held = PAD_BUTTON_B;
        break;
    }
    // out, and safe from here on. (A shine on the ground and Rest have no hitbox to go by)
    if (Drill_HasHitbox(cpu_data) || (((cpu_data->kind == 1) || (cpu_data->kind == 0x16)) && (state == 0x168)) ||
        ((cpu_data->kind == 0xF) && (state == 0x171)))
        Combo_Invincible(cpu);
    return;
}

void Combo_Dodge(FighterData *cpu_data)
{
    int state = cpu_data->state;
    if (cpu_data->hurtstatus.script != 0)
    {
        cb.is_acted = 1;
        return;
    }
    if (Combo_IsOut(cpu_data) && (state != ASID_FALL) && (state != ASID_LANDING) && (state != ASID_WAIT))
        cb.is_acted = 1; // out by something else: a jump, the ledge
    if (cpu_data->phys.air_state == 1)
    {
        if ((state >= ASID_DAMAGEHI1) && (state <= ASID_DAMAGEFLYROLL) && (state != ASID_DAMAGEAIR3))
        {
            cpu_data->cpu.lstickX = 127; // out of the tumble first
            return;
        }
        if ((state != ASID_FALL) && (state != ASID_DAMAGEAIR3))
            return;
        cpu_data->cpu.lstickX = 0;
        cpu_data->cpu.held = CB_SHIELD;
        cpu_data->input.held = 0;
        return;
    }
    if ((state == ASID_WAIT) || (state == ASID_GUARDREFLECT) || Combo_IsLanded(cpu_data))
    {
        cpu_data->input.held = 0;
        cpu_data->cpu.held = CB_SHIELD;
        cpu_data->cpu.lstickY = -127;
    }
    return;
}

// New. A jump and nothing else: they can be hit out of it
void Combo_Jump(FighterData *cpu_data)
{
    int state = cpu_data->state;
    int is_air = (cpu_data->phys.air_state == 1);
    // (Kirby's, Jigglypuff's and Yoshi's own are past the common states)
    if (((state >= ASID_JUMPF) && (state <= ASID_JUMPAERIALB)) || (state > ASID_COMMONLAST))
    {
        cb.is_acted = 1;
        Combo_Recover(cpu_data);
        return;
    }
    if (is_air && (cpu_data->jump.jumps_used >= cpu_data->attr.max_jumps))
    {
        Combo_Dodge(cpu_data); // none left
        return;
    }
    cpu_data->input.held = 0;
    cpu_data->cpu.held = PAD_BUTTON_X;
    if (is_air)
        cpu_data->cpu.lstickX = 127 * Combo_Away(cpu_data, Drill_Get(HMN));
    return;
}

// Out of hitstun
void Combo_Action(GOBJ *cpu, FighterData *cpu_data, FighterData *hmn_data)
{
    if (cb.able++ < CbOptions_Defense[CBD_DELAY].option_val)
        return;
    switch (cb.action)
    {
    case (CBACT_DODGE):
        Combo_Dodge(cpu_data);
        break;
    case (CBACT_INVINCIBLE):
        if (cpu_data->phys.air_state == 1)
        {
            cpu_data->cpu.held = PAD_BUTTON_Y;
            cpu_data->input.down = 0;
        }
        Combo_Invincible(cpu);
        break;
    case (CBACT_ATTACK):
        Combo_Attack(cpu, cpu_data, hmn_data);
        break;
    case (CBACT_JUMP):
        Combo_Jump(cpu_data);
        break;
    case (CBACT_SHIELD):
        if ((cpu_data->state >= ASID_GUARDON) && (cpu_data->state <= ASID_GUARD))
            cb.is_acted = 1;
        if (cpu_data->phys.air_state == 0)
            cpu_data->cpu.held = PAD_TRIGGER_R;
        else
            Combo_Recover(cpu_data);
        break;
    default:
        if (Combo_IsOut(cpu_data))
            cb.is_acted = 1; // (free is all there is)
        Combo_Recover(cpu_data);
        break;
    }
    return;
}

// Held, hit, thrown, falling or down. 1: free now, its action is next
int Combo_Hurt(FighterData *cpu_data, FighterData *hmn_data)
{
    int state = cpu_data->state;
    if (Combo_IsOut(cpu_data))
        return 1;
    if ((state == ASID_DOWNWAITU) || (state == ASID_DOWNWAITD))
    {
        if (HSD_Randi(4) == 0)
            cpu_data->cpu.held = PAD_BUTTON_A;
        else
            Combo_DIStick(COMBODI_RANDOM, cpu_data, hmn_data);
        return 0;
    }
    if (Combo_IsHeld(state))
    {
        Combo_Mash(cpu_data);
        return 0;
    }

    int di = Combo_IsSurvived(hmn_data) ? COMBODI_SURVIVAL : Combo_Now(cpu_data)[CBR_DI].option_val;
    if (cpu_data->flags.hitlag)
    {
        if (cpu_data->dmg.hitlag_frames != 1)
        {
            Combo_SmashDI(cpu_data, hmn_data);
            return 0;
        }
        cb.hitlag = 0;
        int sdi = CbOptions_Defense[CBD_SDI].option_val;
        if (CbOptions_Defense[CBD_SDIWAY].option_val != 0)
            sdi = 3; // (that was before)
        if (Combo_IsSurvived(hmn_data) || (Combo_SlideOff(cpu_data) == 0))
            Combo_DIStick((di == COMBODI_SLIGHTTOWARDS) ? COMBODI_RANDOM : di, cpu_data, hmn_data);
        else
            sdi = 3;
        if (sdi == 2)
            return 0;
        if ((sdi == 3) || (HSD_Randi(3) > sdi))
            Combo_HoldStick(cpu_data);
        Combo_Tech(cpu_data, hmn_data);
        return 0;
    }
    if (Combo_IsThrown(state))
    {
        Combo_DIStick(di, cpu_data, hmn_data);
        return 0;
    }
    if (((state < ASID_DAMAGEHI1) || (state > ASID_DAMAGEFLYROLL)) && (state != ASID_DAMAGEFALL))
        return 0;
    if (cpu_data->flags.hitstun)
    {
        if (cpu_data->phys.air_state == 1)
            Combo_Tech(cpu_data, hmn_data);
        return 0;
    }
    if ((cb.action == CBACT_DODGE) && CB_IS(CbOptions_Defense, CBD_DELAY, 0))
    {
        if (cpu_data->phys.air_state == 1)
        {
            // a push of the stick takes them out of the tumble
            cpu_data->cpu.lstickX = 127;
            B32(cpu_data, 0x628) = 0;
            B32(cpu_data, 0x62C) = 0;
            cpu_data->input.timer_lstick_tilt_x = 255;
        }
        else
        {
            cpu_data->cpu.held = CB_SHIELD;
            cpu_data->cpu.lstickY = -127;
        }
    }
    return 1;
}

void Combo_ThinkCPU(GOBJ *cpu, FighterData *cpu_data, FighterData *hmn_data)
{
    int state = cpu_data->state;
    if (((state != ASID_ESCAPEAIR) || (cpu_data->stateFrame > 6)) &&
        (((state >= ASID_CAPTUREPULLEDHI) && (state <= ASID_CAPTUREFOOT)) ||
         (cpu_data->flags.hitlag && (state >= ASID_DAMAGEHI1) && (state <= ASID_DAMAGEFLYROLL))))
    {
        if (cb.cpu != CBCPU_HURT)
            cb.hitlag = 0;
        cb.cpu = CBCPU_HURT;
    }

    if (cb.cpu == CBCPU_HURT)
    {
        // what they will do is up to the range they are in now, and to the menu as it is now
        static u8 picks[] = {CBACT_DODGE, CBACT_ATTACK, CBACT_JUMP, CBACT_SHIELD};
        cb.action = Combo_Now(cpu_data)[CBR_POST].option_val;
        if (Combo_Hurt(cpu_data, hmn_data) == 0)
            return;
        cb.cpu = CBCPU_ACTION;
        cb.able = 0;
        if (cb.action == CBACT_RANDOM)
            cb.action = picks[HSD_Randi(4)];
    }
    if (cb.cpu == CBCPU_ACTION)
        Combo_Action(cpu, cpu_data, hmn_data);
    else if ((cb.cpu == CBCPU_START) && CB_IS(CbOptions_Main, CB_AFTER, COMBOAFTER_KEEP))
        Combo_Recover(cpu_data); // (no new start brings them back)
    return;
}
