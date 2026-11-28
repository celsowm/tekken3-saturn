#ifndef T3_GAME_RUN_RECORDS_H
#define T3_GAME_RUN_RECORDS_H
/* Best Survival and Time Attack results. The Saturn record is our own encoding (no original save layout is
 * read), checksummed so a damaged record loads as nothing. */
#include <stdint.h>

#define T3_RUN_RECORDS_V1_BYTES 16u
#define T3_RUN_RECORDS_V2_BYTES 84u
#define T3_RUN_RECORDS_BYTES 184u   /* v3: v2 and the names */
#define T3_RUN_NAME 3u
#define T3_RUN_SURVIVORS 10u
#define T3_RUN_CHARACTERS 22u
#define T3_RUN_RECORDS_MAX_WINS 255u
#define T3_RUN_RECORDS_MAX_SECONDS 5999u   /* 99:59, what the result screen can show */

typedef struct {
    uint8_t survival_wins;      /* the most wins in one Survival run; 0 = none yet */
    uint16_t attack_seconds;    /* the fastest ten wins; 0 = none yet */
    /* The ranking screen's tables (ranking.ovl pages 0 and 1): the ten longest Survival runs, best first, and each
     * character's fastest Time Attack; 0 wins or 0 seconds = empty. */
    uint8_t survivor_wins[10],survivor_character[10];
    uint16_t character_seconds[22];
    /* The names entered on the ranking (three symbols); all zero when none was entered. */
    char survivor_name[10][T3_RUN_NAME],character_name[22][T3_RUN_NAME];
} t3_run_records_t;

int t3_run_records_pack(const t3_run_records_t* in,uint8_t out[T3_RUN_RECORDS_BYTES]);
int t3_run_records_unpack(const uint8_t* in,uint32_t bytes,t3_run_records_t* out);
/* Fold a finished run in; returns 1 when it set a new record. Survival counts wins (a run with none is no record), Time
 * Attack the time of a completed run (`completed`: all ten won; a time of 0 is not one). */
int t3_run_records_survival(t3_run_records_t* records,unsigned wins);
int t3_run_records_attack(t3_run_records_t* records,unsigned seconds,int completed);
/* The same, also filling the ranking tables for `character` (0..21): a Survival run enters the top ten when it beats
 * the tenth; a Time Attack time replaces the character's own when faster. */
int t3_run_records_survival_by(t3_run_records_t* records,unsigned wins,unsigned character);
int t3_run_records_attack_by(t3_run_records_t* records,unsigned seconds,int completed,unsigned character);
/* The same again, and *row is the ranking row that takes a name, -1 for none: the survivor index a Survival run
 * entered at, or the character whose Time Attack record it set. That row's name is cleared. */
int t3_run_records_survival_row(t3_run_records_t* records,unsigned wins,unsigned character,int* row);
int t3_run_records_attack_row(t3_run_records_t* records,unsigned seconds,int completed,unsigned character,int* row);
#endif
