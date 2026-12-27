#!/usr/bin/env python3
"""Upgrade the verified Liberty Trainer v0.1 checkout without rebuilding its patch."""
import argparse
import hashlib
import subprocess
import sys
from pathlib import Path

REV = "85fb601a7c10133c43f87ca248d8cdbea8fa4cfe"
SDK = "glue/rexglue-sdk-main/"
TITLE = SDK + "gta4-recomp/"
HEADER = SDK + "include/rex/input/ps5/liberty_trainer.h"
FEEDBACK = TITLE + "src/gta4_sony_feedback.cpp"
OVERLAY = TITLE + "src/ps5/game/ps5_overlay.cpp"
EXPECTED = {
    HEADER: "322f2cdb46e8f21686fb7ce7796a9b9084dd35540c51a4644b8fc400018c6148",
    FEEDBACK: "aae675c8414e70572e814f297c61e20597ef45935848d2cadc5f424756d9af7c",
    OVERLAY: "f712e07a7562c4fdbcdf9a04c440ad2c25dd82810891ecc4df6c60dda5840ba5",
}

def once(s, a, b):
    if s.count(a) != 1:
        raise ValueError("Expected one v0.1 anchor: " + a[:90])
    return s.replace(a,b,1)

def verify_native_sources(root):
    # Independent source checks of the audited native and the underlying
    # wanted engine routine. No guessed executable offsets or data writes.
    tests = {
        (42,"825B2ED8"): ["// bl 0x8225cf68", "// lwz r3,1400(r3)",
            "// lwz r11,544(r3)", "// addi r11,r11,96", "// lwz r11,104(r11)",
            "// cmpw cr6,r31,r11", "// li r5,0", "// bl 0x823cff50",
            "// bl 0x823ad1c8", "// li r5,10000"],
        (42,"825B4690"): ["// lwz r11,8(r3)", "// lwz r4,4(r11)",
            "// lwz r3,0(r11)", "// b 0x825b2ed8"],
        (24,"823CFF50"): ["// lwz r10,544(r11)", "// addi r3,r10,96",
            "// mr r5,r4", "// addi r4,r11,48", "// b 0x8221dee0"],
        (8,"8221DEE0"): ["// li r11,4620", "// stw r11,112(r29)",
            "// lwz r11,-15708(r11)", "// stw r11,20(r29)",
            "// bl 0x8221dbc0"],
        (8,"8221DBC0"): ["// lwz r30,104(r31)", "// stw r11,104(r31)"],
        (42,"825B6D58"): ["// lwz r11,1400(r3)", "// lwz r11,544(r11)",
            "// lwz r11,200(r11)"],
        (10,"8225CF68"): ["// rlwinm r10,r3,2,0,29", "// lwzx r3,r10,r11"],
    }
    cached = {}
    for (n, addr), anchors in tests.items():
        if n not in cached:
            cached[n] = (root / (TITLE + f"generated/gta4_recomp.{n}.cpp")).read_text()
        source = cached[n]
        start = source.index("DEFINE_REX_FUNC(sub_" + addr + ") {")
        end = source.find("\nDEFINE_REX_FUNC(",start+1)
        body = source[start:] if end < 0 else source[start:end]
        for a in anchors:
            if a not in body:
                raise ValueError(f"Native audit failed: {addr} {a}")
    print("Verified wanted native, immediate engine setter, and retail getter.")

