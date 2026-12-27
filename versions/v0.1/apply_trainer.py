#!/usr/bin/env python3
"""Apply the experimental PS5 story-mode trainer to the audited source revision."""
import argparse
from pathlib import Path
import subprocess
import sys

REV = "85fb601a7c10133c43f87ca248d8cdbea8fa4cfe"
SDK = "glue/rexglue-sdk-main/"
TITLE = SDK + "gta4-recomp/"
SRC = TITLE + "src/"
DRIVER = SDK + "src/input/ps5/ps5_input_driver.cpp"
HEADER = SDK + "include/rex/input/ps5/liberty_trainer.h"
OVERLAY = SRC + "ps5/game/ps5_overlay.cpp"
FEEDBACK = SRC + "gta4_sony_feedback.cpp"
FEEDBACK_H = SRC + "gta4_sony_feedback.h"
EVENT = SRC + "gta4_sony_event_hooks.cpp"
SHOT = TITLE + "generated/gta4_recomp.11.cpp"
DAMAGE = TITLE + "generated/gta4_recomp.34.cpp"
FILES = (DRIVER, OVERLAY, FEEDBACK, FEEDBACK_H, EVENT, SHOT, DAMAGE)

def once(text, old, new, label):
    count = text.count(old)
    if count != 1:
        raise ValueError(f"{label}: expected exactly one source anchor, got {count}")
    return text.replace(old, new, 1)

def inside_function(text, function, edit):
    start = text.index("DEFINE_REX_FUNC(" + function + ") {")
    end = text.find("\nDEFINE_REX_FUNC(", start + 1)
    if end < 0:
        end = len(text)
    return text[:start] + edit(text[start:end]) + text[end:]

def add_generated_include(text):
    return once(text, '#include "gta4_init.h"\n',
        '#include "gta4_init.h"\n#include <rex/platform.h>\n'
        '#if REX_PLATFORM_PS5\n#include <rex/input/ps5/liberty_trainer.h>\n#endif\n',
        'generated include')

