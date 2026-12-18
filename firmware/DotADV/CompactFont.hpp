#pragma once
#include <CompactFontData.hpp>

// This renderer is exclusively for ADV's fixed 1x, 16px efontCN_16 labels.
// Font0 handles scaled text. Only the current glyph (32 bytes) lives in RAM.
namespace compactfont {
inline int indexOf(uint16_t code){
  const int page=pages[code>>8];
  if(page==255)return -1;
  const uint32_t *mask=masks+8*page;
  const int word=(code&255)/32;
  const uint32_t bit=1u<<(code&31);
  if(!(mask[word]&bit))return -1;
  int idx=base[page];
  for(int i=0;i<word;i++)idx+=__builtin_popcount(mask[i]);
  return idx+__builtin_popcount(mask[word]&(bit-1));
}
inline const int8_t *metric(int i){return &metrics[3*meta[2*i+1]];}
inline void unpack(int i,uint16_t *rows){
  const uint8_t *p=lines+blocks[i/groupSize]+meta[2*i];
  int left=0;
  uint8_t bits=0;
  for(int shift=0;shift<metric(i)[2];shift+=8){
    uint8_t prev=0;
    for(int row=0;row<16;row++){
      uint16_t node=roots[prev&15];
      while(node>=256){
        if(!left){bits=*p++;left=8;}
        node=trees[2*(node-256)+(bits&1)];
        bits>>=1;--left;
      }
      prev^=node;
      rows[row]|=uint16_t(prev)<<shift;
    }
  }
}
struct PanelFont:lgfx::IFont {
  void getDefaultMetric(lgfx::FontMetrics *m)const override{
    m->height=m->y_advance=16;m->baseline=14;m->y_offset=-14;m->x_offset=0;
  }
  bool updateFontMetric(lgfx::FontMetrics *m,uint16_t code)const override{
    int i=indexOf(code);
    if(i<0){m->width=m->x_advance=16;m->x_offset=0;return false;}
    auto f=metric(i);m->width=f[0];m->x_offset=f[1];m->x_advance=f[2];return true;
  }
  size_t drawChar(lgfx::LGFXBase *gfx,int32_t x,int32_t y,uint16_t code,
                  const lgfx::TextStyle *style,lgfx::FontMetrics *m,int32_t &filled)const override{
    const int i=indexOf(code);
    y+=m->y_offset;
    if(i<0)return drawCharDummy(gfx,x,y,16,16,style,filled);
    uint16_t rows[16]{};
    unpack(i,rows);
    int advance=metric(i)[2];
    gfx->startWrite();
    if(style->back_rgb888!=style->fore_rgb888){
      int left=filled>x?filled:x;
      filled=x+advance;
      if(filled>left)gfx->fillRect(left,y,filled-left,16,style->back_rgb888);
    }
    gfx->setColor(style->fore_rgb888);
    for(int j=0;j<16;j++){
      unsigned row=rows[j];
      for(int k=0;row;){
        int skip=__builtin_ctz(row);row>>=skip;k+=skip;
        int length=__builtin_ctz(~row);
        gfx->writeFillRect(x+k,y+j,length,1);row>>=length;k+=length;
      }
    }
    gfx->endWrite();
    return advance;
  }
};
inline const PanelFont panel;
}