HELPER = r'''
#if REX_PLATFORM_PS5
using liberty_trainer::WantedAction;
using liberty_trainer::WantedStatus;

// Audited in generated .42/.24/.8: player ped +544 -> player data,
// data+96 -> wanted object, wanted+104 -> current stars; wanted+900
// points back to the owning ped. The real engine setter updates the
// crime score, police state, and UI. Never overwrite the stars directly.
bool TrainerWantedReady(uint8_t* base, uint32_t ped) {
  if (!GuestSpan(base, ped, 2692) ||
      (REX_LOAD_U32(ped + 572) & 0x20000000u)) return false;
  const uint32_t data = REX_LOAD_U32(ped + 544);
  const uint32_t transform = REX_LOAD_U32(ped + 32);
  return GuestSpan(base, data, 1000, true) &&
      GuestSpan(base, transform, 64) &&
      REX_LOAD_U32(data + 996) == ped &&
      REX_LOAD_U32(data + 200) <= 6;
}

// Runs synchronously on the guest input thread with the same scoped
// primary-player alias as the upstream snapshot. Registers are copied;
// no retained guest pointers, direct wanted-field writes or remote access.
void TrainerWantedAliased(PPCContext& nested, uint8_t* base) {
  const uint32_t expected_ped = nested.r3.u32;
  const auto action = static_cast<WantedAction>(nested.r4.u32);
  nested.r3.u64 = 0;
  if (!GuestSpan(base, kGameMode, 4) || REX_LOAD_U32(kGameMode) != 0 ||
      !GuestSpan(base, kPrimaryPlayer, 4)) return;
  const uint32_t index = REX_LOAD_U32(kPrimaryPlayer);
  if (index >= kRetailPlayerCount ||
      !GuestSpan(base, kPlayerInfoTable + index * 4, 4)) return;
  const uint32_t info = REX_LOAD_U32(kPlayerInfoTable + index * 4);
  if (!GuestSpan(base, info, 1404) || REX_LOAD_U32(info + 1400) != expected_ped ||
      !TrainerWantedReady(base, expected_ped) ||
      nested.r1.u32 < 4096 ||
      !GuestSpan(base, nested.r1.u32 - 4096, 4096, true)) return;
  const uint32_t data = REX_LOAD_U32(expected_ped + 544);
  const uint32_t current = REX_LOAD_U32(data + 200);
  if (action == WantedAction::Clear && current > 0) {
    // Exact script-native implementation (wrapper 825B4690). Lowering
    // takes its immediate path and also resets the police search state.
    nested.r3.u64 = index;
    nested.r4.u64 = 0;
    sub_825B2ED8(nested, base);
  } else if (action == WantedAction::Add && current < 6) {
    // Same native's verified underlying setter, with zero delay.
    // The game's own maximum-wanted-level cap still applies.
    nested.r3.u64 = expected_ped;
    nested.r4.u64 = current + 1;
    nested.r5.u64 = 0;
    sub_823CFF50(nested, base);
  } else {
    nested.r3.u64 = 2;
    return;
  }
  nested.r3.u64 = 1;
}

void TrainerWantedPoll(PPCContext& context, uint8_t* base,
                       const GuestSnapshot& snapshot, bool ready) {
  if (!ready) return;
  const auto& player = snapshot.player;
  const bool available = TrainerWantedReady(base, player.ped);
  const auto action = liberty_trainer::menu.WantedPoll(
      player.user, player.state.wanted, available, player.state.player_identity);
  if (action == WantedAction::None) return;
  PPCContext nested = context;
  nested.r3.u64 = player.ped;
  nested.r4.u64 = static_cast<uint32_t>(action);
#if defined(GTA4_SONY_PRIMARY_PLAYER_ALIAS)
  GTA4_RunWithPrimaryPlayerInfoAlias(nested, base, TrainerWantedAliased);
#else
  TrainerWantedAliased(nested, base);
#endif
  liberty_trainer::menu.WantedResult(player.user,
      nested.r3.u32 == 1 ? WantedStatus::Sent :
      nested.r3.u32 == 2 ? WantedStatus::NoChange : WantedStatus::Unavailable);
}
#endif

'''

