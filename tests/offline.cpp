#include "../native/menu.hpp"
#include "host_api.hpp"
#include "hum_syllable.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>
using namespace field;
namespace host {
constexpr double tau=6.283185307179586;
constexpr int width=480,height=224;
const unsigned keys[24]={13,40,14,41,15,16,42,17,44,18,45,19,20,46,21,47,22,23,48,24,49,25,50,26}; // Deliberately noncontiguous test device.
alignas(32) unsigned char memory[131072]{};
struct Event {unsigned raw;int value,note;bool step;int at;};
std::vector<Event> events;
std::vector<int> steps;
std::set<int> sounding;
std::map<std::string,std::vector<unsigned char>> files;
std::set<std::string> strings;
std::array<unsigned short,width*height> pixels;
int input[384]{},mixL[64]{},mixR[64]{};
int octave=0,source=0,mode=5,screen=43,tick=0,frames=0;
const Op1fCard otherPage={2};
bool hosted=false,popup=false,disk=false;
bool heldShift=false,seq=true,stageOn=true,cardUp=false,useQueue=false,suppressDisk=false,previewing=false;
std::vector<std::pair<unsigned,unsigned>> pending;
unsigned first=53;
double phase=0;unsigned noise=37;
void require(bool b,const char* why){if(!b)throw std::runtime_error(why);}
int key(unsigned what,unsigned id,int turn=0,unsigned velocity=96){
    unsigned rec[]={id,velocity,123,101};
    Op1fInput e{sizeof(e),what,id,turn,unsigned(mode),cardUp?77u:unsigned(screen),heldShift,cardUp,what==OP1F_UP||what==OP1F_TURN?nullptr:rec,id>=54||what==OP1F_TURN};
    return mt_input(&e);
}
void deliver(unsigned raw,unsigned v){
    if(key(v?(heldShift?OP1F_DOWN_SHIFT:OP1F_DOWN):OP1F_UP,raw,0,v)==1)return;
    auto i=std::find(keys,keys+24,raw)-keys;require(i<24,"an encoder or non-piano key was posted");
    int n=int(first+i);events.push_back({raw,int(v),n,heldShift && seq && mode==7,tick});
    if(v){sounding.insert(n);if(heldShift && seq && mode==7)steps.push_back(n);}else sounding.erase(n);
}
void flush(){auto list=pending;pending.clear();for(auto p:list)deliver(p.first,p.second);}
void display(){
    strings.clear();pixels.fill(OP1F_COLOUR(28,11,27));
    Op1fFrame f{sizeof(f),unsigned(++frames),unsigned(tick*64ull*1000/44100),unsigned(mode),cardUp?77u:unsigned(screen),heldShift,popup,cardUp?&op1f_card_mictrig:hosted?&otherPage:nullptr,disk,pixels.data()};
    if(previewing && !cardUp && screen==43){
        // Presentation matte around the actual pack tile. No stock artwork is reproduced.
        op1f_paint_text(pixels.data(),12,82,"INPUTS",OP1F_COLOUR(241,225,222),2);
    }
    mt_frame(&f);flush();
}
void click(int id=55){key(OP1F_DOWN,id);key(OP1F_UP,id);display();}
void move(int d){if(d)key(OP1F_TURN,0,d*1024);display();}
void edit(int d){if(d)key(OP1F_TURN,1,d*1024);display();}
void back(){click(57);}
void goInput(){mode=5;screen=43;display();click();require(cardUp,"ochre did not open eye");}
void drumImpl(int pos,double& value,int shape){
    value=(shape==1 ? .55*std::exp(-pos/360.)*std::cos(pos*tau*4100./44100.):
                      .6*std::exp(-pos/225.)*std::cos(pos*tau*190./44100.));
}
struct Output {
    std::ofstream video,audio;
    bool running=false;
    double voices[128]{},env[128]{};
    unsigned videoN=0,framesOut=0;
    void start(const char* root){
        std::string r=root;
        video.open(r+"/frames.rgb",std::ios::binary);audio.open(r+"/sound.s16",std::ios::binary);
        require(video.good()&&audio.good(),"preview output folder missing");
        running=true;
    }
    void pcm(){
        if(!running)return;
        short samples[64];
        for(int i=0;i<64;++i){
            double mix=0;
            for(int n=0;n<128;++n){
                bool on=sounding.count(n)!=0;
                if(!on && env[n]<.0001)continue;
                env[n]+=(double(on)-env[n])*(on?.009:.0018);
                voices[n]+=tau*440.*std::exp2((n-69.)/12)/44100.;
                mix+=env[n]*(std::sin(voices[n])+.2*std::sin(voices[n]*2));
            }
            samples[i]=short(std::clamp(mix*.16,-.95,.95)*32767);
        }
        audio.write(reinterpret_cast<char*>(samples),sizeof(samples));framesOut+=64;
        while(framesOut*24ull>videoN*44100ull){
            std::vector<char> rgb;rgb.reserve(width*height*3);
            for(unsigned p:pixels){unsigned r=p>>11,g=(p>>5)&63,b=p&31;rgb.push_back(char((r<<3)|(r>>2)));rgb.push_back(char((g<<2)|(g>>4)));rgb.push_back(char((b<<3)|(b>>2)));}
            video.write(rgb.data(),rgb.size());++videoN;
        }
    }
} out;
std::vector<short> recording;
enum Signal{Quiet,Tone,Clap,Kick,Snap,Syllable,Recording};
void audio(unsigned blocks,Signal kind=Quiet,double hz=0,int wire=0,double gain=1.0){
    for(unsigned b=0;b<blocks;++b){
        for(int i=0;i<64;++i){
            unsigned j=b*64+i;double v=0;
            if(kind==Tone){phase+=tau*hz/44100.;v=.4*gain*std::sin(phase);}
            if(kind==Clap){noise^=noise<<13;noise^=noise>>17;noise^=noise<<5;v=.8*(double(noise)/2147483648.-1)*std::exp(-int(j)/330.);}
            if(kind==Recording && j<recording.size())v=recording[j]/32768.;
            if(kind==Syllable)v=hum_fixture::syllable(j,10000,hz,true)*.6;
            if(kind==Kick || kind==Snap)drumImpl(int(j),v,kind==Snap);
            std::fill(input+6*i,input+6*i+6,0);
            input[6*i+wire]=int(v*2147483647);
            mixL[i]=0x68765432;mixR[i]=-int(0x456789ab);
        }
        Op1fBlock block{sizeof(block),3,2,64,mixL,mixR,0,1,unsigned(tick)};
        mt_process(&block);
        for(int i=0;i<64;i++)require(mixL[i]==0x68765432 && mixR[i]==-int(0x456789ab),"audio stage modified mix");
        ++tick;if(tick%10==0)display();out.pcm();
    }display();
}
void selectMode(int index){goInput();move(-3);move(index);click();}
void closeSettings(){back();back();require(!cardUp,"did not return to instrument");}
std::vector<int> attacks(){std::vector<int> n;for(auto e:events)if(e.value)n.push_back(e.note);return n;}
void resetLog(){events.clear();steps.clear();}
}
using namespace host;
extern "C" const Op1fCard op1f_card_mictrig={1};
extern "C" unsigned op1f_mask(){return 0;}
extern "C" void op1f_unmask(unsigned){}
extern "C" void* op1f_memory(const Op1fCard*,unsigned n){return n==0?memory:nullptr;}
extern "C" int op1f_stage(const Op1fCard*,unsigned n){return n==1 && stageOn;}
extern "C" int op1f_page_show(const Op1fCard*,void*,unsigned){cardUp=true;return 1;}
extern "C" void op1f_page_close(const Op1fCard*){cardUp=false;}
extern "C" int op1f_read(const Op1fCard*,unsigned,const char* p,void* data,unsigned n){
    auto it=files.find(p);if(it==files.end() || it->second.size()>n)return -1;
    std::memcpy(data,it->second.data(),it->second.size());return int(it->second.size());
}
extern "C" int op1f_write(const Op1fCard*,unsigned,const char* p,const void* data,unsigned n){
    if(suppressDisk)return -1;
    auto bytes=static_cast<const unsigned char*>(data);files[p]={bytes,bytes+n};return int(n);
}
extern "C" void op1f_paint_box(void*,int x,int y,int w,int h,unsigned c){
    for(int j=std::max(0,y);j<std::min(height,y+h);++j)
        for(int i=std::max(0,x);i<std::min(width,x+w);++i)pixels[j*width+i]=c;
}
extern "C" void op1f_paint_block(void*,int x,int y,int w,int h,const unsigned short* p,int st,int key){
    require(x>=0&&y>=0&&x+w<=width&&y+h<=height,"eye crossed display");
    for(int j=0;j<h;++j)for(int i=0;i<w;++i)
        if(p[j*st+i]!=key)pixels[(y+j)*width+x+i]=p[j*st+i];
}
extern "C" int op1f_paint_text(void* c,int x,int y,const char* s,unsigned color,int size){
    static const unsigned char font[95][7]={
#include "font.inc"
    };
    strings.insert(s);int start=x;
    for(;*s;++s,x+=6*size){
        int ch=*s;auto& row=font[(ch>=32&&ch<=126?ch:63)-32];
        for(int j=0;j<7;++j)for(int i=0;i<5;++i)if(row[j]&(16>>i))op1f_paint_box(c,x+i*size,y+j*size,size,size,color);
    }return x-start;
}
namespace field { namespace device {
bool internal(){return host::source==0;}
const char* sourceStatus(){return host::source==1?"LINE IN SELECTED":"SELECT INTERNAL MIC";}
const volatile int* received(){return host::input;}
unsigned rawKey(unsigned i){return host::keys[i];}
int firstNote(){return host::first=53+12*host::octave;}
unsigned instrument(){return 0;}
bool endless(){return host::seq;}
bool shift(){return host::heldShift;}
void post(unsigned raw,unsigned v){if(host::useQueue)host::pending.emplace_back(raw,v);else host::deliver(raw,v);}
}}
namespace {
void requireAttacks(std::initializer_list<int> want,const char* why){
    auto result=attacks();
    if(result!=std::vector<int>(want)){
        std::cerr<<why<<" received";for(int n:result)std::cerr<<" "<<n;std::cerr<<"\n";
        throw std::runtime_error(why);
    }
}
void scaleAndRouting(){
    int degrees[][12]={{0,2,4,5,7,9,11,-1},{0,2,3,5,7,8,10,-1},{0,2,3,5,7,9,10,-1},{0,1,3,5,7,8,10,-1},
        {0,2,4,6,7,9,11,-1},{0,2,4,5,7,9,10,-1},{0,1,3,5,6,8,10,-1},{0,2,4,7,9,-1},{0,3,5,7,10,-1},
        {0,3,5,6,7,10,-1},{0,2,3,5,7,8,11,-1},{0,2,3,5,7,9,11,-1},{0,1,4,5,7,8,10,-1},
        {0,1,4,5,7,8,11,-1},{0,2,3,6,7,8,11,-1},{0,2,4,6,8,10,-1},{0,1,3,4,6,7,9,10,-1}};
    for(int s=0;s<17;++s){
        unsigned mask=0;for(int d:degrees[s]){if(d==-1)break;mask|=1u<<d;}
        require(mask==scales[s].mask,"wrong scale intervals");
        for(int root=0;root<12;++root)for(int note=0;note<128;++note){
            int best=-1,dist=1000;
            for(int n=0;n<128;++n)if(mask & (1u<<((n+12-root)%12))){
                if(std::abs(n-note)<=dist){best=n;dist=std::abs(n-note);}
            }
            require(snap(note,root,s)==best,"scale quantization mismatch");
            for(int firstKey:{5,41,53,65,101}){
                int actual=keyboardIndex(best,firstKey)+firstKey;
                require(actual>=firstKey && actual<firstKey+24 && actual%12==best%12,"pitch-class fold");
            }
        }
    }
    std::cout<<"Scale intervals and nearest note: all 26,112 pitch, scale and root combinations passed.\n";
}
void liveHum(){
    seq=false;
    selectMode(0);closeSettings();
    auto humPair=[](int velocity){
        resetLog();audio(65);audio(210,Tone,293.6648,0,.25);audio(100);
        requireAttacks({62},"live Hum on a performance page");
        require(events.size()==2 && events[0].value==velocity && events[1].value==0 &&
                sounding.empty() && steps.empty(),"live Hum velocity, key-up or sequencer isolation");
    };
    humPair(127); // Stock Inputs with the sequencer off, before touching any piano key.
    for(auto view:std::vector<std::pair<int,int>>{{0,8},{1,10},{2,27},{3,39},{0,77},{1,77}}){
        mode=view.first;screen=view.second;hosted=screen==77;display();
        int velocity=82+mode;
        deliver(keys[9],velocity);deliver(keys[9],0);
        humPair(velocity);
    }
    // Taking away a live surface owes a release, including if tone continues.
    resetLog();audio(210,Tone,293.6648);require(sounding.count(62),"no live note before popup");
    popup=true;display();audio(150,Tone,293.6648);require(events.size()==2 && sounding.empty(),"popup release");
    popup=false;disk=true;display();audio(150,Tone,293.6648);require(events.size()==2,"disk produced a key");
    disk=false;hosted=false;mode=8;screen=45;display();audio(160,Tone,293.6648);require(events.size()==2,"browser produced a key");
    selectMode(2);resetLog();seq=true;
    std::cout<<"Live Hum: Inputs, Synth, Drum, Tape, Mixer and hosted instruments with sequencer off; reference-key velocities and release on pause passed.\n";
}
void uiMusic(){
    display();require(strings.count("MIC TRIGGER"),"Inputs eye missing");
    const unsigned short matte=OP1F_COLOUR(28,11,27);
    require(std::all_of(pixels.begin()+width*48,pixels.end(),[&](auto p){return p==matte;}),
            "ribbon covered stock source controls below the top strip");
    for(int y=0;y<22;++y)for(int x=408;x<width;++x)
        require(pixels[y*width+x]==matte,"ribbon covered the stock gain readout");
    require(key(OP1F_DOWN,54)==0&&key(OP1F_DOWN,56)==0&&key(OP1F_TURN,0,1024)==0,"Loopback or source control claimed");
    audio(140,Tone,440);require(events.empty(),"disarmed notes");
    selectMode(0);require(strings.count("MIC TRIGGER / SETTINGS"),"Hum did not open settings");
    move(1);click(); // Hold
    move(1);click(); // Scale lock
    move(1);click();move(2);click(); // D
    move(1);click();move(14);click(); // Hungarian Minor
    require(strings.count("Hungarian Minor"),"scale selection did not persist");
    closeSettings();screen=48;mode=7;display();audio(120);
    audio(220,Tone,293.6648);audio(100);audio(210,Tone,415.3047);audio(120);
    requireAttacks({62,68},"Hum Hold pitches");
    require(sounding==std::set<int>({62,68}),"two notes must stay held across silence");
    audio(180,Clap);require(sounding.empty(),"factory clap did not release all held notes");
    std::cout<<"Hum Hold: D4 + G#4 held across silence, single factory clap released both.\n";
    deliver(keys[9],109);deliver(keys[9],0);
    resetLog();heldShift=true;display();audio(95);
    for(double f:{293.6648,369.9944,369.9944}){audio(205,Tone,f);audio(100);}
    requireAttacks({62,65,65},"Shift phrase note sequence");
    require(steps==std::vector<int>({62,65,65}) && events.size()==6 && sounding.empty(),"Shift entry needs three complete press/release pairs");
    for(unsigned i=0;i<6;++i)require(events[i].step && events[i].value==(i%2==0?109:0),"Shift velocity or event order");
    std::cout<<"Shift + Endless test receiver: D4, F4, F4, three separate down/up pairs with Hold on.\n";
    resetLog();audio(468,Syllable,369.9944);audio(145);
    requireAttacks({65,65,65},"three voiced syllables at one pitch");
    require(events.size()==6 && sounding.empty(),"connected syllables need three releases");
    std::cout<<"Connected same-pitch vocal syllables: three F4 articulations and three releases.\n";
    heldShift=false;display();audio(120);resetLog();
    audio(220,Tone,293.6648);audio(120);require(sounding.count(62),"hold before source change");
    source=1;display();audio(120,Tone,440,2);require(sounding.empty(),"source change stuck");
    for(int other:{1,2,3,4}){source=other;audio(150,Tone,330,2);}
    requireAttacks({62},"source bleed");
    source=0;display();audio(120);resetLog();audio(190,Tone,330,2);audio(100,Tone,330,4);require(events.empty(),"non-mic receive slots leaked");
    audio(190,Tone,293.6648,1);audio(80);requireAttacks({62},"second microphone channel");
    auto raw=events.front().raw;key(OP1F_DOWN,raw);audio(160,Clap);
    require(events.size()==1,"clap cut a physically held key after takeover");
    key(OP1F_UP,raw);sounding.clear();
    std::cout<<"Source and ownership: line, radio, USB, resampling, loud mix and physical-key takeover passed.\n";
    selectMode(1);move(5);click();require(strings.count("HIT / SOUND MAP"),"Hit map missing");
    auto teach=[](unsigned slot,Signal hit,int pitch){
        move(-9);move(slot);click();audio(100);audio(90,hit);
        require(strings.count("PLAY A KEY"),"learn did not reach bind page");
        require(key(OP1F_DOWN,keys[pitch-first])==1,"bind key leaked to stock");
        key(OP1F_UP,keys[pitch-first]);display();require(strings.count("HIT / SOUND MAP"),"bind failed");
    };
    teach(0,Kick,66);teach(1,Snap,65);
    back();closeSettings();screen=48;mode=7;display();audio(100);resetLog();
    audio(100,Kick);audio(100,Snap);audio(100,Kick);
    requireAttacks({65},"colliding Hit slots must share one key");
    require(sounding==std::set<int>({65})&&events.size()==1,"first owner's release stopped second slot");
    audio(100,Snap);require(events.size()==2 && !events.back().value && sounding.empty(),"last Hit owner did not release");
    std::cout<<"Hit: two acoustic signatures trained and bound; snapped unison held until both slots toggled off.\n";
    goInput();move(-3);move(1);click();move(1);click(); // Hold off, scale still on
    closeSettings();audio(100);resetLog();audio(150,Kick);audio(190);
    requireAttacks({65},"Hit scale independently of Hold");require(sounding.empty(),"Hit gate stuck");
    selectMode(0);move(5);click();move(2);click();click();audio(120);audio(100,Clap);
    require(strings.count("Teach my clap"),"custom clap did not learn");
    back();back();closeSettings();audio(600);
    Saved disk{};bool found=false;
    for(auto const& kv:files){Saved tmp{};std::memcpy(&tmp,kv.second.data(),sizeof(tmp));if(Music::valid(tmp) && (!found||Music::generation(tmp)>Music::generation(disk))){disk=tmp;found=true;}}
    require(found,"nothing saved");
    Music restored(NotePort{nullptr,[](void*,int,int){}});
    require(restored.restore(disk) && restored.customClap() && restored.trained(0) && restored.trained(1) &&
        restored.cfg.keys[0]==66 && restored.cfg.scale==14 && restored.cfg.root==2 && !restored.cfg.hold,"restored settings mismatch");
    disk.cfg.root^=1;require(!restored.restore(disk),"corrupt save accepted");
    std::cout<<"Persistence: root, scale, Hold, both Hit maps and custom release clap survived restore; corrupt state rejected.\n";
    selectMode(2);require(!cardUp,"Off did not return to Inputs");resetLog();audio(180,Tone,440);require(events.empty(),"Off produced notes");
}
void recordedClap(const char* path){
    std::ifstream f(path,std::ios::binary|std::ios::ate);require(bool(f),"open raw mono 44.1 kHz PCM");
    auto size=f.tellg();require(size>0 && size%2==0,"bad 16-bit fixture");recording.resize(size/2);
    f.seekg(0);f.read(reinterpret_cast<char*>(recording.data()),size);
    selectMode(0);move(1);click();closeSettings();audio(120);
    audio(210,Tone,293.6648);audio(100);require(sounding.count(62),"no preexisting held note");
    audio(unsigned((recording.size()+63)/64),Recording);audio(140);
    bool released=false;for(auto event:events)if(!event.value && event.note==62)released=true;
    if(!released || !sounding.empty()){
        for(auto e:events)std::cerr<<e.at<<" blocks / key "<<e.note<<" @ "<<e.value<<"\n";
        std::cerr<<"initial D4 released="<<released<<"; final sounding:";
        for(int n:sounding)std::cerr<<" "<<n;
        std::cerr<<"\n";
    }
    require(released && sounding.empty(),"recorded clap left held notes");
    std::cout<<"Recorded clap released D4: "<<path<<"\n";
}
void preview(const char* root){
    previewing=true;out.start(root);display();audio(970);
    goInput();audio(680);click();audio(580);
    move(1);click();audio(350);move(1);click();move(1);click();move(2);audio(480);click();
    move(1);click();move(12);audio(300);move(2);audio(500);click();
    move(1);click();audio(600);move(2);click();audio(420);back();back();
    back();move(1);audio(400);click();move(5);click();audio(610);
    click();audio(480);audio(100,Kick);audio(490);
    key(OP1F_DOWN,keys[9]);key(OP1F_UP,keys[9]);display();audio(330);
    click();audio(430);back();back();back();move(-1);click();
    audio(260);audio(235,Tone,293.6648);audio(200);audio(235,Tone,415.3047);audio(240);
    audio(310,Clap);audio(420);audio(124,Tone,349.2282);audio(15);
}
}
int main(int argc,char** argv){
    try{
        if(argc==3 && std::string(argv[1])=="--clap-s16"){recordedClap(argv[2]);return 0;}
        if(argc==3 && std::string(argv[1])=="--preview"){preview(argv[2]);return 0;}
        useQueue=argc>1 && std::string(argv[1])=="--queued";scaleAndRouting();liveHum();uiMusic();
        std::cout<<(useQueue?"Delayed":"Immediate")<<" keyboard delivery passed.\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
