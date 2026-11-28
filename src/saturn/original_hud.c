/* Original HUD texture pages and CLUT selection follow the pinned
 * Tekken3Remake research (hud.md and tools/remake_import/hud.py), adapted
 * to Saturn VDP1 LUT4 sprites. PolyForm Noncommercial 1.0.0, NOTICE.md.
 * Required Notice: Copyright (c) 2026 n0madic. */
#include "original_hud.h"
#include "disc.h"
#if defined(T3_FIGHTER_PACKS)
#include "fighter_pack.h"
#endif
#include "saturn/cdfs.h"
#include "saturn/vdp1.h"
#include <stdint.h>

enum { CAP_LEFT=0, CAP_RIGHT, HEALTH, DAMAGE, EMPTY,
       MARK_WON, MARK_EMPTY, DIGIT_FIRST, DIGIT_LAST=18, PLATE, NAME_P1, NAME_P2,
       GLYPH_FIRST, REPLAY_FIRST=58, TEAM_ICON_FIRST=64, PIECES=66, TEXT_PALETTES=9 };
/* Immutable descriptors fit the release build's narrow Low WRAM margin.
 * Startup-only upload scratch sits in High WRAM, with its reclaimed pose
 * cache capacity in the opt-in build. The font-2 glyph descriptors and the
 * message colour tables normally live in High WRAM; the experimental
 * ordered-mask build moves them to Low WRAM to preserve its stack reserve. */
static sat_vdp1_texture_t g_piece[GLYPH_FIRST] __attribute__((section(".wram_l")));
static sat_vdp1_texture_t g_glyph[PIECES-GLYPH_FIRST]
#if defined(T3_PARTICLE_ORDERED_MASK_PROBE)
    __attribute__((section(".wram_l")))
#endif
    ;
static uint16_t g_lut[16]
#if !defined(T3_BALL_PROGRAM)   /* Tekken Ball's program has High Work RAM to spare and no Low Work RAM */
    __attribute__((section(".wram_l")))
#endif
    ;
/* FUN_8004D15C (print_text) keeps one glyph set and picks the colour with
 * %c; the Saturn mirrors that with one table per message colour. */
static uint16_t g_text_lut[TEXT_PALETTES]
#if defined(T3_PARTICLE_ORDERED_MASK_PROBE)
    __attribute__((section(".wram_l")))
#endif
    ;
/* The whole HUD.BIN is read in one CDFS call: per-record reads cost a CD
 * seek each, and the sixty-one records of the text glyphs made the boot
 * several seconds longer. The buffer is boot-only scratch. */
/* HUD.BIN is read into the caller's boot scratch (the idle face store); a
 * file larger than that scratch is refused. */
static uint8_t* g_hud_file;
static unsigned g_hud_capacity;

static unsigned u16(const uint8_t* p) {return (unsigned)p[0]|((unsigned)p[1]<<8);}

