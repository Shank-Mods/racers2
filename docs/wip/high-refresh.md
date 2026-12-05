# High refresh rates: feasibility (2026-12-03, static research, not started)

Verdict: smooth 120/144 Hz drawing is feasible and low risk with the logic
unchanged; running the logic itself faster is high effort and high risk.

## How the original times things
- Logic runs at a fixed 30 steps/s: ApplicationPrimaryFrameRate returns 30
  (applicationruntime.cpp:105; the engine base class returns 60). Derived
  globals in simulationtiming.cpp (g_simulationFrameRate 0x00579140, step
  1/30 at 0x005790d0, ms 0x00579114, 30/rate scale 0x00579128).
- RunGameInstance (0x004c3040) -> AdvanceGameFrame (0x004a3aa0): steps while
  NeedsSimulationStep (0x004a3840) says the logic is behind (no max; stops
  catching up after 1 s without drawing), then draws ONCE per loop with an
  interpolation factor 0..1.
- Interpolation already exists: PrepareComponents (0x004e6a00) captures each
  component's transform (0x0042f190) before a step; UpdateComponents
  (0x004aa7b0) blends position linearly and orientation with
  Quaternion::Interpolate (0x004a5780). Covers cars, wheels, car bricks,
  characters' bodies, weapons, pickups, the HUD arrow and the camera.
- No race logic uses real frame time (only pause, loading bar, statistics,
  profiler, random seeds, DirectPlay timestamps).
- Input is polled on a multimedia timer and stored per logic step, so higher
  draw rates don't lower input lag.
- Display: fullscreen defaults to 60 Hz unless `/hz N` (FindBestDisplayMode
  0x004ada60 needs an exact match, else falls back); VSync on by default
  (PRESENT_INTERVAL_ONE); windowed uses interval 0 (uncapped, busy loop).

## Checked in stage 7b (2026-12-05)
- The menu highlight flash (`160 + 95 sin(3 pi t)`) advances on the 30 Hz
  step, so it is the same at any frame rate; at 2400 fps it only looked
  stuck because pictures 2 s apart (3 periods) show the same phase.
- Real-time users (pause overlays: `GlobalPauseController::Update`) take
  deltas of a float clock that telescope, so high frame rates lose no
  time; a float animation time stops growing only after hours of one
  screen at thousands of frames a second.
- The SDL/GL build now waits for vsync in a window by default (`FrameCap`,
  `docs/renderer-port.md` 3.11), which is step 1 of option (a) below for
  that build.

## Still stepping at 30 Hz (not interpolated)
Particles (smoke, sparkles, dust, flame trails, fireworks, explosions,
geysers), skid marks, animated textures / material animators
(UpdateAnimatedResources 0x004c0910), water and sea, rain, snow, lightning,
shooting stars, sun flare intensity, HUD overlay animation, ghost car pose,
non-component limb posing.

## Option (a): high-refresh drawing, logic unchanged (recommended)
1. Default fullscreen refresh to the desktop rate (or `/hz`), optional frame
   limiter / VSync for windowed, a short yield to stop pinning a CPU core.
2. Extend interpolation system by system (draw-side only): particles, skid
   marks, ghost car, phase-driven water/material animation, HUD fades, limbs.
Deterministic; network and recorded input unaffected.

## Option (b): logic faster than 30 Hz (not recommended except as research)
Unscaled per-step multipliers (car angular damping x0.8, sleep damping,
spark/firework drag, smoke growth, per-step particle velocities, frame
counters, ghost recording every 3rd step), handling/AI tuned at 30 Hz,
lock-step network and recorded input counted in steps, regression baselines.
If ever done: an off-by-default `/simrate N`, marked as changing gameplay.
