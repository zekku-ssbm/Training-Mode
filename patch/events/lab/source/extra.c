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
    u8 behind; // who has fewer stocks: 1 nobody, 2 the player, 3 the other, 0 not known
} ExtraTrack;
typedef struct ExtraMove
{
    u16 frame; // from the save state's, 0
    u8 side;   // 0 left, 1 right. 2 to 4 is no platform: from here on ExtraTrack.behind is 1 to 3
    u8 hidden;
    float height;
    float step; // a frame, from the next one on
} ExtraMove;

#define EXTRA_RANDALL 1 // ExtraTrack.parts
#define EXTRA_FOUNTAIN 2
#define EXTRA_OFFSCREEN 8   // the game was played with Slippi's rule for damage off the screen: past the stage's camera bounds
#define EXTRA_WHISPY 16     // ...and its rule for the side Whispy blows to: a dying fighter is on neither
#define EXTRA_SCREENFALL 32 // ...and its rule for one who falls against the screen: he stays where he died
#define EXTRA_UCF84 64      // the game was played with UCF 0.84: more chances for SDI and shield drops than 0.8 has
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

// Behind that part, the moment's own save state: the one the recording would start from with no lead. The lead plays up to
// the frame it is on and goes on from it, so the player gets the game as it was, whatever the lead's own state had not
// carried. Offsets count from this part's first byte
#define OWN_MAGIC 0x5A4B5332 // ZKS2
typedef struct ExtraOwn
{
    u32 magic;
    u16 length;
    u16 at;    // the frame it is on, from the first save state's, 0
    u16 flags; // EXTRA_TURNED, as in the head
    u8 item_num;
    u8 xb;
    u16 items;
    u16 recording; // compressed as the file's own; its save state alone is read. 0: none, the lead starts on the moment's own
    u16 places;    // ExtraPlace[2] a frame up to the hand-over, from frame 1: the player's, the opponent's
    u16 place_num; // frames of them
} ExtraOwn;
typedef struct ExtraPlace
{
    float x, y;
    u16 state;
    u16 xa;
} ExtraPlace;

static u8 *extra;         // the file's data, 0 for none
static ExtraOwn *extra_own; // its second part, 0 for none
static Savestate *extra_state; // the save state in that
static u8 extra_is_over;  // it was loaded, or what played was it already, in this play
static int extra_frame;   // the frame last played
static u16 extra_move;    // the next move
static float extra_height[2];
static float extra_step[2];
static u8 extra_hidden[2];

// Another part of the file, behind the one above (each starts on a multiple of 4, magic and length first): what the save
// state leaves out of the fighters, as bytes and where they go. The program that writes the file knows the fields
#define FIELDS_MAGIC 0x5A4B4631 // ZKF1
typedef struct FieldsHead
{
    u32 magic;
    u16 length;
    u16 at;      // 0 for the recording's own save state, else the frame of the one it goes on from
    u16 num;
    u16 attacks;  // the number the game's next attack gets
    u16 items;    // FieldsItem
    u16 item_num; // 0xFFFF: not all that are out can be made again, and the head's own list of them counts
    u16 stage;    // FieldsStage
    u16 stage_num;
} FieldsHead;
typedef struct FieldsBytes
{
    u8 ply; // 0 the player's
    u8 sub; // 1 Nana, 2 the player's stale moves, 3 the camera, 4 its view of a fighter (ply: and 0x10 for Nana), 5 a C-stick's ends (Extra_SetEnds)
    u16 span_num;
    u16 spans; // FieldsSpan
    u16 data;  // their bytes one after another, compressed as the recording is
    u16 size;  // so many
    u16 ptr_num;
    u16 ptrs; // FieldsPtr
    u16 pose; // FieldsPose, 0 for none
    u16 chain_num;
    u16 chains; // FieldsChain; of a linked item its parts, FieldsBytes
} FieldsBytes;
// A tail or an ear that swings by itself and can be hit
typedef struct FieldsChain
{
    u8 set;
    u8 num;    // bones
    u16 bones; // FieldsSwing
    Vec3 pos;
} FieldsChain;
typedef struct FieldsSwing
{
    float rot[4];
    u8 bytes[0x8C]; // of Melee's own record of the bone, behind its joint
} FieldsSwing;
// A fighter whose pose is made of two animations: one he came from, or a fall's forward or back one
typedef struct FieldsPose
{
    float frame, rate; // his animation's
    float length;      // frames from the one before into it, 0 where he began it at once
    float second_frame, second_rate;
    s16 second; // the other one's number, -1 for none
    u16 num;    // FieldsJoint, right behind
} FieldsPose;
typedef struct FieldsJoint
{
    u8 bone;
    u8 flags; // 1 its turn is a quaternion; 4 in the skeleton Melee mixes his own with between two actions; 8 an item's part that is
              // not to be seen, nothing else of it follows; 16 its size is 1; 32 the same as the one before
    u16 x2;
    // float rot[3], the fourth of a quaternion, trans[3], scale[3]: only what the flags do not say
} FieldsJoint;
typedef struct FieldsItem
{
    FieldsBytes bytes; // of its ItemData; ply and sub: whose
    u16 kind;
    u8 state;
    u8 is_owned; // 0 nobody's
    u8 hold;     // 1 in its owner's hand, 2 it hangs on his bone, 3 on his hand, but it is not the item he holds, 0 neither
    u8 bone;
    u8 steps;    // so many frames its script went on
    u8 hold_kind;
    float frame, rate; // its animation's
    float rot[3], scale[3];
} FieldsItem;
typedef struct FieldsSpan
{
    u16 at; // in FighterData (or the stale moves)
    u16 size;
} FieldsSpan;
typedef struct FieldsPtr
{
    u16 at;
    u8 kind;  // 0 value itself; 1 a fighter's GOBJ, 2 its FighterData, by index: ply, 16 for Nana; 3 the bone index; 4 in the
              // FighterData itself, value bytes from its start; 5 an item's GOBJ, 6 its ItemData, by index; 7 a bone of another;
              // 8 which player; 9 a word of a script of colors, 10 of what it calls; 11 and 12 the same of
              // his action's script
    u8 index;
    u32 value;
} FieldsPtr;
typedef struct FieldsStage
{
    FieldsBytes bytes; // of its Ground
    u16 id;
    s16 anim; // -1 as it is; -2 and below: the part 0, 1, ... of its model, and those behind it, are on `frame`
    float frame;
} FieldsStage;
static u8 fields_is_live; // the stage's own objects run
static FieldsHead *extra_fields[2]; // the recording's own, the later one's; 0 for none
static u16 *stc_attack_count = 0x804D6478;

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

void Fields_RunStage(int is_on);
// The fighters' parts, copied out of the file
void Extra_LoadFields(u8 *data, int size)
{
    for (int i = 0; i < 2; i++)
    {
        if (extra_fields[i] != 0)
            HSD_Free(extra_fields[i]);
        extra_fields[i] = 0;
    }
    Fields_RunStage(0);
    int at = 0;
    while ((at + 8) <= size)
    {
        u32 head[2];
        memcpy(head, data + at, 8);
        int length = head[1] >> 16;
        if (((head[0] >> 16) != 0x5A4B) || (length < 8) || (length > (size - at)))
            return;
        int state = ((head[1] & 0xFFFF) != 0);
        if ((head[0] == FIELDS_MAGIC) && (extra_fields[state] == 0))
        {
            extra_fields[state] = calloc(length);
            memcpy(extra_fields[state], data + at, length);
        }
        at += (length + 3) & ~3;
    }
    return;
}

