/* Stage format v5 header and the floor-scale helpers (no game data). */
#undef NDEBUG
#include "stage_format.h"
#include <assert.h>

int main(void) {
    /* v4's 1,800-unit tile: 64 dots per 1800 PS1 units = 64/(1800*96) per Saturn unit. */
    assert(t3_stage_floor_density(1800u)==1590728);
    assert(t3_stage_floor_density(2500u)==1145324);
    assert(t3_stage_floor_density(2500u)<t3_stage_floor_density(1800u));
    const uint32_t period_x=T3_STAGE_FLOOR_W*65536u, period_y=T3_STAGE_FLOOR_H*65536u;
    assert(t3_stage_floor_origin(0,1800u,period_x)==0);
    assert(t3_stage_floor_origin(1800,1800u,period_x)==64*65536);
    assert(t3_stage_floor_origin(-1800,1800u,period_x)==-64*65536);
    assert(t3_stage_floor_origin(1800,1800u,period_x)%(64*65536)==0);
    /* 2,500-unit tiles advance 64 dots per 2,500 units. */
    assert(t3_stage_floor_origin(2500,2500u,period_y)==64*65536);
    assert(t3_stage_floor_origin(2500*T3_STAGE_FLOOR_W,2500u,period_x)==0);
    assert(T3_STAGE_WORD_FLOOR_TILE_UNITS==8);
    assert(T3_STAGE_WORD_SOURCE==9);
    assert(T3_STAGE_WORD_FLOOR_TILE_UNITS_Y==10);
    assert(T3_STAGE_WORD_COLUMN_OFFSET==11);
    assert(T3_STAGE_ARCADE_VERSION==5u);
    assert(T3_STAGE_FLOOR_TILE_UNITS==1800u);
    /* The y axis scale is 16.16: equal tiles are 1:1, 2500/3125 = 0.8, 3125/6250 = 0.5. */
    assert(t3_stage_floor_y_scale(2500u,2500u)==65536);
    assert(t3_stage_floor_y_scale(2500u,3125u)==52428);
    assert(t3_stage_floor_y_scale(3125u,6250u)==32768);
    return 0;
}
