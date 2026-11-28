#include "team_met_save.h"
#include "saturn/save.h"

/* Save file name for team battle met counts */
#define TEAM_MET_SAVE_NAME "TEAMMET.BIN"

sat_result_t t3_team_met_load(t3_team_met_t out, void* workspace, unsigned bytes)
{
    __builtin_memset(out,0,T3_TEAM_MET_BYTES);
    SAT_TRY(sat_save_init_in(workspace,bytes));
    uint32_t size=0;
    sat_result_t st=sat_save_read(SAT_SAVE_INTERNAL,TEAM_MET_SAVE_NAME,out,T3_TEAM_MET_BYTES,&size);
    if(st!=SAT_OK || size!=T3_TEAM_MET_BYTES) {
        __builtin_memset(out, 0, T3_TEAM_MET_BYTES);
        return st==SAT_OK?SAT_ERR_VERSION:st;
    }
    return SAT_OK;
}

sat_result_t t3_team_met_store(const t3_team_met_t in, void* workspace, unsigned bytes)
{
    SAT_TRY(sat_save_init_in(workspace,bytes));
    const sat_save_record_t record={TEAM_MET_SAVE_NAME,"Team met",SAT_SAVE_ENGLISH,0};
    return sat_save_write(SAT_SAVE_INTERNAL,&record,in,T3_TEAM_MET_BYTES,1);
}

