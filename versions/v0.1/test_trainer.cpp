#include "liberty_trainer.h"
#include <cassert>
#include <iostream>
using namespace liberty_trainer;
int main() {
  Menu m;
  assert(!m.Poll(0, true, kChord)); // disabled by default
  m.Poll(0, true, 0);
  m.Context(true, true, 0);
  assert(!m.Poll(1, true, kChord)); // wrong controller
  assert(m.Poll(0, true, kChord));
  assert(m.Read().open && !m.Read().damage && !m.Read().ammo);
  assert(m.Poll(0, true, kChord)); // held: no reopen
  m.Poll(0,true,0);
  m.Poll(0,true,kCross);
  assert(m.ForGuest(0).damage && !m.ForGuest(1).damage);
  m.Poll(0,true,kCross);
  assert(m.Read().damage);
  m.Poll(0,true,0);
  m.Poll(0,true,kDown);
  m.Poll(0,true,0);
  m.Poll(0,true,kCross);
  assert(m.Read().ammo);
  m.Poll(0,true,0);
  m.Poll(0,true,kCircle);
  assert(!m.Read().open && m.Read().ammo);
  assert(m.Poll(0,true,kCircle)); // do not send close button to game
  assert(m.Poll(0,true,0));
  assert(!m.Poll(0,true,0));
  m.Poll(0,true,kChord);
  m.Poll(0,true,0);
  m.Poll(0,true,kDown);
  m.Poll(0,true,0);
  m.Poll(0,true,kCross);
  assert(!m.Read().damage && !m.Read().ammo); // disable all
  m.Context(true,false,0);
  assert(!m.Read().open && !m.ForGuest(0).ready);
  m.Context(false,false,0);
  assert(!m.Read().ready && !m.Read().damage && !m.Read().ammo);
  assert(!m.Poll(0,true,kCross));
  m.Context(true,true,0);
  m.Poll(0,true,0);
  m.Poll(0,true,kChord);
  m.Poll(0,true,0);
  m.Poll(0,true,kCross);
  assert(m.Read().damage);
  m.Context(true,true,1);
  assert(!m.Read().damage && !m.Read().open);
  assert(!BlocksDamage(1,2) && !KeepsAmmo(3,4));
  {
    ScopedKey dmg(damage_key, true, 1,2);
    ScopedKey ammo(ammo_key, true, 3,4);
    assert(BlocksDamage(1,2) && KeepsAmmo(3,4));
    assert(!BlocksDamage(1,3) && !KeepsAmmo(3,5));
    { ScopedKey nested(damage_key,false,1,2); assert(!BlocksDamage(1,2)); }
    assert(BlocksDamage(1,2));
  }
  assert(!BlocksDamage(1,2) && !KeepsAmmo(3,4));
  std::cout << "Trainer menu state and scoped guest guards: PASS\n";
}