def transform(raw, header):
    s = raw[FEEDBACK].decode()
    s = once(s, 'struct ControlHistory {', HELPER + 'struct ControlHistory {')
    s = once(s, '''  liberty_trainer::menu.Context(trainer_story,
      trainer_story && snapshot.player.state.active && snapshot.player.state.gestures_owned,
      snapshot.valid ? snapshot.player.user : 4);''',
        '''  const bool trainer_ready = trainer_story && snapshot.player.state.active
      && snapshot.player.state.gestures_owned;
  liberty_trainer::menu.Context(trainer_story, trainer_ready,
      snapshot.valid ? snapshot.player.user : 4);
  TrainerWantedPoll(context, base, snapshot, trainer_ready);''')
    o = raw[OVERLAY].decode()
    o = once(o, 'P(484,280)', 'P(484,414)')
    o = once(o, 'P(5,280)', 'P(5,414)')
    o = once(o, '"LIBERTY TRAINER"', '"LIBERTY TRAINER v0.2"')
    o = once(o, 'const char* titles[] = {"Damage shield", "No ammo consumption", "Disable all"};',
        '''const char* titles[] = {"Damage shield", "No ammo consumption",
                          "Clear wanted level", "Add wanted star", "Disable all"};''')
    o = once(o, 'const bool states[] = {menu.damage, menu.ammo, false};',
                 'const bool states[] = {menu.damage, menu.ammo};')
    o = once(o, 'i < 3; ++i', 'i < liberty_trainer::kRows; ++i')
    o = once(o, '''    if (i < 2) label(395, top + 4, 21, states[i] ? accent : muted, states[i] ? "ON" : "OFF");''',
        '''    if (i < 2) label(395, top + 4, 21, states[i] ? accent : muted, states[i] ? "ON" : "OFF");
    else if (i < 4) label(395, top + 4, 21, menu.wanted_available ? accent : muted,
                            menu.wanted_available ? "GO" : "--");''')
    o = once(o, '''  label(22, 237, 19, muted, "D-pad: select   X: toggle   Circle: close");
  label(22, 259, 15, muted, "Game continues running while menu is open.");''',
        '''  const char* stars[] = {"Wanted: 0/6", "Wanted: 1/6", "Wanted: 2/6",
                          "Wanted: 3/6", "Wanted: 4/6", "Wanted: 5/6", "Wanted: 6/6"};
  label(22, 322, 20, accent, stars[(menu.wanted >= 0 && menu.wanted <= 6) ? menu.wanted : 0]);
  using liberty_trainer::WantedStatus;
  const char* result = !menu.wanted_available ? "Wanted actions: on foot only" :
      menu.wanted_status == WantedStatus::Queued ? "Queued..." :
      menu.wanted_status == WantedStatus::Sent ? "Requested - check stars on HUD" :
      menu.wanted_status == WantedStatus::NoChange ? "No change needed" :
      menu.wanted_status == WantedStatus::Unavailable ? "Action unavailable now" :
      "Story mode only - game cap applies";
  label(22, 348, 17, muted, result);
  label(22, 375, 19, muted, "D-pad: select   X: use   Circle: close");
  label(22, 398, 13, muted, "Game continues running while menu is open.");''')
    return {HEADER: header, FEEDBACK:s.encode(), OVERLAY:o.encode()}

def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("repo", type=Path)
    ap.add_argument("--apply", action="store_true")
    args = ap.parse_args()
    root = args.repo.resolve()
    rev = subprocess.check_output(["git","-C",str(root),"rev-parse","HEAD"],text=True).strip()
    if rev != REV: raise ValueError("Unexpected repository revision: " + rev)
    raw = {p:(root/p).read_bytes() for p in EXPECTED}
    for p,h in EXPECTED.items():
        if hashlib.sha256(raw[p]).hexdigest() != h:
            raise ValueError("Source is not the exact v0.1 version: "+p)
    verify_native_sources(root)
    changes = transform(raw,(Path(__file__).parent/"liberty_trainer.h").read_bytes())
    print("Verified v0.1 and prepared three incremental source changes.")
    if not args.apply:
        print("Check only. Add --apply to write the changes.")
        return
    written = []
    try:
        for p,b in changes.items():
            dst = root/p
            tmp = dst.with_name(dst.name+".liberty-v2-tmp")
            if tmp.exists(): raise ValueError("Temporary file exists: "+str(tmp))
            try:
                tmp.write_bytes(b)
                tmp.replace(dst)
                written.append(p)
            finally:
                if tmp.exists(): tmp.unlink()
    except Exception:
        for p in reversed(written): (root/p).write_bytes(raw[p])
        raise
    print("Applied Liberty Trainer v0.2 source upgrade. Rebuild required.")

if __name__ == "__main__":
    try: main()
    except (OSError, ValueError, subprocess.CalledProcessError) as e:
        print("ERROR:", e, file=sys.stderr)
        sys.exit(1)
