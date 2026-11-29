#include "unlock_save.h"
static const char name[]="T3UNLOCK";
#define COMMENT "UNLOCKS"
_Static_assert(sizeof COMMENT-1u<=SAT_SAVE_COMMENT_MAX,"the BIOS refuses a longer comment, and the save with it");
sat_result_t t3_unlock_save_load(t3_unlocks_t* out,void* workspace,unsigned bytes){
    if(!out)return SAT_ERR_INVALID_ARG;
    t3_unlocks_init(out);
    SAT_TRY(sat_save_init_in(workspace,bytes));
    uint8_t data[T3_UNLOCK_BYTES];uint32_t read=0;
    const sat_result_t st=sat_save_read(SAT_SAVE_INTERNAL,name,data,sizeof data,&read);
    if(st==SAT_ERR_NOT_FOUND)return SAT_OK;
    if(st!=SAT_OK)return st;
    return t3_unlocks_unpack(data,read,out)?SAT_OK:SAT_ERR_VERSION;
}
sat_result_t t3_unlock_save_store(const t3_unlocks_t* in,void* workspace,unsigned bytes){
    uint8_t data[T3_UNLOCK_BYTES];
    if(!t3_unlocks_pack(in,data))return SAT_ERR_INVALID_ARG;
    SAT_TRY(sat_save_init_in(workspace,bytes));
    const sat_save_record_t record={name,COMMENT,SAT_SAVE_ENGLISH,0};
    SAT_TRY(sat_save_write(SAT_SAVE_INTERNAL,&record,data,sizeof data,1));
    return sat_save_verify(SAT_SAVE_INTERNAL,name,data,sizeof data);
}