static GOBJ *fields_items[16]; // as they were made

// The bytes of one of them, and its pointers
void Fields_Put(u8 *file, FieldsBytes *these, u8 *to, GOBJ *item)
{
    // (the decompression writes a little past its end)
    int is_plain = (these->size & 0x8000) != 0;
    u8 *bytes = file + these->data;
    if (is_plain == 0)
    {
        bytes = calloc(these->size + 0x200);
        lz77_decompress(file + these->data, bytes);
    }
    FieldsSpan *spans = file + these->spans;
    int at = 0;
    for (int i = 0; i < these->span_num; i++)
    {
        memcpy(to + spans[i].at, bytes + at, spans[i].size);
        at += spans[i].size;
    }
    if (is_plain == 0)
        HSD_Free(bytes);
    FieldsPtr *ptrs = file + these->ptrs;
    for (int i = 0; i < these->ptr_num; i++)
    {
        FieldsPtr *ptr = &ptrs[i];
        u32 value = ptr->value;
        if ((ptr->kind == 1) || (ptr->kind == 2))
        {
            GOBJ *other = Fighter_GetSubcharGObj(ptr->index & 0xF, ptr->index >> 4);
            value = (other == 0) ? 0 : (ptr->kind == 1) ? other : other->userdata;
        }
        else if ((ptr->kind == 3) && (item == 0))
            value = ((FighterData *)to)->bones[ptr->index].joint;
        else if (ptr->kind == 3)
        {
            // (the table of its joints; one of a single joint has none)
            JOBJ **joints = *(JOBJ ***)(to + 0xBBC);
            value = (joints == 0) ? item->hsd_object : joints[ptr->index];
        }
        else if (ptr->kind == 4)
            value += (u32)to;
        else if (ptr->kind == 7)
        {
            // (somebody else's bone, value which: what holds him)
            GOBJ *other = Fighter_GetSubcharGObj(ptr->index & 0xF, ptr->index >> 4);
            value = (other == 0) ? 0 : ((FighterData *)other->userdata)->bones[value].joint;
        }
        else if ((ptr->kind == 11) || (ptr->kind == 12))
        {
            // (the word `value` of his action's script; 12, `index` words into what that word calls)
            static u32 *(*Fighter_GetAction)(FighterData *fighter, int action) = 0x80085FD4;
            value = Fighter_GetAction((FighterData *)to, *(int *)(to + 0x14))[3] + (value * 4);
            if (ptr->kind == 12)
                value = *(u32 *)value + (ptr->index * 4);
        }
        else if ((ptr->kind == 9) || (ptr->kind == 10))
        {
            // (a word of a script of colors, value which script and which word of it; 10, so many words into what that word calls: of the fighters', their second table's,
            // the items' or Battlefield's fades)
            static u32 *const tables[] = {0x804D653C, 0x804D6538, 0x804D6D04, 0x804D6ACC};
            int table = (ptr->kind == 9) ? ptr->index : (value >> 24);
            value = *(u32 *)(*tables[table] + (((value >> 16) & 0xFF) * ((table == 3) ? 4 : 8))) + ((value & 0xFFFF) * 4);
            if (ptr->kind == 10)
                value = *(u32 *)value + (ptr->index * 4);
        }
        else if ((ptr->kind == 5) || (ptr->kind == 6))
        {
            GOBJ *other = fields_items[ptr->index];
            value = (other == 0) ? 0 : (ptr->kind == 5) ? other : other->userdata;
        }
        else if (ptr->kind == 8)
        {
            // (which player, value how many bytes: Practice's have their own numbers)
            GOBJ *other = Fighter_GetSubcharGObj(ptr->index, 0);
            if (other == 0)
                continue;
            if (value == 1)
            {
                *(to + ptr->at) = ((FighterData *)other->userdata)->ply;
                continue;
            }
            value = ((FighterData *)other->userdata)->ply;
        }
        *(u32 *)(to + ptr->at) = value;
    }
    return;
}

// (Melee's own ways to begin an animation out of the pose there is, to play a frame of it, and to begin the second one)
static void (*Fighter_BeginAnim)(GOBJ *fighter, float frame, float rate, float length) = 0x8006EBE8;
static void (*Fighter_PlayAnim)(GOBJ *fighter) = 0x8006E9B4;
static void (*Fighter_BeginSecond)(FighterData *fighter_data, int anim, float frame, float rate) = 0x8006EDD0;
// The next of a pose's bones -> the one after it. at keeps the last one's numbers; flags: its flags, and which bone << 8
FieldsJoint *Fields_ReadJoint(FieldsJoint *joint, float *at, int *flags)
{
    *flags = (joint->bone << 8) | joint->flags;
    float *next = &joint[1];
    if (joint->flags & (8 | 32))
        return next;
    at[0] = *next++;
    at[1] = *next++;
    at[2] = *next++;
    at[3] = (joint->flags & 1) ? *next++ : 0;
    for (int i = 4; i < 7; i++)
        at[i] = *next++;
    for (int i = 7; i < 10; i++)
        at[i] = (joint->flags & 16) ? 1 : *next++;
    return next;
}

void Fields_SetPose(GOBJ *fighter, FieldsPose *pose)
{
    FighterData *fighter_data = fighter->userdata;
    FieldsJoint *joints = (u8 *)pose + sizeof(FieldsPose);
    int flags;
    if (pose->length != 0)
        Fighter_BeginAnim(fighter, pose->frame, pose->rate, pose->length);
    if (pose->second >= 0)
        Fighter_BeginSecond(fighter_data, pose->second, pose->second_frame, pose->second_rate);
    // (-2: only his bones, turned by his move besides its animation. -3: an action without one, such as a shield held up:
    // what is left of another one's would go on, and the next without its own would wait for it to end)
    static void (*JOBJ_RemoveAnims)(JOBJ *jobj, int of) = 0x8036F550;
    if (pose->length != 0)
        Fighter_PlayAnim(fighter);
    else if (pose->second == -3)
        JOBJ_RemoveAnims(fighter->hsd_object, 1); // (the joints', not the textures')
    else if (pose->second != -2)
        JOBJ_AnimAll(*(JOBJ **)((int)fighter_data + 0x8AC));
    float at[10]; // turn, place, size
    for (int i = 0; i < pose->num; i++)
    {
        joints = Fields_ReadJoint(joints, at, &flags);
        int bone = flags >> 8;
        JOBJ *jobj = (flags & 4) ? *(JOBJ **)((int)&fighter_data->bones[bone] + 4) : fighter_data->bones[bone].joint;
        if (jobj == 0)
            continue;
        if (flags & 1)
            jobj->flags |= 1 << 17;
        else
            jobj->flags &= ~(1 << 17);
        memcpy(&jobj->rot, at, sizeof(jobj->rot));
        memcpy(&jobj->trans, at + 4, sizeof(jobj->trans));
        memcpy(&jobj->scale, at + 7, sizeof(jobj->scale));
    }
    // (the second skeleton's own matrices, which nobody asks for as long as he is in one action)
    JOBJ *second = *(JOBJ **)((int)fighter_data + 0x8AC);
    if (second != 0)
        JOBJ_SetMtxDirtySub(second);
    JOBJ_SetMtxDirtySub(fighter->hsd_object);
    return;
}