__attribute__((optimize("Os"))) sat_result_t t3_original_hud_init(void* scratch,unsigned bytes) {
    g_hud_file=scratch;
    g_hud_capacity=bytes;
    sat_cdfs_volume_t* volume;
    sat_cdfs_file_t file;
    SAT_TRY(t3_disc_volume(&volume));
    SAT_TRY(sat_cdfs_lookup(volume,"TEAMHUD.BIN",&file));
    if(file.size<12 || file.size>g_hud_capacity)return SAT_ERR_VERSION;
    uint32_t read=0;
    const sat_result_t st=sat_cdfs_read_at(volume,&file,0,g_hud_file,file.size,&read);
    if(st!=SAT_OK || read!=file.size)return st!=SAT_OK?st:SAT_ERR_IO;
    const uint8_t* data=g_hud_file;
    static const uint8_t magic[8]={'T','3','H','U','D','0','4',0};
    for(unsigned j=0;j<8;++j)if(data[j]!=magic[j])return SAT_ERR_VERSION;
    if(u16(data+8)!=PIECES || u16(data+10)!=TEXT_PALETTES)return SAT_ERR_VERSION;
    uint32_t at=12;
    for(unsigned i=0;i<PIECES;++i) {
        if(at+40u>file.size)return SAT_ERR_VERSION;
        const unsigned width=u16(data+at),padded=u16(data+at+2),height=u16(data+at+4),
                       bytes=u16(data+at+6);
        if(!width || width>padded || padded&7u || !height || bytes!=padded*height/2u ||
           at+40u+bytes>file.size)return SAT_ERR_VERSION;
        at+=8;
        for(unsigned j=0;j<16;++j)g_lut[j]=(uint16_t)u16(data+at+2u*j);
        at+=32u;
        uint16_t lut;
        SAT_TRY(sat_vdp1_upload_lut(g_lut,&lut));
        SAT_TRY(sat_tex_upload_lut4_pixels(i<GLYPH_FIRST?&g_piece[i]:&g_glyph[i-GLYPH_FIRST],
                                           data+at,(uint16_t)padded,
                                           (uint16_t)height,lut));
        at+=bytes;
    }
    for(unsigned i=0;i<TEXT_PALETTES;++i) {
        if(at+32u>file.size)return SAT_ERR_VERSION;
        for(unsigned j=0;j<16;++j)g_lut[j]=(uint16_t)u16(data+at+2u*j);
        at+=32u;
        SAT_TRY(sat_vdp1_upload_lut(g_lut,&g_text_lut[i]));
    }
    return at==file.size?SAT_OK:SAT_ERR_VERSION;
}

#if defined(T3_FIGHTER_PACKS)
sat_result_t t3_original_hud_load_names(void* scratch,unsigned bytes) {
    for(unsigned actor=0;actor<2u;++actor) {
        const uint32_t size=t3_fighter_pack_section_bytes(actor,T3_PACK_NAMES);
        if(size<8u || size>bytes)return SAT_ERR_CAPACITY;
        SAT_TRY(t3_fighter_pack_read(actor,T3_PACK_NAMES,0,scratch,size));
        /* Big-endian width, padded width, height; then for each side a
         * little-endian table and the LUT4 texels. P1's art sits flush left
         * and P2's flush right, as the original draws them. */
        const uint8_t* data=scratch;
        const unsigned padded=(unsigned)(data[2]<<8|data[3]),height=(unsigned)(data[4]<<8|data[5]);
        const uint32_t sheet=32u+padded*height/2u;
        if(!padded || padded&7u || 8u+2u*sheet!=size)return SAT_ERR_VERSION;
        const uint8_t* side=data+8u+actor*sheet;
        for(unsigned j=0;j<16;++j)g_lut[j]=(uint16_t)u16(side+2u*j);
        uint16_t lut;
        SAT_TRY(sat_vdp1_upload_lut(g_lut,&lut));
        SAT_TRY(sat_tex_upload_lut4_pixels(&g_piece[actor?NAME_P2:NAME_P1],side+32,
                                           (uint16_t)padded,(uint16_t)height,lut));
    }
    return SAT_OK;
}
#endif

static sat_result_t draw(unsigned piece,int x,int y,int width,int height,uint16_t palette) {
    if(piece>=PIECES || width<=0 || height<=0)return SAT_ERR_INVALID_ARG;
    const sat_vdp1_texture_t* texture=
        piece<GLYPH_FIRST?&g_piece[piece]:&g_glyph[piece-GLYPH_FIRST];
    return sat_draw_sprite_scaled_screen(texture,(int16_t)(x+width/2),
        (int16_t)(y+height/2),(uint16_t)width,(uint16_t)height,palette);
}

