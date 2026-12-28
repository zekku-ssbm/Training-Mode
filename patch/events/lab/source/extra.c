// What a recording's file carries behind its own data (zekku/FORMAT.md; a file without it plays as
// before): the random seed and the controllers' own sticks of every frame, the heights of Fountain of Dreams' side
// platforms, the items in hand or in the air at the start. All numbers count from the first byte of this data.

#define EXTRA_MAGIC 0x5A4B5831 // ZKX1
typedef struct ExtraHead
{
    u32 magic;
    u16 length;
    u8 tracks;
    u8 item_num;
    s32 frame; // the replay's frame the save state is on
    u16 items;
    u16 flags; // EXTRA_SECOND and on
    u8 chances[6]; // the CPU's slots', for a random pick; all 0 is as often each
    u16 lead;      // your own recording plays this many frames before the controller is yours
} ExtraHead;
typedef struct ExtraTrack
{
    u16 frames;
    u16 seeds;     // u32 a frame, the seed as the frame starts; one alone when there is a step
    u16 draws;     // u8 a frame, random numbers drawn from there to the fighters' input, 255 is not known
    u16 raw;       // s8[4] a frame, both controllers' own stick, X and Y
    u16 moves;     // ExtraMove
    u16 move_num;
    u32 seed_step; // what each frame's seed is more than the one before
    float height[2]; // the platforms before the save state's frame
    u8 hidden[2];
    u8 parts;
    u8 x1b;
} ExtraTrack;
typedef struct ExtraMove
{
    u16 frame; // from the save state's, 0
    u8 side;   // 0 left
    u8 hidden;
    float height;
    float step; // a frame, from the next one on
} ExtraMove;

#define EXTRA_RANDALL 1 // ExtraTrack.parts
#define EXTRA_FOUNTAIN 2
#define EXTRA_NOCARDINALS 4 // the game was played without the fix that makes a stick at an axis' end 1.0
typedef struct ExtraItem
{
    u8 ply; // 0 the player's
    u8 x1;
    u16 kind;
    u8 face; // a turnip's
    u8 state;
    u16 is_flying; // else in the fighter's hand
    float timer;   // frames it has left
    float x, y;
    float facing;
    float vel_x, vel_y;
    u16 instance; // the attack it hits with
    u8 attack;
    u8 x23;
} ExtraItem;

static u8 *extra;         // the file's data, 0 for none
static int extra_frame;   // the frame last played
static u16 extra_move;    // the next move
static float extra_height[2];
static float extra_step[2];
static u8 extra_hidden[2];

static u32 **stc_seed = 0x804D5F94;
static u8 *stc_padlib = 0x804C1F78; // qnum, qread, qwrite, qcount, type, queue

// The Fountain's platform gobj as Melee has it (grIzumi)
typedef struct IzumiPlat
{
    s16 state; // 0 still, 1 waits, 2 moves to a height, 3 goes under, 4 is under
    s16 timer;
    s16 joint;
    s16 xa;
    JOBJ *jobj;
    float height;
    float target;
} IzumiPlat;
static void (*Izumi_PlatThink)(GOBJ *gobj) = 0x801CC358;
static void (*Stage_PlayAnim)(GOBJ *gobj, int joint, int kind, int unk, float frame, float rate) = 0x801C7FF8;
#define IZUMI_PLAT 4 // its map gobj id

// The game takes the fighters in the order of their ports, and who comes first shows (a fighter who jumps out of the
// other's way before it is pushed). Here the player is always made first: the other way round where the game had it so
static void (*GObj_Reorder)(int kind, GOBJ *gobj, int p_link, int p_priority, GOBJ *position) = 0x8039032C;
#define EXTRA_SECOND 1 // the player's port came after the other's in the game
#define EXTRA_PORTS 0x100 // the two bits over it are the player's port, the next two the opponent's
#define EXTRA_TURNED 2 // the player turned around since his state began; the next bit: the opponent did
void Extra_SetOrder(int is_second)
{
    int last = is_second ? 0 : 1;
    for (int i = 0; i < 2; i++)
    {
        GOBJ *gobj = Fighter_GetSubcharGObj(last, i);
        if (gobj != 0)
            GObj_Reorder(0, gobj, gobj->p_link, gobj->p_priority, 0); // to the end of those with its priority
    }
    return;
}