// Melee's record of a set of bones that swing: the sets at 0x2F0 of a fighter
typedef struct SwingBone
{
    JOBJ *joint;
    u8 bytes[0x8C];
    struct SwingBone *next;
    int x94;
} SwingBone;
typedef struct SwingSet
{
    int bone;
    SwingBone *bones;
    int num;
    Vec3 pos;
} SwingSet;
void Fields_SetChains(u8 *file, FieldsBytes *these, GOBJ *fighter)
{
    FieldsChain *chains = file + these->chains;
    for (int i = 0; i < these->chain_num; i++)
    {
        SwingSet *set = (int)fighter->userdata + 0x2F0 + (chains[i].set * sizeof(SwingSet));
        FieldsSwing *saved = file + chains[i].bones;
        SwingBone *bone = set->bones;
        set->pos = chains[i].pos;
        for (int j = 0; (j < chains[i].num) && (bone != 0); j++)
        {
            // (not the three limits in the middle, which are the model's)
            memcpy(bone->bytes, saved[j].bytes, 0x68);
            memcpy(&bone->bytes[0x74], &saved[j].bytes[0x74], sizeof(saved[j].bytes) - 0x74);
            memcpy(&bone->joint->rot, saved[j].rot, sizeof(saved[j].rot));
            JOBJ_SetMtxDirtySub(bone->joint);
            bone = bone->next;
        }
    }
    return;
}

// Every item that is out, by Melee's own way to make one: then it is brought to its state and its frame, and put in the
// hand or on the bone it was on
static void (*Item_Attach)(GOBJ *item, GOBJ *fighter, int bone) = 0x8026AB54;
static void (*JOBJ_FollowJoint)(JOBJ *jobj, JOBJ *to) = 0x8000C2F8;
static void (*Turnip_SetFace)(GOBJ *item, int x1, float face) = 0x80273670;
static void (*Item_Anim)(GOBJ *item) = 0x802694CC;
// An item of several parts that hold on to each other (tethers, Sheik's chain, Ness's yo-yo): Melee's own maker builds them
GOBJ *Fields_MakeLinked(int kind, int parts, GOBJ *owner)
{
    static GOBJ *(*Hookshot_Make)(GOBJ *owner, Vec3 *pos, float facing, int kind) = 0x802A2BA4;
    static GOBJ *(*Grapple_Make)(GOBJ *owner, Vec3 *pos, float facing) = 0x802B7C18;
    static GOBJ *(*Chain_Make)(GOBJ *owner, Vec3 *pos, float facing) = 0x802BB290;
    static GOBJ *(*Yoyo_Make)(GOBJ *owner, float facing, Vec3 *pos, int action) = 0x802BE9D8;
    static GOBJ *(*String_Make)(GOBJ *owner, Vec3 *pos, int action, float facing) = 0x802C27D4;
    FighterData *owner_data = owner->userdata;
    Vec3 pos = owner_data->phys.pos;
    float facing = owner_data->facing_direction;
    if ((kind == 62) || (kind == 63) || (kind == 96))
    {
        // (it is of as many parts as the action has that it is thrown in, and in no other the maker makes one: he may hang on it by
        // now, pull somebody in, or have landed)
        int state = owner_data->state;
        if (kind == 96)
            owner_data->state = ((parts > 38) && (parts < 56)) ? 357 : 212;
        else
            owner_data->state = (parts > ((kind == 62) ? 19 : 13)) ? 360 : 212;
        // (Samus's is twice as long on the ground after four presses at the right time, which she counts)
        u8 *presses = (int)owner_data + 0x2240;
        int *in_air = (int)owner_data + 0xE0;
        int was_presses = *presses, was_in_air = *in_air;
        if (kind == 96)
        {
            *presses = (parts > 55) ? 4 : 0;
            *in_air = (owner_data->state == 357);
        }
        GOBJ *item = (kind == 96) ? Grapple_Make(owner, &pos, facing) : Hookshot_Make(owner, &pos, facing, kind);
        if (kind == 96)
        {
            *presses = was_presses;
            *in_air = was_in_air;
        }
        owner_data->state = state;
        return item;
    }
    if (kind == 97)
        return Chain_Make(owner, &pos, facing);
    if (kind == 102)
        return Yoyo_Make(owner, facing, &pos, owner_data->state);
    return String_Make(owner, &pos, owner_data->state, facing);
}
#define LINK_JOBJ 0x1D4 // ItemLink
// The parts' own numbers, from the first one on
void Fields_SetParts(u8 *file, FieldsItem *this, GOBJ *item)
{
    int at = (this->kind == 102) ? 8 : (this->kind == 113) ? 4 : 0;
    u8 *part = *(u8 **)((int)item->userdata + 0xDD4 + at);
    FieldsBytes *these = file + this->bytes.chains;
    int first = 0;
    // (a hookshot's or a grapple's numbers in its file, which its maker has just worked out for the action he is in now)
    if (these[0].ply == 0xFF)
        Fields_Put(file, &these[first++], *(u8 **)(*(int *)((int)item->userdata + 0xC4) + 4), item);
    for (int i = first; (i < this->bytes.chain_num) && (part != 0); i++)
    {
        Fields_Put(file, &these[i], part, item);
        JOBJ *jobj = *(JOBJ **)(part + LINK_JOBJ);
        if ((these[i].pose != 0) && (jobj != 0))
        {
            // (its model: the one behind it hangs from where it is)
            float *model = file + these[i].pose;
            memcpy(&jobj->rot, model, sizeof(jobj->rot));
            memcpy(&jobj->scale, model + 4, sizeof(jobj->scale));
            memcpy(&jobj->trans, model + 7, sizeof(jobj->trans));
            JOBJ_SetMtxDirtySub(jobj);
        }
        part = *(u8 **)(part + 4);
    }
    return;
}

// The part n of a model, counted as Melee counts an item's
JOBJ *Fields_GetPart(JOBJ *root, int n)
{
    JOBJ *jobj = root;
    while ((jobj != 0) && (n-- > 0))
    {
        if (jobj->child != 0)
        {
            jobj = jobj->child;
            continue;
        }
        while ((jobj != 0) && (jobj != root) && (jobj->sibling == 0))
            jobj = jobj->parent;
        jobj = ((jobj == 0) || (jobj == root)) ? 0 : jobj->sibling;
    }
    return jobj;
}

