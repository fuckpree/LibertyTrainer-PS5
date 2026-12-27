#include "liberty_trainer.h"
#include <bit>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <map>
#include <cassert>
#include <iostream>
#include <cstddef>
#define REX_PLATFORM_PS5 1
#define REX_CODE_BASE 0x82140000ull
#define REX_CODE_SIZE 0x94635Cull
struct R {union {uint32_t u32;uint64_t u64;};R():u64(0){}};
struct PPCContext {R r1,r3,r4,r5;};
using PPCFunc=void(PPCContext&,uint8_t*);
struct PPCFuncMapping{size_t guest;PPCFunc* host;};
static std::map<uint32_t,uint8_t> mem;
uint32_t load32(uint8_t*,uint32_t a){uint32_t v=0;for(unsigned i=0;i<4;i++)v=(v<<8)|mem[a+i];return v;}
uint8_t load8(uint8_t*,uint32_t a){return mem[a];}
void store32(uint8_t*,uint32_t a,uint32_t v){for(unsigned i=0;i<4;i++)mem[a+i]=uint8_t(v>>(24-i*8));}
#define REX_LOAD_U32(a) load32(base,a)
#define REX_LOAD_U8(a) load8(base,a)
#define REX_STORE_U32(a,v) store32(base,a,v)
constexpr uint32_t kGameMode=0x10000,kPrimaryPlayer=0x10004,kPlayerInfoTable=0x10008,kRetailPlayerCount=16;
bool GuestSpan(uint8_t* base,uint32_t a,size_t n,bool=false){return base&&a&&n&&uint64_t(a)+n<=0x100000000ull;}
struct GTA4SonyLocalPlayer {uint32_t user=0,ped=0;struct {bool active=true,gestures_owned=true,in_vehicle=false,driver=false;uint32_t player_identity=0;} state;};
struct GuestSnapshot {GTA4SonyLocalPlayer player{};bool valid=false;};
GuestSnapshot ReadSnapshot(PPCContext&,uint8_t*){return {};}
uint64_t SDL_GetTicks(){return 1000;}
static unsigned calls=0;
void fake_get_player(PPCContext& ctx,uint8_t* base){
  const uint32_t f=ctx.r3.u32, a=REX_LOAD_U32(f+8);
  assert(REX_LOAD_U32(f+4)==2&&REX_LOAD_U32(f+12)==0);
  assert(REX_LOAD_U32(a)==7);
  const uint32_t out=REX_LOAD_U32(a+4);
  REX_STORE_U32(out,0x1234u);
  ctx.r3.u64=555;
  ++calls;
}
void fake_return(PPCContext& ctx,uint8_t* base){
  const uint32_t f=ctx.r3.u32;
  assert(REX_LOAD_U32(f+4)==1);
  REX_STORE_U32(REX_LOAD_U32(f),1);
  ++calls;
}
enum MockNative {
 First,Next,Exists,Sprite,Type,Coords,Mission,Position,Heading,Car,Model,
 IsCar,IsBike,Ground,Road,Safe,Collision,Load,SetCar,SetHeading,SetSpeed,SetPed,Count
};
constexpr const char* mock_names[]={
 "GET_FIRST_BLIP_INFO_ID","GET_NEXT_BLIP_INFO_ID","DOES_BLIP_EXIST","GET_BLIP_SPRITE",
 "GET_BLIP_INFO_ID_TYPE","GET_BLIP_COORDS","GET_MISSION_FLAG","GET_CHAR_COORDINATES",
 "GET_CHAR_HEADING","GET_CAR_CHAR_IS_USING","GET_CAR_MODEL","IS_THIS_MODEL_A_CAR",
 "IS_THIS_MODEL_A_BIKE","GET_GROUND_Z_FOR_3D_COORD","GET_CLOSEST_CAR_NODE_WITH_HEADING",
 "GET_SAFE_POSITION_FOR_CHAR","REQUEST_COLLISION_AT_POSN","LOAD_SCENE","SET_CAR_COORDINATES",
 "SET_CAR_HEADING","SET_CAR_FORWARD_SPEED","SET_CHAR_COORDINATES"};
