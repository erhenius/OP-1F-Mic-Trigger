#pragma once
#include "core/mic_triggers.hpp"
namespace field {
using mic_triggers::Engine;
using mic_triggers::Event;
using mic_triggers::Type;
using Byte=unsigned char;
enum Mode { Off, Hum, Hit };
enum Lesson { None, HitSound, HitKey, RemapKey, ClapSound };
struct Scale { const char* name; unsigned mask; };
extern const Scale scales[17];
extern const char* const names[12];
int snap(int pitch,int root,int scale);
int keyboardIndex(int pitch,int first);
struct Config {
    Byte mode=Off,hold=0,locked=0,root=0,scale=0,lock=12,transpose=48;
    Byte keys[8]={60,62,64,65,67,69,71,72};
};
struct Saved {
    Byte tag[4],generation[4];
    Config cfg;
    Byte musicBytes,clapBytes,music[96],clap[32],checksum[4];
};
struct NotePort { void* context; void (*key)(void*,int,int); };
class Music {
public:
    explicit Music(NotePort sink);
    Config cfg;
    Lesson lesson=None;
    unsigned slot=0,revision=0,meter=0,flashes=0,clears=0;
    int heard=-1,played=-1,first=53;
    bool mic=false,armed=false,step=false;
    void environment(bool internal,bool playable,bool entering,int firstNote);
    void configure(Config next);
    void block(const int* stereo);
    void clear();
    void discontinuity();
    void click();
    bool trained(unsigned i) const;
    bool customClap() const;
    void learnHit(unsigned i);
    void learnClap();
    void remap(unsigned i);
    bool bind(int note);
    void cancel();
    void factoryClap();
    unsigned held() const;
    bool isHeld(unsigned k) const {return k<24 && owners_[k]!=0;}
    void save(Saved& out,unsigned generation) const;
    static bool valid(const Saved& in);
    static unsigned generation(const Saved& in);
    bool restore(const Saved& in);
private:
    NotePort out_;
    Engine engine_,claps_;
    Byte sources_[32]{},owners_[24]{};
    unsigned clapCooldown_=0,clapIgnore_=0,noiseSamples_=0,crossings_=0,rough_=0,energy_=0;
    mic_triggers::HitEnvelope clapEnvelope_{};
    short clapWave_[160]{};
    int clapSum_=0;
    int previous_=0;
    unsigned quietTail_=0;
    bool clapEvent_=false,learnedClap_=false,waitForAttack_=false;
    static void event(void*,const Event&);
    static void clapEvent(void*,const Event&);
    bool factoryHit(const int*);
    void trigger(unsigned source,int pitch,int vel);
    void release(unsigned source);
    void resetDetectors();
};
}