void Fields_MakeItems(FieldsHead *fields)
{
    for (GOBJ *this = (*stc_gobj_list)->item, *next; this != 0; this = next)
    {
        next = this->next;
        Item_Destroy(this);
    }
    FieldsItem *these = (u8 *)fields + fields->items;
    memset(fields_items, 0, sizeof(fields_items));
    for (int i = 0; i < fields->item_num; i++)
    {
        FieldsItem *this = &these[i];
        GOBJ *owner = this->is_owned ? Fighter_GetSubcharGObj(this->bytes.ply, this->bytes.sub & 1) : 0;
        if (this->is_owned && (owner == 0))
            continue;
        if (this->bytes.chain_num != 0)
        {
            GOBJ *linked = (owner == 0) ? 0 : Fields_MakeLinked(this->kind, this->bytes.chain_num, owner);
            fields_items[i] = linked;
            if (linked != 0)
                ItemStateChange(linked, this->state, 2);
            continue;
        }
        SpawnItem spawn;
        memset(&spawn, 0, sizeof(spawn));
        spawn.parent_gobj = owner;
        spawn.parent_gobj2 = owner;
        spawn.it_kind = this->kind;
        spawn.hold_kind = this->hold_kind;
        spawn.facing_direction = 1;
        spawn.unk7 = 0x80;
        GOBJ *item = Item_CreateItem1(&spawn);
        if (item == 0)
            continue;
        fields_items[i] = item;
        ItemData *item_data = item->userdata;
        if ((this->kind >= 114) && (this->kind <= 124))
        {
            // Mr. Game & Watch's are drawn in his colors, by a list of their bones
            static void (*GameWatch_SetItem)(GOBJ *item, GOBJ *fighter, void *attr) = 0x8027CE64;
            void *attr = **(void ***)(*(int *)((int)item_data + 0xC4) + 4);
            if (owner != 0)
                GameWatch_SetItem(item, owner, attr);
            else
                *(void **)((int)item_data + 0xDD4) = attr;
        }
        JOBJ *jobj = item->hsd_object;
        FighterData *owner_data = (owner == 0) ? 0 : owner->userdata;
        if (this->hold == 1)
        {
            owner_data->heldItem = item;
            Item_Attach(item, owner, this->bone);
        }
        if (this->hold == 3)
        {
            // (the way Melee hangs it there, without the sound and what the item does besides when it is picked up)
            static void (*Item_Hang)(GOBJ *item, GOBJ *fighter, int bone) = 0x802742F4;
            Item_Hang(item, owner, this->bone);
        }
        ItemStateChange(item, this->state, 2);
        if (this->hold == 2)
            JOBJ_FollowJoint(jobj, owner_data->bones[this->bone].joint);
        for (int j = 0; j < this->steps; j++)
            Item_Anim(item);
        JOBJ_ReqAnimAll(jobj, this->frame);
        JOBJ_AnimAll(jobj);
    }
    // (their bytes when all are there: one may point at another)
    for (int i = 0; i < fields->item_num; i++)
    {
        GOBJ *item = fields_items[i];
        if (item == 0)
            continue;
        FieldsItem *this = &these[i];
        ItemData *item_data = item->userdata;
        JOBJ *jobj = item->hsd_object;
        // (which fighter's items it was counted with, and that it was, stay as the game just made it: one caught or reflected
        // is another's in the bytes, and the game stops when it takes off more than it counted)
        int *counted_kind = (int)item_data + 0x514;
        u32 *flags = (int)item_data + 0xDC8;
        int kind = *counted_kind;
        u32 is_counted = *flags & 0x20000;
        static u16 gamewatch_kept[] = {0x5C8, 0xBC4, 0xBC8, 0xDD4};
        int kept[4];
        for (int j = 0; j < 4; j++)
            kept[j] = *(int *)((int)item_data + gamewatch_kept[j]);
        Fields_Put(fields, &this->bytes, item_data, item);
        if (this->kind == 99)
        {
            // (a turnip gets its face before it moves: that takes its animation away)
            Turnip_SetFace(item, 0, *(int *)((int)item_data + 0xDD8));
            ItemStateChange(item, this->state, 2);
            for (int j = 0; j < this->steps; j++)
                Item_Anim(item);
            JOBJ_ReqAnimAll(jobj, this->frame);
            JOBJ_AnimAll(jobj);
            Fields_Put(fields, &this->bytes, item_data, item);
        }
        for (int j = 0; (this->kind >= 114) && (this->kind <= 124) && (this->kind != 123) && (j < 4); j++)
            *(int *)((int)item_data + gamewatch_kept[j]) = kept[j];
        *counted_kind = kind;
        *flags = (*flags & ~0x20000) | is_counted;
        if (this->bytes.chain_num != 0)
        {
            Fields_SetParts(fields, this, item);
            continue;
        }
        if (this->bytes.pose != 0)
        {
            FieldsPose *pose = (u8 *)fields + this->bytes.pose;
            FieldsJoint *joints = &pose[1];
            for (int j = 0; j < pose->num; j++)
            {
                // (all of an item's are parts to hide: nothing follows one)
                JOBJ *part = Fields_GetPart(jobj, joints[j].bone);
                if (part != 0)
                    JOBJ_SetFlags(part, JOBJ_HIDDEN);
            }
        }
        // (its animation goes at its own speed: a sword's swing, the flight of a Shy Guy that was hit)
        static void (*JObj_SetRate)(JOBJ *jobj, float rate) = 0x8000BA0C;
        JObj_SetRate(jobj, this->rate);
        memcpy(&jobj->rot, this->rot, sizeof(this->rot));
        memcpy(&jobj->scale, this->scale, sizeof(this->scale));
        jobj->trans = item_data->pos;
        JOBJ_SetMtxDirtySub(jobj);
        if ((this->kind == 56) || (this->kind == 57))
        {
            // Fox's Illusion and Falco's Phantasm keep the model their ghost is loaded from, and the ghost. One not there yet
            // is made by the game when it is time
            static JOBJ *(*Illusion_MakeGhost)(GOBJ *item) = 0x8029CD78;
            int *vars = (int)item_data + 0xDD4;
            vars[0] = **(int **)(*(int *)((int)item_data + 0xC4) + 0x10);
            vars[2] = 0;
            if (this->state == 2)
                vars[2] = Illusion_MakeGhost(item);
        }
    }
    return;
}

// The stage's own objects (Whispy, what sends the Shy Guys): Melee's code goes on from there
static void (*Stage_SetAnim)(GOBJ *gobj, int id, int anim) = 0x801C8138;

// Battlefield's background: 3 is what changes it (it waits, it fades out, the new one fades in), 1, 2 and 4 are the backgrounds
#define BATTLE_CHANGES 3
void Fields_SetBattlefield(FieldsHead *fields)
{
    static GOBJ *(*Battle_Make)(int id) = 0x80219D84;
    static void (*Stage_DestroyGObj)(GOBJ *gobj) = 0x801C4A08;
    static void (*Stage_StartFade)(GOBJ *gobj, void *script, int is_looped) = 0x801C9604;
    void **scripts = *(void ***)0x804D6ACC; // [0] in, [1] out
    FieldsStage *these = (u8 *)fields + fields->stage;
    int seen = 0, state = 0;
    for (int i = 0; i < fields->stage_num; i++)
        seen |= 1 << these[i].id;
    for (int id = 1; id < 5; id++)
    {
        GOBJ *gobj = Stage_GetMapGObj(id);
        if ((id == BATTLE_CHANGES) || ((gobj != 0) == ((seen >> id) & 1)))
            continue;
        if (gobj != 0)
            Stage_DestroyGObj(gobj);
        else
            Battle_Make(id);
    }
    for (int i = 0; i < fields->stage_num; i++)
    {
        FieldsStage *this = &these[i];
        GOBJ *gobj = Stage_GetMapGObj(this->id);
        if (gobj == 0)
            continue;
        JOBJ *jobj = gobj->hsd_object;
        u8 *data = gobj->userdata;
        if (this->id == BATTLE_CHANGES)
        {
            Fields_Put(fields, &this->bytes, data, 0);
            state = *(int *)(data + 0xC4);
            if (state == 1)
                Stage_SetAnim(gobj, this->id, 0);
            if (state == 0)
                JOBJ_SetFlagsAll(jobj, JOBJ_HIDDEN);
            else
                JOBJ_ClearFlagsAll(jobj, JOBJ_HIDDEN);
        }
        else if (this->anim >= 0)
        {
            // (one that fades, 0 in and 1 out: how far it is comes after)
            Stage_StartFade(gobj, scripts[this->anim], 0);
            Fields_Put(fields, &this->bytes, data, 0);
        }
        JOBJ_ReqAnimAll(jobj, this->frame);
        JOBJ_AnimAll(jobj);
    }
    return;
}

