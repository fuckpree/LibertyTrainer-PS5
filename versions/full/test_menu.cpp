#include "liberty_trainer.h"
#include <cassert>
#include <iostream>
using namespace liberty_trainer;
int main(){
  Menu m;
  auto press=[&](uint32_t b){m.Poll(0,true,0);m.Poll(0,true,b);};
  auto select=[&](unsigned n){for(unsigned i=0;i<n;i++)press(kDown);press(kCross);};
  assert(!m.Poll(0,true,kChord));
  m.Context(true,true,0);m.Observe(0,42,3,false,false);press(kChord);
  assert(m.Read().open&&m.Read().page==Page::Main);
  press(kCross);assert(m.Read().page==Page::Player);
  press(kCross);assert(m.Read().damage);
  m.Poll(0,true,kCross);assert(m.Read().damage);
  select(1);assert(m.HasWork());auto heal=m.Take();
  assert(heal.action==Action::Heal&&m.Valid(heal,true)&&!m.HasWork());
  press(kCircle);assert(m.Read().page==Page::Main);
  select(1);assert(m.Read().page==Page::Weapons);
  press(kCross);assert(m.Read().ammo);
  select(3);auto pistol=m.Take();assert(pistol.action==Action::Weapon&&pistol.arg==7);
  press(kCircle);select(2);assert(m.Read().page==Page::Vehicles);press(kCross);
  assert(m.Read().page==Page::Spawn);press(kCross);
  auto spawn=m.Take();assert(spawn.action==Action::Spawn&&spawn.arg==Hash("sultanrs"));
  m.Streaming(true);press(kCross);assert(m.Take().action==Action::None);
  for(int i=0;i<8;i++){press(kDown);}press(kCross);assert(m.Take().action==Action::Cancel);
  m.Streaming(false);
  press(kCircle);press(kCircle);select(3);assert(m.Read().page==Page::Wanted);
  press(kCross);assert(m.Read().never&&m.HasWork());
  auto clear=m.Take();assert(clear.automatic&&clear.action==Action::ClearWanted);
  m.Result(clear,"Missing","test",false);assert(!m.Read().never);
  select(1);assert(m.Take().action==Action::ClearWanted);
  press(kCircle);select(4);assert(m.Read().page==Page::Teleport);
  press(kCross);auto save=m.Take();assert(save.action==Action::SavePosition);m.Saved(save,true);
  select(1);assert(m.Take().action==Action::ReturnPosition);
  m.Observe(0,43,0,true,true);assert(!m.Valid(save)&&!m.Read().saved);
  press(kCross);assert(m.Take().action==Action::None);
  press(kCircle);select(5);assert(m.Read().page==Page::World);
  press(kCross);assert(m.Take().action==Action::Time);
  press(kCircle);select(6);assert(m.Read().page==Page::Settings);
  press(kCross);assert(m.Read().theme==1);
  select(2);assert(!m.Read().damage&&!m.Read().ammo);
  m.Context(false,false,0);assert(!m.Read().ready&&!m.Read().open&&!m.HasWork());
  {ScopedKey d(damage_key,true,1,2);ScopedKey a(ammo_key,true,3,4);
   assert(BlocksDamage(1,2)&&KeepsAmmo(3,4));assert(!KeepsAmmo(3,5));}
  assert(!BlocksDamage(1,2)&&!KeepsAmmo(3,4));
  assert(Hash("SultanRS")==0xee6024bc);
  std::cout<<"Full Edition menu, state, all categories and command guards: PASS\n";
}
