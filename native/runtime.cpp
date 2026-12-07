// Some freestanding GCC aggregate copies resolve to these two C routines.
extern "C" void* memcpy(void* dst,const void* src,__SIZE_TYPE__ count){
    volatile unsigned char* d=static_cast<unsigned char*>(dst);
    const unsigned char* s=static_cast<const unsigned char*>(src);
    while(count--)*d++=*s++;
    return dst;
}
extern "C" void* memset(void* dst,int v,__SIZE_TYPE__ count){
    volatile unsigned char* p=static_cast<unsigned char*>(dst);
    while(count--)*p++=static_cast<unsigned char>(v);
    return dst;
}
