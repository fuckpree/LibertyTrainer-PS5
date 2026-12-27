# Source notes

The source snapshots in `versions/` preserve each experimental trainer stage:

- `v0.1/`: local damage and weapon-ammo guards plus controller overlay.
- `v0.2/`: wanted level queue and readout.
- `full/`: expanded menu and native bridge, model streaming, road spawns, time/weather, saved positions.
- `teleport/`: current menu and bridge with fixed marker lookup and occupied road-vehicle teleport.

The unified installer composes these patches locally, checking the exact pinned upstream commit and known source fingerprints. Native registration pairs are generated from the local checkout only. Never ship that generated index or game code as part of this project.

The bridge runs on the existing game script native dispatch path, validates story mode and active local player identity, resolves registered native names, then constructs an isolated argument frame. Rendering stays in the existing overlay. Pending requests are bound to the current script and player context. The trainer does not patch the system firmware or require a network service.

## Reference material

- Pinned port: https://github.com/elripalda/gta4-ps5/tree/85fb601a7c10133c43f87ca248d8cdbea8fa4cfe
- GTA IV native signature reference: https://github.com/HazardX/gta4_scripthookdotnet/blob/master/ScriptHookDotNet/ScriptingOrig.h
- GTA IV radar identifiers: https://wiki.gtaconnected.com/Resources/GTAIV/RadarBlips
- Coordinate blip: https://happinessmp.net/natives/GET_BLIP_COORDS/
- Collision and ground: https://happinessmp.net/natives/REQUEST_COLLISION_AT_POSN/ and https://happinessmp.net/natives/GET_GROUND_Z_FOR_3D_COORD/
- Scene loading: https://happinessmp.net/natives/LOAD_SCENE/
- Vehicle coordinates: https://happinessmp.net/natives/SET_CAR_COORDINATES/

The script VM and native registration/dispatch anchors were inspected at the pinned source revision. Host fixtures use synthetic data; they do not contain retail game source or actual game memory. Actual console stability must be established through controlled testing.
