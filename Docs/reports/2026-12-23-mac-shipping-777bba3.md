# Hatanashi package report

**Result: PASS**

- Commit: 777bba3aa839096df950e0ce86eac3d5168621c1, 0 uncommitted files (read when BuildCookRun started)
- Target: Mac arm64, Shipping
- Machine: Apple M4 Pro (Mac16,11), 64 GB, macOS 27.0.1
- Started (UTC): 2026-12-23 16:59:16
- Engine: 5.8.4 at /Users/Shared/Epic Games/UE_5.8
- Game binary: Dist/Mac-Shipping/Hatanashi-Mac-Shipping.app/Contents/MacOS/Hatanashi-Mac-Shipping, arm64, SHA-256 cd00686c894c53726bec9cdc12fb3caeec8438a1def85189fc439251244fcc3f

| Step | Result | Detail | Seconds |
|---|---|---|---|
| doctor | PASS | no failures, 2 warnings | 1.0 |
| core tests | PASS | 188 tests | 184.5 |
| data check | PASS | data: PASS, 0 errors, 0 warnings | 0.1 |
| licence check | PASS | licences: PASS, 3459 binary files, 0 errors | 0.2 |
| editor build | PASS | exit code 0 | 4.3 |
| boot map | PASS | already present | 0.0 |
| package | PASS | exit code 0 | 125.8 |
| smoke test | PASS | the packaged game reported HATA_SMOKE PASS and sent a picture that is not a single colour | 13.2 |
| autoplay slice | PASS | without a screen, faster than real time, 0 pictures | 5.9 |
| autoplay boss | PASS | in real time, 10 pictures | 81.8 |
| autoplay death | PASS | without a screen, faster than real time, 0 pictures | 1.6 |
| autoplay save | PASS | without a screen, faster than real time, 0 pictures | 3.0 |
| autoplay ch2 | PASS | without a screen, faster than real time, 0 pictures | 5.7 |

What the game said while it played `slice`:

```
NOTE plays with the keyboard
NOTE lets the enemies win in this room on purpose, to see a death and the hub after it
NOTE plays with a gamepad
SUMMARY 296 s of play, 2 runs, 12 rooms, 1 deaths, 1 fights with boss_gonzo, well visited
PASS slice: chapter 1 from a new game to the promotion, with a death and the hidden well
```

What the game said while it played `boss`:

```
NOTE plays with a gamepad
CHEAT skips the rooms before boss_gonzo
FRAMES average 19.97 ms (50 fps), slowest 1% 21.75 ms (46 fps), worst 30.86 ms, 3417 frames; the first second of every map is left out
FRAMES of that on average: game 0.64 ms, render thread 15.31 ms, graphics chip 18.03 ms, at 1280 x 720, quality 2 of 3, no frame limit but the screen's own
FRAMES average ms by place: room_ch1_gonzo_camp 20.0  19.9
SUMMARY 80 s of play, 1 runs, 2 rooms, 0 deaths, 1 fights with boss_gonzo, well not visited
PASS boss: boss_gonzo fell and the promotion was shown
```

What the game said while it played `death`:

```
NOTE plays with the keyboard
NOTE lets the enemies win in this room on purpose, to see a death and the hub after it
NOTE plays with a gamepad
SUMMARY 43 s of play, 2 runs, 2 rooms, 1 deaths, 0 fights with boss_gonzo, well not visited
PASS death: died once, went through the hub and stands in the first room of the next run
```

What the game said while it played `save`:

```
NOTE plays with the keyboard
CHEAT starts the run with two boons: boon_blood_rush takes health and boon_jizo_bib gives a ward in every room that is entered
SUMMARY 21 s of play, 1 runs, 2 rooms, 0 deaths, 0 fights with boss_gonzo, well not visited
PASS save: quits in the middle of a fight: room_ch1_sister_house depth 2 health 90 coins 9 boons boon_blood_rush,boon_jizo_bib,boon_ferry_coin, ward 1 reward 0 enemies 3
NOTE came back as it was left: room_ch1_sister_house depth 2 health 90 coins 9 boons boon_blood_rush,boon_jizo_bib,boon_ferry_coin, ward 1 reward 0 enemies 3
SUMMARY 13 s of play, 0 runs, 1 rooms, 0 deaths, 0 fights with boss_gonzo, well not visited
PASS save: stops after the reward was taken: room_ch1_sister_house depth 2 health 90 coins 9 boons boon_blood_rush,boon_jizo_bib,boon_ferry_coin,boon_spear_tip, ward 0 reward 1 enemies 0
NOTE came back as it was left: room_ch1_sister_house depth 2 health 90 coins 9 boons boon_blood_rush,boon_jizo_bib,boon_ferry_coin,boon_spear_tip, ward 0 reward 1 enemies 0
SUMMARY 1 s of play, 0 runs, 1 rooms, 0 deaths, 0 fights with boss_gonzo, well not visited
PASS save: stopped in a fight and after a reward, and went on both times where the game was left
```

What the game said while it played `ch2`:

```
CHEAT begins with a save in which every chapter before this one has been cleared
NOTE plays with the keyboard
SUMMARY 274 s of play, 1 runs, 10 rooms, 0 deaths, 1 fights with boss_gensai, well not visited
PASS ch2: ch2 from the ferry to the fall of boss_gensai, in 1 runs
```

What the packaged game drew, reduced to at most 320 pixels in width:

The smoke test covers start-up, one picture, data loading and one save round trip. A script that passed shows that the game can be finished by a program with quick reactions, not that it is fun or fair.

```
OK    Unreal Engine      5.8.4 (CL 58902052) at /Users/Shared/Epic Games/UE_5.8
WARN  macOS              27.0.1 on Apple Silicon, newer than the macOS 15 that Epic recommends for 5.8
WARN  Xcode              27.3.0 is newer than anything Epic lists for 5.8, support unknown; accepted by Apple_SDK.json
                         -> engine 5.8.4 or later is needed on macOS 27; if the build fails, install Xcode 26.1.1, or 26.6 on macOS 27, next to this one (Apple sign-in needed) and set DEVELOPER_DIR to its Contents/Developer
OK    Metal toolchain    Apple metal version 32023.928 (metalfe-32023.928.1)
OK    Python             3.9.6
OK    Disk space         7136 GB free (our thresholds: 60 GB to build, 150 GB to be comfortable)
OK    Git LFS            git-lfs/3.8.1
OK    CMake              cmake version 4.5.2
doctor: 6 OK, 2 WARN, 0 FAIL
```

Logs: Dist/Reports/20261223T165916Z-Mac-Shipping-logs

## Starts

The same app was then started 30 times without a window (`-HataSmoke -RenderOffscreen`): 30 of 30 ended with `HATA_SMOKE PASS`, median 4.1 s, longest 4.3 s.
