/* SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
 * Required Notice: Copyright (c) 2026 n0madic
 * Attachment dynamics against the original routine run in the pinned research
 * harness (tools/research/attachment_cases.py, "T3AD" case file). Usage:
 *   test_psx_attachment cases.bin pose-tables-dir jp-exe.bin
 * With no arguments the test only checks that an unusable call is refused. */
#include "psx_attachment.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t* slurp(const char* path,size_t* size) {
    FILE* f=fopen(path,"rb");uint8_t* b;long n;
    if(!f){fprintf(stderr,"cannot open %s\n",path);exit(2);}
    fseek(f,0,SEEK_END);n=ftell(f);fseek(f,0,SEEK_SET);
    b=malloc((size_t)n+1);if(fread(b,1,(size_t)n,f)!=(size_t)n)exit(2);
    fclose(f);*size=(size_t)n;return b;
}
static int16_t r16(const uint8_t** p){int16_t v=(int16_t)(uint16_t)((*p)[0]|((*p)[1]<<8));*p+=2;return v;}
static int32_t r32(const uint8_t** p){uint32_t v=(uint32_t)(*p)[0]|((uint32_t)(*p)[1]<<8)|((uint32_t)(*p)[2]<<16)|((uint32_t)(*p)[3]<<24);*p+=4;return (int32_t)v;}
static void joint(const uint8_t** p,t3_psx_joint_t* j) {
    for(unsigned r=0;r<3;++r)for(unsigned c=0;c<3;++c)j->rotation.m[r][c]=r16(p);
    j->origin.x=r32(p);j->origin.y=r32(p);j->origin.z=r32(p);
}
int main(int argc,char** argv) {
    t3_psx_attachment_state_t st;
    t3_psx_matrix_t out;
    int16_t rest[3]={0,0,0};int32_t offset[3]={0,0,0};
    t3_psx_joint_t joints[22]={0};
    if(t3_psx_attachment_update(0,&st,0,rest,joints,joints,offset,0,&out))return 1;
    if(argc<4){puts("no case file: refusal only");return 0;}
    {
        size_t n,tn,gn,rn,en;uint8_t* cases=slurp(argv[1],&n);
        char path[1024];
        snprintf(path,sizeof path,"%s/psx_trig.bin",argv[2]);uint8_t* trig=slurp(path,&tn);
        snprintf(path,sizeof path,"%s/psx_ground.bin",argv[2]);uint8_t* ground=slurp(path,&gn);
        snprintf(path,sizeof path,"%s/psx_rsqrt.bin",argv[2]);uint8_t* rs=slurp(path,&rn);(void)rn;
        uint8_t* exe=slurp(argv[3],&en);
        t3_psx_ground_tables_t gt;t3_psx_rsqrt_t rsqrt={rs,768};
        t3_psx_attachment_tables_t tb;
        t3_psx_attachment_data_t data;
        const uint8_t* p=cases+4;uint32_t version,count,exact=0,near=0,bad=0,worst=0,skipped=0;
        #define EXE(a) (exe+((a)-0x80010000u)+0x800u)
        if(!t3_psx_ground_tables_bind((t3_psx_trig_t){trig,0x2800},ground,gn,&gt)){puts("bind");return 1;}
        tb.trig=&gt.trig;tb.ground=&gt;tb.rsqrt=&rsqrt;
        version=(uint32_t)r32(&p);count=(uint32_t)r32(&p);(void)version;
        for(unsigned k=0;k<10;++k)for(unsigned c=0;c<6;++c) {
            const uint8_t* q=EXE(0x80096144u+24u*k+4u*c);data.limit[k][c]=(int8_t)r32(&q);
        }
        {const uint8_t* q=EXE(0x80096134u);for(unsigned c=0;c<4;++c)data.clamp[c]=r16(&q);}
        for(uint32_t c=0;c<count;++c) {
            unsigned slot=p[0],att=p[1],started=p[2];int16_t expect[9],gold_rest[3];
            t3_psx_joint_t j[6];int32_t yaw,pitch;
            p+=4;for(unsigned k=0;k<3;++k)gold_rest[k]=r16(&p);
            memset(&data.record,0,sizeof data.record);
            for(unsigned k=0;k<12;++k)data.record[att][k]=r16(&p);
            for(unsigned k=0;k<6;++k)joint(&p,&j[k]);
            for(unsigned k=0;k<3;++k)offset[k]=r16(&p);
            for(unsigned k=0;k<9;++k)expect[k]=r16(&p);
            yaw=r32(&p);pitch=r32(&p);(void)yaw;(void)pitch;
            data.slot=(uint8_t)slot;data.mask=(uint8_t)(1u<<att);
            t3_psx_attachment_reset(&st);st.started[att]=(uint8_t)started;
            if(!t3_psx_attachment_update(&data,&st,att,gold_rest,&j[1],&j[0],offset,&tb,&out)) {
                ++skipped;continue; /* a case not ported: the rest rotation stays */
            }
            {
                uint32_t diff=0;
                for(unsigned r=0;r<3;++r)for(unsigned q=0;q<3;++q) {
                    int32_t d=out.m[r][q]-expect[r*3+q];if(d<0)d=-d;
                    if((uint32_t)d>diff)diff=(uint32_t)d;
                }
                if(getenv("V") && c<6){printf("c%u slot %u att %u started %u\n got",c,slot,att,started);for(unsigned k=0;k<9;++k)printf(" %d",out.m[k/3][k%3]);printf("\n exp");for(unsigned k=0;k<9;++k)printf(" %d",expect[k]);printf("\n");}
                if(diff==0)++exact;else if(diff<=64)++near;else ++bad;
                if(diff>worst)worst=diff;
            }
        }
        printf("cases %u exact %u within64 %u off %u skipped %u worst %u\n",count,exact,near,bad,skipped,worst);
        return bad?1:0;
    }
}
