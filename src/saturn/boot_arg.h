#ifndef T3_BOOT_ARG_H
#define T3_BOOT_ARG_H
/* The argument the intro, menu and fight programs hand each other through sat_exec.
 * A program that receives a different size treats the start as a cold boot. */
enum {
    BOOT_ARG_BYTES=26,    /* Team and Survival append their mode state between fights. */
    ARG_PHASE=0, ARG_PICK0=1, ARG_PICK1=2,
    /* Arcade and Survival picks carry the costume in their top bits (character ids stay below 64). */
    ARG_PICK_ID=0x3F, ARG_COSTUME_SHIFT=6,
    ARG_STAGE=3,           /* arcade ladder: the fight index, 0-9 */
    ARG_FLAGS=4,           /* bit 0 debug, 1 practice, 2-3 run mode, 4 music off, 5 VS MODE, 6 TEKKEN BALL (ARG_STAGE is then its ball type, 0-2), 7 TEAM BATTLE */
    ARG_WINS=5, ARG_SECONDS=6,                 /* two bytes, high first */
    ARG_SEED=8,            /* arcade ladder: four bytes, high first */
    ARG_LADDER=12,         /* LADDER_ON while a one-player arcade run lasts; LADDER_CARRY with a score to keep */
    ARG_CARRY_WINS=13,     /* two bytes: both sides' round wins */
    ARG_CARRY_PLAYED=15,   /* rounds played */
    ARG_OPTIONS=16,        /* two bytes: GAME OPTION (game_options.h), set by the menu for every fight and read back on a restart */
    ARG_KEYS=18,           /* eight bytes: KEY CONFIGURATION (key_config.h); all zero is the default layout */
    /* LADDER_CHALLENGE: a challenger's VS match interrupts the run; LADDER_SWAP: port 2's player
     * won one and carries the run on, so the fight reads the two pads the other way round. */
    ARG_VERSUS=0x20,       /* ARG_FLAGS bit 5: VS MODE, or a two-player TEKKEN BALL (with ARG_BALL) */
    ARG_BALL=0x40,         /* ARG_FLAGS bit 6 */
    ARG_BALL_PLAYED=0x80,  /* ARG_FLAGS bit 7: a Tekken Ball game has been played (the next opponent is not forced to be Gon) */
    ARG_TEAM=0x80,         /* ARG_FLAGS bit 7 (alias): TEAM BATTLE mode (mutually exclusive with ARG_BALL) */
    LADDER_ON=1, LADDER_CARRY=2, LADDER_CHALLENGE=4, LADDER_SWAP=8,
    LADDER_LOST=32,        /* the run ended in GAME OVER: the menu counts it in the statistics */
    LADDER_GON=64,         /* the player beat Gon as the CPU opponent: the menu unlocks him */
    LADDER_RETRY=16,       /* CONTINUE? was answered: the select screen runs again, keeping the fight index and the seed */
    PHASE_TITLE='T', PHASE_MENU='M', PHASE_SELECT='S', PHASE_FIGHT='F', PHASE_DEMO='D', PHASE_RESULT='R',
    PHASE_ENDING='E', PHASE_TEAM_VS='V',
    PHASE_THEATER='H',     /* THEATER: the menu hands one movie to the intro program (ARG_PICK0: ENDnn, or THEATER_OPENING; ARG_PICK1: the list cursor), which hands the argument back */
    THEATER_OPENING=60,
    PHASE_OGRE='O'         /* the fight program's Ogre scene, then the reload against True Ogre */
};
#endif
