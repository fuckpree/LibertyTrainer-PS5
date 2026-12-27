#pragma once

#include <array>
#include <cstdint>
#include <mutex>

// Original, session-only controller menu state. No game binaries or assets.
namespace liberty_trainer {
constexpr uint32_t kL3 = 0x00000002u, kR3 = 0x00000004u;
constexpr uint32_t kUp = 0x00000010u, kDown = 0x00000040u;
constexpr uint32_t kCircle = 0x00002000u, kCross = 0x00004000u;
constexpr uint32_t kChord = kL3 | kR3;
constexpr uint32_t kMenuKeys = kChord | kUp | kDown | kCircle | kCross;

enum class WantedAction : uint8_t { None, Clear, Add };
enum class WantedStatus : uint8_t { Idle, Queued, Sent, Unavailable, NoChange };
constexpr unsigned kRows = 5;

struct View {
  bool ready = false, open = false, damage = false, ammo = false;
  unsigned selected = 0;
  int wanted = 0;
  bool wanted_available = false;
  WantedStatus wanted_status = WantedStatus::Idle;
};

class Menu {
 public:
  // Story-mode is verified separately at each guest mutation. An unavailable
  // gameplay context closes the menu; leaving story or losing the owner disarms it.
  void Context(bool story, bool ready, uint32_t owner) {
    std::lock_guard<std::mutex> lock(mu_);
    if (!story || owner >= previous_.size() || owner != owner_) {
      view_ = {};
      draining_ = false;
      pending_ = WantedAction::None;
      identity_ = 0;
    }
    owner_ = story && owner < previous_.size() ? owner : 4;
    view_.ready = story && ready && owner_ < previous_.size();
    if (!view_.ready) {
      pending_ = WantedAction::None;
      view_.wanted_available = false;
      view_.wanted_status = WantedStatus::Idle;
    }
    if (!view_.ready && view_.open) {
      view_.open = false;
      draining_ = true;
    }
  }

  // True means return a neutral controller state to the guest. The menu does
  // not pause the game's simulation. UI and game polling share this edge state.
  bool Poll(uint32_t user, bool active, uint32_t raw) {
    std::lock_guard<std::mutex> lock(mu_);
    if (user >= previous_.size()) return false;
    const uint32_t last = previous_[user];
    previous_[user] = raw;
    if (!active || user != owner_ || !view_.ready) return false;
    const bool chord = (raw & kChord) == kChord;
    const bool new_chord = chord && (last & kChord) != kChord;
    if (draining_) {
      if (!(raw & kMenuKeys)) draining_ = false;
      return true;
    }
    if (new_chord) {
      view_.open = !view_.open;
      draining_ = !view_.open;
      if (!view_.open) pending_ = WantedAction::None;
      return true;
    }
    if (!view_.open) return false;
    const uint32_t pressed = raw & ~last;
    if (pressed & kCircle) {
      view_.open = false;
      pending_ = WantedAction::None;
      draining_ = true;
      return true;
    }
    if (pressed & kUp) view_.selected = (view_.selected + kRows - 1) % kRows;
    else if (pressed & kDown) view_.selected = (view_.selected + 1) % kRows;
    if (pressed & kCross) {
      switch (view_.selected) {
        case 0: view_.damage = !view_.damage; break;
        case 1: view_.ammo = !view_.ammo; break;
        case 2: QueueWanted(WantedAction::Clear); break;
        case 3: QueueWanted(WantedAction::Add); break;
        case 4:
          view_.damage = view_.ammo = false;
          pending_ = WantedAction::None;
          view_.wanted_status = WantedStatus::Idle;
          break;
      }
    }
    return true;
  }

  // Only the synchronous guest poll publishes the state and takes commands.
  // Controller/overlay threads never invoke or cache guest functions.
  WantedAction WantedPoll(uint32_t user, int stars, bool available, uint32_t identity = 0) {
    std::lock_guard<std::mutex> lock(mu_);
    if (!view_.ready || user != owner_) return WantedAction::None;
    if (identity != identity_) {
      pending_ = WantedAction::None;
      view_.wanted_status = WantedStatus::Idle;
      identity_ = identity;
    }
    view_.wanted = stars;
    view_.wanted_available = available;
    const auto action = pending_;
    pending_ = WantedAction::None;
    if (action == WantedAction::None) return action;
    if (!view_.open || !available) {
      view_.wanted_status = WantedStatus::Unavailable;
      return WantedAction::None;
    }
    return action;
  }
  void WantedResult(uint32_t user, WantedStatus status) {
    std::lock_guard<std::mutex> lock(mu_);
    if (view_.ready && user == owner_) view_.wanted_status = status;
  }

  View Read() const {
    std::lock_guard<std::mutex> lock(mu_);
    return view_;
  }
  View ForGuest(uint32_t user) const {
    std::lock_guard<std::mutex> lock(mu_);
    return view_.ready && user == owner_ ? view_ : View{};
  }

 private:
  void QueueWanted(WantedAction action) {
    if (!view_.wanted_available) {
      view_.wanted_status = WantedStatus::Unavailable;
      return;
    }
    if ((action == WantedAction::Clear && view_.wanted == 0) ||
        (action == WantedAction::Add && view_.wanted == 6)) {
      view_.wanted_status = WantedStatus::NoChange;
      return;
    }
    pending_ = action;
    view_.wanted_status = WantedStatus::Queued;
  }
  mutable std::mutex mu_;
  View view_{};
  uint32_t owner_ = 4;
  std::array<uint32_t, 4> previous_{};
  bool draining_ = false;
  WantedAction pending_ = WantedAction::None;
  uint32_t identity_ = 0;
};
inline Menu menu;

// Guest arguments exist only during an existing invocation. Do not cache guest
// pointers or use the overlay thread to read/modify game memory.
struct Key { uint32_t first = 0, second = 0; };
inline thread_local Key damage_key, ammo_key;

class ScopedKey {
 public:
  ScopedKey(Key& target, bool enable, uint32_t first, uint32_t second)
      : target_(target), previous_(target) {
    target_ = enable && first && second ? Key{first, second} : Key{};
  }
  ~ScopedKey() { target_ = previous_; }
  ScopedKey(const ScopedKey&) = delete;
  ScopedKey& operator=(const ScopedKey&) = delete;
 private:
  Key& target_;
  Key previous_;
};

inline bool Matches(const Key& key, uint32_t a, uint32_t b) {
  return a && b && key.first == a && key.second == b;
}
inline bool BlocksDamage(uint32_t victim, uint32_t response) {
  return Matches(damage_key, victim, response);
}
inline bool KeepsAmmo(uint32_t weapon, uint32_t owner) {
  return Matches(ammo_key, weapon, owner);
}
}  // namespace liberty_trainer
