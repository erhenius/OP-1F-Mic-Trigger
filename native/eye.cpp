#include "eye.hpp"
namespace field {
namespace {
struct Shard { unsigned char x,height; short speed; unsigned short phase; unsigned char jog; signed char side; unsigned short color; };
struct RibbonColumn { unsigned char sourceX,top,bottom,upperLip,lowerLip; };
#include "eye_data.inc"
inline int hi(int a,int b){return a>b?a:b;}
inline int lo(int a,int b){return a<b?a:b;}
inline Pixel rgb(int r,int g,int b){return Pixel((r<<11)|(g<<5)|b);}
inline Pixel mix(Pixel a,Pixel b,unsigned n) {
    unsigned m=256-n;
    return rgb((((a>>11)*m+(b>>11)*n+128)>>8),
               ((((a>>5)&63)*m+((b>>5)&63)*n+128)>>8),
               (((a&31)*m+(b&31)*n+128)>>8));
}
inline Pixel light(Pixel a,Pixel b){return rgb(lo(31,(a>>11)+(b>>11)),lo(63,((a>>5)&63)+((b>>5)&63)),lo(31,(a&31)+(b&31)));}
inline void shade(Pixel* buf,int x,int y,Pixel c,unsigned alpha){
    y-=Eye::CropTop;
    if(unsigned(x)<Eye::SourceW && unsigned(y)<Eye::CropH){
        Pixel& p=buf[y*Eye::SourceW+x];p=mix(p,c,alpha);
    }
}
void splinter(Pixel* buf,const Shard& s,unsigned i,unsigned t) {
    // Limit time before multiplication. The speed is signed Q8 pixels/second.
    const int span=Eye::SourceH+s.height+12;
    const int cycle=span*256;
    int position=(int(s.phase)+int(t/1000%unsigned(cycle))*s.speed+
                  int(t%1000)*s.speed/1000)%cycle;
    if(position<0)position+=cycle;
    const int y=position/256-s.height, mid=s.height/2;
    for(int k=0;k<s.height;++k){
        int shift=k<mid?0:k<mid+2?(k-mid)*s.jog/2:s.jog;
        int x=s.x+shift;
        for(int p=lo(0,s.side);p<=hi(0,s.side);++p)shade(buf,x+p,y+k,s.color,27+i%37);
        shade(buf,x,y+k,s.color,k>0 && k<=s.height/6 ?146+i%52:73+i%64);
    }
}
}
void Eye::draw(unsigned ms,unsigned focus) {
    const unsigned frame=ms/40;
    if(frame==lastFrame && focus==lastFocus)return;
    lastFrame=frame;lastFocus=focus;
    const unsigned index=(ms%4850)*117/4850;
    const int px=108+(scanX[index]*(256-int(focus)))/256;
    const int py=61+(scanY[index]*(256-int(focus)))/256;
    for(int y=CropTop;y<CropTop+CropH;++y)for(int x=0;x<SourceW;++x){
        const int i=y*SourceW+x;
        Pixel p=wall[i];
        if(y>=topEdge[x] && y<=bottomEdge[x]){
            int xx=x-px+104,yy=y-py+34;
            if(unsigned(xx)<209 && unsigned(yy)<69){
                const int k=yy*209+xx;
                p=light(p,focus?mix(glow[k],flare[k],focus):glow[k]);
            }
        }
        unsigned j=paneIndex[i];
        socket[(y-CropTop)*SourceW+x]=paneAlpha[j]?mix(p,paneColor[j],paneAlpha[j]):p;
    }
    for(unsigned i=0;i<sizeof(shards)/sizeof(shards[0]);++i)splinter(socket,shards[i],i,ms);
    for(int y=0;y<H;++y){
        const Pixel* row=socket+(y*(CropH-1)/(H-1))*SourceW;
        for(int x=0;x<W;++x){
            const RibbonColumn& c=ribbonMap[x];
            Pixel p=Clear;
            int roof=y-c.top, sill=c.bottom-y;
            if(roof>=0 && sill>=0){
                p=row[c.sourceX];
                // Broken faces catch the light; the recess just inside them falls into shadow.
                if(roof==0)p=mix(p,rgb(27,18,16),88+18*c.upperLip);
                else if(roof<c.upperLip)p=mix(p,rgb(11,3,7),160);
                else if(sill==0)p=mix(p,rgb(9,3,6),200);
                else if(sill<c.lowerLip)p=mix(p,rgb(23,7,10),140);
                else if(sill==c.lowerLip)p=mix(p,rgb(31,25,11),60+18*c.lowerLip);
                else if(roof==c.upperLip)p=mix(p,0,150);
                if(p==Clear)p^=1;
            }
            ribbon[y*W+x]=p;
        }
    }
}
}
