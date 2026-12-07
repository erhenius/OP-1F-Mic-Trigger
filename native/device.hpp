#pragma once
namespace field { namespace device {
#ifdef FIELD_HOST
bool internal();
const char* sourceStatus();
const volatile int* received();
unsigned rawKey(unsigned);
int firstNote();
unsigned instrument();
bool endless();
bool shift();
void post(unsigned raw,unsigned velocity);
#else
// The read-only audio and keyboard interfaces of the original Field OS 1.7.3.
template<class T> inline T read(unsigned address){return *reinterpret_cast<const volatile T*>(address);}
inline bool internal(){return read<unsigned>(0x11902e48u)==0 && read<unsigned char>(0x8490cc92u)==0;}
inline const char* sourceStatus(){
    switch(read<unsigned>(0x11902e48u)){
    case 0:return read<unsigned char>(0x8490cc92u)?"HEADSET MIC":"INTERNAL MIC";
    case 1:return "LINE IN SELECTED";case 2:return "RADIO SELECTED";
    case 3:return "USB SELECTED";case 4:return "RESAMPLING SELECTED";default:return "SELECT INTERNAL MIC";
    }
}
inline const volatile int* received(){
    const unsigned a=0x119015a0u,b=0x11901ba0u;
    const unsigned filling=read<unsigned>(0x2007e004u);
    if(filling!=a && filling!=b)return nullptr;
    return reinterpret_cast<const volatile int*>(filling==a?b:a);
}
inline unsigned rawKey(unsigned index){return read<unsigned>(0x8490c9f8u+4*index);}
inline unsigned instrument(){return read<unsigned>(0x84d21088u)?8:read<unsigned>(0x11904704u);}
inline int firstNote(){
    unsigned i=instrument();if(i>=8)return 53;
    int oct=read<int>(0x0802be08u+4*i);
    return 53+12*((oct>=-4 && oct<=4)?oct:0);
}
inline bool shift(){return read<unsigned char>(0x84c96230u)!=0;}
inline bool endless(){
    if(instrument()>=8 || read<unsigned>(0x08018bd4u)!=0x08018d2cu ||
       read<unsigned>(0x08018d2cu)!=0x8401011cu || !read<unsigned char>(0x08018d35u) ||
       read<unsigned char>(0x84d0f321u))return false;
    unsigned type=read<unsigned>(0x84d1ccccu);if(type>=7)return false;
    unsigned ctrl=read<unsigned>(0x08018d38u+4*type);
    if((ctrl&3u) || !((ctrl>=0x80000000u && ctrl<0x90000000u) ||
                       (ctrl>=0x08000000u && ctrl<0x08040000u)))return false;
    return read<unsigned>(ctrl)==0x8400ec58u;
}
inline void post(unsigned raw,unsigned velocity){
    unsigned low,high;
    // As on a piano key, the low read latches the high half for this gesture.
    asm volatile("%0 = CYCLES; %1 = CYCLES2;" : "=d"(low), "=d"(high) : : "memory");
    const unsigned event[]={raw,velocity,low,high};
    reinterpret_cast<void(*)(const unsigned*)>(0x8c0b2794u)(event);
    reinterpret_cast<void(*)()>(0x8c0b2530u)();
}
#endif
}}
