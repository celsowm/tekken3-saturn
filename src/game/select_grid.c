#include "select_grid.h"

enum { GON=17, OGRE=14, TRUE_OGRE=20 };

/* The list at Rev.1 0x800B9638. */
static const uint8_t g_cells[T3_SELECT_ROWS][T3_SELECT_COLUMNS]={
    {7,4,5,1,6,8,0,3,2,9,GON},
    {19,12,11,13,OGRE,TRUE_OGRE,10,16,15,18,GON},
};

unsigned t3_select_id(t3_select_cursor_t cursor) {return g_cells[cursor.row][cursor.column];}

t3_select_cursor_t t3_select_move(t3_select_cursor_t cursor,int across,int down) {
    if(down)cursor.row^=1u;
    if(across>0)cursor.column=(uint8_t)((cursor.column+1u)%T3_SELECT_COLUMNS);
    if(across<0)cursor.column=(uint8_t)((cursor.column+T3_SELECT_COLUMNS-1u)%T3_SELECT_COLUMNS);
    return cursor;
}

t3_select_cursor_t t3_select_find(unsigned id) {
    for(uint8_t row=0;row<T3_SELECT_ROWS;++row)
        for(uint8_t column=0;column<T3_SELECT_COLUMNS;++column)
            if(g_cells[row][column]==id)return (t3_select_cursor_t){row,column};
    return (t3_select_cursor_t){0,0};
}

unsigned t3_select_face(unsigned id) {return id==TRUE_OGRE?OGRE:id;}

int t3_select_cell_unlocked(t3_select_cursor_t c,uint32_t unlocked) {return (unlocked>>g_cells[c.row][c.column]&1u)!=0;}

/* The hidden eleventh cell is Gon's: it is only on the ring while he is unlocked, and an unlocked row end is
 * reached by moving past either end. */
t3_select_cursor_t t3_select_move_unlocked(t3_select_cursor_t cursor,int across,int down,uint32_t unlocked) {
    if(across) {
        for(unsigned n=1;n<T3_SELECT_COLUMNS;++n) {
            t3_select_cursor_t next=cursor;
            next.column=(uint8_t)((cursor.column+(across>0?n:T3_SELECT_COLUMNS-n))%T3_SELECT_COLUMNS);
            if(t3_select_cell_unlocked(next,unlocked)) {cursor=next;break;}
        }
    }
    if(down) {
        t3_select_cursor_t best=cursor;
        int found=0;
        for(int d=0;d<(int)T3_SELECT_COLUMNS && !found;++d)
            for(int sign=-1;sign<=1 && !found;sign+=2) {
                const int col=(int)cursor.column+sign*d;
                if(col<0||col>=(int)T3_SELECT_COLUMNS)continue;
                const t3_select_cursor_t other={(uint8_t)(cursor.row^1u),(uint8_t)col};
                if(t3_select_cell_unlocked(other,unlocked)) {best=other;found=1;}
            }
        cursor=best;
    }
    return cursor;
}

t3_select_cursor_t t3_select_find_unlocked(unsigned id,uint32_t unlocked) {
    t3_select_cursor_t c=t3_select_find(id);
    if(t3_select_cell_unlocked(c,unlocked))return c;
    for(uint8_t row=0;row<T3_SELECT_ROWS;++row)
        for(uint8_t column=0;column<T3_SELECT_COLUMNS;++column) {
            c=(t3_select_cursor_t){row,column};
            if(t3_select_cell_unlocked(c,unlocked))return c;
        }
    return (t3_select_cursor_t){0,0};
}