static_assert(std::size(mock_names)==Count);
static uint32_t cursor=0,car_handle=700;
static bool waypoint_active=true,mission_active=true,collision_ready=true,road_vehicle=true;
static unsigned car_moves=0,ped_moves=0,loads=0,heading_sets=0,speed_sets=0;
static float moved_x=0;
static uint32_t marker_sprite(uint32_t b){return b==11?8:b==22?0:b==33?3:12;}
static bool marker_exists(uint32_t b){return (b==11&&waypoint_active)||(b==22&&mission_active)||b==33||b==44;}
static uint32_t marker_type(uint32_t b){return b==33?2:4;} // moving ped objective excluded
static uint32_t marker_select(uint32_t selector,uint32_t last){
  for(auto b:{11u,22u,33u,44u})if(b>last&&marker_exists(b)&&
      (selector==4?marker_type(b)==4:marker_sprite(b)==selector))return b;
  return 0;
}
template<MockNative N> void mock(PPCContext& ctx,uint8_t* base){
  const uint32_t f=ctx.r3.u32,a=REX_LOAD_U32(f+8),ret=REX_LOAD_U32(f);
  auto arg=[&](unsigned n){assert(n<REX_LOAD_U32(f+4));return REX_LOAD_U32(a+4*n);};
  auto out=[&](unsigned n,uint32_t v){REX_STORE_U32(arg(n),v);};
  auto fl=[](float n){return std::bit_cast<uint32_t>(n);};
  auto val=[&](unsigned n){return std::bit_cast<float>(arg(n));};
  auto result=[&](uint32_t n){REX_STORE_U32(ret,n);};
  if constexpr(N==First){cursor=marker_select(arg(0),0);result(cursor);}
  if constexpr(N==Next){cursor=marker_select(arg(0),cursor);result(cursor);}
  if constexpr(N==Exists)result(marker_exists(arg(0)));
  if constexpr(N==Sprite)result(marker_sprite(arg(0)));
  if constexpr(N==Type)result(marker_type(arg(0)));
  if constexpr(N==Coords){
    assert(REX_LOAD_U32(f+4)==2&&marker_type(arg(0))==4);
    out(1,fl(arg(0)==11?1200.0f:400.0f));
    REX_STORE_U32(arg(1)+4,fl(500));
    REX_STORE_U32(arg(1)+8,fl(arg(0)==11?0.0f:30.0f));
  }
  if constexpr(N==Mission)result(mission_active);
  if constexpr(N==Position){assert(arg(0)==0x1234);out(1,fl(100));out(2,fl(200));out(3,fl(30));}
  if constexpr(N==Heading)out(1,fl(0));
  if constexpr(N==Car){assert(arg(0)==0x1234);out(1,car_handle);}
  if constexpr(N==Model){assert(arg(0)==car_handle);out(1,999);}
  if constexpr(N==IsCar)result(road_vehicle);
  if constexpr(N==IsBike)result(0);
  if constexpr(N==Ground){if(collision_ready){out(3,fl(30));result(1);}}
  if constexpr(N==Road){
    out(3,fl(val(0)+3));out(4,fl(val(1)));out(5,fl(30));out(6,fl(90));result(1);
  }
  if constexpr(N==Safe){
    assert(arg(3)==1);out(4,fl(val(0)));out(5,fl(val(1)));out(6,fl(30.5f));result(1);
  }
  if constexpr(N==Collision){assert(REX_LOAD_U32(f+4)==3);}
  if constexpr(N==Load){assert(REX_LOAD_U32(f+4)==3);++loads;}
  if constexpr(N==SetCar){assert(arg(0)==car_handle&&REX_LOAD_U32(f+4)==4);moved_x=val(1);++car_moves;}
  if constexpr(N==SetHeading){assert(arg(0)==car_handle);++heading_sets;}
  if constexpr(N==SetSpeed){assert(arg(0)==car_handle&&val(1)==0);++speed_sets;}
  if constexpr(N==SetPed){assert(arg(0)==0x1234);moved_x=val(1);++ped_moves;}
}

