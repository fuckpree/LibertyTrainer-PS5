// Included only inside gta4_sony_feedback.cpp's private namespace on PS5.
#if REX_PLATFORM_PS5
using liberty_trainer::Action;
using liberty_trainer::Command;
using liberty_trainer::menu;
constexpr uint32_t kTrainerNativeTable=0x831927A0; // sub_82845600 / sub_82846948
constexpr uint32_t kTrainerScript=0x8319277C;     // sub_82844200 current thread
struct TrainerNativeReg {uint32_t name,callback;};
static constexpr TrainerNativeReg trainer_regs[]={
#include "liberty_trainer_registry.inc"
};

bool TrainerNameMatches(uint8_t* base,uint32_t address,const char* name) {
  size_t n=0;while(name[n])++n;
  if(!n||n>64||!GuestSpan(base,address,n+1))return false;
  for(size_t i=0;i<n;++i){
    auto a=REX_LOAD_U8(address+i);
    auto b=static_cast<uint8_t>(name[i]);
    if(a>='A'&&a<='Z')a+=32;
    if(b>='A'&&b<='Z')b+=32;
    if(a!=b)return false;
  }
  return REX_LOAD_U8(address+n)==0;
}

// Resolve only exact allowlisted names actually present in the guest's
// native registry, with matching string + callback provenance in generated
// registration sites. The dispatch bridge never accepts arbitrary addresses.
PPCFunc* TrainerResolve(uint8_t* base,const char* name) {
  if(!GuestSpan(base,kTrainerNativeTable,16))return nullptr;
  const uint32_t entries=REX_LOAD_U32(kTrainerNativeTable);
  const uint32_t capacity=REX_LOAD_U32(kTrainerNativeTable+4);
  if(!capacity||capacity>65536||!GuestSpan(base,entries,size_t(capacity)*8))return nullptr;
  const uint32_t hash=liberty_trainer::Hash(name);
  uint32_t callback=0;
  for(uint32_t i=0;i<capacity;++i){
    const uint32_t p=entries+i*8;
    if(REX_LOAD_U32(p)==hash){callback=REX_LOAD_U32(p+4);break;}
  }
  if(!callback||callback<REX_CODE_BASE||callback>=REX_CODE_BASE+REX_CODE_SIZE)return nullptr;
  bool exact=false;
  for(const auto& r:trainer_regs){
    if(r.callback==callback&&TrainerNameMatches(base,r.name,name)){exact=true;break;}
  }
  if(!exact)return nullptr;
  for(size_t i=0;PPCFuncMappings[i].guest!=0;++i)
    if(PPCFuncMappings[i].guest==callback)return PPCFuncMappings[i].host;
  return nullptr;
}

// Actual VM ABI in generated .65 sub_82844200, native dispatch at 82844B9C:
// {return pointer, arg count, arg pointer, zero}, 32-bit big-endian words.
// Scratch lives BELOW the real interpreter stack, not in its native context.
// All output pointers refer only to our scratch. A fresh register copy per
// call preserves the interrupted interpreter's registers.
class TrainerFrame {
 public:
  TrainerFrame(PPCContext& original,uint8_t* memory):parent(original),base(memory) {
    const uint32_t sp=parent.r1.u32;
    if(sp<8192||!GuestSpan(base,sp-8192,8192,true))return;
    child_sp=sp-512;frame=sp-256;args=frame+32;outs=frame+96;ret=frame+128;
    valid=true;
  }
  bool Has(const char* name) {
    if(!valid)return false;
    if(TrainerResolve(base,name))return true;
    missing=name;return false;
  }
  bool HasAll(std::initializer_list<const char*> names){
    for(const char* n:names)if(!Has(n))return false;
    return true;
  }
  uint32_t Out(unsigned i)const{return outs+i*4;}
  uint32_t Read(unsigned i)const{return REX_LOAD_U32(Out(i));}
  void Write(unsigned i,uint32_t v){REX_STORE_U32(Out(i),v);}
  uint32_t Return()const{return REX_LOAD_U32(ret);}
  bool Call(const char* name,std::initializer_list<uint32_t> values) {
    if(!valid||values.size()>12)return false;
    const auto func=TrainerResolve(base,name);
    if(!func){missing=name;return false;}
    // Output values are initialized separately by each call site.
    REX_STORE_U32(child_sp,parent.r1.u32); // valid caller back chain
    REX_STORE_U32(ret,0);
    REX_STORE_U32(frame,ret);
    REX_STORE_U32(frame+4,static_cast<uint32_t>(values.size()));
    REX_STORE_U32(frame+8,args);
    REX_STORE_U32(frame+12,0);
    unsigned i=0;
    for(auto v:values){REX_STORE_U32(args+4*i,v);++i;}
    PPCContext child=parent;
    child.r1.u64=child_sp;
    child.r3.u64=frame;
    func(child,base);
    return true;
  }
  bool valid=false;
  const char* missing="";
 private:
  PPCContext& parent;
  uint8_t* base;
  uint32_t child_sp=0,frame=0,args=0,outs=0,ret=0;
};