sat_result_t t3_original_hud_bar(int x,int y,int width,int length,int recent,int inner_right) {
    /* FUN_8004E55C: the caps overlap the fill by two original pixels, so the
     * fill spans x+2..width-2; `length` and `recent` are already in those
     * fill pixels (152 original units mapped by the caller). */
    const int cap=5,fill=width-4,height=12;
    if(width<2*cap || length<0 || recent<0 || length>fill || recent>fill)return SAT_ERR_INVALID_ARG;
    SAT_TRY(draw(CAP_LEFT,x,y,cap,height,0));
    SAT_TRY(draw(CAP_RIGHT,x+width-cap,y,cap,height,0));
    SAT_TRY(draw(EMPTY,x+2,y,fill,height,0));
    if(recent>0)
        SAT_TRY(draw(DAMAGE,inner_right?x+2+fill-recent:x+2,y,recent,height,0));
    if(length>0)
        SAT_TRY(draw(HEALTH,inner_right?x+2+fill-length:x+2,y,length,height,0));
    return SAT_OK;
}

sat_result_t t3_original_hud_timer(unsigned seconds,int x,int y) {
    if(seconds>99)seconds=99;
    /* FUN_8004E410: 16x46 digits fifteen original pixels apart. */
    SAT_TRY(draw(DIGIT_FIRST+seconds/10,x,y,14,23,0));
    return draw(DIGIT_FIRST+seconds%10,x+13,y,14,23,0);
}

sat_result_t t3_original_hud_timer_infinite(int x,int y) {
    SAT_TRY(draw(DIGIT_FIRST+10,x,y,14,23,0));
    return draw(DIGIT_FIRST+11,x+13,y,14,23,0);
}

sat_result_t t3_original_hud_mark(unsigned player,unsigned won,int x,int y) {
    (void)player;
    /* FUN_8004E87C: 15x18 marks. */
    return draw(won?MARK_WON:MARK_EMPTY,x,y,13,9,0);
}

sat_result_t t3_original_hud_plate(int x,int y,int width) {
    /* FUN_8004EB9C: the 2x10 plate quad stretched under the name; the
     * original rows y+9..y+19 halve to five screen rows. */
    if(width<=0)return SAT_ERR_INVALID_ARG;
    return draw(PLATE,x,y,width,5,0);
}

sat_result_t t3_original_hud_name(unsigned player,int x,int y,int width) {
    /* FUN_8004EB9C: the padded name sheet, 16 rows halved to eight. P1's
     * art is flush left in its sheet and P2's flush right (hud.py), so the
     * drawn width is the padded sheet scaled by the screen mapping. */
    if(width<=0)return SAT_ERR_INVALID_ARG;
    return draw(player?NAME_P2:NAME_P1,x,y,width,8,0);
}

sat_result_t t3_original_hud_text(const char* text,unsigned colour,unsigned font,int x,int y) {
    /* FUN_8004D15C (print_text) with font 2: one 24 x 40 glyph per character
     * at a 22-pixel advance, in the original 384 x 480 coordinates; the
     * caller passes the original %c colour and the original x, y (%H, %V).
     * Each glyph maps by the 2D rectangle x' = x*20/23, y' = (y-20)/2
     * from its own original x, so the positions stay exact; spaces advance
     * the pen like the original. The colour picks one of the message
     * tables, replacing the glyph's embedded palette (%c). */
    static const char GLYPH_CHARS[]="ABCDEFGHIJKLMNOPRSTUWXY!.?123456789V";
    static const char REPLAY_CHARS[]="REPLAY";
    _Static_assert(sizeof GLYPH_CHARS-1==REPLAY_FIRST-GLYPH_FIRST,"font 2 glyph order");
    _Static_assert(sizeof REPLAY_CHARS-1==TEAM_ICON_FIRST-REPLAY_FIRST,"font 1 glyph order");
    static const uint8_t COLOUR_SLOT[10]={9u,0u,1u,2u,3u,4u,5u,9u,6u,7u};
    if(!text || (font!=1u && font!=2u) || colour>9u)return SAT_ERR_INVALID_ARG;
    const unsigned slot=font==1u?(colour==7u?8u:9u):COLOUR_SLOT[colour];
    if(slot==9u)return SAT_ERR_INVALID_ARG;
    const uint16_t palette=g_text_lut[slot];
    const int sy=(y-20)/2;
    const char* chars=font==1u?REPLAY_CHARS:GLYPH_CHARS;
    const unsigned first=font==1u?REPLAY_FIRST:GLYPH_FIRST;
    const int advance=font==1u?13:22;
    int pen=x;
    for(const char* at=text;*at;++at) {
        const char c=*at;
        if(c==' ') { pen+=advance; continue; }
        unsigned piece=PIECES;
        for(unsigned i=0;chars[i];++i)
            if(chars[i]==c) { piece=first+i; break; }
        if(piece==PIECES)return SAT_ERR_INVALID_ARG;
        const int sx=t3_original_hud_x(pen);
        SAT_TRY(draw(piece,sx,sy,font==1u?14:21,font==1u?12:20,palette));
        pen+=advance;
    }
    return SAT_OK;
}

