#pragma once
inline bool unavailablePreset(int layer,int choice){
  return choice<presetCount&&presets[choice]==(layer<<8|0xf1);
}
inline void layerTitle(int layer,char *buf,size_t n){
  const char *names[]={ui("基础层","Base"),ui("Fn 层","Fn"),ui("自定义","Custom"),ui("自定义","Custom")};
  snprintf(buf,n,"L%d  %s",layer,names[layer]);
}
inline const char *compactLegend(int i){
  switch(i){
    case 0:return "Es";case 13:return "Dl";case 14:return "Tb";case 41:return "En";
    case 42:return "Ct";case 43:return "Op";case 44:return "Al";case 55:return "Sp";
    default:return keyLegend(i);
  }
}
inline void keyGrid(const Desktop &d,const CompanionTheme &t,const Config &cfg){
  char out[76],title[96];
  const char *binding=bindingTitle(cfg,d.layer,d.key,out,sizeof(out));
  const char *prefix[]={"","Fn + ","L2 + ","L3 + "};
  snprintf(title,sizeof(title),"%s%s  →  %s",d.key==Fn?"":prefix[d.layer],keyLegend(d.key),binding);
  label(8,25,1,t.ink,title);
  const int left=8+motion.keyColumn(d.key%14*16);
  const int top=46+motion.focus(d.key/14*16);
  for(int i=0;i<56;i++){
    const int x=8+i%14*16,y=46+i/14*16;
    const bool edited=cfg.map.values[d.layer][i]!=inheritKey;
    int frame=edited?t.emphasis:t.key;
    box(x+1,y,13,14,frame);box(x,y+1,15,12,frame);
    box(x+1,y+1,13,12,t.bg);
  }
  box(left+1,top,13,14,t.accent);box(left,top+1,15,12,t.accent);
  for(int i=0;i<56;i++){
    const int x=8+i%14*16,y=46+i/14*16;
    const bool edited=cfg.map.values[d.layer][i]!=inheritKey;
    const bool active=x-left<8&&left-x<8&&y-top<8&&top-y<8;
    int ink=active?selectedInk:edited?t.emphasis:t.ink;
    const char *key=compactLegend(i);
    label(x+(key[1]?2:5),y+3,0,ink,key);
    if(edited)box(x+5,y+11,5,1,ink);
  }
}
inline void keyboardPanel(int page,const Desktop &d,const CompanionTheme &t,const Config &cfg){
  char title[64],value[64];
  const char *hint=ui("↑↓选 Enter开","↑↓ Enter");
  if(page==Layers){
    MenuList rows(d.layer,4,t.accent);
    for(int i=0;i<4;i++){
      int changes=0;
      for(auto v:cfg.map.values[i])if(v!=inheritKey)++changes;
      layerTitle(i,title,sizeof(title));
      const int y=rows.y(i),fg=rows.active(i)?selectedInk:t.ink;
      box(10,y+3,13,10,fg);box(11,y+4,11,8,rows.active(i)?t.accent:t.bg);
      for(int j=0;j<3;j++)box(13+j*3,y+6,2,2,fg);
      box(14,y+10,5,1,fg);label(29,y,1,fg,title);
      snprintf(value,sizeof(value),ui("已改 %d 键","%d edited"),changes);
      alignRight(213,y,rows.active(i)?selectedInk:t.muted,changes?value:i<2?ui("默认","Default"):ui("继承 L0","From L0"));
      arrowHead(222,y+8,fg);
    }
  }else{
    box(0,0,240,21,panelBar.bg);
    if(page==KeyPick){
      layerTitle(d.layer,title,sizeof(title));
      snprintf(value,sizeof(value),"%d/56",d.key+1);
      bool locked=reservedKey(d.layer,d.key);
      alignRight(232,2,panelBar.ink,locked?ui("保留键","Locked"):value);
      keyGrid(d,t,cfg);
      hint=locked?ui("方向键选键","Arrows"):ui("方向键选 Enter改","Arrows Enter");
    }else{
      snprintf(title,sizeof(title),"L%d %s",d.layer,keyLegend(d.key));
      alignRight(232,2,panelBar.ink,ui("选择动作","Action"));
      const auto v=cfg.map.values[d.layer][d.key];
      int keys[presetCount+1],n=0,idx=0;
      for(int i=0;i<choiceCount(v);++i){
        if(unavailablePreset(d.layer,i))continue;
        if(i==d.choice)idx=n;
        keys[n++]=i;
      }
      MenuList rows(idx,n,t.accent);
      for(int i=0;i<n;i++)if(rows.visible(i)){
        int k=keys[i],y=rows.y(i),ink=rows.active(i)?selectedInk:t.ink;
        if(k==presetIndex(v)){
          segment(10,y+8,14,y+12,ink);segment(14,y+12,22,y+4,ink);
        }
        label(29,y,1,ink,k==presetCount?bindingTitle(cfg,d.layer,d.key,value,sizeof(value)):
              k==0?ui("默认键位","Default"):k==6?ui("无动作","Off"):presetNames[k]);
      }
      hint=ui("↑↓选 Enter存","↑↓ Enter save");
    }
    label(8,2,1,t.accent,title);
  }
  label(8,116,1,t.accent,page==Layers?ui("< 键盘配置 >","< Keys >"):ui("Esc 返回","Esc Back"));
  alignRight(232,116,panelBar.ink,hint);
}
