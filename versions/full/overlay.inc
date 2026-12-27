namespace {
void DrawLibertyTrainer(ImGuiIO& io) {
  const auto v=liberty_trainer::menu.Read();
  if(!v.open||!v.ready)return;
  const float scale=std::min(io.DisplaySize.x/1920.0f,io.DisplaySize.y/1080.0f);
  if(scale<=0)return;
  const float x=io.DisplaySize.x/scale-566,y=98;
  auto P=[&](float a,float b){return ImVec2((x+a)*scale,(y+b)*scale);};
  auto* dl=ImGui::GetForegroundDrawList();
  auto* font=ImGui::GetFont();
  auto label=[&](float a,float b,float size,ImU32 color,const char* str){
    dl->AddText(font,size*scale,P(a,b),color,str);
  };
  const ImU32 white=IM_COL32(245,248,251,255), muted=IM_COL32(160,174,188,255);
  const ImU32 accent=v.theme==1?IM_COL32(113,185,255,255):
      v.theme==2?IM_COL32(231,156,255,255):IM_COL32(100,237,180,255);
  const auto rows=liberty_trainer::Rows(v.page);
  constexpr unsigned visible=8;
  const unsigned count=static_cast<unsigned>(rows.size());
  const unsigned shown=std::min(count,visible);
  const unsigned first=v.selected>=shown?v.selected-shown+1:0;
  const float rows_end=148+shown*46;
  const float height=rows_end+100;
  dl->AddRectFilled(P(0,0),P(534,height),IM_COL32(12,18,26,248),11*scale);
  dl->AddRectFilled(P(0,0),P(534,7),accent,3*scale);
  dl->AddRectFilled(P(0,7),P(534,104),IM_COL32(24,35,46,255));
  label(24,16,30,white,"LIBERTY TRAINER");
  label(24,52,21,accent,"FULL EDITION  /  STORY MODE");
  label(24,82,16,muted,"PS5  -  SINGLE PLAYER");
  label(24,113,24,white,liberty_trainer::PageName(v.page));
  char count_text[48];
  std::snprintf(count_text,sizeof(count_text),"%u / %u",v.selected+1,count);
  label(441,115,18,muted,count_text);
  for(unsigned n=0;n<shown;++n){
    const unsigned i=first+n;
    const auto& r=rows[i];
    const bool selected=i==v.selected, available=liberty_trainer::Available(v,r);
    const float top=148+n*46;
    if(selected){
      dl->AddRectFilled(P(10,top-2),P(524,top+40),IM_COL32(48,69,82,255),6*scale);
      dl->AddRectFilled(P(10,top-2),P(14,top+40),accent,2*scale);
    }
    label(26,top+6,23,available?white:muted,r.label);
    using liberty_trainer::Kind;
    if(r.kind==Kind::Submenu)label(480,top+5,24,accent,">");
    else if(r.kind==Kind::Damage||r.kind==Kind::Ammo||r.kind==Kind::Never){
      const bool on=r.kind==Kind::Damage?v.damage:r.kind==Kind::Ammo?v.ammo:v.never;
      label(438,top+6,20,on?accent:muted,on?"ON":"OFF");
    }else if(r.kind==Kind::Theme)label(405,top+6,19,accent,v.theme==1?"BLUE":v.theme==2?"VIOLET":"MINT");
    else if(!available)label(453,top+6,18,muted,"N/A");
    else label(451,top+6,18,accent,"USE");
  }
  dl->AddRectFilled(P(0,rows_end+2),P(534,height),IM_COL32(22,32,43,255),7*scale);
  char info[96];std::snprintf(info,sizeof(info),"Wanted: %d/6   |   %s%s",
      v.wanted,v.driver?"Driving":v.in_vehicle?"Passenger":"On foot",v.busy?"   |   Loading":"");
  label(24,rows_end+9,17,accent,info);
  label(24,rows_end+31,18,white,v.status);
  if(v.detail&&v.detail[0])label(24,rows_end+53,15,muted,v.detail);
  label(24,rows_end+76,17,muted,"D-pad: select  X: use  Circle: back  L3+R3: close");
}
} // namespace

