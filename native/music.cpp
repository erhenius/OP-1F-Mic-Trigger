#include "music.hpp"
namespace field {
const char* const names[12]={"C","C#","D","D#","E","F","F#","G","G#","A","Bb","B"};
#define D(n) (1u<<(n))
const Scale scales[17]={
    {"Major",0xab5},{"Natural Minor",0x5ad},{"Dorian",0x6ad},{"Phrygian",0x5ab},
    {"Lydian",0xad5},{"Mixolydian",0x6b5},{"Locrian",0x56b},
    {"Major Pentatonic",0x295},{"Minor Pentatonic",0x4a9},{"Minor Blues",0x4e9},
    {"Harmonic Minor",0x9ad},{"Melodic Minor (asc.)",0xaad},
    {"Phrygian Dominant",D(0)|D(1)|D(4)|D(5)|D(7)|D(8)|D(10)},
    {"Double Harmonic Major",D(0)|D(1)|D(4)|D(5)|D(7)|D(8)|D(11)},
    {"Hungarian Minor",D(0)|D(2)|D(3)|D(6)|D(7)|D(8)|D(11)},
    {"Whole Tone",0x555},{"Diminished Half-Whole",0x6db}};
#undef D
int snap(int pitch,int root,int scale) {
    for(int distance=0;distance<12;++distance){
        int up=pitch+distance,down=pitch-distance;
        if(up<128 && (scales[scale].mask & (1u<<((up+12-root)%12))))return up;
        if(down>=0 && (scales[scale].mask & (1u<<((down+12-root)%12))))return down;
    }
    return pitch;
}
int keyboardIndex(int pitch,int first){
    int i=pitch-first;
    while(i<0)i+=12;
    while(i>23)i-=12;
    return i;
}
namespace {
unsigned word(const Byte* p){return p[0]|unsigned(p[1])<<8|unsigned(p[2])<<16|unsigned(p[3])<<24;}
void word(Byte* p,unsigned v){for(int i=0;i<4;++i)p[i]=Byte(v>>(8*i));}
unsigned sum(const Saved& s){
    unsigned hash=2166136261u;
    const Byte* bytes=reinterpret_cast<const Byte*>(&s);
    for(unsigned i=0;i<__builtin_offsetof(Saved,checksum);++i)hash=(hash^bytes[i])*16777619u;
    return hash;
}
int absolute(int a){return a<0?-a:a;}
}
Music::Music(NotePort sink):out_(sink),engine_(event,this),claps_(clapEvent,this){
    engine_.activate(0);claps_.activate(0);
    mic_triggers::Settings settings;settings.mode=mic_triggers::Mode::hum;
    engine_.configure(0,settings);
}
void Music::release(unsigned source){
    if(!sources_[source])return;
    int k=sources_[source]-1;
    sources_[source]=0;
    if(--owners_[k]==0)out_.key(out_.context,k,0);
}
void Music::clear(){for(unsigned i=0;i<32;++i)release(i);}
void Music::resetDetectors(){
    engine_.input_lost();claps_.input_lost();clapCooldown_=noiseSamples_=crossings_=rough_=energy_=0;
    previous_=clapSum_=0;clapIgnore_=0;clapEnvelope_={};clapEvent_=learnedClap_=waitForAttack_=false;quietTail_=0;meter=0;
}
void Music::discontinuity(){cancel();clear();resetDetectors();heard=played=-1;}
void Music::environment(bool internal,bool playable,bool entering,int firstNote){
    if(internal!=mic || playable!=armed || entering!=step || firstNote!=first){
        discontinuity();
        if(!internal || !playable)cancel();
    }
    first=firstNote;mic=internal;armed=playable;step=entering;
}
void Music::configure(Config next){
    if(next.mode!=cfg.mode || next.hold!=cfg.hold || next.locked!=cfg.locked ||
       next.root!=cfg.root || next.scale!=cfg.scale || next.transpose!=cfg.transpose){
        cancel();discontinuity();
    }
    cfg=next;
    mic_triggers::Settings s;
    s.mode=cfg.mode==Hit?mic_triggers::Mode::hit:mic_triggers::Mode::hum;
    s.transpose=int(cfg.transpose)-48;s.pitch_lock=cfg.lock;
    engine_.configure(0,s);++revision;
}
void Music::trigger(unsigned source,int pitch,int vel){
    heard=pitch;
    const int quant=cfg.locked?snap(pitch,cfg.root,cfg.scale):pitch;
    const int k=keyboardIndex(quant,first);played=first+k;
    if(cfg.mode==Hum && cfg.hold && !step)source=8+unsigned(k);
    if(cfg.mode==Hit && cfg.hold && !step && sources_[source]){release(source);return;}
    if(sources_[source]==k+1)return;
    release(source);
    if(!owners_[k]++){out_.key(out_.context,k,vel);++flashes;}
    sources_[source]=Byte(k+1);
}
unsigned Music::held() const{unsigned n=0;for(auto count:owners_)if(count)++n;return n;}
void Music::event(void* ctx,const Event& e){
    Music& m=*static_cast<Music*>(ctx);
    if(e.type==Type::learned && m.lesson==HitSound){m.lesson=HitKey;return;}
    if(m.lesson!=None || m.cfg.mode==Off || !m.mic || !m.armed)return;
    if(e.type!=Type::note_on && e.type!=Type::note_off)return;
    unsigned src=8;int pitch=e.key;
    if(m.cfg.mode==Hit){
        if(e.key<16 || e.key>=24)return;
        src=unsigned(e.key-16);pitch=m.cfg.keys[src];
    }
    if(e.type==Type::note_off){if(!m.cfg.hold || m.step)m.release(src);}
    else m.trigger(src,pitch,e.velocity);
}
void Music::clapEvent(void* ctx,const Event& e){
    Music& m=*static_cast<Music*>(ctx);
    if(e.type==Type::learned)m.learnedClap_=true;
    if(e.type==Type::note_on)m.clapEvent_=true;
}
bool Music::factoryHit(const int* pcm){
    // A handclap can be bright or hollow. Check a short attack for a repeating
    // waveform so a pitched whistle at the same brightness cannot clear a chord.
    for(int i=0;i<64;++i){
        int l=pcm[2*i]>>16,r=pcm[2*i+1]>>16;
        int v=absolute(l)>absolute(r)?l:r;
        unsigned level=unsigned(absolute(v));
        bool attack=clapEnvelope_.push(level,1100);
        if(!noiseSamples_ && !attack){previous_=v;continue;}
        energy_+=level;rough_+=unsigned(absolute(v-previous_));
        if((v<0)!=(previous_<0))++crossings_;
        previous_=v;clapSum_+=v;
        if((noiseSamples_&3)==3){clapWave_[noiseSamples_/4]=short(clapSum_/4);clapSum_=0;}
        if(++noiseSamples_!=640)continue;
        bool clap=energy_>240000 && crossings_>=17 && rough_>energy_/9;
        noiseSamples_=energy_=rough_=crossings_=0;
        if(!clap)continue;
        for(int lag=3;lag<=76;++lag){
            unsigned difference=0,magnitude=0;
            for(int j=14;j<78;++j){
                int a=clapWave_[j],b=clapWave_[j+lag];
                difference+=unsigned(absolute(a-b));magnitude+=unsigned(absolute(a)+absolute(b));
            }
            if(magnitude && difference*100u<magnitude*24u){clap=false;break;}
        }
        if(clap)return true;
    }
    return false;
}
void Music::block(const int* pcm){
    if(!mic || !armed || cfg.mode==Off)return;
    unsigned peak=0;
    for(int i=0;i<128;++i){unsigned v=unsigned(absolute(pcm[i]>>16));if(v>peak)peak=v;}
    meter=peak>meter?peak:meter-meter/16;
    if(lesson==ClapSound || (cfg.mode==Hum && cfg.hold && !step)){
        if(lesson==ClapSound || customClap())claps_.process(pcm);
        else if(!clapCooldown_ && !clapIgnore_ && factoryHit(pcm))clapEvent_=true;
        if(clapIgnore_)--clapIgnore_;
        if(learnedClap_){learnedClap_=false;if(claps_.bind(60)){lesson=None;++revision;clapCooldown_=70;}}
        if(clapEvent_){
            clapEvent_=false;clear();heard=played=-1;engine_.input_lost();clapCooldown_=55;waitForAttack_=true;quietTail_=0;++clears;
        }
        if(waitForAttack_){
            // A reverberant tail can ring at a stable pitch. Resume on the next
            // attack following a short quiet gap, never in the middle of that tail.
            if(peak<480){if(quietTail_<12)++quietTail_;}
            else if(quietTail_<12)quietTail_=0;
            if(clapCooldown_)--clapCooldown_;
            if(clapCooldown_ || quietTail_<12 || peak<720)return;
            waitForAttack_=false;
        }else if(clapCooldown_){--clapCooldown_;return;}
        if(lesson==ClapSound)return;
    }
    engine_.process(pcm);
}
bool Music::trained(unsigned i) const{return i<8 && engine_.destination(0)->bindings[i].set;}
bool Music::customClap() const{return claps_.destination(0)->bindings[0].set;}
void Music::click(){
    engine_.suppress_control_click();claps_.suppress_control_click();
    clapIgnore_=32;noiseSamples_=crossings_=rough_=energy_=0;clapSum_=previous_=0;clapEnvelope_={};
}
void Music::learnHit(unsigned i){cancel();clear();if(i<8 && engine_.learn(i)){slot=i;lesson=HitSound;click();}}
void Music::learnClap(){cancel();clear();if(claps_.learn(0)){lesson=ClapSound;click();}}
void Music::remap(unsigned i){cancel();clear();if(trained(i)){slot=i;lesson=RemapKey;}}
bool Music::bind(int note){
    if(note<0 || note>127 || (lesson!=RemapKey && (lesson!=HitKey || !engine_.bind(16+slot))))return false;
    cfg.keys[slot]=Byte(note);lesson=None;click();++revision;return true;
}
void Music::cancel(){engine_.cancel_learn();claps_.cancel_learn();lesson=None;}
void Music::factoryClap(){cancel();claps_.clear_project();claps_.activate(0);++revision;}
void Music::save(Saved& out,unsigned gen) const{
    out=Saved{};out.tag[0]='M';out.tag[1]='T';out.tag[2]='F';out.tag[3]=1;word(out.generation,gen);
    out.cfg=cfg;out.musicBytes=Byte(engine_.save_settings(out.music,sizeof(out.music)));
    out.clapBytes=Byte(claps_.save_settings(out.clap,sizeof(out.clap)));word(out.checksum,sum(out));
}
unsigned Music::generation(const Saved& s){return word(s.generation);}
bool Music::valid(const Saved& s){
    const Config& c=s.cfg;
    if(s.tag[0]!='M'||s.tag[1]!='T'||s.tag[2]!='F'||s.tag[3]!=1||sum(s)!=word(s.checksum)||
       c.mode>Hit||c.hold>1||c.locked>1||c.root>=12||c.scale>=17||c.lock>20||c.transpose>96||
       s.musicBytes>sizeof(s.music)||s.clapBytes>sizeof(s.clap))return false;
    for(auto k:c.keys)if(k>127)return false;
    return true;
}
bool Music::restore(const Saved& s){
    if(!valid(s))return false;
    if(!engine_.load_settings(s.music,s.musicBytes)||!claps_.load_settings(s.clap,s.clapBytes))return false;
    configure(s.cfg);return true;
}
}