// Does the player's own recording play this frame, before the controller is his? Until the lead is over, or his first
// press in it
static u8 extra_taken; // the controller is his
int Extra_IsLead(int frame)
{
    ExtraHead *head = extra;
    if ((head == 0) || (head->lead == 0) || extra_taken || (LabOptions_Record[OPTREC_HMNMODE].option_val != 0))
        return 0;
    if (frame > head->lead)
    {
        extra_taken = 1;
        return 0;
    }
    return 1;
}
int Extra_LeadLeft(int frame)
{
    return ((Extra_IsLead(frame) == 0) || (frame < 0)) ? 0 : (((ExtraHead *)extra)->lead - frame);
}
int Extra_GetLead()
{
    ExtraHead *head = extra;
    return ((head == 0) || extra_taken) ? 0 : head->lead;
}

// A CPU slot by the file's chances, -1 when it has none
int Extra_PickSlot()
{
    ExtraHead *head = extra;
    int all = 0;
    if (head == 0)
        return -1;
    for (int i = 0; i < 6; i++)
        all += head->chances[i];
    if (all == 0)
        return -1;
    int pick = (u32)OSGetTick() % all;
    for (int i = 0; i < 6; i++)
    {
        pick -= head->chances[i];
        if (pick < 0)
            return i;
    }
    return -1;
}

ExtraTrack *Extra_GetTrack()
{
    ExtraHead *head = extra;
    int line = (LabOptions_Record[OPTREC_HMNMODE].option_val == 2) && (LabOptions_Record[OPTREC_HMNSLOT].option_val == 2);
    if (line && (head->tracks > 1))
        return extra + sizeof(ExtraHead) + sizeof(ExtraTrack);
    return extra + sizeof(ExtraHead);
}

void Extra_Load(u8 *data, int size)
{
    if (extra != 0)
    {
        HSD_Free(extra);
        extra = 0;
    }
    ExtraHead head;
    if (size < sizeof(ExtraHead))
        return;
    memcpy(&head, data, sizeof(ExtraHead));
    Extra_SetOrder((head.magic == EXTRA_MAGIC) && (head.flags & EXTRA_SECOND));
    if ((head.magic != EXTRA_MAGIC) || (head.length > size))
        return;
    extra = calloc(head.length);
    memcpy(extra, data, head.length);
    extra_frame = -1;
    return;
}

// Puts the platforms where they are: Melee's own think moves the model and the ground
void Extra_SetPlatforms(int is_think)
{
    for (GOBJ *gobj = (*stc_gobj_list)->cobj; gobj != 0; gobj = gobj->next)
    {
        map_gobjData *map_data = gobj->userdata;
        if ((map_data == 0) || (map_data->map_gobjID != IZUMI_PLAT))
            continue;

        JOBJ *jobj = gobj->hsd_object;
        IzumiPlat *plat = &map_data->xc4;
        int side = (jobj->trans.X > 0);
        if (extra_hidden[side])
        {
            // under the floor: Melee's state 3 hides it, 4 counts down
            if (plat->state != 4)
                plat->state = 3;
            plat->timer = 1000;
        }
        else
        {
            if (plat->state == 4)
            {
                JOBJ_ClearFlagsAll(jobj, JOBJ_HIDDEN);
                Stage_PlayAnim(gobj, 0, 7, 0, 0, 1);
            }
            plat->state = 2;
            plat->height = extra_height[side];
            plat->target = extra_height[side];
        }
        if (is_think)
            Izumi_PlatThink(gobj);
    }
    return;
}

