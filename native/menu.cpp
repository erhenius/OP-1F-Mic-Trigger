#include "menu.hpp"
#include "field_api.hpp"
namespace field {
namespace {
constexpr unsigned bg=OP1F_COLOUR(28,11,27),bar=OP1F_COLOUR(49,17,36),line=OP1F_COLOUR(106,45,77),
    text=OP1F_COLOUR(244,230,224),muted=OP1F_COLOUR(203,148,174),yellow=OP1F_COLOUR(238,255,57),
    green=OP1F_COLOUR(165,253,66),ochre=OP1F_COLOUR(238,155,83),sel=OP1F_COLOUR(61,41,38);
int clamp(int x,int a,int b){return x<a?a:x>b?b:x;}
struct Word {
    char buf[56]{};unsigned len=0;
    void chr(char c){if(len+1<sizeof(buf)){buf[len++]=c;buf[len]=0;}}
    void add(const char* s){while(*s)chr(*s++);}
    void num(int n){
        if(n<0){chr('-');n=-n;}
        if(n>=10)num(n/10);
        chr(char('0'+n%10));
    }
    void note(int n){if(n<0){add("--");return;}add(names[n%12]);num(n/12-1);}
};
void label(void* c,int x,int y,const char* s,unsigned color,int size=1){op1f_paint_text(c,x,y,s,color,size);}
void box(void* c,int x,int y,int w,int h,unsigned col){op1f_paint_box(c,x,y,w,h,col);}
void frame(void* c,int x,int y,int w,int h,unsigned col){box(c,x,y,w,1,col);box(c,x,y+h-1,w,1,col);box(c,x,y,1,h,col);box(c,x+w-1,y,1,h,col);}
const char* modeName(unsigned m){return m==Hum?"HUM":m==Hit?"HIT":"OFF";}
const char* title(Page p){
    switch(p){
    case Page::Modes:return "INPUTS / MIC TRIGGER";case Page::Settings:return "MIC TRIGGER / SETTINGS";
    case Page::HumEdit:return "MIC TRIGGER / HUM";case Page::HitMap:return "HIT / SOUND MAP";
    case Page::Slot:return "HIT / SLOT";case Page::Root:return "SCALE LOCK / ROOT";
    case Page::Scale:return "SCALE LOCK / SCALE";case Page::Teach:return "HIT / SOUND MAP";
    case Page::Clap:return "HUM / RELEASE CLAP";}
    return "";
}
const char* foot(Page p,Lesson l){
    if(p==Page::Teach)return l==HitSound?"Make one distinct sound. Red cancels.":"Play the piano key this sound should trigger.";
    if(p==Page::Clap && l==ClapSound)return "Clap once. Red cancels.";
    if(p==Page::Modes)return "Blue scrolls    Ochre selects a mode    Red exits";
    return "Blue scrolls    Ochre selects    Red goes back";
}
}
int Menu::rows(const Music&) const{
    switch(page){
    case Page::Modes:case Page::HumEdit:return 3;
    case Page::Settings:return 6;
    case Page::HitMap:return 8;
    case Page::Slot:case Page::Clap:return 2;
    case Page::Root:return 12;
    case Page::Scale:return 17;
    case Page::Teach:return 1;
    }return 1;
}
void Menu::open(const Music& m){go(Page::Modes,m.cfg.mode==Hit?1:0);}
bool Menu::act(Action a,int value,Music& m){
    Config c=m.cfg;
    if(a==Action::Bind){if(page==Page::Teach && m.bind(value))go(Page::HitMap,slot);return false;}
    if(a==Action::Back){
        m.cancel();
        switch(page){
        case Page::Modes:return true;
        case Page::Settings:open(m);break;
        case Page::Root:go(Page::Settings,3);break;
        case Page::Scale:go(Page::Settings,4);break;
        case Page::HumEdit:case Page::HitMap:go(Page::Settings,5);break;
        case Page::Slot:case Page::Teach:go(Page::HitMap,slot);break;
        case Page::Clap:go(Page::HumEdit,2);break;
        }return false;
    }
    if(a==Action::Move){if(page!=Page::Teach && m.lesson!=ClapSound)row=clamp(row+value,0,rows(m)-1);return false;}
    if(a==Action::Edit){
        if(page==Page::Settings && (row==1 || row==2)){
            Byte& flag=row==1?c.hold:c.locked;flag=value>0;
        }else if(page==Page::HumEdit && row<2){
            if(row==0)c.lock=Byte(clamp(int(c.lock)+value,0,20));
            else c.transpose=Byte(clamp(int(c.transpose)+value,0,96));
        }else return act(Action::Move,value,m);
        m.configure(c);return false;
    }
    if(page==Page::Modes){
        c.mode=row==0?Hum:row==1?Hit:Off;m.configure(c);
        if(c.mode==Off)return true;
        go(Page::Settings);return false;
    }
    if(page==Page::Settings){
        switch(row){
        case 0:open(m);break;
        case 1:c.hold=!c.hold;m.configure(c);break;
        case 2:c.locked=!c.locked;m.configure(c);break;
        case 3:go(Page::Root,c.root);break;
        case 4:go(Page::Scale,c.scale);break;
        case 5:go(c.mode==Hum?Page::HumEdit:Page::HitMap);break;
        }return false;
    }
    if(page==Page::Root || page==Page::Scale){
        if(page==Page::Root){c.root=Byte(row);go(Page::Settings,3);}
        else{c.scale=Byte(row);go(Page::Settings,4);}
        m.configure(c);return false;
    }
    if(page==Page::HitMap){
        slot=row;
        if(m.trained(slot))go(Page::Slot);else if(m.mic && m.armed){m.learnHit(slot);go(Page::Teach);}
    }else if(page==Page::Slot){
        if(!m.mic || !m.armed)return false;
        if(row==0)m.remap(slot);else m.learnHit(slot);
        go(Page::Teach);
    }else if(page==Page::HumEdit && row==2)go(Page::Clap);
    else if(page==Page::Clap && m.lesson==None){
        if(row==0){if(m.mic && m.armed)m.learnClap();}else{m.factoryClap();go(Page::HumEdit,2);}
    }
    return false;
}
void Menu::sync(const Music& m,unsigned ms){
    if(flashCount!=m.flashes){flashCount=m.flashes;flashAt=ms;sawFlash=true;}
    if(clearCount!=m.clears){clearCount=m.clears;clearAt=ms;sawClear=true;}
    if(page==Page::Teach && m.lesson==None)go(Page::HitMap,slot);
}
void Menu::paint(void* canvas,Eye& eye,const Music& m,unsigned ms,bool full,bool keysReady,bool saved,const char* sourceStatus){
    if(!canvas)return;
    const unsigned age=ms-flashAt;
    unsigned focus=0;
    if(sawFlash && age<410)focus=age<70?96+age*160/70:age<180?256:(410-age)*256/230;
    eye.draw(ms,focus);
    if(full){
        box(canvas,0,0,480,224,bg);
        box(canvas,0,0,480,Eye::H,0);
    }
    op1f_paint_block(canvas,0,0,Eye::W,Eye::H,eye.ribbon,Eye::W,Eye::Clear);
    if(!full){
        label(canvas,8,4,"MIC TRIGGER",text);
        label(canvas,8,39,m.cfg.mode==Hum?"OCHRE > HUM":m.cfg.mode==Hit?"OCHRE > HIT":"OCHRE > OPEN",ochre);
        return;
    }
    box(canvas,0,48,480,23,bar);box(canvas,0,70,480,1,line);
    label(canvas,9,52,title(page),text,2);
    label(canvas,450,5,modeName(m.cfg.mode),m.cfg.mode==Off?muted:green);
    const char* status=!keysReady?"KEYBOARD UNAVAILABLE":!m.mic?sourceStatus:m.cfg.mode==Off?"STANDBY":
        !m.armed?"INPUT PAUSED":m.lesson==HitSound?"MAKE THE SOUND":m.lesson==HitKey||m.lesson==RemapKey?"PLAY A KEY":
        m.lesson==ClapSound?"CLAP ONCE":sawClear && ms-clearAt<700?"CLAP / RELEASED":m.step?"ENDLESS / SHIFT":
        focus?"NOTE ON":m.held() && m.cfg.hold?"HOLD":"LISTENING";
    label(canvas,322,50,status,focus?green:muted);
    Word notes;
    if(!m.mic)notes.add("MIC PAUSED");
    else if(m.cfg.hold && m.held() && !m.step){
        unsigned shown=0;for(int k=0;k<24;++k)if(m.isHeld(k)){if(shown++==3){notes.add(" +");break;}if(shown>1)notes.chr(' ');notes.note(m.first+k);}
    }else if(m.played>=0){notes.note(m.heard);notes.add(" > ");notes.note(m.played);}
    else notes.add(m.cfg.mode==Off?"OFF":sawClear && ms-clearAt<700?"NONE HELD":"--");
    label(canvas,322,61,notes.buf,green);
    box(canvas,434,62,37,3,line);box(canvas,434,62,clamp(int(m.meter)*37/15000,0,37),3,focus?yellow:green);
    int n=rows(m);int first=clamp(row-3,0,n>7?n-7:0),visible=n>7?7:n;
    int rh=visible==7?18:visible==6?21:25;
    for(int j=0;j<visible;++j){
        int i=first+j,y=74+j*rh;bool on=i==row;Word l,r;
        switch(page){
        case Page::Modes:l.add(i==0?"Hum":i==1?"Hit":"Off");if((i==0&&m.cfg.mode==Hum)||(i==1&&m.cfg.mode==Hit)||(i==2&&m.cfg.mode==Off))r.add("ACTIVE");break;
        case Page::Settings:{
            const char* const f[]={"Mode","Hold","Scale lock","Root","Scale",m.cfg.mode==Hum?"Hum settings":"Hit sound map"};
            l.add(f[i]);
            if(!i)r.add(modeName(m.cfg.mode));else if(i==1||i==2)r.add((i==1?m.cfg.hold:m.cfg.locked)?"On":"Off");
            else if(i==3)r.add(names[m.cfg.root]);else if(i==4)r.add(scales[m.cfg.scale].name);else r.chr('>');
            break;}
        case Page::Root:l.add(names[i]);if(i==m.cfg.root)r.add("SET");break;
        case Page::Scale:l.add(scales[i].name);if(i==m.cfg.scale)r.chr('*');break;
        case Page::HumEdit:l.add(i==0?"Pitch lock":i==1?"Transpose":"Release clap");
            if(!i){r.num(m.cfg.lock*5);r.chr('%');}else if(i==1){r.num(int(m.cfg.transpose)-48);r.add(" st");}else r.add(m.customClap()?"Learned":"Factory");break;
        case Page::HitMap:l.add("Slot ");l.num(i+1);if(m.trained(i))r.note(m.cfg.keys[i]);else r.add("Empty");break;
        case Page::Slot:l.add(i?"Relearn sound":"Assigned key");if(!i)r.note(m.cfg.keys[slot]);break;
        case Page::Teach:l.add(m.lesson==HitSound?"Make the sound":"Press a piano key");r.chr('#');r.num(slot+1);break;
        case Page::Clap:l.add(i?"Use factory clap":m.lesson==ClapSound?"Clap once":"Teach my clap");break;
        }
        if(on){box(canvas,4,y,472,rh-2,sel);frame(canvas,4,y,472,rh-2,yellow);label(canvas,9,y+(rh-7)/2,">",yellow);}
        else box(canvas,8,y+rh-3,464,1,line);
        int valueSize=l.len*12u+r.len*12u+12u>445u?1:2;
        const int right=468-int(r.len)*6*valueSize;
        int labelSize=l.len*12u<=unsigned(right-25)?2:1;
        label(canvas,20,y+(rh-7*labelSize)/2,l.buf,on?yellow:text,labelSize);
        label(canvas,right,y+(rh-7*valueSize)/2,r.buf,on?yellow:muted,valueSize);
    }
    box(canvas,0,202,480,22,bar);box(canvas,0,202,480,1,line);
    const char* help=!saved?"Settings could not be saved":
        page==Page::HumEdit && row<2?"Turn ochre to adjust    Blue scrolls    Red goes back":foot(page,m.lesson);
    label(canvas,9,210,help,text);
}
}
