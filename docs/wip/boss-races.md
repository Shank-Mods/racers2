# Boss races (work in progress)

Branch `worktree-agent-a74a6c96ccedadbb6` (based on `work/thiscall-windows` at
`adaf022`). Drafts only: every file is compile-checked with
`tools/fork/compile_one.py`, nothing has been linked or run yet.

## Which boss is which

Track 5 of worlds 1-4 is the boss track. The boss is not an object of the
world file: `PrepareSecondarySessionPlayers` (`0x00428650`) gives every
computer racer a racer type from the world when the session mode is 6 (a boss
race, set by the foyer manager's state 4) and the track is 5, and makes it a
two-racer race:

| World | `/race N` | World file | Boss racer type | Racer class | AI object |
|---|---|---|---|---|---|
| 1 Arctic | 1 | `ARCTIC.WRL` | 4 | LegoBergRacer (`0x0043e0e0`) | cBergAIObject (`0x00453430`) |
| 2 Adventurers | 2 | `DINO.WRL` | 5 | LegoNormalRacer (a car) | cCarAIObject (bonus weapon kind 8 every few seconds) |
| 3 Mars (LOM) | 3 | `MARS.WRL` | 2 | LegoMechRacer (`0x00445ef0`) | cMechAIObject (`0x004598c0`) |
| 4 Xalax | 4 | `CARCRAZE.WRL` | 6 | LegoNormalRacer (a car) | cCarAIObject |

Types 5 and 6 get fixed driver gains (+0x338..+0x340) in the same routine;
type 5 is the cCarAIObject "bonus racer" that demands and fires weapon kind 8.

Classes the "Track 5" layer of each world asks for (from the saved world
files, `tools/fork/gtc_extract.py` + a record parser; layer = template flags
bits 5..12, the layer manager's group masks at template +0x2f8):

- Arctic (layers 7, 14, 23): cAIQuad, cAISection, cAISupervisor, cCheckPoint,
  cCheckPointSupervisor, cCinematicCamera, cDirectionalLight, cFoyerStartPos,
  cGeneralMobile, cGeneralStatic, cKillBox, cKillSphere, cMapMarker,
  cRaceStartPos, cScriptTrigger, cSkeleton, cSkyBox, cSpinner, cSpline,
  cThePits, cWeaponPickup.
- Adventurers (layers 5, 11, 12, 13, 15): as above plus cLegoStomperMech,
  cSplineSkeleton; no cKillSphere.
- Mars (layers 9, 10, 25): as Arctic plus cClouds, cSunFlare; no cKillBox,
  cKillSphere.
- Xalax (layers 9, 10, 18, 19, 21, 26, 27): adds cCinematicTarget,
  cFlareCircle, cLegoTerrain, cMiniFig, cModelAndSpotLight, cSplineLinker,
  cSpotLightLinker, cThrusterMobile.

No world asks for cBergAIObject or cMechAIObject by record: the boss racers
create them by name in their own setup (racer +0x90 before
`LegoRacer::Initialize`). The track sweep of 2026-11-29 already ran all four
track 5 layers as normal races, so the world classes are all present.

## Status

See the list below; it is kept up to date with each commit.

## How to test

(filled in once the `/race` option sets up a boss race)