// Pokemon Stadium's screen: what it shows, how long yet, and whom
#define STADIUM_SCREEN 1
void Fields_SetScreen(FieldsHead *fields, FieldsStage *this)
{
    static void (*Stadium_Show)(GOBJ *gobj, int what, int frames) = 0x801D2528;
    GOBJ *gobj = Stage_GetMapGObj(STADIUM_SCREEN);
    if (gobj == 0)
        return;
    Stadium_Show(gobj, this->anim, 1);
    Fields_Put(fields, &this->bytes, gobj->userdata, 0);
    return;
}

// A platform of Fountain's, `frame` which: where it is, where it goes, and how long it waits
void Fields_SetPlatform(FieldsHead *fields, FieldsStage *this)
{
    for (GOBJ *gobj = (*stc_gobj_list)->cobj; gobj != 0; gobj = gobj->next)
    {
        map_gobjData *map_data = gobj->userdata;
        if ((map_data == 0) || (map_data->map_gobjID != IZUMI_PLAT))
            continue;
        IzumiPlat *plat = &map_data->xc4;
        if (plat->joint != (int)this->frame)
            continue;
        JOBJ *jobj = gobj->hsd_object;
        IzumiPlat now = *plat;
        Fields_Put(fields, &this->bytes, map_data, 0);
        IzumiPlat then = *plat;
        *plat = now;
        // (Melee's own think moves the model and the ground: twice, so the ground did not move to get there)
        for (int i = 0; i < 2; i++)
        {
            if (then.state == 4)
            {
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
                plat->height = then.height;
                plat->target = then.height;
            }
            Izumi_PlatThink(gobj);
        }
        plat->state = then.state;
        plat->timer = then.timer;
        plat->height = then.height;
        plat->target = then.target;
        // (its water)
        JOBJ_ReqAnimAll(jobj, this->anim);
        JOBJ_AnimAll(jobj);
    }
    return;
}

// The Lab has them stopped (Hazards_Disable): they go again for a recording that has them, as long as it is the one loaded
void Fields_RunGObj(int id, void *think, int is_on)
{
    // (what Melee gives every one of them, its animation first, and its own)
    static void (*Stage_Anim)(GOBJ *gobj) = 0x801C1CD0;
    static void (*Stage_Think)(GOBJ *gobj) = 0x801C1D38;
    GOBJ *gobj = Stage_GetMapGObj(id);
    GObj_RemoveProc(gobj);
    if (is_on)
    {
        GObj_AddProc(gobj, Stage_Anim, 1);
        GObj_AddProc(gobj, Stage_Think, 4);
        GObj_AddProc(gobj, think, 4);
    }
    return;
}
void Fields_RunStage(int is_on)
{
    static void (*ShyGuys_Think)(GOBJ *gobj) = 0x801E3418;
    static void (*Whispy_Think)(GOBJ *gobj) = 0x802113E0;
    static void (*Whispy_ThinkEyes)(GOBJ *gobj) = 0x80211C1C;
    if (is_on == fields_is_live)
        return;
    fields_is_live = is_on;
    int stage = Stage_ExternalToInternal(Stage_GetExternalID());
    if (stage == GR_STORY)
        Fields_RunGObj(3, ShyGuys_Think, is_on);
    else if (stage == GR_OLDPU)
    {
        *ftchkdevice_windnum = is_on;
        Fields_RunGObj(7, Whispy_Think, is_on);
        Fields_RunGObj(6, Whispy_ThinkEyes, is_on);
    }
    return;
}
void Fields_SetStage(FieldsHead *fields)
{
    if (fields->stage_num != 0)
        Fields_RunStage(1);
    FieldsStage *these = (u8 *)fields + fields->stage;
    int stage = Stage_ExternalToInternal(Stage_GetExternalID());
    if (stage == GR_BATTLE)
    {
        Fields_SetBattlefield(fields);
        return;
    }
    for (int i = 0; i < fields->stage_num; i++)
    {
        FieldsStage *this = &these[i];
        if (stage == GR_IZUMI)
        {
            Fields_SetPlatform(fields, this);
            continue;
        }
        if (stage == GR_PSTAD)
        {
            Fields_SetScreen(fields, this);
            continue;
        }
        GOBJ *gobj = Stage_GetMapGObj(this->id);
        if (gobj == 0)
            continue;
        if (this->anim <= -2)
        {
            if ((i == 0) || (these[i - 1].id != this->id) || (these[i - 1].anim > -2))
                Fields_SetMoving(gobj, this, fields->stage_num - i);
            continue;
        }
        JOBJ *jobj = gobj->hsd_object;
        if (jobj->child != 0)
            jobj = jobj->child;
        if (this->anim >= 0)
        {
            Stage_SetAnim(gobj, this->id, this->anim);
            JOBJ_ReqAnimAll(jobj, this->frame);
            JOBJ_AnimAll(jobj);
        }
        Fields_Put(fields, &this->bytes, gobj->userdata, 0);
    }
    return;
}

// The parts of a stage's model go on where they were: a part of Final Destination's draws a random number each time around
void Fields_SetMoving(GOBJ *gobj, FieldsStage *these, int num)
{
    JOBJ *root = gobj->hsd_object, *jobj = root;
    for (int n = 0; (jobj != 0) && (n < 200); n++)
    {
        FieldsStage *mine = 0;
        for (int i = 0; i < num; i++)
            if ((these[i].id == these[0].id) && (these[i].anim <= -2) && ((-2 - these[i].anim) <= n))
                mine = &these[i];
        if (mine != 0)
            JOBJ_ReqAnim(jobj, mine->frame);
        if (jobj->child != 0)
        {
            jobj = jobj->child;
            continue;
        }
        while ((jobj != 0) && (jobj != root) && (jobj->sibling == 0))
            jobj = jobj->parent;
        jobj = ((jobj == 0) || (jobj == root)) ? 0 : jobj->sibling;
    }
    JOBJ_AnimAll(root);
    return;
}

// Fountain: its platforms go by Melee's own clock from here on, the recording need not move them
int Fields_HasPlatforms(FieldsHead *fields)
{
    if ((fields == 0) || (fields->stage_num == 0))
        return 0;
    return Stage_ExternalToInternal(Stage_GetExternalID()) == GR_IZUMI;
}

// Whose special Kirby has: his hat, and what comes with it, as Melee gives it when he swallows him. His own (4) is none
void Kirby_SetCopy(GOBJ *kirby, int kind)
{
    static void (*Kirby_GiveCopy)(GOBJ *kirby, int kind, int is_heard) = 0x800F1BAC;
    static void (*Kirby_LoseCopy)(GOBJ *kirby, int is_star) = 0x800F5D04;
    FighterData *fighter_data = kirby->userdata;
    if (fighter_data->kind != 4)
        return;
    int now = *(int *)((int)fighter_data + 0x2238);
    if (now == kind)
        return;
    if (now != 4)
        Kirby_LoseCopy(kirby, 0);
    if (kind != 4)
        Kirby_GiveCopy(kirby, kind, 0);
    return;
}

