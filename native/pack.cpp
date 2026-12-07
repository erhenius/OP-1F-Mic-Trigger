#include "field_api.hpp"
#include "device.hpp"
#include "menu.hpp"
#ifdef FIELD_HOST
#include <new>
#else
inline void* operator new(__SIZE_TYPE__,void* address) noexcept{return address;}
#endif
extern "C" const Op1fCard op1f_card_mictrig OP1F_NAMED("op1f_card_mictrig");
namespace field {
namespace {
const Op1fCard* const card=&op1f_card_mictrig;
constexpr unsigned inputScreen=43,ochreClick=55,redClick=57;
struct Critical {
    unsigned previous;
    Critical():previous(op1f_mask()){}
    ~Critical(){op1f_unmask(previous);}
};
inline void publish(){__asm__ volatile("":::"memory");}
struct Keyboard {
    Byte raw[24]{},index[54]{},physical[24]{},ours[24]{},downEcho[24]{},upEcho[24]{};
    unsigned deadline[24]{},now=0,referenceVelocity=127;
    bool valid=false,playable=false;
    void init(){
        for(unsigned i=0;i<24;++i){
            unsigned id=device::rawKey(i);
            if(id<13 || id>=54 || id==38 || index[id])return;
            raw[i]=Byte(id);index[id]=Byte(i+1);
        }valid=true;
    }
    void send(int k,int v,bool hum){
        {
            Critical lock;
            if(!valid || (v && (!playable || physical[k])))return;
            if(v){
                if(hum)v=int(referenceVelocity);
                ours[k]=1;++downEcho[k];
            }
            else{if(!ours[k])return;ours[k]=0;if(physical[k])return;++upEcho[k];}
            deadline[k]=now+1000;
        }
        device::post(raw[k],unsigned(v));
    }
    int observe(const Op1fInput& e,bool down,bool& own){
        if(!valid || e.key>=54 || !index[e.key])return -1;
        int k=index[e.key]-1;
        Critical lock;
        if(int(now-deadline[k])>0)downEcho[k]=upEcho[k]=0;
        Byte& echo=down?downEcho[k]:upEcho[k];
        if(echo){--echo;own=true;return k;}
        physical[k]=down;
        if(down){
            ours[k]=0; // A musician playing this key takes over its release.
            if(e.record && e.record[0]==e.key && e.record[1]>=1 && e.record[1]<=127)
                referenceVelocity=e.record[1];
        }
        return k;
    }
};
struct InputBlock {int pcm[128];unsigned epoch,shift;};
struct Command {Action action;int value;};
struct State {
    Keyboard keyboard;
    Music music;
    Menu menu;
    Eye eye;
    InputBlock blocks[64];
    Command controls[24];
    unsigned commandIn=0,commandOut=0;
    volatile unsigned written=0,readAt=0,epoch=0,overruns=0,listening=0;
    bool routed=false;
    unsigned seenEpoch=0,seenOverruns=0;
    volatile unsigned bindEnabled=0,tile=0,openMode=0;
    bool oursBefore=false,diskRead=false,saveOK=true;
    unsigned seenEdit=0,changedAt=0,storedEdit=0,serial=0,lastAttempt=0;
    unsigned target=~0u;
    int blueRemainder=0,ochreRemainder=0;
    static void sendKey(void* p,int k,int v){
        State& s=*static_cast<State*>(p);
        s.keyboard.send(k,v,s.music.cfg.mode==Hum);
    }
    State():music(NotePort{this,sendKey}){keyboard.init();}
    void push(Action action,int value){
        Critical lock;
        if(commandIn-commandOut<24){controls[commandIn%24]={action,value};++commandIn;}
    }
    bool pop(Command& c){
        Critical lock;
        if(commandOut==commandIn)return false;
        c=controls[commandOut++%24];return true;
    }
    void discard(){Critical lock;readAt=written;seenEpoch=epoch;seenOverruns=overruns;}
    void load(){
        Saved a{},b{};
        bool haveA=op1f_read(card,0,"state0.bin",&a,sizeof(a))==int(sizeof(a))&&Music::valid(a);
        bool haveB=op1f_read(card,0,"state1.bin",&b,sizeof(b))==int(sizeof(b))&&Music::valid(b);
        const Saved* first=nullptr;const Saved* second=nullptr;
        if(haveA && (!haveB || int(Music::generation(a)-Music::generation(b))>0)){first=&a;second=haveB?&b:nullptr;}
        else if(haveB){first=&b;second=haveA?&a:nullptr;}
        if(first && music.restore(*first))serial=Music::generation(*first);
        else if(second && music.restore(*second))serial=Music::generation(*second);
        storedEdit=seenEdit=music.revision;diskRead=true;
    }
    void save(const Op1fFrame& f){
        if(!diskRead || f.disk)return;
        if(seenEdit!=music.revision){seenEdit=music.revision;changedAt=f.ms;}
        if(storedEdit==seenEdit || (!f.popup && f.ms-changedAt<600) ||
            (!saveOK && f.ms-lastAttempt<1500))return;
        Saved s{};music.save(s,serial+1);lastAttempt=f.ms;
        const char* file=(serial+1)&1?"state1.bin":"state0.bin";
        saveOK=op1f_write(card,0,file,&s,sizeof(s))==int(sizeof(s));
        if(saveOK){++serial;storedEdit=seenEdit;}
    }
    void turn(bool edit,int delta){
        int& residual=edit?ochreRemainder:blueRemainder;
        residual+=delta;int steps=residual/1024;residual-=steps*1024;
        if(steps)push(edit?Action::Edit:Action::Move,steps);
    }
    void display(const Op1fFrame& f){
        keyboard.now=f.ms;
        if(!diskRead && !f.disk)load();
        bool mine=f.page==card;
        if(oursBefore && !mine){music.cancel();bindEnabled=0;}
        oursBefore=mine;
        if(openMode){menu.open(music);openMode=0;}
        tile=f.screen==inputScreen && !f.page && !f.popup && !f.disk;
        const bool available=device::internal();
        // A hosted instrument can own the display while the piano still plays it.
        const bool instrumentView=f.mode<=1 || f.mode==7;
        const bool stockLiveView=!f.page && (f.mode==2 || f.mode==3 || tile);
        const bool can=keyboard.valid && !f.disk && !f.popup &&
            (instrumentView || stockLiveView || mine) && op1f_stage(card,1);
        keyboard.playable=can;
        bool atEndless=can && !mine && f.mode==7 && device::endless();
        bool entry=atEndless && f.shift;
        int base=device::firstNote();unsigned inst=device::instrument();
        if(inst!=target || available!=music.mic || can!=music.armed || entry!=music.step ||
           base!=music.first || epoch!=seenEpoch || overruns!=seenOverruns){
            discard();music.discontinuity();target=inst;
        }
        music.environment(available,can,entry,base);
        Command c;
        while(pop(c)){
            if(!mine)continue;
            if(c.action==Action::Enter || c.action==Action::Bind || c.action==Action::Back){
                discard();music.click();
            }
            if(menu.act(c.action,c.value,music)){
                music.cancel();bindEnabled=0;op1f_page_close(card);break;
            }
        }
        listening=music.cfg.mode!=Off && can && available;
        unsigned limit=written;
        while(readAt!=limit){
            InputBlock& block=blocks[readAt%64];publish();
            if(listening && block.epoch==seenEpoch && (!atEndless || bool(block.shift)==entry) && device::internal())
                music.block(block.pcm);
            publish();++readAt;
        }
        menu.sync(music,f.ms);
        bindEnabled=mine && (music.lesson==HitKey || music.lesson==RemapKey);
        save(f);
        if(f.canvas && (mine || tile))menu.paint(f.canvas,eye,music,f.ms,mine,keyboard.valid,saveOK,device::sourceStatus());
    }
};
static_assert(sizeof(State)<=131072,"declared pack memory must fit the state");
State* volatile state;
}
}
using namespace field;
extern "C" void mt_process(const Op1fBlock* b) OP1F_NAMED("mt_process");
extern "C" void mt_process(const Op1fBlock* b){
    State* s=state;if(!s || !b || b->frames!=64)return;
    const volatile int* src=nullptr;
    if(s->listening && device::internal())src=device::received();
    bool live=src!=nullptr;
    if(s->routed!=live){s->routed=live;++s->epoch;}
    if(!live)return;
    unsigned w=s->written;
    if(w-s->readAt>=64){++s->overruns;return;}
    InputBlock& block=s->blocks[w%64];
    // Both microphone slots of the completed receive buffer. Line, RF, USB,
    // output mix and the buffer the DMA is filling are never read as microphone audio.
    for(unsigned i=0;i<64;++i){block.pcm[2*i]=src[6*i];block.pcm[2*i+1]=src[6*i+1];}
    block.epoch=s->epoch;block.shift=device::shift();publish();s->written=w+1;
}
extern "C" int mt_input(const Op1fInput* e) OP1F_NAMED("mt_input");
extern "C" int mt_input(const Op1fInput* e){
    State* s=state;if(!s || !e || e->bytes<sizeof(*e))return 0;
    bool down=e->what==OP1F_DOWN || e->what==OP1F_DOWN_SHIFT;
    bool own=false;
    if(down || e->what==OP1F_UP){
        int piano=s->keyboard.observe(*e,down,own);
        if(piano>=0){
            if(!own && down && e->mine && s->bindEnabled){
                s->bindEnabled=0;s->push(Action::Bind,device::firstNote()+piano);return 1;
            }
            return down?OP1F_SEEN:0;
        }
    }
    if(!e->mine){
        if(s->tile && e->screen==inputScreen && down && e->key==ochreClick){
            if(op1f_page_show(card,nullptr,0)){s->openMode=1;return 1;}
        }
        return 0;
    }
    if(e->what==OP1F_TURN && e->key<2){s->turn(e->key==1,e->turn);return 1;}
    if(down && (e->key==ochreClick || e->key==redClick)){
        s->push(e->key==ochreClick?Action::Enter:Action::Back,0);return 1;
    }
    return 0;
}
extern "C" void mt_frame(const Op1fFrame* f) OP1F_NAMED("mt_frame");
extern "C" void mt_frame(const Op1fFrame* f){
    if(!f || f->bytes<sizeof(*f))return;
    if(!state){
        void* mem=op1f_memory(card,0);
        if(!mem)return;
        State* ready=new(mem) State;publish();state=ready;
    }
    state->display(*f);
}