def transform(files, header):
    changed = {}
    s = files[DRIVER]
    s = once(s, '#include <rex/input/ps5/ps5_input_driver.h>',
                '#include <rex/input/ps5/ps5_input_driver.h>\n#include <rex/input/ps5/liberty_trainer.h>', DRIVER)
    s = once(s, '  // The packet number only moves when the state does, as XInput\'s does.',
             '  // Consume controller input while the trainer owns the pad.\n'
             '  if (liberty_trainer::menu.Poll(user_index, active, data.buttons)) gp = {};\n'
             '  // The packet number only moves when the state does, as XInput\'s does.', DRIVER)
    changed[DRIVER] = s

    s = files[FEEDBACK]
    s = once(s, '#include <rex/runtime.h>', '#include <rex/runtime.h>\n#include <rex/platform.h>\n'
             '#if REX_PLATFORM_PS5\n#include <rex/input/ps5/liberty_trainer.h>\n#endif', FEEDBACK)
    s = once(s,
        'void GTA4_SonyEndPoll(PPCContext& context, uint8_t* base) {\n  auto snapshot = ReadSnapshot(context, base);',
        '''void GTA4_SonyEndPoll(PPCContext& context, uint8_t* base) {
  auto snapshot = ReadSnapshot(context, base);
#if REX_PLATFORM_PS5
  // 0 is the story-mode candidate; other/unknown modes fail closed.
  const bool trainer_story = snapshot.valid && GuestSpan(base, kGameMode, 4)
      && REX_LOAD_U32(kGameMode) == 0;
  liberty_trainer::menu.Context(trainer_story,
      trainer_story && snapshot.player.state.active && snapshot.player.state.gestures_owned,
      snapshot.valid ? snapshot.player.user : 4);
#endif''', FEEDBACK)
    s = once(s, 'void GTA4_SonyEmit(const GTA4SonyLocalPlayer& player, sony::Event event, float strength) {',
        '''#if REX_PLATFORM_PS5
bool GTA4_TrainerReadLocalPlayer(PPCContext& context, uint8_t* base,
                                 GTA4SonyLocalPlayer& player) {
  // Re-resolve local identity in the actual guest hook. Do not rely on an
  // overlay-thread pointer, cached offsets, or a previously observed game mode.
  if (!GuestSpan(base, kGameMode, 4) || REX_LOAD_U32(kGameMode) != 0) return false;
  const auto snapshot = ReadSnapshot(context, base);
  if (!snapshot.valid || !snapshot.player.state.active || !snapshot.player.state.gestures_owned)
    return false;
  player = snapshot.player;
  return player.user < 4 && player.ped != 0 && REX_LOAD_U32(kGameMode) == 0;
}
#endif

void GTA4_SonyEmit(const GTA4SonyLocalPlayer& player, sony::Event event, float strength) {''', FEEDBACK)
    changed[FEEDBACK] = s

    s = files[FEEDBACK_H]
    s = once(s, 'void GTA4_SonyEmit(const GTA4SonyLocalPlayer& player,',
        '''// Defined for the PS5 title only; it verifies story gameplay on each call.
bool GTA4_TrainerReadLocalPlayer(PPCContext& context, uint8_t* base,
                                 GTA4SonyLocalPlayer& player);
void GTA4_SonyEmit(const GTA4SonyLocalPlayer& player,''', FEEDBACK_H)
    changed[FEEDBACK_H] = s

    s = files[EVENT]
    s = once(s, '#include <rex/runtime.h>', '#include <rex/runtime.h>\n#include <rex/platform.h>\n'
             '#if REX_PLATFORM_PS5\n#include <rex/input/ps5/liberty_trainer.h>\n#endif', EVENT)
    s = once(s, '  __imp__sub_824DC670(ctx, base);',
        '''#if REX_PLATFORM_PS5
  GTA4SonyLocalPlayer trainer_player{};
  uint32_t trainer_flags = 0;
  const bool trainer_damage = GTA4_TrainerReadLocalPlayer(ctx, base, trainer_player)
      && victim == trainer_player.ped
      && liberty_trainer::menu.ForGuest(trainer_player.user).damage
      && Readable(base, response, kResponseFlagsOffset, 1, trainer_flags)
      && !(REX_LOAD_U8(trainer_flags) & 0x82u);
  // Scope the verified victim AND response to this synchronous call. The
  // generated site follows its own existing hit-rejection path, not a guessed
  // write to a health field; calculate-only and already processed calls pass.
  liberty_trainer::ScopedKey trainer_guard(liberty_trainer::damage_key,
      trainer_damage, victim, response);
#endif
  __imp__sub_824DC670(ctx, base);''', EVENT)
    s = once(s, '  __imp__sub_8226F428(ctx, base);',
        '''#if REX_PLATFORM_PS5
  GTA4SonyLocalPlayer trainer_player{};
  const bool trainer_ammo = GTA4_TrainerReadLocalPlayer(ctx, base, trainer_player)
      && owner == trainer_player.ped
      && liberty_trainer::menu.ForGuest(trainer_player.user).ammo;
  liberty_trainer::ScopedKey trainer_guard(liberty_trainer::ammo_key,
      trainer_ammo, weapon, owner);
#endif
  __imp__sub_8226F428(ctx, base);''', EVENT)
    changed[EVENT] = s

    # Guard the two exact decrements, leaving all other stores and control flow
    # intact. Only the matching synchronous locally-owned shot can activate it.
    def ammo_edit(body):
        for offset in (28, 30):
            store = f'\tREX_STORE_U16(r27.u32 + {offset}, ctx.r11.u16);'
            body = once(body, store, '#if REX_PLATFORM_PS5\n'
                '\tif (!liberty_trainer::KeepsAmmo(r27.u32, r31.u32))\n'
                '#endif\n' + store, f'ammo store +{offset}')
        return body
    changed[SHOT] = inside_function(add_generated_include(files[SHOT]), 'sub_8226F428', ammo_edit)

    # This label follows initialization of the existing damage response. The
    # earlier rejection path clears its acceptance flag and returns normally.
    def damage_edit(body):
        if 'loc_824DC6F8:' not in body:
            raise ValueError('Existing damage rejection target missing')
        return once(body, 'loc_824DC714:\n',
            'loc_824DC714:\n#if REX_PLATFORM_PS5\n'
            '\tif (liberty_trainer::BlocksDamage(r29.u32, r28.u32)) goto loc_824DC6F8;\n'
            '#endif\n', 'damage rejection branch')
    changed[DAMAGE] = inside_function(add_generated_include(files[DAMAGE]), 'sub_824DC670', damage_edit)

    s = files[OVERLAY]
    s = once(s, '#include <rex/logging.h>', '#include <rex/logging.h>\n#include <rex/input/ps5/liberty_trainer.h>', OVERLAY)
    s = once(s, 'void GameOverlay::OnDraw(ImGuiIO& io) {\n  Capture();',
        '''namespace {
void DrawLibertyTrainer(ImGuiIO& io) {
  const auto menu = liberty_trainer::menu.Read();
  if (!menu.open || !menu.ready) return;
  const float scale = std::min(io.DisplaySize.x / 1920.0f, io.DisplaySize.y / 1080.0f);
  if (scale <= 0) return;
  const float x = io.DisplaySize.x / scale - 516, y = 110;
  auto P = [&](float dx, float dy) { return ImVec2((x + dx) * scale, (y + dy) * scale); };
  auto* dl = ImGui::GetForegroundDrawList();
  auto* font = ImGui::GetFont();
  auto label = [&](float dx, float dy, float size, ImU32 color, const char* str) {
    dl->AddText(font, size * scale, P(dx, dy), color, str);
  };
  const ImU32 white = IM_COL32(245, 248, 250, 255);
  const ImU32 muted = IM_COL32(168, 177, 187, 255);
  const ImU32 accent = IM_COL32(98, 234, 182, 255);
  dl->AddRectFilled(P(0,0), P(484,280), IM_COL32(13, 19, 26, 244), 12 * scale);
  dl->AddRectFilled(P(0,0), P(5,280), accent, 3 * scale);
  label(22, 16, 29, white, "LIBERTY TRAINER");
  label(22, 52, 19, muted, "STORY MODE ONLY - EXPERIMENTAL");
  const char* titles[] = {"Damage shield", "No ammo consumption", "Disable all"};
  const bool states[] = {menu.damage, menu.ammo, false};
  for (unsigned i = 0; i < 3; ++i) {
    const float top = 88 + 46 * i;
    if (i == menu.selected)
      dl->AddRectFilled(P(12, top - 3), P(472, top + 36),
                        IM_COL32(48, 67, 77, 255), 5 * scale);
    label(24, top + 4, 23, white, titles[i]);
    if (i < 2) label(395, top + 4, 21, states[i] ? accent : muted, states[i] ? "ON" : "OFF");
  }
  label(22, 237, 19, muted, "D-pad: select   X: toggle   Circle: close");
  label(22, 259, 15, muted, "Game continues running while menu is open.");
}
}  // namespace

void GameOverlay::OnDraw(ImGuiIO& io) {
  Capture();
  DrawLibertyTrainer(io);''', OVERLAY)
    changed[OVERLAY] = s
    changed[HEADER] = header
    return changed

