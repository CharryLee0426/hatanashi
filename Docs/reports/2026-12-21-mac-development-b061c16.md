# Hatanashi package report

**Result: PASS**

- Commit: b061c16c1e00b457e4c46c7aafeae189b5f3ed70, 0 uncommitted files (read when BuildCookRun started)
- Target: Mac arm64, Development
- Machine: Apple M4 Pro (Mac16,11), 64 GB, macOS 27.0.1
- Started (UTC): 2026-12-22 06:25:35
- Engine: 5.8.4 at /Users/Shared/Epic Games/UE_5.8
- Game binary: Dist/Mac-Development/Hatanashi.app/Contents/MacOS/Hatanashi, arm64, SHA-256 b17284b3c9899b546108ae5ad7cac613418384777d3c383a889098c28cfbb5c7

| Step | Result | Detail | Seconds |
|---|---|---|---|
| doctor | PASS | no failures, 2 warnings | 1.2 |
| core tests | PASS | 52 tests | 16.0 |
| data check | PASS | data: PASS, 0 errors, 0 warnings | 0.1 |
| licence check | PASS | licences: PASS, 1766 binary files, 0 errors | 0.1 |
| editor build | PASS | exit code 0 | 11.5 |
| boot map | PASS | already present | 0.0 |
| package | PASS | exit code 0 | 116.8 |
| smoke test | PASS | the packaged game reported HATA_SMOKE PASS and sent a picture that is not a single colour | 13.2 |
| autoplay slice | PASS | without a screen, faster than real time, 0 pictures | 6.0 |
| autoplay boss | PASS | in real time, 19 pictures | 128.6 |
| autoplay death | PASS | without a screen, faster than real time, 0 pictures | 1.8 |
| autoplay save | PASS | without a screen, faster than real time, 0 pictures | 3.7 |

- Repeated start: autoplay-save-1: the first start died with signal 11 before its first line and was repeated

What the game said while it played `slice`:

```
NOTE plays with the keyboard
NOTE lets the enemies win in this room on purpose, to see a death and the hub after it
NOTE plays with a gamepad
SUMMARY 284 s of play, 2 runs, 12 rooms, 1 deaths, 1 fights with Gonzo, well visited
PASS slice: chapter 1 from a new game to the promotion, with a death and the hidden well
```

What the game said while it played `boss`:

```
NOTE plays with a gamepad
CHEAT skips the rooms before Gonzo
FRAMES average 23.01 ms (43 fps), slowest 1% 60.12 ms (17 fps), worst 121.14 ms, 5074 frames; the first second of every map is left out
FRAMES of that on average: game 1.20 ms, render thread 22.83 ms, graphics chip 22.72 ms, at 1280 x 720, quality 2 of 3, no frame limit but the screen's own
FRAMES average ms by place: room_ch1_gonzo_camp 24.9  22.0 hub 17.2
SUMMARY 127 s of play, 2 runs, 4 rooms, 1 deaths, 2 fights with Gonzo, well not visited
PASS boss: Gonzo fell and the promotion was shown
```

What the game said while it played `death`:

```
NOTE plays with the keyboard
NOTE lets the enemies win in this room on purpose, to see a death and the hub after it
NOTE plays with a gamepad
SUMMARY 46 s of play, 2 runs, 2 rooms, 1 deaths, 0 fights with Gonzo, well not visited
PASS death: died once, went through the hub and stands in the first room of the next run
```

What the game said while it played `save`:

```
NOTE plays with the keyboard
CHEAT starts the run with two boons: boon_blood_rush takes health and boon_jizo_bib gives a ward in every room that is entered
SUMMARY 19 s of play, 1 runs, 2 rooms, 0 deaths, 0 fights with Gonzo, well not visited
PASS save: quits in the middle of a fight: room_ch1_village_gate depth 2 health 90 coins 9 boons boon_blood_rush,boon_jizo_bib,boon_last_ember, ward 1 reward 0 enemies 3
NOTE came back as it was left: room_ch1_village_gate depth 2 health 90 coins 9 boons boon_blood_rush,boon_jizo_bib,boon_last_ember, ward 1 reward 0 enemies 3
SUMMARY 12 s of play, 0 runs, 1 rooms, 0 deaths, 0 fights with Gonzo, well not visited
PASS save: stops after the reward was taken: room_ch1_village_gate depth 2 health 83 coins 9 boons boon_blood_rush,boon_jizo_bib,boon_last_ember,boon_backstab, ward 0 reward 1 enemies 0
NOTE came back as it was left: room_ch1_village_gate depth 2 health 83 coins 9 boons boon_blood_rush,boon_jizo_bib,boon_last_ember,boon_backstab, ward 0 reward 1 enemies 0
SUMMARY 1 s of play, 0 runs, 1 rooms, 0 deaths, 0 fights with Gonzo, well not visited
PASS save: stopped in a fight and after a reward, and went on both times where the game was left
```

The smoke test covers start-up, one picture, data loading and one save round trip. A script that passed shows that the game can be finished by a program with quick reactions, not that it is fun or fair.

```
OK    Unreal Engine      5.8.4 (CL 58902052) at /Users/Shared/Epic Games/UE_5.8
WARN  macOS              27.0.1 on Apple Silicon, newer than the macOS 15 that Epic recommends for 5.8
WARN  Xcode              27.3.0 is newer than anything Epic lists for 5.8, support unknown; accepted by Apple_SDK.json
                         -> engine 5.8.4 or later is needed on macOS 27; if the build fails, install Xcode 26.1.1, or 26.6 on macOS 27, next to this one (Apple sign-in needed) and set DEVELOPER_DIR to its Contents/Developer
OK    Metal toolchain    Apple metal version 32023.928 (metalfe-32023.928.1)
OK    Python             3.9.6
OK    Disk space         7437 GB free (our thresholds: 60 GB to build, 150 GB to be comfortable)
OK    Git LFS            git-lfs/3.8.1
OK    CMake              cmake version 4.5.2
doctor: 6 OK, 2 WARN, 0 FAIL
```

Logs: Dist/Reports/20261222T062535Z-Mac-Development-logs
