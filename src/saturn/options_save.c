#include "options_save.h"
#include "saturn/save.h"
static const char name[]="T3OPTION";
#define COMMENT "OPTIONS"
_Static_assert(sizeof COMMENT-1u<=SAT_SAVE_COMMENT_MAX,"the BIOS refuses a longer comment, and the save with it");
/* The record: a version byte, then the two packed bytes. */
enum { VERSION=1, RECORD_BYTES=1+T3_GAME_OPTIONS_BYTES };
sat_result_t t3_options_save_load(t3_game_options_t* out,void* workspace,unsigned bytes){
    if(!out)return SAT_ERR_INVALID_ARG;
    t3_game_options_default(out);
    SAT_TRY(sat_save_init_in(workspace,bytes));
    uint8_t data[RECORD_BYTES];uint32_t read=0;
    const sat_result_t st=sat_save_read(SAT_SAVE_INTERNAL,name,data,sizeof data,&read);
    if(st==SAT_ERR_NOT_FOUND)return SAT_OK;
    if(st!=SAT_OK)return st;
    if(read!=sizeof data || data[0]!=VERSION)return SAT_ERR_VERSION;
    return t3_game_options_unpack(data+1,out)?SAT_OK:SAT_ERR_VERSION;
}
sat_result_t t3_options_save_store(const t3_game_options_t* in,void* workspace,unsigned bytes){
    uint8_t data[RECORD_BYTES];
    data[0]=VERSION;
    t3_game_options_pack(in,data+1);
    SAT_TRY(sat_save_init_in(workspace,bytes));
    const sat_save_record_t record={name,COMMENT,SAT_SAVE_ENGLISH,0};
    SAT_TRY(sat_save_write(SAT_SAVE_INTERNAL,&record,data,sizeof data,1));
    return sat_save_verify(SAT_SAVE_INTERNAL,name,data,sizeof data);
}
