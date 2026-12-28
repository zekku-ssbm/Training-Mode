// A fighter that is there and not seen. Everything about it goes on as before; only what the eye could follow it by
// is gone: the body and what it holds, its shadow, the dust and flashes of its moves, the glass that shows it off
// screen, its name tag, and the camera's turning after it. What is heard stays.
//
// Melee's own flag for an unseen fighter does most of that, and Melee takes it back by itself whenever the fighter
// begins another action: whoever is hit, grabbed or free again is there on that very frame.

// When Hide_Set is called: the priority and the link of the GObj whose process does. The fighters have moved and told
// the camera where they are (18, link 8), the camera has not looked yet (18, link 18)
#define HIDE_PRI 18
#define HIDE_PLINK 17
#define HIDE_CAM 0x10 // CameraBox from cam_pos on

typedef struct HideFighter
{
    u8 is_hidden;
    s16 state;                 // the action it was hidden in
    u8 cam[sizeof(CameraBox)]; // the camera's box on it, as it was before the camera was held
} HideFighter;
static HideFighter hide_fighters[2]; // by its place in the player's pair

// Said every frame, for one fighter. is_held: the camera stays where it was, seen or not
void Hide_Set(GOBJ *fighter, int is_hidden, int is_held)
{
    FighterData *data = fighter->userdata;
    HideFighter *hide = &hide_fighters[data->flags.ms];
    u8 *box = (u8 *)data->cameraBox + HIDE_CAM;

    if (is_held || is_hidden)
        memcpy(box, &hide->cam[HIDE_CAM], sizeof(CameraBox) - HIDE_CAM);
    else
        memcpy(&hide->cam[HIDE_CAM], box, sizeof(CameraBox) - HIDE_CAM);

    if (is_hidden)
    {
        // (dust and flashes already in the air would go on beside it; those of a new action came with it)
        if ((hide->is_hidden == 0) || (hide->state != data->state))
            Effect_DestroyAll(fighter);
        data->flags.invisible = 1;
    }
    else if (hide->is_hidden)
        data->flags.invisible = 0;
    hide->is_hidden = is_hidden;
    hide->state = data->state;
    return;
}
