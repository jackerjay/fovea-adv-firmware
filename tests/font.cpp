// Run the production glyph decoder against the unpacked M5GFX/HTML reference.
#include <cstdio>
#include <cassert>
#include <cstring>
#include <cstdint>
namespace lgfx{
struct TextStyle{uint32_t back_rgb888=1,fore_rgb888=1;};
struct FontMetrics{int height,y_advance,baseline,y_offset,x_offset,width,x_advance;};
struct LGFXBase{
    uint16_t bits[16]{};
    int clip=0;
    void startWrite(){}
    void endWrite(){}
    void setColor(uint32_t){}
    void fillRect(int,int,int,int,uint32_t){assert(false);}
    void writeFillRect(int x,int y,int w,int h){
        assert(h==1&&x>=0&&w>0&&x+w<=16&&y>=0&&y<16);
        bits[y]|=(((1U<<w)-1)<<x)>>clip;
    }
};
struct IFont{
    virtual void getDefaultMetric(FontMetrics*)const=0;
    virtual bool updateFontMetric(FontMetrics*,uint16_t)const=0;
    virtual size_t drawChar(LGFXBase*,int32_t,int32_t,uint16_t,const TextStyle*,FontMetrics*,int32_t&)const=0;
    size_t drawCharDummy(LGFXBase*,int32_t,int32_t,int32_t,int32_t,const TextStyle*,int32_t&)const{return 16;}
};
}
#include "CompactFont.hpp"
int main(int argc,char **argv){
    assert(argc==2);
    FILE* in=fopen(argv[1],"rb");assert(in);
    uint16_t code,ref[16]; int8_t metric[3];
    lgfx::TextStyle st;
    int seen=0;
    for(int i=0;i<65536;i++){
        lgfx::FontMetrics m{};compactfont::panel.getDefaultMetric(&m);
        if(!compactfont::panel.updateFontMetric(&m,i)){
            lgfx::LGFXBase canvas;int32_t filled=0;
            assert(m.x_advance==16 && m.width==16 && m.x_offset==0);
            assert(compactfont::panel.drawChar(&canvas,0,14,i,&st,&m,filled)==16);
            continue;
        }
        assert(fread(&code,2,1,in)==1&&code==i);
        assert(fread(metric,1,3,in)==3&&fread(ref,2,16,in)==16);
        assert(metric[0]==m.width&&metric[1]==m.x_offset&&metric[2]==m.x_advance&&m.baseline==14);
        lgfx::LGFXBase canvas;int32_t filled=0;
        auto w=compactfont::panel.drawChar(&canvas,0,14,i,&st,&m,filled);
        assert(int(w)==m.x_advance);
        assert(memcmp(canvas.bits,ref,32)==0);
        lgfx::LGFXBase clipped;clipped.clip=3;
        compactfont::panel.drawChar(&clipped,0,14,i,&st,&m,filled);
        for(int y=0;y<16;y++)assert(clipped.bits[y]==(ref[y]>>3));
        seen++;
    }
    assert(seen==7545&&fgetc(in)==EOF);fclose(in);
    printf("OK %d identical glyphs, metrics, 65536 lookups\n",seen);
}