// His animation has begun again on its way (Pikachu under his Thunder): his script goes by all of its frames, and the load played
// it only to the frame the animation is on. From its start to where it is; true if there was something to play
int Fighter_PlayScript(FighterData *fighter_data)
{
    static void (*Fighter_SkipScript)(GOBJ *fighter) = 0x80073354; // (as the load does: no sounds)
    int action = *(int *)((int)fighter_data + 0x14);
    if ((*(float *)((int)fighter_data + 0x898) == 0) || (action < 0) || (fighter_data->flags.is_thrown == 1))
        return 0;
    float *timer = (int)fighter_data + 0x3E4;
    *timer = -timer[1];                                                                                       // its clock
    *(u32 *)((int)fighter_data + 0x3EC) = *(u32 *)(*(u32 *)((int)fighter_data + 0x24) + (action * 0x18) + 0xC); // its start
    *(int *)((int)fighter_data + 0x3F0) = 0;                                                                   // no loop yet
    Fighter_SkipScript(fighter_data->fighter);
    return 1;
}

// Parts of him with an animation of their own, five at most: a hand that holds something, a blaster's grip. The bones it moves
// are left out of his action's, by a mark on each. Those the load has go, those of the state begin
typedef struct FighterGrip
{
    int x0;
    float length, frame, rate; // how long he mixes into it
    s8 next, now;              // -1 none
    s16 x12;
} FighterGrip;
void Fields_SetGrips(FieldsHead *fields, FieldsBytes *this, GOBJ *fighter)
{
    static void (*Grip_Begin)(GOBJ *fighter, int part, int anim, float length) = 0x80070B88;
    static void (*Grip_End)(GOBJ *fighter, int part) = 0x80070CC4;
    FighterGrip *grips = (int)fighter->userdata + 0x8B0;
    for (int i = 0; i < 5; i++)
        if (grips[i].now != -1)
            Grip_End(fighter, i);
    Fields_Put(fields, this, fighter->userdata, 0);
    for (int i = 0; i < 5; i++)
        if (grips[i].now != -1)
            Grip_Begin(fighter, i, grips[i].now, 0);
    return; // (its numbers come with the rest of his)
}

// That save state was loaded: the rest of the fighters, the items and the stage as the game had them
static u8 *stc_game_camera = 0x80452C68; // Melee's Camera
static int (*Match_GetKOs)(GOBJ *fighter) = 0x8016C75C;
// The order Melee has the stage's floors and ceilings in (sub 9). It turns its lists around whenever a part of the stage
// moves, and a computer's fighter, Nana, lands on the first floor she can reach. After everything that moves the stage
typedef struct Island
{
    struct Island *next;
    u8 x4[0x20];
    s16 line; // it begins with
} Island;
void Fields_SetFloors(FieldsHead *fields)
{
    if (fields == 0)
        return;
    FieldsBytes *these = (u8 *)fields + sizeof(FieldsHead);
    for (int i = 0; i < fields->num; i++)
    {
        if (these[i].sub != 9)
            continue;
        s16 order[204];
        FieldsSpan *spans = (u8 *)fields + these[i].spans;
        if (spans->size > sizeof(order))
            return;
        Fields_Put(fields, &these[i], (u8 *)order, 0);
        s16 *line = &order[4];
        // (floors: the first of all, the last that never moves, the first that moves; and the same of the ceilings)
        static u8 firsts[2] = {0x0, 0x4}, lasts[2] = {0x8, 0xC}, movings[2] = {0x10, 0x14};
        u8 *root = 0x80458E88;
        for (int j = 0; j < 2; j++)
        {
            int still = order[j * 2], num = still + order[(j * 2) + 1];
            Island **first = root + firsts[j], **last = root + lasts[j], **moving = root + movings[j];
            Island *now[100];
            int now_num = 0, found = 0;
            for (Island *island = *first; (island != 0) && (now_num < 100); island = island->next)
                now[now_num++] = island;
            if ((now_num == num) && (num > 0))
            {
                Island *then[100];
                for (int k = 0; k < num; k++)
                {
                    then[k] = 0;
                    for (int l = 0; l < num; l++)
                        if ((now[l] != 0) && (now[l]->line == line[k]))
                        {
                            then[k] = now[l];
                            now[l] = 0;
                            found++;
                            break;
                        }
                }
                // (only where they are the same ones)
                if (found == num)
                {
                    for (int k = 0; k < num; k++)
                        then[k]->next = (k == (num - 1)) ? 0 : then[k + 1];
                    *first = then[0];
                    *last = (still == 0) ? 0 : then[still - 1];
                    *moving = (still == num) ? 0 : then[still];
                }
            }
            line += num;
        }
    }
    return;
}

void Extra_SetFields(int state)
{
    FieldsHead *fields = extra_fields[state];
    if (fields == 0)
        return;
    FieldsBytes *these = (u8 *)fields + sizeof(FieldsHead);
    for (int i = 0; i < fields->num; i++)
    {
        // (before the items: his copy's own come with it)
        GOBJ *kirby = (these[i].sub == 7) ? Fighter_GetSubcharGObj(these[i].ply, 0) : 0;
        if (kirby == 0)
            continue;
        int kind = 0;
        Fields_Put(fields, &these[i], (u8 *)&kind, 0);
        Kirby_SetCopy(kirby, kind);
    }
    if (fields->item_num != 0xFFFF)
        Fields_MakeItems(fields);
    for (int i = 0; i < fields->num; i++)
    {
        FieldsBytes *this = &these[i];
        if ((this->sub == 5) || (this->sub == 7) || (this->sub == 9))
            continue;
        if ((this->sub == 3) || (this->sub == 6))
        {
            Fields_Put(fields, this, (this->sub == 3) ? stc_game_camera : (u8 *)0x804D6480, 0); // (6: the next attack's number)
            continue;
        }
        if (this->sub == 4)
        {
            GOBJ *seen = Fighter_GetSubcharGObj(this->ply & 0xF, this->ply >> 4);
            if (seen != 0)
                Fields_Put(fields, this, ((FighterData *)seen->userdata)->cameraBox, 0);
            continue;
        }
        if (this->sub == 8)
        {
            // Sheik asleep behind Zelda: her needles
            for (int j = 0; j < 2; j++)
            {
                GOBJ *asleep = Fighter_GetSubcharGObj(this->ply, j);
                if ((asleep != 0) && (((FighterData *)asleep->userdata)->kind == 7))
                    Fields_Put(fields, this, asleep->userdata, 0);
            }
            continue;
        }
        GOBJ *fighter = Fighter_GetSubcharGObj(this->ply, this->sub & 1);
        if (fighter == 0)
            continue;
        if (this->sub < 2)
            Fields_SetGrips(fields, this, fighter);
        if (this->pose != 0)
            Fields_SetPose(fighter, (u8 *)fields + this->pose);
        Fields_SetChains(fields, this, fighter);
        Fields_Put(fields, this, (this->sub == 2) ? Fighter_GetStaleMoveTable(this->ply) : fighter->userdata, 0);
        if ((this->sub < 2) && Fighter_PlayScript(fighter->userdata))
            Fields_Put(fields, this, fighter->userdata, 0); // (what the script did on its way)
        // (his model goes at the speed his numbers say: Nana in the middle of a run's turn stands still in it)
        static void (*Fighter_SetAnimRate)(GOBJ *fighter, float rate) = 0x8006F0FC;
        if ((this->sub < 2) && (this->pose != 0) && (((FieldsPose *)((u8 *)fields + this->pose))->second == -2))
            Fighter_SetAnimRate(fighter, *(float *)((int)fighter->userdata + 0x89C));
        // Nana taunts when her player's KOs are not as many as she remembers: here they are this match's, not her game's
        if (this->sub == 1)
            *(int *)((int)fighter->userdata + 0x1B14) = Match_GetKOs(fighter);
        // (how far he reaches to either side and up, as Melee works it out at the end of every frame: Nana keeps her distance by
        // Popo's)
        static void (*Fighter_Measure)(FighterData *fighter) = 0x800A0DA4;
        if (this->sub < 2)
            Fighter_Measure(fighter->userdata);
    }
    Fields_SetStage(fields);
    if (fields->attacks != 0)
        *stc_attack_count = fields->attacks;
    return;
}

