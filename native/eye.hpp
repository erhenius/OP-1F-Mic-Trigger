#pragma once
namespace field {
using Pixel=unsigned short;
struct Eye {
    enum { W=480,H=48,Clear=0x07ff,SourceW=202,SourceH=123,CropTop=28,CropH=67 };
    Pixel ribbon[W*H],socket[SourceW*CropH];
    unsigned lastFrame=~0u, lastFocus=~0u;
    void draw(unsigned ms, unsigned focus);
};
}