uint32_t TrainerFloat(float f){return std::bit_cast<uint32_t>(f);}
struct TrainerPosition {float x=0,y=0,z=0;};
bool TrainerFinite(const TrainerPosition& p){
  return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)&&
      std::abs(p.x)<10000&&std::abs(p.y)<10000&&std::abs(p.z)<2000;
}
float TrainerDistance(const TrainerPosition& a,const TrainerPosition& b){
  return std::sqrt((a.x-b.x)*(a.x-b.x)+(a.y-b.y)*(a.y-b.y)+(a.z-b.z)*(a.z-b.z));
}
bool TrainerHandle(uint32_t h){return h!=0&&h!=0xFFFFFFFFu;}
bool TrainerReadPosition(TrainerFrame& f,uint32_t ped,TrainerPosition& p){
  for(unsigned i=0;i<3;++i)f.Write(i,0xFFFFFFFFu);
  if(!f.Call("GET_CHAR_COORDINATES",{ped,f.Out(0),f.Out(1),f.Out(2)}))return false;
  p={std::bit_cast<float>(f.Read(0)),std::bit_cast<float>(f.Read(1)),std::bit_cast<float>(f.Read(2))};
  return TrainerFinite(p);
}
bool TrainerReadHeading(TrainerFrame& f,uint32_t ped,float& heading){
  f.Write(0,0xFFFFFFFFu);
  if(!f.Call("GET_CHAR_HEADING",{ped,f.Out(0)}))return false;
  heading=std::bit_cast<float>(f.Read(0));
  return std::isfinite(heading)&&std::abs(heading)<720;
}
bool TrainerVehicleModel(uint32_t model){
  for(const auto& r:liberty_trainer::spawn_rows)
    if(r.action==Action::Spawn&&r.arg==model)return true;
  return false;
}
bool TrainerWeapon(uint32_t weapon){
  for(const auto& r:liberty_trainer::weapon_rows)
    if(r.action==Action::Weapon&&r.arg==weapon)return true;
  return false;
}

struct TrainerSpawnJob {
  bool active=false,cancel=false;
  Command command{};
  uint32_t script=0,script_id=0;
  uint64_t deadline=0,next=0;
};
TrainerSpawnJob trainer_spawn;
struct TrainerSavedPosition {bool valid=false;uint32_t epoch=0;TrainerPosition pos{};};
TrainerSavedPosition trainer_saved;
std::atomic_flag trainer_script_guard=ATOMIC_FLAG_INIT;
uint64_t trainer_next_tick=0; // accessed only under script guard

void TrainerFinishSpawn(TrainerFrame& f,const char* text,bool ok=true){
  // Release the model streaming request only on the script that owns it.
  f.Call("MARK_MODEL_AS_NO_LONGER_NEEDED",{trainer_spawn.command.arg});
  menu.Result(trainer_spawn.command,text,f.missing,ok);
  trainer_spawn={};menu.Streaming(false);
}

struct TrainerRequest {
  Command command{};
  GTA4SonyLocalPlayer player{};
  uint32_t script=0,script_id=0;
  uint64_t now=0;
  bool continuation=false;
};
thread_local TrainerRequest* trainer_request=nullptr;