// Are that state's items made by it?
int Extra_HasItems(int state)
{
    return (extra_fields[state] != 0) && (extra_fields[state]->item_num != 0xFFFF);
}

void Extra_Load(u8 *data, int size)
{
    if (extra != 0)
    {
        HSD_Free(extra);
        extra = 0;
    }
    Extra_LoadFields(data, size);
    if (extra_own != 0)
    {
        HSD_Free(extra_own);
        if (extra_state != 0)
            HSD_Free(extra_state);
        extra_own = 0;
        extra_state = 0;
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

    int own_at = (head.length + 3) & ~3;
    ExtraOwn own;
    if (size < (own_at + sizeof(ExtraOwn)))
        return;
    memcpy(&own, data + own_at, sizeof(ExtraOwn));
    if ((own.magic != OWN_MAGIC) || (own.length > (size - own_at)))
        return;
    extra_own = calloc(own.length);
    memcpy(extra_own, data + own_at, own.length);
    if (own.recording == 0)
        return;
    RecordingSave *save = calloc(sizeof(RecordingSave) * 1.06);
    lz77_decompress((u8 *)extra_own + own.recording, save);
    extra_state = calloc(sizeof(Savestate));
    memcpy(extra_state, &save->savestate, sizeof(Savestate));
    HSD_Free(save);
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
        if (move->side > 1)
            continue;
        extra_hidden[move->side] = move->hidden;
        extra_height[move->side] = move->height;
        extra_step[move->side] = move->step;
    }
    return;
}

// Melee's own ways to make them
static GOBJ *(*Turnip_Create)(GOBJ *fighter, Vec3 *pos, int bone, int kind, float facing) = 0x802BD4AC;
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

