#include "liberty_trainer.h"
#include <cassert>
#include <iostream>
using namespace liberty_trainer;
int main() {
  Menu m;
  auto press = [&](uint32_t bits) { m.Poll(0,true,0); m.Poll(0,true,bits); };
  assert(!m.Poll(0,true,kChord));
  m.Context(true,true,0);
  m.Poll(0,true,0);
  assert(!m.Poll(1,true,kChord));
  press(kChord);
  assert(m.Read().open);
  press(kCross);
  assert(m.Read().damage);
  assert(m.Poll(0,true,kCross)); assert(m.Read().damage);
  press(kDown); press(kCross); assert(m.Read().ammo);
  press(kDown);
  press(kCross); assert(m.Read().wanted_status == WantedStatus::Unavailable);
  assert(m.WantedPoll(0,2,true) == WantedAction::None);
  press(kCross); assert(m.Read().wanted_status == WantedStatus::Queued);
  assert(m.WantedPoll(1,2,true) == WantedAction::None);
  assert(m.WantedPoll(0,2,true) == WantedAction::Clear);
  assert(m.WantedPoll(0,2,true) == WantedAction::None);
  m.WantedResult(0,WantedStatus::Sent); assert(m.Read().wanted_status == WantedStatus::Sent);
  press(kDown); press(kCross); assert(m.WantedPoll(0,2,true) == WantedAction::Add);
  m.WantedPoll(0,6,true); press(kCross); assert(m.Read().wanted_status == WantedStatus::NoChange);
  m.WantedPoll(0,3,true); press(kCross); m.Context(true,false,0);
  assert(m.WantedPoll(0,3,true)==WantedAction::None); assert(!m.Read().open);
  m.Context(true,true,0); press(kChord); // release draining on interrupted menu
  if(!m.Read().open) {press(0); press(kChord);}
  assert(m.Read().open);
  press(kDown); assert(m.Read().selected==4); press(kCross);
  assert(!m.Read().damage && !m.Read().ammo);
  press(kUp); m.WantedPoll(0,3,true); press(kCross); press(kCircle);
  assert(m.WantedPoll(0,3,true)==WantedAction::None);
  m.Poll(0,true,0); press(kChord);
  m.WantedPoll(0,3,true,100); press(kCross);
  assert(m.WantedPoll(0,3,true,101)==WantedAction::None); // identity changed
  m.Context(false,false,0); assert(!m.Read().ready && !m.Read().damage && !m.Read().ammo);
  {ScopedKey d(damage_key,true,1,2); ScopedKey a(ammo_key,true,3,4);
   assert(BlocksDamage(1,2) && KeepsAmmo(3,4));
   {ScopedKey nested(damage_key,false,1,2); assert(!BlocksDamage(1,2));}
   assert(BlocksDamage(1,2));}
  assert(!BlocksDamage(1,2) && !KeepsAmmo(3,4));
  std::cout << "Trainer v0.2 menu, one-shot queue and scoped guards: PASS\n";
}