void Extra_Move(ExtraTrack *track, int frame)
{
    ExtraMove *moves = extra + track->moves;
    for (int i = 0; i < 2; i++)
        extra_height[i] += extra_step[i];
    while ((extra_move < track->move_num) && (moves[extra_move].frame <= frame))
    {
        ExtraMove *move = &moves[extra_move++];
        extra_hidden[move->side] = move->hidden;
        extra_height[move->side] = move->height;
        extra_step[move->side] = move->step;
    }
    return;
}

// Melee's own ways to make them
static GOBJ *(*Turnip_Create)(GOBJ *fighter, Vec3 *pos, int bone, int kind, float facing) = 0x802BD4AC;
static void (*Turnip_SetFace)(GOBJ *item, int x1, float face) = 0x80273670;
static void (*Laser_Create)(GOBJ *fighter, Vec3 *pos, int state, int kind, float angle, float speed) = 0x8029C504;
static GOBJ *(*Needle_Create)(GOBJ *fighter, Vec3 *pos, int kind, float facing) = 0x802AFD8C;
static void (*Needle_Throw)(GOBJ *item, GOBJ *fighter, int kind) = 0x802AFEA8;
static void (*Fighter_HoldItem)(GOBJ *fighter, int x1) = 0x80094818;
static void (*Peach_DropTurnip)(GOBJ *fighter) = 0x8011B704;
#define ITKIND_TURNIP 99
#define ITKIND_NEEDLE 79

void Extra_HoldItem(GOBJ *fighter, ExtraItem *saved)
{
    FighterData *fighter_data = fighter->userdata;
    if (fighter_data->heldItem != 0)
        return;
    // the bone Melee holds it by
    int part = *(u8 *)(*(int *)((int)fighter_data->ftData + 0x8) + 0x10);
    Vec3 pos = fighter_data->phys.pos;
    GOBJ *item = Turnip_Create(fighter, &pos, part, saved->kind, fighter_data->facing_direction);
    if (item == 0)
        return;

    ItemData *item_data = item->userdata;
    fighter_data->heldItem = item;
    if (saved->kind == ITKIND_TURNIP)
    {
        // its face: what it hits for, and the look
        int *vars = (int)item_data + 0xDD4;
        int *attr = *(int *)(*(int *)((int)item_data + 0xC4) + 0x4);
        vars[1] = saved->face;
        vars[2] = attr[2 + (saved->face * 2) + 1];
        Turnip_SetFace(item, 0, saved->face);
        if (fighter_data->kind == 9)
        {
            *(GOBJ **)((int)fighter_data + 0x2248) = item;
            fighter_data->cb.OnDeath2 = Peach_DropTurnip;
            fighter_data->cb.OnTakeDamage = Peach_DropTurnip;
        }
    }
    Fighter_HoldItem(fighter, 0);
    *(float *)((int)item_data + 0xD44) = saved->timer;

    return;
}

void Extra_FlyItem(GOBJ *fighter, ExtraItem *saved)
{
    // it takes the attack its fighter is in as it is made
    int *attack = (int)fighter->userdata + 0x2068;
    u16 *instance = (int)fighter->userdata + 0x206C;
    int attack_now = *attack;
    u16 instance_now = *instance;
    *attack = saved->attack;
    *instance = saved->instance;

    Vec3 pos = {saved->x, saved->y, 0};
    GOBJ *item = 0;
    if (saved->kind == ITKIND_NEEDLE)
    {
        item = Needle_Create(fighter, &pos, saved->kind, saved->facing);
        if (item != 0)
            Needle_Throw(item, fighter, (saved->vel_y == 0) ? 1 : 0);
    }
    else
    {
        Laser_Create(fighter, &pos, saved->state, saved->kind, atan2(saved->vel_y, saved->vel_x),
                     sqrtf((saved->vel_x * saved->vel_x) + (saved->vel_y * saved->vel_y)));
        // (it says nothing back: the one just made)
        for (GOBJ *this = (*stc_gobj_list)->item; this != 0; this = this->next)
        {
            ItemData *this_data = this->userdata;
            if ((this_data->fighter == fighter) && (this_data->itemID == saved->kind) &&
                (*(u16 *)((int)this_data + 0xD8C) == saved->instance) && (this_data->pos.X == pos.X) && (this_data->pos.Y == pos.Y))
                item = this;
        }
    }
    *attack = attack_now;
    *instance = instance_now;
    if (item == 0)
        return;

    ItemData *item_data = item->userdata;
    item_data->pos = pos;
    item_data->self_vel.X = saved->vel_x;
    item_data->self_vel.Y = saved->vel_y;
    float *timer = (int)item_data + 0xD44;
    if (saved->kind != ITKIND_NEEDLE)
    {
        // a laser grows by its speed / 11.25 a frame, up to its length: by as many frames as it has flown
        float *scale = (int)item_data + 0xDD4;
        *scale = (*timer - saved->timer) * sqrtf((saved->vel_x * saved->vel_x) + (saved->vel_y * saved->vel_y)) / 11.25;
    }
    *timer = saved->timer;

    return;
}