#if defined(T3_PARTICLE_ORDERED_MASK_PROBE)
#include "stage_vdp2.h"
/* The original draws the HUD after every effect, so no particle shows through
 * it. The particle layer sits above the VDP1 sprites, so the cells under the
 * HUD's opaque rectangles are cleared instead. Positions are those main.c
 * passes to the draw functions above (320x224 screen pixels). The bars are
 * opaque rectangles; the timer digits, plates and names are treated as
 * rectangles too, which also hides particles behind their transparent pixels.
 * The round-win marks and the ROUND/READY text are not covered. */
static sat_result_t occlude_rect(int left,int top,int right,int bottom) {
    if(left<0)left=0;
    if(top<0)top=0;
    if(right>319)right=319;
    if(bottom>223)bottom=223;
    if(left>right || top>bottom)return SAT_OK;
    for(int ty=top>>3;ty<=bottom>>3;++ty)for(int tx=left>>3;tx<=right>>3;++tx) {
        if(!t3_stage_particle_multi_has_cell((unsigned)tx,(unsigned)ty))continue;
        uint8_t coverage[8];
        for(int row=0;row<8;++row) {
            const int y=ty*8+row;unsigned bits=0;
            if(y>=top && y<=bottom)
                for(int col=0;col<8;++col) {
                    const int x=tx*8+col;
                    if(x>=left && x<=right)bits|=0x80u>>col;
                }
            coverage[row]=(uint8_t)bits;
        }
        SAT_TRY(t3_stage_particle_multi_occlude((unsigned)tx,(unsigned)ty,coverage));
    }
    return SAT_OK;
}
sat_result_t t3_original_hud_occlude_particles(void) {
    SAT_TRY(occlude_rect(9,10,9+136-1,10+12-1));
    SAT_TRY(occlude_rect(176,10,176+136-1,10+12-1));
    const int timer=t3_original_hud_x(169);
    SAT_TRY(occlude_rect(timer,1,timer+26,1+23-1));
    const int p1_plate=t3_original_hud_x(10),p1_name=t3_original_hud_x(14);
    const int p2_plate=t3_original_hud_x(324),p2_name=t3_original_hud_x(322);
    SAT_TRY(occlude_rect(p1_plate,27,p1_plate+35-1,27+5-1));
    SAT_TRY(occlude_rect(p1_name,23,p1_name+28-1,23+8-1));
    SAT_TRY(occlude_rect(p2_plate,27,p2_plate+30-1,27+5-1));
    return occlude_rect(p2_name,23,p2_name+28-1,23+8-1);
}

#endif

__attribute__((optimize("Os"))) sat_result_t t3_original_hud_team(unsigned side,unsigned current,unsigned size) {
    if(side>1u || !size || size>8u || current>=size)return SAT_ERR_INVALID_ARG;
    for(unsigned i=0;i<size;++i) {
        const int x=t3_original_hud_x(side?202+9*(int)i:156-9*(int)i);
        const sat_scaled_sprite_cmd_t cmd={(int16_t)(x-160),-90,(int16_t)(x+8-160),-79,
            &g_glyph[TEAM_ICON_FIRST-GLYPH_FIRST+(i<current)],0,side?SAT_SPRITE_FLAG_FLIP_H:0};
        SAT_TRY(sat_draw_sprite_scaled(&cmd));
    }
    return SAT_OK;
}
