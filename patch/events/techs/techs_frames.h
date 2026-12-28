// The first frame a fighter's techs, and its getups, can be told apart. Frame 1 is the first of the action. In the
// game's own order of fighters (FighterData's kind).
//
// all: every tech of the fighter can be told from every other. zekku/readable.py finds these in the game's own
// animations.

typedef struct TechsFrames
{
    unsigned char all;
    unsigned char tech[3];  // each one's own: in place, forward, back, as the fighter faces
    unsigned char up[2][4]; // lying face up, face down: stand, forward, back, attack
} TechsFrames;

#define TECHS_FIGHTERS 27
static const TechsFrames techs_frames[TECHS_FIGHTERS] = {
    {9, {8, 9, 9}, {{12, 3, 9, 10}, {11, 5, 11, 11}}}, // Mario
    {6, {5, 6, 3}, {{17, 6, 7, 15}, {9, 5, 7, 8}}}, // Fox
    {7, {7, 7, 6}, {{6, 5, 5, 6}, {21, 9, 6, 20}}}, // Captain Falcon
    {10, {8, 8, 10}, {{3, 3, 6, 4}, {3, 6, 7, 6}}}, // Donkey Kong
    {8, {3, 8, 8}, {{7, 8, 5, 3}, {8, 5, 4, 7}}}, // Kirby
    {8, {3, 8, 7}, {{11, 8, 7, 9}, {15, 13, 14, 6}}}, // Bowser
    {9, {9, 7, 5}, {{12, 10, 5, 10}, {7, 6, 9, 11}}}, // Link
    {8, {8, 8, 4}, {{6, 10, 7, 12}, {10, 9, 7, 11}}}, // Sheik
    {9, {8, 9, 9}, {{8, 4, 8, 4}, {11, 5, 10, 11}}}, // Ness
    {4, {3, 4, 3}, {{12, 7, 5, 12}, {14, 11, 9, 13}}}, // Peach
    {9, {8, 9, 8}, {{5, 3, 5, 3}, {9, 5, 7, 7}}}, // Ice Climbers
    {9, {8, 9, 8}, {{5, 3, 5, 3}, {9, 5, 7, 7}}}, // Ice Climbers (Nana)
    {7, {7, 7, 4}, {{3, 3, 5, 5}, {15, 3, 3, 15}}}, // Pikachu
    {9, {5, 9, 8}, {{7, 5, 5, 5}, {14, 10, 12, 12}}}, // Samus
    {9, {9, 9, 8}, {{6, 3, 4, 4}, {9, 5, 7, 5}}}, // Yoshi
    {9, {8, 9, 8}, {{8, 9, 9, 3}, {11, 9, 9, 9}}}, // Jigglypuff
    {16, {15, 16, 16}, {{8, 6, 6, 5}, {11, 7, 9, 7}}}, // Mewtwo
    {9, {8, 9, 9}, {{12, 3, 8, 10}, {10, 5, 11, 11}}}, // Luigi
    {8, {8, 7, 6}, {{7, 5, 4, 8}, {7, 3, 10, 11}}}, // Marth
    {5, {3, 5, 4}, {{12, 7, 4, 14}, {15, 11, 10, 14}}}, // Zelda
    {9, {9, 7, 6}, {{13, 11, 5, 12}, {12, 6, 12, 12}}}, // Young Link
    {9, {8, 9, 8}, {{11, 3, 7, 9}, {10, 5, 10, 10}}}, // Dr. Mario
    {5, {5, 5, 3}, {{17, 6, 7, 15}, {9, 5, 7, 9}}}, // Falco
    {9, {9, 8, 5}, {{3, 3, 5, 3}, {15, 3, 3, 15}}}, // Pichu
    {7, {3, 7, 7}, {{16, 6, 6, 18}, {16, 6, 6, 18}}}, // Mr. Game & Watch
    {7, {7, 7, 6}, {{5, 5, 5, 6}, {13, 4, 5, 12}}}, // Ganondorf
    {9, {9, 7, 6}, {{7, 5, 4, 9}, {6, 3, 8, 8}}}, // Roy
};
