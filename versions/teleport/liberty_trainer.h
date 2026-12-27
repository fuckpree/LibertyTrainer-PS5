#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <span>

namespace liberty_trainer {
constexpr uint32_t kL3=2, kR3=4, kUp=0x10, kDown=0x40, kCircle=0x2000, kCross=0x4000;
constexpr uint32_t kChord=kL3|kR3, kMenuKeys=kChord|kUp|kDown|kCircle|kCross;
enum class Page : uint8_t { Main, Player, Weapons, Vehicles, Spawn, Wanted, Teleport, World, Settings };
enum class Action : uint8_t {
  None, Heal, Armour, Money, Weapon, Loadout, Repair, Clean, Unlock, Paint,
  Spawn, ClearWanted, SetWanted, SavePosition, ReturnPosition, Forward,
  Time, Weather, NativeCheck, Cancel, Waypoint, MissionMarker
};
enum class Kind : uint8_t { Submenu, Damage, Ammo, Never, Action, Theme, Reset, Close };
enum class Need : uint8_t { Any, Foot, Driver, FootOrDriver };
struct Row {
  const char* label;
  Kind kind;
  Page page=Page::Main;
  Action action=Action::None;
  uint32_t arg=0;
  Need need=Need::Any;
};
constexpr Row sub(const char* s,Page p) { return {s,Kind::Submenu,p}; }
constexpr Row toggle(const char* s,Kind k) { return {s,k}; }
constexpr Row act(const char* s,Action a,uint32_t arg=0,Need n=Need::Any) {
  return {s,Kind::Action,Page::Main,a,arg,n};
}
constexpr uint32_t Hash(const char* s) {
  uint32_t h=0;
  for (;*s;++s) {
    unsigned char c=static_cast<unsigned char>(*s);
    if (c>='A' && c<='Z') c+=32;
    if (c=='\\') c='/';
    h+=c; h+=h<<10; h^=h>>6;
  }
  h+=h<<3; h^=h>>11; h+=h<<15;
  return h<2 ? h+2 : h;
}
inline constexpr Row main_rows[]={
  sub("Player",Page::Player),sub("Weapons",Page::Weapons),sub("Vehicles",Page::Vehicles),
  sub("Wanted level",Page::Wanted),sub("Teleport",Page::Teleport),sub("World",Page::World),
  sub("Settings",Page::Settings)};
inline constexpr Row player_rows[]={
  toggle("Damage shield",Kind::Damage),act("Restore health",Action::Heal),
  act("Full armour",Action::Armour),act("Add $10,000",Action::Money,10000),
  act("Add $100,000",Action::Money,100000)};
inline constexpr Row weapon_rows[]={
  toggle("Unlimited ammo",Kind::Ammo),act("Starter loadout",Action::Loadout),
  act("Baseball bat",Action::Weapon,1),act("Pistol",Action::Weapon,7),
  act("Combat pistol",Action::Weapon,9),act("Pump shotgun",Action::Weapon,10),
  act("Micro SMG",Action::Weapon,12),act("MP5",Action::Weapon,13),
  act("AK-47",Action::Weapon,14),act("Carbine rifle",Action::Weapon,15),
  act("Sniper rifle",Action::Weapon,16),act("Rocket launcher",Action::Weapon,18)};
inline constexpr Row vehicle_rows[]={
  sub("Vehicle spawner",Page::Spawn),act("Repair current vehicle",Action::Repair,0,Need::Driver),
  act("Clean current vehicle",Action::Clean,0,Need::Driver),
  act("Unlock current vehicle",Action::Unlock,0,Need::Driver),
  act("Paint index 0",Action::Paint,0,Need::Driver),
  act("Paint index 27",Action::Paint,27,Need::Driver)};
inline constexpr Row spawn_rows[]={
  act("Sultan RS",Action::Spawn,Hash("sultanrs"),Need::Foot),
  act("Infernus",Action::Spawn,Hash("infernus"),Need::Foot),
  act("Turismo",Action::Spawn,Hash("turismo"),Need::Foot),
  act("Comet",Action::Spawn,Hash("comet"),Need::Foot),
  act("Banshee",Action::Spawn,Hash("banshee"),Need::Foot),
  act("Patriot",Action::Spawn,Hash("patriot"),Need::Foot),
  act("NRG 900",Action::Spawn,Hash("nrg900"),Need::Foot),
  act("Sanchez",Action::Spawn,Hash("sanchez"),Need::Foot),
  act("Cancel vehicle request",Action::Cancel)};
inline constexpr Row wanted_rows[]={
  toggle("Never wanted",Kind::Never),act("Clear wanted level",Action::ClearWanted),
  act("One star",Action::SetWanted,1),act("Two stars",Action::SetWanted,2),
  act("Three stars",Action::SetWanted,3),act("Four stars",Action::SetWanted,4),
  act("Five stars",Action::SetWanted,5),act("Six stars",Action::SetWanted,6)};
inline constexpr Row teleport_rows[]={
  act("Save current position",Action::SavePosition),
  act("Return to saved position",Action::ReturnPosition,0,Need::FootOrDriver),
  act("Move forward 5 metres",Action::Forward,0,Need::FootOrDriver),
  act("Teleport to map waypoint",Action::Waypoint,0,Need::FootOrDriver),
  act("Teleport to mission marker",Action::MissionMarker,0,Need::FootOrDriver),
  act("Cancel teleport",Action::Cancel)};
inline constexpr Row world_rows[]={
  act("Dawn - 06:00",Action::Time,6),act("Noon - 12:00",Action::Time,12),
  act("Sunset - 18:00",Action::Time,18),act("Midnight - 00:00",Action::Time,0),
  act("Extra sunny",Action::Weather,0),act("Cloudy",Action::Weather,3),
  act("Rain",Action::Weather,4),act("Fog",Action::Weather,6),
  act("Lightning",Action::Weather,7)};
inline constexpr Row settings_rows[]={
  toggle("Menu accent",Kind::Theme),act("Check native support",Action::NativeCheck),
  toggle("Disable all toggles",Kind::Reset),toggle("Close trainer",Kind::Close)};
inline std::span<const Row> Rows(Page p) {
  switch(p){
    case Page::Player:return player_rows; case Page::Weapons:return weapon_rows;
    case Page::Vehicles:return vehicle_rows; case Page::Spawn:return spawn_rows;
    case Page::Wanted:return wanted_rows; case Page::Teleport:return teleport_rows;
    case Page::World:return world_rows; case Page::Settings:return settings_rows;
    default:return main_rows;
  }
}
inline const char* PageName(Page p) {
  switch(p){
    case Page::Player:return "Player";case Page::Weapons:return "Weapons";
    case Page::Vehicles:return "Vehicles";case Page::Spawn:return "Vehicle spawner";
    case Page::Wanted:return "Wanted level";case Page::Teleport:return "Teleport";
    case Page::World:return "World";case Page::Settings:return "Settings";
    default:return "Main menu";
  }
}
struct View {
  bool ready=false,open=false,damage=false,ammo=false,never=false;
  bool in_vehicle=false,driver=false,busy=false,saved=false;
  unsigned selected=0,theme=0;
  int wanted=0;
  Page page=Page::Main;
  const char* status="Ready";
  const char* detail="";
};
struct Command {
  Action action=Action::None;
  uint32_t arg=0,user=4,identity=0,epoch=0;
  bool automatic=false;
};
inline bool Available(const View& v,const Row& r) {
  if(r.need==Need::Foot && v.in_vehicle) return false;
  if(r.need==Need::Driver && !v.driver) return false;
  if(r.need==Need::FootOrDriver && v.in_vehicle && !v.driver) return false;
  if(r.action==Action::ReturnPosition && !v.saved) return false;
  return true;
}
class Menu {
 public:
  void Context(bool story,bool ready,uint32_t owner) {
    std::lock_guard lock(mu_);
    if(!story || owner>=previous_.size() || owner!=owner_) {
      if(owner_!=4 || view_.ready) ++epoch_;
      const unsigned theme=view_.theme;
      view_={};view_.theme=theme;pending_={};auto_clear_=false;identity_=0;draining_=false;
    }
    owner_=story&&owner<previous_.size()?owner:4;
    view_.ready=story&&ready&&owner_<previous_.size();
    if(!view_.ready) {
      pending_={};auto_clear_=false;
      if(view_.open) {view_.open=false;draining_=true;}
    }
    Refresh();
  }
  void Observe(uint32_t user,uint32_t identity,int stars,bool vehicle,bool driver) {
    std::lock_guard lock(mu_);
    if(!view_.ready || user!=owner_)return;
    if(identity!=identity_) {
      ++epoch_; pending_={}; identity_=identity;view_.saved=false;
    }
    view_.wanted=stars;view_.in_vehicle=vehicle;view_.driver=driver;
    auto_clear_=view_.never&&stars>0;
    Refresh();
  }
  bool Poll(uint32_t user,bool active,uint32_t raw) {
    std::lock_guard lock(mu_);
    if(user>=previous_.size())return false;
    const uint32_t last=previous_[user];previous_[user]=raw;
    if(!active||user!=owner_||!view_.ready)return false;
    if(draining_){if(!(raw&kMenuKeys))draining_=false;return true;}
    if((raw&kChord)==kChord && (last&kChord)!=kChord) {
      if(view_.open)Close();else{view_.open=true;view_.page=Page::Main;view_.selected=0;}
      return true;
    }
    if(!view_.open)return false;
    const uint32_t pressed=raw&~last;
    if(pressed&kCircle){
      if(view_.page==Page::Main)Close();
      else {view_.page=view_.page==Page::Spawn?Page::Vehicles:Page::Main;view_.selected=0;}
      return true;
    }
    auto rows=Rows(view_.page);
    if(pressed&kUp)view_.selected=(view_.selected+rows.size()-1)%rows.size();
    else if(pressed&kDown)view_.selected=(view_.selected+1)%rows.size();
    if(pressed&kCross){
      const Row r=rows[view_.selected];
      switch(r.kind){
        case Kind::Submenu:view_.page=r.page;view_.selected=0;break;
        case Kind::Damage:view_.damage=!view_.damage;break;
        case Kind::Ammo:view_.ammo=!view_.ammo;break;
        case Kind::Never:view_.never=!view_.never;auto_clear_=view_.never&&view_.wanted>0;break;
        case Kind::Theme:view_.theme=(view_.theme+1)%3;break;
        case Kind::Reset:
          view_.damage=view_.ammo=view_.never=false;auto_clear_=false;pending_={};
          if(stream_)pending_={Action::Cancel,0,owner_,identity_,epoch_,false};
          view_.status="Toggles disabled";view_.detail="";break;
        case Kind::Close:Close();break;
        case Kind::Action:
          if(!Available(view_,r)){view_.status="Unavailable in this context";view_.detail="";break;}
          if(stream_&&r.action!=Action::Cancel){view_.status="Finish or cancel current request";view_.detail="";break;}
          pending_={r.action,r.arg,owner_,identity_,epoch_,false};
          view_.status="Queued";view_.detail="";break;
      }
      Refresh();
    }
    return true;
  }
  bool HasWork()const {return work_.load(std::memory_order_acquire);}
  Command Take() {
    std::lock_guard lock(mu_);
    Command c=pending_;pending_={};
    if(!view_.ready)c={};
    if(c.action==Action::None && auto_clear_ && !stream_ && view_.ready) {
      c={Action::ClearWanted,0,owner_,identity_,epoch_,true};auto_clear_=false;
    }
    Refresh();return c;
  }
  bool Valid(const Command& c,bool require_open=false)const {
    std::lock_guard lock(mu_);
    return view_.ready&&(!require_open||view_.open)&&
        c.user==owner_&&c.identity==identity_&&c.epoch==epoch_;
  }
  void Result(const Command& c,const char* s,const char* detail="",bool success=true) {
    std::lock_guard lock(mu_);
    if(c.user!=owner_||c.epoch!=epoch_)return;
    if(c.automatic){if(!success){view_.never=false;auto_clear_=false;view_.status=s;view_.detail=detail;}}
    else{view_.status=s;view_.detail=detail;}
    Refresh();
  }
  void Streaming(bool active) {
    std::lock_guard lock(mu_);stream_=active;view_.busy=active;Refresh();
  }
  void Saved(const Command& c,bool saved){
    std::lock_guard lock(mu_);if(c.epoch==epoch_&&c.user==owner_)view_.saved=saved;
  }
  View Read()const {std::lock_guard lock(mu_);return view_;}
  View ForGuest(uint32_t user)const {
    std::lock_guard lock(mu_);return view_.ready&&user==owner_?view_:View{};
  }
 private:
  void Close(){view_.open=false;draining_=true;pending_={};Refresh();}
  void Refresh(){work_.store(pending_.action!=Action::None||auto_clear_||stream_,std::memory_order_release);}
  mutable std::mutex mu_;
  View view_{};Command pending_{};
  uint32_t owner_=4,identity_=0,epoch_=0;
  std::array<uint32_t,4> previous_{};
  bool draining_=false,stream_=false,auto_clear_=false;
  std::atomic<bool> work_{false};
};
inline Menu menu;

// Existing, physically tested v0.1 damage/ammo scope retained.
struct Key {uint32_t first=0,second=0;};
inline thread_local Key damage_key,ammo_key;
class ScopedKey {
 public:
  ScopedKey(Key& target,bool enable,uint32_t first,uint32_t second):
      target_(target),previous_(target){target_=enable&&first&&second?Key{first,second}:Key{};}
  ~ScopedKey(){target_=previous_;}
  ScopedKey(const ScopedKey&)=delete;ScopedKey& operator=(const ScopedKey&)=delete;
 private: Key& target_;Key previous_;
};
inline bool Matches(const Key& k,uint32_t a,uint32_t b){return a&&b&&k.first==a&&k.second==b;}
inline bool BlocksDamage(uint32_t a,uint32_t b){return Matches(damage_key,a,b);}
inline bool KeepsAmmo(uint32_t a,uint32_t b){return Matches(ammo_key,a,b);}
} // namespace liberty_trainer
