// What a try is in Attack On Shield, told by the fighters from beside the event: from your hit on their shield until
// their answer is over. Nothing of the game in here: zekku/test/shield_test.c runs it on a PC.

enum SHIELD_THEY
{
    SHIELDTHEY_UP,     // the shield is up, or they just stand
    SHIELDTHEY_STUN,   // in shieldstun
    SHIELDTHEY_ANSWER, // anything else they do
    SHIELDTHEY_HIT,    // you hit or grabbed them
    SHIELDTHEY_GONE,   // dead
};
enum SHIELD_END
{
    SHIELDEND_NONE, // it goes on, or there is none
    SHIELDEND_GRABBED, // you were: wrong
    SHIELDEND_HIT,     //
    SHIELDEND_YOURS,   // you hit or grabbed them: right
    SHIELDEND_SAFE,    // their attack met nobody: right
    SHIELDEND_NOTRY,   // they did nothing that could have hit you, and you nothing to them
};
typedef struct ShieldTry
{
    unsigned char is_on;
    unsigned char has_answered;
    unsigned char has_attacked; // a hitbox of theirs was out
    unsigned char quiet;        // frames of the shield after shieldstun
} ShieldTry;
#define SHIELD_QUIET 30 // (they answer at once: no answer after this many frames is none)

// A frame of it. is_yours: your fighter is in the freeze of its own hit (a shot's hit leaves it free)
int Shield_Step(ShieldTry *try, int they, int is_yours, int is_attack, int you_grabbed, int you_hit)
{
    int end = SHIELDEND_NONE;
    if (they == SHIELDTHEY_STUN)
    {
        // (hit again on the very frame their shield was back: the try before is over)
        if (try->is_on && try->has_answered)
        {
            end = try->has_attacked ? SHIELDEND_SAFE : SHIELDEND_NOTRY;
            try->is_on = 0;
        }
        // every hit on the shield starts it over
        try->is_on |= (is_yours != 0);
        try->has_answered = 0;
        try->has_attacked = 0;
        try->quiet = 0;
        return end;
    }
    if (try->is_on == 0)
        return SHIELDEND_NONE;

    if (they == SHIELDTHEY_ANSWER)
        try->has_answered = 1;
    if (try->has_answered && is_attack)
        try->has_attacked = 1;

    if (you_grabbed || you_hit)
        end = you_grabbed ? SHIELDEND_GRABBED : SHIELDEND_HIT; // (also when both were hit)
    else if (they == SHIELDTHEY_HIT)
        end = SHIELDEND_YOURS;
    else if (they == SHIELDTHEY_GONE)
        end = SHIELDEND_NOTRY;
    else if (they == SHIELDTHEY_UP)
    {
        if (try->has_answered)
            end = try->has_attacked ? SHIELDEND_SAFE : SHIELDEND_NOTRY;
        else if (++try->quiet >= SHIELD_QUIET)
            end = SHIELDEND_NOTRY;
    }
    if (end != SHIELDEND_NONE)
        try->is_on = 0;
    return end;
}
