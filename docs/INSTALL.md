# Installation, local build and recovery

## Start safely

This repository is a source-only trainer and is intended for a locally built, compatible port and your own legitimate game installation. It is not GTA VI and does not install a licensed retail game.

1. Confirm your source revision: `git -C /path/to/checkout rev-parse HEAD` must show `85fb601a7c10133c43f87ca248d8cdbea8fa4cfe`.
2. Confirm your existing port launches and your local SDK, renderer and Ninja build are configured. Follow the pinned upstream build guide linked in the README. If any source or configuration check fails, stop rather than force a patch.
3. Back up your working application executable, independent save and settings. The installer backs up precisely the source files it changes and the locally built eboot if it exists; this does not back up console saves.
4. Use the README quick-start commands or run `python3 tools/apply_current.py /path/to/checkout --apply` and build against your already configured checkout.

### Maintain an existing build

The local build wrapper runs:
```bash
ninja -C out/ps5 -j2 gta4
PS5_LTO_JOBS=2 bash ps5/tools/ps5_package.sh out/ps5 /path/to/built/ps5-plume-triangle
```
It outputs a new local eboot and a SHA-256 checksum. The upstream package step is not a signed retail PKG installer. Console compatibility and a runnable app depend on your existing legitimate port, firmware, dependencies and locally supplied game files.

For a separate already-working trainer app, only update its executable. Do not touch the original title's installed package, game data, save directory or system folders. The developer tested a separate mounted homebrew folder at `/data/homebrew/PPSA94014/`; other installs may use a different path.

- Close the trainer fully; unmount only that trainer if necessary.
- Back up the existing remote eboot and confirm the exact destination directory.
- Transfer the new eboot with binary transfer mode. No need to transfer the game data again.
- Verify the transfer completed before remounting or launching. If you see `550 Text file busy`, close/unmount the app instead of forcing a write.

If the trainer fails to launch, restore the previous eboot to the same location and relaunch. If needed, restore the source files from the timestamped backup before rebuilding. Make a separate save for testing, particularly in missions.

## Test the teleport beta

1. Launch the separate trainer app in offline free roam. Test existing toggles first.
2. Choose Settings → Check native support; record any unavailable native name.
3. Set a nearby custom map waypoint, return to gameplay, open Teleport, and choose the waypoint action while on foot.
4. Try the same waypoint in a stationary car while driving. Confirm you remain in the driver's seat and can drive after the move.
5. With an independent save, test a fixed mission destination. Closest matching destination is selected if multiple appear. It does not force mission completion and may interfere with mission-specific scripted events.
6. Try longer-range waypoints only after nearby ones work. A remote scene loading request may briefly stall. Keep the trainer open while preparing the teleport; use Cancel teleport or close the trainer to cancel a queued job.

No safe destination, unrecognized marker, or missing native should result in an aborted teleport. Marker decoding, native binding and streaming behavior still need on-console verification for the new revision. Vehicles use a nearby validated road node (within 75 m of marker), rather than forcing the player/vehicle into a wall, roof, or water. This does not guarantee safety or correct mission behavior.

## Publishing

Do not commit output directories, game archives, binaries, copied application assets, copyrighted music, saves, PS5 usernames, console identifiers, credentials or keys. Distribute only your original changes and documentation; direct users to their own authorized local source and game installation. The .gitignore is a safety net, not a substitute for inspecting every staged file.