void Extra_MakeItems()
{
    ExtraHead *head = extra;
    ExtraItem *items = extra + head->items;
    for (int i = 0; i < head->item_num; i++)
    {
        GOBJ *fighter = Fighter_GetGObj(items[i].ply);
        if (fighter == 0)
            continue;
        if (items[i].is_flying)
            Extra_FlyItem(fighter, &items[i]);
        else
            Extra_HoldItem(fighter, &items[i]);
    }
    return;
}

// Randall goes round once in 1200 frames from the match's first: where he is follows from the frame alone
#define RANDALL_LAP 1200
static void (*Stage_UpdateGround)(GOBJ *gobj) = 0x801C2FE0;
void Extra_SetRandall(int frame)
{
    GOBJ *gobj = Stage_GetMapGObj(2);
    if ((Stage_ExternalToInternal(Stage_GetExternalID()) != GR_STORY) || (gobj == 0))
        return;
    // twice, so his ground did not move to get there
    for (int i = 0; i < 2; i++)
    {
        JOBJ_ReqAnimAll(gobj->hsd_object, (frame + 124) % RANDALL_LAP);
        JOBJ_AnimAll(gobj->hsd_object);
        Stage_UpdateGround(gobj);
    }
    return;
}

// Every attack has a number of its own, counted up from the match's start, and a hit with a number already among the
// fighter's last ten does not wear the move out again. The saved ten have the game's numbers: count on from past them
static u16 *stc_attack_count = 0x804D6478;
void Extra_SetAttackCount()
{
    for (int i = 0; i < 2; i++)
    {
        u16 *stale = Fighter_GetStaleMoveTable(i);
        for (int j = 0; j < 10; j++)
        {
            u16 number = stale[2 + (j * 2) + 1];
            if ((number >= *stc_attack_count) && (number < 0xFF00))
                *stc_attack_count = number + 1;
        }
    }
    return;
}

// The save state was loaded: the stage as it was on its frame
void Extra_Reset()
{
    extra_frame = 0;
    extra_taken = 0;
    Extra_SetAttackCount();
    if (extra == 0)
        return;
    // a fighter who turned around in the middle of his state (a roll forward) still moves by the way he began it
    for (int i = 0; i < 2; i++)
    {
        GOBJ *fighter = Fighter_GetGObj(i);
        if ((((ExtraHead *)extra)->flags & (EXTRA_TURNED << i)) && (fighter != 0))
        {
            FighterData *fighter_data = fighter->userdata;
            fighter_data->facing_direction_repeated = -fighter_data->facing_direction;
        }
    }
    ExtraTrack *track = Extra_GetTrack();
    if (track->parts & EXTRA_RANDALL)
        Extra_SetRandall(((ExtraHead *)extra)->frame);
    if (track->parts & EXTRA_FOUNTAIN)
    {
        extra_move = 0;
        for (int i = 0; i < 2; i++)
        {
            extra_height[i] = track->height[i];
            extra_hidden[i] = track->hidden[i];
            extra_step[i] = 0;
        }
        // twice, so the ground did not move to get there
        Extra_SetPlatforms(1);
        Extra_Move(track, 0);
        Extra_SetPlatforms(1);
    }
    Extra_MakeItems();
    return;
}

