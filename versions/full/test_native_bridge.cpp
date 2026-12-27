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
PPCFuncMapping PPCFuncMappings[]={{0x82140020,fake_get_player},{0x82140024,fake_return},{0,nullptr}};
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
}
