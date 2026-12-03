# Adventure milestone saves (test data)

`GameSave` files written by the rebuild during Adventure tests, so a test can
start at a point in the story instead of playing up to it. They hold no
names or other personal text; besides the Adventure slot they carry the
settings block (unlocks, options) of the PC the test ran on.

Load one without touching the user's own save:

```powershell
.venv\Scripts\python.exe tools\fork\quick_test.py --save tools\fork\saves\adventure-sandy-story7.GameSave `
    --game-args "/warp" --keys "14:tap RETURN; 17:tap RETURN; 19:tap DOWN; 20:tap RETURN; 23:tap LEFT; 24:tap RETURN" --seconds 60
```

quick_test copies the file into the run's own user folder (fork option
`/savedir`, see `docs/testing.md`); the keys pick 1 Player > Adventure >
CONTINUE GAME > yes. The island is up about 26 s after the start. Never copy
these over `Documents\Games\LEGO Racers 2\Saved Games\GameSave`.

| File | Where it starts | Written by |
| --- | --- | --- |
| `adventure-sandy-story7.GameSave` | Sandy Bay, story step 7: all four Sandy Bay challenges won, 4 bricks, arrow at Sparky's jetty (save question, then the jump menu: `tools/fork/keys/adventure-load-dino.keys`) | SAVE GAME YES at the jetty, 2026-12-02 |
| `adventure-dino-cheat1.GameSave` | Dino Island (loads there, about 40 s after the start: Sparky's arrival scene, then free driving at the temple). The original's cheat codes 1 and 13 were typed on the island before saving: all worlds unlocked and every world's four tracks **and boss marked won** (cheat 1 sets the boss bits too, so a boss race won from here plays no boss scene). Good for reaching any world quickly, not for the story's own boss path | Sparky's "back to Sandy Bay?" NO, then SAVE GAME YES at Dino hot spot 8, 2026-12-03 |
| `adventure-dino-start.GameSave` | Dino Island at its start, no cheats: Sandy Bay's four challenges won, none of Dino's tracks yet. Loads onto Dino (free driving about 41 s after the start); F6 then walks the hot spots 0-3 (tracks 1-4) and 4 (the boss) | Sandy story-7 save, Sparky's jump to Dino, then "back to Sandy Bay?" NO and SAVE GAME YES at Dino hot spot 8, 2026-12-03 |
| `adventure-dino-done.GameSave` | Dino Island completed by racing (`/autodrive /autowin`): four tracks and the boss won, boss scene and "world completed" seen, 8/35 bricks. Loads onto Dino (the world-completed scene plays again on arrival, as in retail: `GetFoyerSceneIndex` `0x00411a30`) | Same jump point, after the boss win, 2026-12-03 |
| `adventure-mars-start.GameSave` | Mars at its start: Sandy Bay and Dino Island completed, no Mars track yet. Loads onto Mars | From `adventure-dino-done`: back to Sandy Bay, Sparky at hot spot 11 ("Travel to Mars?" YES), MARS movie, car builder (first garage car), then "back to Sandy Bay?" NO and SAVE GAME YES at Mars hot spot 8, 2026-12-03 |
| `adventure-mars-done.GameSave` | Mars completed by racing (`/autodrive /autowin`): four tracks and the boss. Loads onto Mars | Mars hot spot 8 after the boss win, 2026-12-03 |
| `adventure-arctic-start.GameSave` | Arctic at its start (Sandy Bay, Dino and Mars done, 12 bricks). Loads onto Arctic | From `adventure-mars-done`: back to Sandy Bay, Sparky at the helipad (hot spot 9, "... WORLD. DO YOU WANT TO GO NOW?" YES), ARCTIC movie, car builder, then NO / SAVE GAME YES at Arctic hot spot 8, 2026-12-03 |
| `adventure-arctic-done.GameSave` | Arctic completed by racing (`/autodrive /autowin`): Sandy Bay, Dino, Mars and Arctic done. Loads onto Arctic | Arctic hot spot 8 after the boss win, 2026-12-03 |
| `adventure-xalax-start.GameSave` | Xalax at its start (the other four worlds done, 16 bricks). Loads onto Xalax | From `adventure-arctic-done`: back to Sandy Bay, hot spot 12 ("To Xalax!" YES), XALAX movie, car builder, then NO / SAVE GAME YES at Xalax hot spot 8, 2026-12-03 |
| `adventure-complete.GameSave` | The Adventure finished: Xalax's boss beaten, end movie and credits seen, 20/35 bricks. Loads onto Xalax (world completed) | Xalax hot spot 8 after the credits, 2026-12-03 |