void TrainerDispatchAliased(PPCContext& ctx,uint8_t* base){
  if(!trainer_request)return;
  auto& req=*trainer_request;
  const auto& c=req.command;
  uint32_t index=0;
  // Revalidate the exact local player and independently verified story mode.
  if(!GuestSpan(base,kGameMode,4)||REX_LOAD_U32(kGameMode)!=0||
      !GuestSpan(base,kPrimaryPlayer,4))return;
  index=REX_LOAD_U32(kPrimaryPlayer);
  if(index>=kRetailPlayerCount||!GuestSpan(base,kPlayerInfoTable+index*4,4))return;
  const uint32_t info=REX_LOAD_U32(kPlayerInfoTable+index*4);
  if(!GuestSpan(base,info,1404)||REX_LOAD_U32(info+1400)!=req.player.ped||
      !GuestSpan(base,req.player.ped,2692))return;

  TrainerFrame f(ctx,base);
  auto fail=[&](const char* s="Native unavailable"){menu.Result(c,s,f.missing,false);};
  auto sent=[&](){menu.Result(c,"Request sent - check game");};
  if(!f.valid){fail("Guest stack unavailable");return;}

  if(req.continuation) {
    if(!trainer_spawn.active||req.script!=trainer_spawn.script||
       req.script_id!=trainer_spawn.script_id)return;
    if(trainer_spawn.cancel||!menu.Valid(c,true)||req.player.state.in_vehicle||
       req.player.state.player_identity!=c.identity){
      TrainerFinishSpawn(f,"Vehicle request cancelled",false);return;
    }
    if(req.now>=trainer_spawn.deadline){TrainerFinishSpawn(f,"Model loading timed out",false);return;}
    if(req.now<trainer_spawn.next)return;
    trainer_spawn.next=req.now+100;
    if(!f.Call("HAS_MODEL_LOADED",{c.arg})){TrainerFinishSpawn(f,"Model check unavailable",false);return;}
    if(!f.Return())return;
    // Recover the local ped's actual script handle from the verified player index.
    f.Write(0,0xFFFFFFFFu);
    if(!f.Call("GET_PLAYER_CHAR",{index,f.Out(0)})||!TrainerHandle(f.Read(0))){
      TrainerFinishSpawn(f,"Local character unavailable",false);return;
    }
    const uint32_t ped=f.Read(0);
    TrainerPosition p,road;float direction=0;
    if(!TrainerReadPosition(f,ped,p)||!TrainerReadHeading(f,ped,direction)){
      TrainerFinishSpawn(f,"Position unavailable",false);return;
    }
    const float angle=direction*0.01745329252f;
    const float tx=p.x-std::sin(angle)*12,ty=p.y+std::cos(angle)*12;
    for(unsigned i=0;i<4;++i)f.Write(i,0xFFFFFFFFu);
    if(!f.Call("GET_CLOSEST_CAR_NODE_WITH_HEADING",{TrainerFloat(tx),TrainerFloat(ty),
          TrainerFloat(p.z),f.Out(0),f.Out(1),f.Out(2),f.Out(3)})||!f.Return()){
      TrainerFinishSpawn(f,"No suitable nearby road",false);return;
    }
    road={std::bit_cast<float>(f.Read(0)),std::bit_cast<float>(f.Read(1)),std::bit_cast<float>(f.Read(2))};
    const float heading=std::bit_cast<float>(f.Read(3));
    const float distance=TrainerDistance(p,road);
    if(!TrainerFinite(road)||!std::isfinite(heading)||distance<4||distance>45||
        std::abs(p.z-road.z)>5){TrainerFinishSpawn(f,"Move closer to an open road",false);return;}
    f.Write(0,0xFFFFFFFFu);
    if(!f.Call("CREATE_CAR",{c.arg,TrainerFloat(road.x),TrainerFloat(road.y),
          TrainerFloat(road.z+0.5f),f.Out(0),0})||!TrainerHandle(f.Read(0))){
      TrainerFinishSpawn(f,"Vehicle creation failed",false);return;
    }
    const uint32_t car=f.Read(0);
    f.Call("SET_CAR_HEADING",{car,TrainerFloat(heading)});
    f.Write(0,car);
    f.Call("MARK_CAR_AS_NO_LONGER_NEEDED",{f.Out(0)});
    TrainerFinishSpawn(f,"Vehicle spawned nearby");return;
  }
  if(!menu.Valid(c,!c.automatic)||req.player.state.player_identity!=c.identity){
    fail("Gameplay context changed");return;
  }
  if(c.action==Action::Cancel){
    if(trainer_spawn.active){trainer_spawn.cancel=true;menu.Result(c,"Cancelling vehicle request");}
    else menu.Result(c,"No vehicle request");
    return;
  }
  if(c.action==Action::NativeCheck){
    const bool ok=f.HasAll({"GET_PLAYER_CHAR","GET_CHAR_HEALTH","SET_CHAR_HEALTH","GET_CHAR_ARMOUR","ADD_ARMOUR_TO_CHAR","ADD_SCORE",
      "GIVE_WEAPON_TO_CHAR","CLEAR_WANTED_LEVEL","ALTER_WANTED_LEVEL",
      "APPLY_WANTED_LEVEL_CHANGE_NOW","GET_CAR_CHAR_IS_USING","FIX_CAR",
      "SET_VEHICLE_DIRT_LEVEL","LOCK_CAR_DOORS","CHANGE_CAR_COLOUR",
      "IS_THIS_MODEL_A_VEHICLE","REQUEST_MODEL","HAS_MODEL_LOADED","CREATE_CAR",
      "GET_CLOSEST_CAR_NODE_WITH_HEADING","SET_CAR_HEADING","MARK_MODEL_AS_NO_LONGER_NEEDED",
      "MARK_CAR_AS_NO_LONGER_NEEDED","GET_CHAR_COORDINATES","GET_CHAR_HEADING",
      "GET_SAFE_POSITION_FOR_CHAR","SET_CHAR_COORDINATES","SET_TIME_OF_DAY","FORCE_WEATHER_NOW"});
    if(ok)menu.Result(c,"Native names verified","Runtime actions still experimental");
    else fail("First unavailable native:");
    return;
  }
  if(c.action==Action::Money){
    if((c.arg!=10000&&c.arg!=100000)||!f.Call("ADD_SCORE",{index,c.arg})){fail();return;}
    sent();return;
  }
  if(c.action==Action::ClearWanted||c.action==Action::SetWanted){
    if(c.action==Action::ClearWanted){
      if(!f.HasAll({"CLEAR_WANTED_LEVEL","APPLY_WANTED_LEVEL_CHANGE_NOW"})||
         !f.Call("CLEAR_WANTED_LEVEL",{index})||!f.Call("APPLY_WANTED_LEVEL_CHANGE_NOW",{index})){fail();return;}
    }else{
      if(c.arg<1||c.arg>6||!f.HasAll({"ALTER_WANTED_LEVEL","APPLY_WANTED_LEVEL_CHANGE_NOW"})){
        fail();return;
      }
      if(!f.Call("ALTER_WANTED_LEVEL",{index,c.arg})||
         !f.Call("APPLY_WANTED_LEVEL_CHANGE_NOW",{index})){fail();return;}
    }
    sent();return;
  }
  if(c.action==Action::Time){
    if(c.arg>23||!f.Call("SET_TIME_OF_DAY",{c.arg,0})){fail();return;}
    sent();return;
  }
  if(c.action==Action::Weather){
    if(c.arg>7||!f.Call("FORCE_WEATHER_NOW",{c.arg})){fail();return;}
    sent();return;
  }
  if(!f.Has("GET_PLAYER_CHAR")){fail();return;}
  f.Write(0,0xFFFFFFFFu);
  if(!f.Call("GET_PLAYER_CHAR",{index,f.Out(0)})||!TrainerHandle(f.Read(0))){
    fail("Local character unavailable");return;
  }
  const uint32_t ped=f.Read(0);
  if(c.action==Action::Heal){
    f.Write(0,0xFFFFFFFFu);
    if(!f.HasAll({"GET_CHAR_HEALTH","SET_CHAR_HEALTH"})||
       !f.Call("GET_CHAR_HEALTH",{ped,f.Out(0)})||f.Read(0)==0xFFFFFFFFu){fail();return;}
    if(f.Read(0)>=200){menu.Result(c,"Health already full");return;}
    if(!f.Call("SET_CHAR_HEALTH",{ped,200})){fail();return;}
    sent();return;
  }
  if(c.action==Action::Armour){
    f.Write(0,0xFFFFFFFFu);
    if(!f.HasAll({"GET_CHAR_ARMOUR","ADD_ARMOUR_TO_CHAR"})||
       !f.Call("GET_CHAR_ARMOUR",{ped,f.Out(0)})||f.Read(0)==0xFFFFFFFFu){fail();return;}
    if(f.Read(0)>=100){menu.Result(c,"Armour already full");return;}
    if(!f.Call("ADD_ARMOUR_TO_CHAR",{ped,100-f.Read(0)})){fail();return;}
    sent();return;
  }
  if(c.action==Action::Weapon||c.action==Action::Loadout){
    if(!f.Has("GIVE_WEAPON_TO_CHAR")){fail();return;}
    if(c.action==Action::Weapon){
      if(!TrainerWeapon(c.arg)||!f.Call("GIVE_WEAPON_TO_CHAR",{ped,c.arg,c.arg==18?8u:120u,1})){
        fail();return;
      }
    }else{
      for(const auto weapon:{1u,7u,10u,13u,15u,16u})
        if(!f.Call("GIVE_WEAPON_TO_CHAR",{ped,weapon,weapon==1?1u:120u,0})){fail();return;}
    }
    sent();return;
  }
  if(c.action==Action::Repair||c.action==Action::Clean||c.action==Action::Unlock||c.action==Action::Paint){
    if(!req.player.state.in_vehicle||!req.player.state.driver){fail("Drive a vehicle first");return;}
    f.Write(0,0xFFFFFFFFu);
    if(!f.Call("GET_CAR_CHAR_IS_USING",{ped,f.Out(0)})||!TrainerHandle(f.Read(0))){
      fail("Vehicle unavailable");return;
    }
    const uint32_t car=f.Read(0);bool ok=false;
    switch(c.action){
      case Action::Repair:ok=f.Call("FIX_CAR",{car});break;
      case Action::Clean:ok=f.Call("SET_VEHICLE_DIRT_LEVEL",{car,TrainerFloat(0)});break;
      case Action::Unlock:ok=f.Call("LOCK_CAR_DOORS",{car,1});break;
      case Action::Paint:if(c.arg==0||c.arg==27)ok=f.Call("CHANGE_CAR_COLOUR",{car,c.arg,c.arg});break;
      default:break;
    }
    if(!ok){fail();return;}sent();return;
  }
  if(req.player.state.in_vehicle){fail("Get out of the vehicle first");return;}
  if(c.action==Action::Spawn){
    if(trainer_spawn.active||!TrainerVehicleModel(c.arg)){fail("Vehicle request unavailable");return;}
    if(!f.HasAll({"IS_THIS_MODEL_A_VEHICLE","REQUEST_MODEL","HAS_MODEL_LOADED",
        "CREATE_CAR","GET_CHAR_COORDINATES","GET_CHAR_HEADING","GET_CLOSEST_CAR_NODE_WITH_HEADING",
        "SET_CAR_HEADING","MARK_CAR_AS_NO_LONGER_NEEDED","MARK_MODEL_AS_NO_LONGER_NEEDED"})){
      fail();return;
    }
    if(!f.Call("IS_THIS_MODEL_A_VEHICLE",{c.arg})||!f.Return()){fail("Vehicle model unavailable");return;}
    if(!f.Call("REQUEST_MODEL",{c.arg})){fail();return;}
    trainer_spawn={true,false,c,req.script,req.script_id,req.now+15000,req.now+100};
    menu.Streaming(true);menu.Result(c,"Streaming vehicle model...");return;
  }
  TrainerPosition p;
  if(!TrainerReadPosition(f,ped,p)){fail("Position unavailable");return;}
  if(c.action==Action::SavePosition){
    trainer_saved={true,c.epoch,p};menu.Saved(c,true);menu.Result(c,"Position saved");return;
  }
  TrainerPosition destination;
  if(c.action==Action::ReturnPosition){
    if(!trainer_saved.valid||trainer_saved.epoch!=c.epoch||
        TrainerDistance(p,trainer_saved.pos)>150){fail("Saved position too far or unavailable");return;}
    destination=trainer_saved.pos;
  }else if(c.action==Action::Forward){
    float heading=0;if(!TrainerReadHeading(f,ped,heading)){fail("Heading unavailable");return;}
    const float a=heading*0.01745329252f;
    destination={p.x-5*std::sin(a),p.y+5*std::cos(a),p.z};
  }else{fail("Unknown command");return;}
  // Let the game choose a safe loaded position; never force an unchecked
  // distant teleport or blindly write world coordinates.
  for(unsigned i=0;i<3;++i)f.Write(i,0xFFFFFFFFu);
  if(!f.HasAll({"GET_SAFE_POSITION_FOR_CHAR","SET_CHAR_COORDINATES"})||
     !f.Call("GET_SAFE_POSITION_FOR_CHAR",{TrainerFloat(destination.x),TrainerFloat(destination.y),
           TrainerFloat(destination.z),1,f.Out(0),f.Out(1),f.Out(2)})||!f.Return()){
    fail("No safe destination");return;
  }
  const TrainerPosition safe={std::bit_cast<float>(f.Read(0)),std::bit_cast<float>(f.Read(1)),std::bit_cast<float>(f.Read(2))};
  if(!TrainerFinite(safe)||TrainerDistance(destination,safe)>12||
       !f.Call("SET_CHAR_COORDINATES",{ped,TrainerFloat(safe.x),TrainerFloat(safe.y),TrainerFloat(safe.z)})){
    fail("Destination unavailable");return;
  }
  sent();
}