PPCFuncMapping PPCFuncMappings[]={{0x82140020,fake_get_player},{0x82140024,fake_return},{0x82140100,mock<First>},{0x82140104,mock<Next>},{0x82140108,mock<Exists>},{0x8214010c,mock<Sprite>},{0x82140110,mock<Type>},{0x82140114,mock<Coords>},{0x82140118,mock<Mission>},{0x8214011c,mock<Position>},{0x82140120,mock<Heading>},{0x82140124,mock<Car>},{0x82140128,mock<Model>},{0x8214012c,mock<IsCar>},{0x82140130,mock<IsBike>},{0x82140134,mock<Ground>},{0x82140138,mock<Road>},{0x8214013c,mock<Safe>},{0x82140140,mock<Collision>},{0x82140144,mock<Load>},{0x82140148,mock<SetCar>},{0x8214014c,mock<SetHeading>},{0x82140150,mock<SetSpeed>},{0x82140154,mock<SetPed>},{0,nullptr}};
#include "liberty_trainer_native.inl"
int main(){
  uint8_t dummy=0;uint8_t* base=&dummy;
  const char* one="GET_PLAYER_CHAR";
  const char* two="HAS_MODEL_LOADED";
  for(size_t i=0;i<=15;i++)mem[0x82000100+i]=uint8_t(one[i]);
  for(size_t i=0;i<=16;i++)mem[0x82000140+i]=uint8_t(two[i]);
  REX_STORE_U32(kTrainerNativeTable,0x90000000);
  REX_STORE_U32(kTrainerNativeTable+4,8);
  REX_STORE_U32(0x90000000,liberty_trainer::Hash(one));
  REX_STORE_U32(0x90000004,0x82140020);
  REX_STORE_U32(0x90000008,liberty_trainer::Hash(two));
  REX_STORE_U32(0x9000000c,0x82140024);
  assert(TrainerResolve(base,one)==fake_get_player);
  assert(TrainerResolve(base,two)==fake_return);
  assert(!TrainerResolve(base,"NOT_A_NATIVE"));
  // A forged hash/handler pair must fail the independently checked name.
  REX_STORE_U32(0x90000010,liberty_trainer::Hash("ALTER_WANTED_LEVEL"));
  REX_STORE_U32(0x90000014,0x82140020);
  assert(!TrainerResolve(base,"ALTER_WANTED_LEVEL"));
  PPCContext ctx;ctx.r1.u64=0x70010000;ctx.r3.u64=0xAABB;
  TrainerFrame frame(ctx,base);assert(frame.valid);
  frame.Write(0,0xFFFFFFFFu);
  assert(frame.Call(one,{7,frame.Out(0)}));
  assert(frame.Read(0)==0x1234&&ctx.r3.u64==0xAABB&&ctx.r1.u64==0x70010000);
  assert(frame.Call(two,{0x11223344})&&frame.Return()==1);
  assert(calls==2);
  assert(!frame.Call("NOT_A_NATIVE",{}));
  std::cout<<"Native registry/name guard and isolated guest ABI frame (mock): PASS\n";
  // Register synthetic GTA IV natives for an end-to-end teleport dispatch.
  REX_STORE_U32(kTrainerNativeTable+4,64);
  for(unsigned i=0;i<Count;++i){
    const uint32_t name_addr=0x82000200+i*128,callback=0x82140100+i*4;
    for(size_t k=0;;++k){mem[name_addr+k]=uint8_t(mock_names[i][k]);if(!mock_names[i][k])break;}
    REX_STORE_U32(0x90000018+i*8,liberty_trainer::Hash(mock_names[i]));
    REX_STORE_U32(0x9000001c+i*8,callback);
  }
  // Real bridge identity guards: local index 7, player info and ped match.
  REX_STORE_U32(kGameMode,0);REX_STORE_U32(kPrimaryPlayer,7);
  REX_STORE_U32(kPlayerInfoTable+7*4,0x20000);REX_STORE_U32(0x20000+1400,0x30000);
  using namespace liberty_trainer;
  menu.Context(true,true,0);menu.Observe(0,42,0,true,true);
  auto press=[&](uint32_t b){menu.Poll(0,true,0);menu.Poll(0,true,b);};
  press(kChord);for(int i=0;i<4;++i)press(kDown);press(kCross);
  assert(menu.Read().page==Page::Teleport);
  GTA4SonyLocalPlayer player;player.user=0;player.ped=0x30000;
  player.state.player_identity=42;player.state.in_vehicle=true;player.state.driver=true;
  auto run=[&](Command c,uint64_t now,bool continuation=false){
    TrainerRequest req{c,player,0x50000,123,now,continuation};
    trainer_request=&req;TrainerDispatchAliased(ctx,base);trainer_request=nullptr;
  };
  // Waypoint row (3), long-distance: wait for collision, move occupied car only.
  for(int i=0;i<3;++i)press(kDown);
  press(kCross);auto tp=menu.Take();assert(tp.action==Action::Waypoint);
  run(tp,1000);assert(trainer_tp.active&&menu.Read().busy);
  run(tp,1200,true);assert(loads==1&&car_moves==0&&ped_moves==0);
  collision_ready=false;run(tp,1500,true);assert(trainer_tp.active&&car_moves==0);
  collision_ready=true;run(tp,1800,true);
  assert(!trainer_tp.active&&!menu.Read().busy&&car_moves==1&&ped_moves==0&&moved_x==1203&&heading_sets==1&&speed_sets==1);
  // Mission objective row (4): fixed coordinate only; move player on foot.
  player.state.in_vehicle=player.state.driver=false;menu.Observe(0,42,0,false,false);
  press(kDown);press(kCross);auto mission=menu.Take();assert(mission.action==Action::MissionMarker);
  run(mission,2000);assert(trainer_tp.active&&trainer_tp.blip==22);
  run(mission,2200,true);run(mission,2500,true);
  assert(!trainer_tp.active&&car_moves==1&&ped_moves==1&&moved_x==400);
  // No mission or map waypoint -> no movement.
  mission_active=false;run(mission,3000);assert(!trainer_tp.active&&ped_moves==1);
  waypoint_active=false;run(tp,3000);assert(!trainer_tp.active&&ped_moves==1);
  waypoint_active=true;mission_active=true;
  // Driver changes vehicle while scene is loading -> cancel.
  player.state.in_vehicle=player.state.driver=true;menu.Observe(0,42,0,true,true);
  run(tp,4000);assert(trainer_tp.active);
  car_handle=701;run(tp,4200,true);assert(!trainer_tp.active&&car_moves==1);
  car_handle=700;
  // Marker disappears during streaming -> cancel before displacement.
  run(tp,5000);assert(trainer_tp.active);waypoint_active=false;
  run(tp,5200,true);assert(!trainer_tp.active&&car_moves==1);waypoint_active=true;
  // Boats/aircraft excluded; passenger can't issue a driver teleport.
  road_vehicle=false;run(tp,6000);assert(!trainer_tp.active&&car_moves==1);
  road_vehicle=true;
  player.state.driver=false;menu.Observe(0,42,0,true,false);
  assert(!Available(menu.Read(),teleport_rows[3]));
  run(tp,6000);assert(!trainer_tp.active&&car_moves==1);
  std::cout<<"Waypoint/mission selection, collision wait, occupied vehicle, on-foot, and cancellation (mock): PASS\n";

}
