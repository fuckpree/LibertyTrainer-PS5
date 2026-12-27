# Liberty Trainer · PS5

An unofficial, controller-driven trainer for the GTA IV PS5 recompilation port. Built for **offline story mode**. No online hooks, cheat database, proprietary game files, game binaries, soundtrack, console keys, or prebuilt PKG are distributed.

**Current source release: Full Edition — Teleport Update (experimental).**

The earlier Full Edition was built and played on the project owner's PS5. The newer waypoint/vehicle teleport paths pass synthetic host tests but have not yet been confirmed on physical hardware. Treat new teleport features as a beta; back up your saves before testing.

## Features

| Menu | Options |
|---|---|
| Player | Damage shield, restore health, armour, money |
| Weapons | No ammo consumption, weapon grants, starter loadout |
| Vehicles | Repair, clean, paint, unlock, model spawner |
| Wanted | Clear wanted level, never wanted, set 1–6 stars |
| Teleport | Personal map waypoint, fixed mission destination, save/return location, short forward move |
| World | Time presets and weather |
| Settings | Three accent colours, native availability check, disable all toggles |

Vehicle teleport moves the occupied road vehicle rather than separately moving its driver. The new teleport code looks for fixed markers, requests scene/collision data, checks a nearby landing point, and cancels if the character, vehicle or marker changes. It excludes passengers, boats, aircraft, moving entity objectives and unsupported UI-only markers. A safe point near a marker is not necessarily the exact trigger location.

### Controller

- **L3 + R3:** toggle the trainer.
- **D-pad up/down:** navigate.
- **Cross:** select or toggle.
- **Circle:** go back or close.
- **Settings → Disable all toggles:** reset persistent cheats.

## Compatibility

This is a **source modification**, not a retail PKG, ASI plugin, or standalone game. It targets the locally supplied, already-working [GTA IV PS5 port](https://github.com/elripalda/gta4-ps5) at exactly commit `85fb601a7c10133c43f87ca248d8cdbea8fa4cfe` (source title ID `PPSA94004`). The developer's separate test app was `PPSA94014`. Do not assume these identifiers exist on your console.

Requirements: Linux (Ubuntu 24.04 or WSL2), the pinned source checkout you are authorized to use, a configured PS5 build with Ninja/CMake and the existing built Plume/PS5 SDK. See the [pinned upstream build guide](https://github.com/elripalda/gta4-ps5/blob/85fb601a7c10133c43f87ca248d8cdbea8fa4cfe/ps5/BUILD.md) for its configuration prerequisites. Use your own legitimate game files and existing local installation. The trainer does not supply or fetch them.

## Quick installation: USB or internal storage

**Start with a complete, locally prepared Liberty Trainer application folder.** The GitHub source ZIP is not that folder and cannot be installed directly. Follow the [local build quick start](#quick-start) below once to produce your trainer executable. Use the locally built port folder (or a separately prepared, already-working homebrew app), your own compatible game data, and the local trainer executable.

| Method | Where the complete app folder goes |
|---|---|
| FTP / internal storage | `/data/homebrew/<TITLE_ID>/` |
| USB drive | `USB:/homebrew/<TITLE_ID>/` (seen by the PS5 as, for example, `/mnt/usb0/homebrew/<TITLE_ID>/`) |

The title ID must match the app's own `sce_sys/param.json`. The developer's separate test app is `PPSA94014`; the upstream local build uses `PPSA94004`. Never register two applications with the same title ID or overwrite your original installed game.

After copying the folder, open **ShadowMount+ → Library → Scan**. If transferring from USB to internal storage, open **Installation**, browse the USB drive, select the complete app folder, and choose a writable internal destination. The existing internal-folder workflow was tested; USB installation is documented by ShadowMount+ but has not been tested with Liberty Trainer on hardware.

See the [step-by-step installation guide with the exact folder layout and FTP/USB instructions](docs/INSTALL.md#copy-a-prepared-app-folder). No downloadable ready-to-play PKG or game files are included in this repository.

## Quick start

Clone **this source-only trainer repository** next to your already-prepared checkout:

```bash
git clone https://github.com/fuckpree/LibertyTrainer-PS5.git
cd LibertyTrainer-PS5

# Check compatibility without editing anything:
python3 tools/apply_current.py /path/to/your/gta4-ps5-checkout

# Patch, rebuild, run the existing local packaging step,
# and stage the new eboot.bin + checksum in a NEW directory:
BUILD_JOBS=2 bash tools/build_local.sh \
  /path/to/your/gta4-ps5-checkout \
  /path/to/your/built/ps5-plume-triangle \
  /path/to/new/LibertyTrainer-output
```

The unified installer recognizes clean pinned source, exact v0.1/v0.2, and the exact Full Edition. It leaves a timestamped backup of any changed source files and an existing eboot. If already current, it does not rewrite the source. Refuses unknown revision or incompatible modifications. It does not reset your existing build, transfer data, install anything on the console or ask for credentials.

The package step runs within your existing local source checkout. Only the newly built eboot and checksum are staged by the script; no downloadable all-in-one game PKG is generated here. The full port app, any installed game data, and local build artifacts remain on your machine. Do not upload them to this repository.

See [installation and recovery](docs/INSTALL.md) for safe deployment.

## Test and contribute

```bash
bash tools/test_host.sh
```

The host tests exercise the menu, scoped guard logic, native-call ABI mocks, fixed waypoint selection, collision waits, occupied-car movement, and cancellation. They do not execute the retail game or reproduce the PS5 runtime.

Bug reports: please include the trainer revision, source commit, console firmware, whether you were in a mission or free roam, seat context, exact status shown by the menu, and a redacted log excerpt. Never attach game files, accounts, licenses, IP addresses, or full save data.

See [changelog](CHANGELOG.md) and [source notes](docs/ARCHITECTURE.md).

## Attribution and license

The original Liberty Trainer code and patch tooling are offered under GPL-3.0-or-later; see [LICENSE](LICENSE). The upstream port, RexGlue, PS5 SDK, Plume and other dependencies remain subject to their respective licenses. Short source anchors in the patch scripts identify where to insert the trainer into a locally supplied checkout; no upstream generated game code or proprietary files are included.

This independent community project is not affiliated with Rockstar Games, Take-Two, or Sony.