void TrainerScriptPoll(PPCContext& ctx,uint8_t* base){
  if(!menu.HasWork()||trainer_script_guard.test_and_set(std::memory_order_acquire))return;
  struct Guard{~Guard(){trainer_script_guard.clear(std::memory_order_release);}}guard;
  const uint64_t now=SDL_GetTicks();
  if(!trainer_spawn.active&&now<trainer_next_tick)return;
  // The VM publishes its current script around the audited native dispatch.
  if(!GuestSpan(base,kGameMode,4)||REX_LOAD_U32(kGameMode)!=0){
    if(trainer_spawn.active){trainer_spawn={};menu.Streaming(false);}
    return;
  }
  if(!GuestSpan(base,kTrainerScript,4))return;
  const uint32_t script=REX_LOAD_U32(kTrainerScript);
  if(!GuestSpan(base,script,96)||!REX_LOAD_U32(script+4)||REX_LOAD_U32(script+12)!=0)return;
  const uint32_t script_id=REX_LOAD_U32(script+4);
  if(trainer_spawn.active&&now<trainer_spawn.deadline+5000&&
      (script!=trainer_spawn.script||script_id!=trainer_spawn.script_id))return;
  if(now<trainer_next_tick)return;
  trainer_next_tick=now+50;
  auto snapshot=ReadSnapshot(ctx,base);
  const bool ready=snapshot.valid&&snapshot.player.state.active&&snapshot.player.state.gestures_owned;
  auto run=[&](TrainerRequest& req){
    struct Scope{
      TrainerRequest* prior=trainer_request;
      explicit Scope(TrainerRequest& r){trainer_request=&r;}
      ~Scope(){trainer_request=prior;}
    }scope(req);
    PPCContext nested=ctx;
#if defined(GTA4_SONY_PRIMARY_PLAYER_ALIAS)
    GTA4_RunWithPrimaryPlayerInfoAlias(nested,base,TrainerDispatchAliased);
#else
    TrainerDispatchAliased(nested,base);
#endif
  };
  if(trainer_spawn.active){
    if(!ready||!menu.Valid(trainer_spawn.command,true))trainer_spawn.cancel=true;
    const auto queued=menu.Take();
    if(queued.action==Action::Cancel)trainer_spawn.cancel=true;
    if(now>trainer_spawn.deadline+5000){
      menu.Result(trainer_spawn.command,"Vehicle request expired","Script no longer available",false);
      trainer_spawn={};menu.Streaming(false);return;
    }
    if(script==trainer_spawn.script&&script_id==trainer_spawn.script_id){
      if(!ready){
        TrainerFrame f(ctx,base);
        TrainerFinishSpawn(f,"Vehicle request cancelled",false);return;
      }
      TrainerRequest req{trainer_spawn.command,snapshot.player,script,script_id,now,true};
      run(req);
    }
    return;
  }
  const auto c=menu.Take();
  if(c.action==Action::None)return;
  if(!ready||!menu.Valid(c,!c.automatic)||snapshot.player.user!=c.user||
      snapshot.player.state.player_identity!=c.identity){
    menu.Result(c,"Gameplay context changed","",false);return;
  }
  if(c.automatic)trainer_next_tick=now+250;
  TrainerRequest req{c,snapshot.player,script,script_id,now,false};
  run(req);
}
#endif