void Extra_MakeItems(ExtraItem *items, int num)
{
    for (int i = 0; i < num; i++)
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

// A fighter who turned around in the middle of his state (a roll forward) still moves by the way he began it
void Extra_SetTurned(int flags)
{
    for (int i = 0; i < 2; i++)
    {
        GOBJ *fighter = Fighter_GetGObj(i);
        if ((flags & (EXTRA_TURNED << i)) && (fighter != 0))
        {
            FighterData *fighter_data = fighter->userdata;
            fighter_data->facing_direction_repeated = -fighter_data->facing_direction;
        }
    }
    return;
}

// Did the lead play up to its save state's frame as the game did? Then what plays has everything a save state leaves out (a
// special move's own numbers), and goes on
int Extra_IsExact()
{
    for (int i = 0; i < 2; i++)
    {
        for (int j = 0; j < 2; j++)
        {
            FtStateData *saved = &extra_state->ft_state[i].data[j];
            GOBJ *fighter = Fighter_GetSubcharGObj(i, j);
            if ((saved->is_exist == 0) || (fighter == 0))
                continue;
            FighterData *data = fighter->userdata;
            // (a file has the percent in two halves)
            float percent = (data->dmg.percent + data->dmg.percent_temp) - (saved->dmg.percent + saved->dmg.percent_temp);
            // (a state with no animation counts none: -1 or -2)
            int is_animated = (data->stateFrame >= 0) || (saved->stateFrame >= 0);
            if ((data->state != saved->state) || (data->facing_direction != saved->facing_direction) ||
                (data->phys.air_state != saved->phys.air_state) ||
                (is_animated && (fabs(data->stateFrame - saved->stateFrame) > 0.01)) ||
                (fabs(data->phys.pos.X - saved->phys.pos.X) > 0.0001) || (fabs(data->phys.pos.Y - saved->phys.pos.Y) > 0.0001) ||
                (fabs(data->phys.self_vel.X - saved->phys.self_vel.X) > 0.0001) ||
                (fabs(data->phys.self_vel.Y - saved->phys.self_vel.Y) > 0.0001) ||
                (fabs(data->phys.kb_vel.X - saved->phys.kb_vel.X) > 0.0001) ||
                (fabs(data->phys.kb_vel.Y - saved->phys.kb_vel.Y) > 0.0001) || (fabs(percent) > 0.001) ||
                (fabs(data->shield.health - saved->shield.health) > 0.01))
                return 0;
        }
    }
    return 1;
}

// The moment's own save state, over the lead that plays: the fighters are put as it has them, the rest of the game goes on
void Extra_LoadOver()
{
    extra_is_over = 1;
    for (int i = 0; i < 2; i++)
        extra_state->ft_state[i].player_block.controller = Fighter_GetPlayerblock(i)->controller;
    event_vars->is_load_over = 1;
    event_vars->Savestate_Load(extra_state);
    event_vars->is_load_over = 0;
    Extra_SetAttackCount();
    Extra_SetTurned(extra_own->flags);
    Extra_SetFields(1);
    if (Extra_HasItems(1) == 0)
        Extra_MakeItems((u8 *)extra_own + extra_own->items, extra_own->item_num);
    Fields_SetFloors(extra_fields[1]);
    return;
}

// The save state was loaded: the stage as it was on its frame
static int extra_is_kept;
void Extra_Reset()
{
    extra_frame = 0;
    extra_taken = 0;
    extra_is_over = 0;
    Extra_SetAttackCount();
    if (extra == 0)
        return;
    if (extra_is_kept == 0)
    {
        Extra_SetTurned(((ExtraHead *)extra)->flags);
        Extra_SetFields(0);
    }
    ExtraTrack *track = Extra_GetTrack();
    if (track->parts & EXTRA_RANDALL)
        Extra_SetRandall(((ExtraHead *)extra)->frame);
    if ((track->parts & EXTRA_FOUNTAIN) && (Fields_HasPlatforms(extra_fields[0]) == 0))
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
    if (Extra_HasItems(0) == 0)
        Extra_MakeItems(extra + ((ExtraHead *)extra)->items, ((ExtraHead *)extra)->item_num);
    Fields_SetFloors(extra_fields[0]);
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
// The fighters of a recording with Slippi's own rules (Offscreen Damage.asm, Whispy Side.asm and Screen Fall *.asm read it): 0x58, and which
// Who has fewer stocks on that frame of the recording; after its end, as it was then
int Extra_GetBehind(ExtraTrack *track, int frame)
{
    ExtraMove *moves = extra + track->moves;
    int behind = track->behind;
    for (int i = 0; (i < track->move_num) && (moves[i].frame <= frame); i++)
        if (moves[i].side > 1)
            behind = moves[i].side - 1;
    return behind;
}

#define UCF84_ON 0x2430    // UCF84_On (Header.s)
#define TM_STANDING 0x2431 // TM_Standing
#define TM_SCREEN 0x2432   // TM_Screen
void Extra_Mark()
{
    int mark_rec = (extra != 0) && (rec_state->is_exist != 0);
    int parts = mark_rec ? Extra_GetTrack()->parts : 0;
    int behind = mark_rec ? Extra_GetBehind(Extra_GetTrack(), extra_frame + 1) : 0;
    int mark = ((parts & EXTRA_OFFSCREEN) ? 1 : 0) | ((parts & EXTRA_WHISPY) ? 2 : 0) | ((parts & EXTRA_SCREENFALL) ? 4 : 0);
    for (int i = 0; i < 2; i++)
    {
        // (the controller fix a recording is played with is its own game's; the player's hands have what they always have)
        int is_played = (mark_rec == 0) ? 0 : (i == 0) ? ((LabOptions_Record[OPTREC_HMNMODE].option_val == 2) || Extra_IsLead(extra_frame)) : (LabOptions_Record[OPTREC_CPUMODE].option_val == RECMODE_PLAY);
        for (int j = 0; j < 2; j++)
        {
            GOBJ *fighter = Fighter_GetSubcharGObj(i, j);
            if (fighter != 0)
                *(u8 *)((int)fighter->userdata + UCF84_ON) = is_played ? ((parts & EXTRA_UCF84) ? 1 : 2) : 0;
            // (his place by stocks, for how long a grab holds him: Standing.asm)
            if (fighter != 0)
                *(u8 *)((int)fighter->userdata + TM_STANDING) = (behind == 0) ? 0 : (behind == (2 + i)) ? 2 : 1;
            if (fighter != 0)
                *(u8 *)((int)fighter->userdata + TM_SCREEN) = mark_rec && (extra_fields[0] != 0);
            if (fighter != 0)
                *(u8 *)((int)fighter->userdata + 0x23F3) = (mark != 0) ? (0x58 | mark) : 0; // MEX_align (Header.s)
        }
    }
    return;
}

// The state is put on a frame after its load, and the load's own frame was played: did somebody begin another action in it?
int Extra_HasActed()
{
    for (int i = 0; i < 2; i++)
    {
        for (int j = 0; j < 2; j++)
        {
            FtStateData *saved = &rec_state->ft_state[i].data[j];
            GOBJ *fighter = Fighter_GetSubcharGObj(i, j);
            if ((saved->is_exist == 0) || (fighter == 0))
                continue;
            FighterData *data = fighter->userdata;
            if ((data->state != saved->state) || (data->stateBlend != 0))
                return 1;
        }
    }
    return 0;
}

void Extra_Think(GOBJ *gobj)
{
    Extra_SetPorts();
    Extra_Mark();
    if ((extra == 0) || (rec_state->is_exist == 0))
        return;

    // (a load makes him the computer's again until the event thinks: it would think for him this frame, and draw random
    // numbers before the first ones of the recording)
    if (LabOptions_Record[OPTREC_CPUMODE].option_val != 0)
        Fighter_SetSlotType(1, 0);

    int frame = event_vars->game_timer - rec_state->frame;
    if (frame < 1)
        return;
    if (frame <= extra_frame)
    {
        // (the state's bones on another action, on his way into it: Melee mixes the two and stops at the first turn that is
        // a quaternion)
        if ((frame <= 2) && Extra_HasActed())
        {
            event_vars->is_load_over = 1;
            event_vars->Savestate_Load(rec_state);
            event_vars->is_load_over = 0;
        }
        // (further on it is one the player saved on the way: the start's numbers are not his)
        extra_is_kept = (frame > 2);
        Extra_Reset();
        extra_is_kept = 0;
    }
    ExtraTrack *track = Extra_GetTrack();
    if ((track->parts & EXTRA_FOUNTAIN) && (Fields_HasPlatforms(extra_fields[0]) == 0))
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
// The controller fix makes a C-stick at an axis' end 1.0 too, and the recording has it at 79 of 80. ply: and which end << 4;
// its spans are frames after its save state
void Extra_SetEnds(int ply)
{
    HSD_Pad *pad = PadGet(((FighterData *)Fighter_GetGObj(ply)->userdata)->player_controller_number, PADGET_ENGINE);
    for (int i = 0; i < 2; i++)
    {
        FieldsHead *fields = extra_fields[i];
        if (fields == 0)
            continue;
        FieldsBytes *these = (u8 *)fields + sizeof(FieldsHead);
        int frame = extra_frame - fields->at;
        for (int j = 0; j < fields->num; j++)
        {
            FieldsSpan *spans = (u8 *)fields + these[j].spans;
            if ((these[j].sub != 5) || ((these[j].ply & 0xF) != ply))
                continue;
            for (int k = 0; k < these[j].span_num; k++)
            {
                if ((frame < spans[k].at) || (frame >= (spans[k].at + spans[k].size)))
                    continue;
                int end = these[j].ply >> 4;
                pad->fsubstickX = (end == 0) ? 1 : (end == 1) ? -1 : 0;
                pad->fsubstickY = (end == 2) ? 1 : (end == 3) ? -1 : 0;
            }
        }
    }
    return;
}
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
                Extra_SetEnds(i);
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

// The lead's fighters stand where the game had them, frame by frame: what its save state had not carried (a push, the
// wind) moves them by little, and the moment's own would put them back in one jump
void Extra_SetPlaces()
{
    ExtraPlace *places = (u8 *)extra_own + extra_own->places;
    for (int i = 0; i < 2; i++)
    {
        ExtraPlace *place = &places[((extra_frame - 1) * 2) + i];
        GOBJ *fighter = Fighter_GetGObj(i);
        if (fighter == 0)
            continue;
        FighterData *fighter_data = fighter->userdata;
        if ((fighter_data->state != place->state) || fighter_data->flags.is_thrown)
            continue;
        if ((fabs(fighter_data->phys.pos.X - place->x) < 0.001) && (fabs(fighter_data->phys.pos.Y - place->y) < 0.001))
            continue;
        fighter_data->phys.pos.X = place->x;
        fighter_data->phys.pos.Y = place->y;
        JOBJ *jobj = fighter->hsd_object;
        jobj->trans = fighter_data->phys.pos;
        JOBJ_SetMtxDirtySub(jobj);
    }
    return;
}

// The last proc of a frame, so the frame is drawn as the state has it
void Extra_End(GOBJ *gobj)
{
    if ((extra_own == 0) || (extra_frame < 1) || (rec_state->is_exist == 0) ||
        (extra_frame != (event_vars->game_timer - rec_state->frame)))
        return;
    // (not once the controller is the player's: his game goes on from where he took it)
    if ((LabOptions_Record[OPTREC_HMNMODE].option_val != 2) && extra_taken)
        return;
    if ((extra_frame == extra_own->at) && (extra_state != 0) && (extra_is_over == 0))
    {
        if (Extra_IsExact())
            extra_is_over = 1;
        else
            Extra_LoadOver();
    }
    else if (extra_frame <= extra_own->place_num)
        Extra_SetPlaces();
    return;
}

void Extra_Init()
{
    extra = 0;
    extra_fields[0] = 0;
    extra_fields[1] = 0;
    fields_is_live = 0;
    extra_own = 0;
    extra_state = 0;
    extra_frame = -1;
    GObj_AddProc(GObj_Create(0, 7, 0), Extra_Think, 0);
    GObj_AddProc(GObj_Create(0, 7, 0), Extra_End, 23);
    return;
}
