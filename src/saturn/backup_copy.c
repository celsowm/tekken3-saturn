#include "backup_copy.h"
#include <string.h>
sat_result_t t3_backup_copy(sat_save_device_t from,sat_save_device_t to,void* workspace,unsigned bytes,unsigned* copied){
    static sat_save_entry_t list[SAT_SAVE_LIST_MAX];
    static uint8_t data[2048] __attribute__((aligned(4)));
    uint16_t total=0;
    unsigned done=0,seen=0;
    if(copied)*copied=0;
    SAT_TRY(sat_save_init_in(workspace,bytes));
    sat_save_device_info_t info;
    SAT_TRY(sat_save_device_info(from,&info));
    if(!info.connected)return SAT_ERR_NOT_CONNECTED;
    SAT_TRY(sat_save_device_info(to,&info));
    if(!info.connected)return SAT_ERR_NOT_CONNECTED;
    SAT_TRY(sat_save_list(from,0,list,SAT_SAVE_LIST_MAX,&total));
    if(total>SAT_SAVE_LIST_MAX)total=SAT_SAVE_LIST_MAX;
    for(uint16_t i=0;i<total;++i) {
        const sat_save_entry_t* e=&list[i];
        if(e->name[0]!='T'||e->name[1]!='3')continue;
        ++seen;
        uint32_t size=0;
        if(e->data_size>sizeof data)return SAT_ERR_INVALID_ARG;
        SAT_TRY(sat_save_read(from,e->name,data,sizeof data,&size));
        const sat_save_record_t record={e->name,e->comment,e->language,e->date};
        SAT_TRY(sat_save_write(to,&record,data,size,1));
        SAT_TRY(sat_save_verify(to,e->name,data,size));
        ++done;
    }
    if(copied)*copied=done;
    return seen?SAT_OK:SAT_ERR_NOT_FOUND;
}
