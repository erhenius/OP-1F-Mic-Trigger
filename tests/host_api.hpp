#pragma once
#define OP1F_NAMED(s) __asm__(s)
#define OP1F_COLOUR(r,g,b) ((((unsigned)(r)&248)<<8)|(((unsigned)(g)&252)<<3)|((unsigned)(b)>>3))
struct Op1fCard{int tag;};
struct Op1fFrame{unsigned bytes,frame,ms,mode,screen,shift,popup;const Op1fCard* page;unsigned disk;void* canvas;};
struct Op1fInput{unsigned bytes,what,key;int turn;unsigned mode,screen,shift,mine;const unsigned* record;unsigned thread;};
struct Op1fBlock{unsigned bytes,point,host,frames;int* left;int* right;unsigned period,playing,block;};
enum{OP1F_DOWN=1,OP1F_DOWN_SHIFT,OP1F_UP,OP1F_TURN,OP1F_SEEN=2};
extern "C" {
unsigned op1f_mask();void op1f_unmask(unsigned);
void* op1f_memory(const Op1fCard*,unsigned);
int op1f_stage(const Op1fCard*,unsigned);
int op1f_page_show(const Op1fCard*,void*,unsigned);
void op1f_page_close(const Op1fCard*);
int op1f_read(const Op1fCard*,unsigned,const char*,void*,unsigned);
int op1f_write(const Op1fCard*,unsigned,const char*,const void*,unsigned);
void op1f_paint_box(void*,int,int,int,int,unsigned);
int op1f_paint_text(void*,int,int,const char*,unsigned,int);
void op1f_paint_block(void*,int,int,int,int,const unsigned short*,int,int);
int mt_input(const Op1fInput*);void mt_frame(const Op1fFrame*);void mt_process(const Op1fBlock*);
extern const Op1fCard op1f_card_mictrig;
}
