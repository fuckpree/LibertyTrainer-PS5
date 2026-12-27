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

## Copy a prepared app folder

You can move a locally prepared app to your console without compiling on the PS5. **A complete application folder is required**, not the source ZIP from GitHub and not a lone `eboot.bin`. This repository does not distribute a prebuilt application folder, game data or PKG.

### 1. Prepare the app on your PC

- Follow the [README's quick start](../README.md#quick-start) to build your local trainer executable. The port's local packaging step produces an app directory at `out/ps5/ps5-app/PPSA94004/`; the trainer wrapper stages the newly built executable and its SHA-256 checksum in a separate output directory.
- Use a separate, compatible app folder. Keep every required module, configuration file, presentation file and other resource already present in your locally built app. Put the locally built trainer `eboot.bin` at its root. Do not use the executable with an unrelated app build.
- Check `sce_sys/param.json` for the actual title ID. Use the corresponding folder name. If the upstream title ID is already installed, do not register a second copy under that ID. A separate test app requires consistent application metadata and an unused title ID; simply renaming a folder is insufficient.
- Use your own compatible game data. For an already-working local port, preserve its `UserData/LibertyRecomp/game/` directory and all other required data. For initial game-data setup, the [pinned upstream build guide](https://github.com/elripalda/gta4-ps5/blob/85fb601a7c10133c43f87ca248d8cdbea8fa4cfe/ps5/BUILD.md#on-the-ps5) describes the app's `install/` folder for your own matching USA disc image and Title Update 8. Do not assume another region or version is compatible.

Example layout for the developer's separately prepared test app (other local builds use a different title ID):

```text
PPSA94014/
├── eboot.bin
├── sce_sys/
│   └── param.json
├── sce_module/
├── UserData/
│   └── LibertyRecomp/
│       └── game/       # your own compatible game data
└── ...                # keep all remaining local app files and directories
```

The whole `PPSA94014` folder is copied, not each directory separately. The game-data layout shown is for an already provisioned app; it is not a list of all required assets.

### 2A. Internal storage using FTP

1. Fully close the app. Confirm that the target path is not your original game or an existing app with a conflicting title ID.
2. Open your existing PS5 FTP service in a client such as FileZilla, using the console's own LAN address and FTP port. Set **Transfer → Transfer type → Binary**.
3. On the **local side**, navigate to the parent directory containing your prepared `PPSA94014` folder.
4. On the **remote side**, navigate to `/data/homebrew/` (create it if your homebrew setup does not already have it).
5. Upload the complete app folder. The example destination is `/data/homebrew/PPSA94014/eboot.bin`, with `sce_sys/` directly beside it — not `/data/homebrew/PPSA94014/PPSA94014/eboot.bin`.
6. Wait for the queue to finish and resolve failed transfers. Verify the app is complete before opening ShadowMount+.

### 2B. USB drive

1. Use a supported USB drive with sufficient free space. exFAT is a practical choice for files larger than the FAT32 file-size limit. Back up any data before formatting; formatting erases the drive.
2. On the USB's root, create `homebrew` if it does not already exist.
3. Copy your complete prepared app folder into it. Example on Windows: `G:\\homebrew\\PPSA94014\\eboot.bin`. Your drive letter and title ID may differ.
4. Safely eject the USB from your computer, then connect it to your PS5.
5. In **ShadowMount+ → Installation**, browse the detected USB storage, open `homebrew`, select the prepared app folder, and choose an available internal destination such as `/data/homebrew/` if offered. Start the copy/install operation and wait for it to finish. A folder installation copies and registers a source; it is not a retail PKG installation.
6. Alternatively, ShadowMount+ documents scanning supported external folders under `/mnt/usb0/homebrew/` through `/mnt/usb7/homebrew/`. If you choose to mount from USB rather than copy internally, confirm the actual USB slot and that the port can write its saves/settings. Keep the USB connected while in use. Do not register the USB and internal copies of the same title ID simultaneously.

USB folder discovery and copying are described in the [ShadowMount+ documentation](https://github.com/drakmor/ShadowMountPlus#game-locations-and-scanning). **This project's internal-storage test app has been used on hardware; USB launch and fresh USB installation have not been validated by the trainer author.** Copying to internal storage is the recommended first USB test. Available actions and labels vary with ShadowMount+ version.

### 3. Register and launch

1. Open **ShadowMount+ → Library → Scan** (or add the exact source path if it is not within an active scan root).
2. Find the title using the name in its local metadata. Verify its source and mount/register it if needed.
3. Launch the homebrew title from the PS5 home screen. Once its game data is ready, enter offline story mode and press **L3 + R3** to open Liberty Trainer.
4. If it does not appear, check the scan location, title ID, `eboot.bin`, `sce_sys/param.json`, nesting, available storage and the ShadowMount+ log. Do not delete or overwrite the original game to fix a scan error.

For an existing **working** Liberty Trainer app, do not transfer all your game data again: follow the executable-only update instructions above. First back up the existing executable and saves, and close the app before replacing its executable.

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