def git(root, *args):
    return subprocess.run(["git", "-C", str(root), *args], check=True,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True).stdout.strip()

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("repo", type=Path, help="Existing elripalda/gta4-ps5 Git checkout")
    parser.add_argument("--apply", action="store_true", help="Write source changes; default is check only")
    args = parser.parse_args()
    root = args.repo.resolve()
    if git(root, "rev-parse", "HEAD") != REV:
        raise ValueError(f"This kit is pinned to {REV}. Use a separate checkout of that commit.")
    if git(root, "status", "--porcelain", "--", *FILES, HEADER):
        raise ValueError("A target file is modified or the trainer header exists. No files changed.")
    raw = {p: (root/p).read_bytes() for p in FILES}
    # Keep LF as upstream. Do not silently transform a different revision.
    originals = {p: b.decode("utf-8") for p,b in raw.items()}
    header = (Path(__file__).parent / "liberty_trainer.h").read_text(encoding="utf-8")
    changes = transform(originals, header)
    if (root/HEADER).exists():
        raise ValueError("Trainer header already exists.")
    print(f"Verified commit {REV} and {len(changes)} source edits.")
    if not args.apply:
        print("Check only. Add --apply to write the patch.")
        return
    written = []
    try:
        for p, value in changes.items():
            dest = root/p
            temp = dest.with_name(dest.name + ".liberty-trainer-tmp")
            if temp.exists():
                raise ValueError(f"Temporary file already exists: {temp}")
            try:
                temp.write_bytes(value.encode("utf-8"))
                temp.replace(dest)
                written.append(p)
            finally:
                if temp.exists(): temp.unlink()
    except Exception:
        for p in reversed(written):
            if p in raw: (root/p).write_bytes(raw[p])
            else: (root/p).unlink()
        raise
    print("Applied. Review with git diff; this is NOT a prebuilt PS5 app.")

if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, subprocess.CalledProcessError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        sys.exit(1)