// On Battlefield and Final Destination a fighter comes back over the place of his port. The Lab's players are the first
// two whatever port they had, and its respawn code goes by a table of its own: told the port, it leaves the game's place
// (ASM/Additional Codes/Neutral Respawn, which reads this word)
void Extra_SetPorts()
{
    int flags = (extra == 0) ? 0 : ((ExtraHead *)extra)->flags;
    for (int i = 0; i < 2; i++)
        Fighter_GetPlayerblock(i)->x3C = (flags & EXTRA_PORTS) ? (1 + ((flags >> (9 + (i * 2))) & 3)) : 0;
    return;
}

// The first proc of a frame, right after the timer's
void Extra_Think(GOBJ *gobj)
{
    Extra_SetPorts();
    if ((extra == 0) || (rec_state->is_exist == 0))
        return;

    int frame = event_vars->game_timer - rec_state->frame;
    if (frame < 1)
        return;
    if (frame <= extra_frame)
        Extra_Reset();
    ExtraTrack *track = Extra_GetTrack();
    if (track->parts & EXTRA_FOUNTAIN)
    {
        while (extra_frame < frame)
            Extra_Move(track, ++extra_frame);
        Extra_SetPlatforms(0);
    }
    extra_frame = frame;

    if ((frame <= track->frames) && (track->seeds != 0))
    {
        u32 *seeds = extra + track->seeds;
        **stc_seed = (track->seed_step != 0) ? (seeds[0] + (track->seed_step * (frame - 1))) : seeds[frame - 1];
    }

    return;
}

// The controllers' own sticks for the controller fixes, which read what the controller sent, and the seed as the first
// fighter's input is read. After the recordings are put in the pads
void Extra_Inputs()
{
    if ((extra == 0) || (extra_frame < 1))
        return;
    ExtraTrack *track = Extra_GetTrack();
    if (extra_frame > track->frames)
        return;

    if (track->raw != 0)
    {
        s8 *raw = extra + track->raw + ((extra_frame - 1) * 4);
        u8 *queue = *(u8 **)(stc_padlib + 8);
        int entry = (stc_padlib[1] + stc_padlib[0] - 1) % stc_padlib[0];
        for (int i = 0; i < 2; i++)
        {
            int is_played = (i == 0) ? ((LabOptions_Record[OPTREC_HMNMODE].option_val == 2) || Extra_IsLead(extra_frame)) : (LabOptions_Record[OPTREC_CPUMODE].option_val == RECMODE_PLAY);
            GOBJ *fighter = Fighter_GetGObj(i);
            if (is_played && (fighter != 0))
            {
                FighterData *fighter_data = fighter->userdata;
                u8 *stick = &queue[(entry * 0x30) + (fighter_data->player_controller_number * 0xC) + 2];
                stick[0] = raw[(i * 2)];
                stick[1] = raw[(i * 2) + 1];
                stick[6] = (track->parts & EXTRA_NOCARDINALS) ? 0xCC : 0; // (UCF Store Inputs.asm)
            }
        }
    }

    if ((track->draws != 0) && (track->seeds != 0))
    {
        int draws = *(extra + track->draws + (extra_frame - 1));
        u32 *seeds = extra + track->seeds;
        u32 seed = (track->seed_step != 0) ? (seeds[0] + (track->seed_step * (extra_frame - 1))) : seeds[extra_frame - 1];
        if (draws != 255)
        {
            for (int i = 0; i < draws; i++)
                seed = (seed * 214013) + 2531011;
            **stc_seed = seed;
        }
    }

    return;
}

void Extra_Init()
{
    extra = 0;
    extra_frame = -1;
    GObj_AddProc(GObj_Create(0, 7, 0), Extra_Think, 0);
    return;
}
