/* Run the shipped pack's callback machine code against an isolated open-field ABI fixture.
   This links to op1emu's BF707 interpreter. It neither loads a firmware image nor opens a disk. */
#include "emu.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
int emu_step_one(void);
enum { BASE=0x8d300000u, API=0x8d390000u, WORK=0x85000000u, ARG=0x86000000u, STACK=0x86700000u };
static const u32 keys[]={13,40,14,41,15,16,42,17,44,18,45,19,20,46,21,47,22,23,48,24,49,25,50,26};
static u32 card,frameFn,inputFn,stageFn,owner,on,off,lastKey,lastVelocity,ticks,serial;
static u32 inputHash,menuHash,animated,modeNow,screenNow,shiftOn;
static u64 lastStamp;
static int quietPaint;
static u32 noise=37;
static void check(int ok,const char* why){if(!ok){fprintf(stderr,"BF707: %s (PC %08x)\n",why,PCREG);exit(1);}}
static u32 stackarg(int n){return mem_read32(SPREG+4*n);}
static u32 invoke(u32 fn,u32 arg) {
    SPREG=STACK;FPREG=STACK;DREG(0)=arg;RETSREG=0x85e00000u;PCREG=fn;
    for(unsigned n=0;PCREG!=0x85e00000u;++n){
        check(n<15000000,"callback exceeded instruction budget");
        if(PCREG==0x8c0b2794u){
            u32 record=DREG(0);lastKey=mem_read32(record);
            unsigned velocity=mem_read32(record+4);
            if(velocity){lastVelocity=velocity;++on;}else ++off;
            u32 hi=mem_read32(record+12);
            u64 stamp=((u64)hi<<32)|mem_read32(record+8);
            check(hi==3 && stamp>lastStamp,"key timestamp did not follow the 64-bit hardware clock");
            lastStamp=stamp;
            PCREG=RETSREG;continue;
        }
        if(PCREG==0x8c0b2530u){PCREG=RETSREG;continue;}
        if(PCREG>=API && PCREG<API+24*16){
            unsigned index=(PCREG-API)/16,res=0;
            switch(index){
            case 0:case 1:case 2:break; // level marker, mask, unmask
            case 3:res=WORK;break;case 4:res=1;break;
            case 5:owner=card;res=1;break;case 6:owner=0;break;
            case 7:res=(u32)-1;break;case 8:res=stackarg(4);break;
            case 9:case 10:break; // text, box
            case 11:{
                u32 w=stackarg(3),h=stackarg(4),p=stackarg(5);u32 hash=2166136261u;
                check(!DREG(1) && !DREG(2) && w==480 && h==48 && stackarg(6)==w,
                      "eye must fit the top ribbon");
                u32 key=stackarg(7),clear=0,green=0;
                for(u32 y=0;y<h;y++)for(u32 x=0;x<w;x++){
                    u16 pixel=mem_read16(p+2*(y*w+x));
                    hash=(hash^pixel)*16777619u;
                    if(pixel==key)++clear;
                    else if(((pixel>>5)&63)>45 && (pixel&31)<15)++green;
                    if(x>=408 && y<22)check(pixel==key,"stock gain covered");
                }
                check(clear>5000 && w*h-clear>5000 && green>10,"missing tear, transparency or emitter");
                if(!owner)inputHash=hash;
                else if(!menuHash)menuHash=hash;
                else if(hash!=menuHash)animated=1;
                break;}
            default:check(0,"missing ABI fixture");
            }
            DREG(0)=res;PCREG=RETSREG;continue;
        }
        check(PCREG>=BASE && PCREG<API,"call outside pack or known ABI");
        check(!emu_step_one(),"CPU instruction exception");++emu_insns;
    }
    return DREG(0);
}
static void args(u32* words,unsigned count){mem_write_buf(ARG,words,4*count);}
static void display(unsigned mode,unsigned screen,unsigned shift){
    modeNow=mode;screenNow=screen;shiftOn=shift;
    u32 f[]={40,++serial,ticks*64*1000u/44100u,mode,screen,shift,0,owner,0,quietPaint?0:1};
    args(f,10);invoke(frameFn,ARG);
}
static int click(unsigned id){
    u32 e[]={40,1,id,0,modeNow,screenNow,shiftOn,owner!=0,0,1};args(e,10);return invoke(inputFn,ARG);
}
static void audio_blocks(unsigned count,double hz,unsigned source){
    mem_write32(0x11902e48u,source);
    for(unsigned b=0;b<count;++b){
        u32 filling=ticks&1?0x119015a0u:0x11901ba0u,read=filling==0x119015a0u?0x11901ba0u:0x119015a0u;
        mem_write32(0x2007e004u,filling);
        check(mem_read32(0x2007e004u)==filling,"receive DMA fixture did not latch");
        for(unsigned i=0;i<64;i++){
            int v=hz>0?(int)(760000000.*sin(6.283185307179586*hz*(64.*ticks+i)/44100.)):0;
            if(hz<0){
                noise^=noise<<13;noise^=noise>>17;noise^=noise<<5;
                v=(int)((noise/2147483648.-1.)*1800000000.*exp(-(64.*b+i)/330.));
            }
            mem_write32(read+24*i,v);mem_write32(read+24*i+8,0x74000000); // unrelated line input always loud
        }
        u32 block[]={36,3,2,64,0x86010000,0x86010100,0,1,++ticks};args(block,9);invoke(stageFn,ARG);
        if(ticks%10==0)display(modeNow,screenNow,shiftOn);
    }
    display(modeNow,screenNow,shiftOn);
}
static void check_pair(unsigned mode,unsigned screen,unsigned shift,unsigned velocity){
    unsigned starts=on,ends=off;
    display(mode,screen,shift);audio_blocks(60,0,0);audio_blocks(150,293.6648,0);audio_blocks(80,0,0);
    check(on==starts+1 && off==ends+1 && lastKey==keys[62-53] && lastVelocity==velocity,
          "expected one D4 down/up pair at keyboard velocity");
}
int main(int argc,char** argv){
    check(argc==3,"expected relocated pack image and card offset");
    emu_log=stderr;mem_init();memset(&cpu->state,0,sizeof(cpu->state));cec.ipend=IVG15_B;
    SYSCFGREG=SYSCFG_CCEN;CYCLES2SHDREG=3;
    FILE* f=fopen(argv[1],"rb");check(f!=NULL,"open pack image");
    fseek(f,0,SEEK_END);long count=ftell(f);rewind(f);
    check(fread(mem_ptr(BASE),1,count,f)==(size_t)count,"read pack image");fclose(f);
    card=BASE+(u32)strtoul(argv[2],NULL,10);frameFn=mem_read32(card+32);inputFn=mem_read32(card+44);
    u32 asks=mem_read32(card+56);stageFn=mem_read32(mem_read32(asks+12+8)+40);
    for(int i=0;i<24;i++)mem_write32(0x8490c9f8u+4*i,keys[i]);
    display(5,43,0);check(inputHash,"stock Inputs ribbon not rendered");
    check(click(55) && owner==card,"ochre did not select the eye");
    display(5,77,0);check(menuHash==inputHash,"input and menu eye differ at the same time");
    check(click(55),"Hum select");display(5,77,0);
    ticks=400;display(5,77,0);check(animated,"static eye");
    quietPaint=1;click(57);display(5,77,0);click(57);display(5,43,0);check(!owner,"could not leave menu");
    check_pair(5,43,0,127);
    { // A performance key the pack observes and passes to stock.
        u32 record[]={keys[3],88,10,3};
        mem_write_buf(ARG+64,record,sizeof(record));
        u32 e[]={40,1,keys[3],0,0,8,0,0,ARG+64,0};args(e,10);
        check(invoke(inputFn,ARG)==2,"reference piano key consumed");
        e[1]=3;e[8]=0;args(e,10);invoke(inputFn,ARG);
    }
    check_pair(0,8,0,88);
    check_pair(3,39,0,88);
    mem_write32(0x08018bd4u,0x08018d2cu);mem_write32(0x08018d2cu,0x8401011cu);mem_write8(0x08018d35u,1);
    mem_write32(0x08018d38u,0x85030000u);mem_write32(0x85030000u,0x8400ec58u);mem_write8(0x84c96230u,1);
    check_pair(7,48,1,88);
    unsigned pairs=on;
    audio_blocks(100,440,1);check(on==pairs && off==pairs,"line input leaked through microphone gate");
    mem_write8(0x84c96230u,0);mem_write32(0x11902e48u,0);display(5,43,0);
    check(click(55),"reopen eye");display(5,77,0);click(55);display(5,77,0);
    {u32 e[]={40,4,0,1024,5,77,0,1,0,1};args(e,10);invoke(inputFn,ARG);}
    display(5,77,0);click(55);display(5,77,0);click(57);display(5,77,0);click(57);display(5,43,0);
    check(!owner,"could not leave Hold settings");
    display(0,8,0);audio_blocks(60,0,0);audio_blocks(150,293.6648,0);audio_blocks(100,0,0);
    check(on==pairs+1 && off==pairs,"native Hum Hold released on silence");
    audio_blocks(150,415.3047,0);audio_blocks(100,0,0);
    check(on==pairs+2 && off==pairs,"native Hum Hold did not accumulate second note");
    audio_blocks(100,-1,0);check(on==pairs+2 && off==pairs+2,"native clap did not release both notes");
    printf("BF707 pack: transparent animated 480x48 ribbon, D4 down/up on Inputs, Synth, Mixer and Shift-Endless, key velocities 127/88, advancing key timestamps, line exclusion, D4/G#4 Hold and clap release. %llu instructions.\n",(unsigned long long)emu_insns);
    return 0;
}
