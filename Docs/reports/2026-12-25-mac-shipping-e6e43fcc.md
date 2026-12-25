# Hatanashi package report

**Result: PASS**

- Commit: e6e43fcc0d54833d64ece64b333e42b94174c1a5, 0 uncommitted files (read when BuildCookRun started)
- Target: Mac arm64, Shipping
- Machine: Apple M4 Pro (Mac16,11), 64 GB, macOS 27.0.1
- Started (UTC): 2026-12-25 08:02:03
- Engine: 5.8.4 at /Users/Shared/Epic Games/UE_5.8
- Game binary: Dist/Mac-Shipping/Hatanashi-Mac-Shipping.app/Contents/MacOS/Hatanashi-Mac-Shipping, arm64, SHA-256 6067f490052984aa88fefdd10fa31106de08d99400bd016ea214beae38211899

Flow check: NOT RUN. Only a Development package has it, see --flow-check.

| Step | Result | Detail | Seconds |
|---|---|---|---|
| doctor | PASS | no failures, 2 warnings | 1.3 |
| core tests | PASS | 435 tests | 439.4 |
| data check | PASS | data: PASS, 0 errors, 0 warnings | 0.5 |
| licence check | PASS | licences: PASS, 6200 binary files, 0 errors | 0.4 |
| editor build | PASS | exit code 0 | 4.1 |
| boot map | PASS | already present | 0.0 |
| package | PASS | exit code 0 | 236.4 |
| smoke test | PASS | the packaged game reported HATA_SMOKE PASS and sent a picture that is not a single colour | 20.3 |
| autoplay slice | PASS | without a screen, faster than real time, 0 pictures | 7.3 |
| autoplay boss | PASS | in real time, 10 pictures | 79.3 |
| autoplay death | PASS | without a screen, faster than real time, 0 pictures | 2.1 |
| autoplay save | PASS | without a screen, faster than real time, 0 pictures | 3.8 |
| autoplay ch2 | PASS | without a screen, faster than real time, 0 pictures | 6.8 |
| autoplay save_ch2 | PASS | without a screen, faster than real time, 0 pictures | 6.9 |
| autoplay ferry_ch2 | PASS | without a screen, faster than real time, 0 pictures | 4.1 |
| autoplay ch3 | PASS | without a screen, faster than real time, 0 pictures | 9.4 |
| autoplay save_ch3 | PASS | without a screen, faster than real time, 0 pictures | 6.6 |
| autoplay ferry_ch3 | PASS | without a screen, faster than real time, 0 pictures | 3.6 |
| autoplay ch4 | PASS | without a screen, faster than real time, 0 pictures | 10.5 |
| autoplay save_ch4 | PASS | without a screen, faster than real time, 0 pictures | 8.7 |
| autoplay ferry_ch4 | PASS | without a screen, faster than real time, 0 pictures | 6.1 |
| autoplay damage | PASS | without a screen, faster than real time, 0 pictures | 3.3 |

What the game said while it played `slice`:

```
NOTE plays with the keyboard
NOTE lets the enemies win in this room on purpose, to see a death and the hub after it
NOTE plays with a gamepad
SUMMARY 291 s of play, 2 runs, 12 rooms, 1 deaths, 1 fights with boss_gonzo, hidden room visited, at most 5 bodies at once and 4 with a boss
PASS slice: chapter 1 from a new game to the promotion, with a death and the hidden well
```


What the game said while it played `boss`:

```
NOTE plays with a gamepad
CHEAT skips the rooms before boss_gonzo
FRAMES average 18.07 ms (55 fps), slowest 1% 27.02 ms (37 fps), worst 37.69 ms, 3675 frames; the first second of every map is left out
FRAMES of that on average: game 0.84 ms, render thread 13.27 ms, graphics chip 41.98 ms, at 1280 x 720, quality 2 of 3, no frame limit but the screen's own
FRAMES average ms by place, and in brackets from one frame to the next, which is what one feels: after_the_run 18.8 (2.8) room_ch1_gonzo_camp 17.9 (3.6)
SUMMARY 78 s of play, 1 runs, 2 rooms, 0 deaths, 1 fights with boss_gonzo, hidden room not visited, at most 0 bodies at once and 4 with a boss
PASS boss: boss_gonzo fell and the promotion was shown
```


What the game said while it played `death`:

```
NOTE plays with the keyboard
NOTE lets the enemies win in this room on purpose, to see a death and the hub after it
NOTE plays with a gamepad
SUMMARY 44 s of play, 2 runs, 2 rooms, 1 deaths, 0 fights with boss_gonzo, hidden room not visited, at most 4 bodies at once and 0 with a boss
PASS death: died once, went through the hub and stands in the first room of the next run
```


What the game said while it played `save`:

```
NOTE plays with the keyboard
CHEAT starts the run with two boons: boon_blood_rush takes health and boon_jizo_bib gives a ward in every room that is entered
SUMMARY 21 s of play, 1 runs, 2 rooms, 0 deaths, 0 fights with boss_gonzo, hidden room not visited, at most 4 bodies at once and 0 with a boss
PASS save: quits in the middle of a fight: room_ch1_burning_lane depth 2 health 90 coins 9 boons boon_blood_rush,boon_jizo_bib,boon_ferry_coin, ward 1 reward 0 enemies 3
NOTE came back as it was left: room_ch1_burning_lane depth 2 health 90 coins 9 boons boon_blood_rush,boon_jizo_bib,boon_ferry_coin, ward 1 reward 0 enemies 3
SUMMARY 18 s of play, 0 runs, 1 rooms, 0 deaths, 0 fights with boss_gonzo, hidden room not visited, at most 4 bodies at once and 0 with a boss
PASS save: stops after the reward was taken: room_ch1_burning_lane depth 2 health 90 coins 9 boons boon_blood_rush,boon_jizo_bib,boon_ferry_coin,boon_grudge_mark, ward 1 reward 1 enemies 0
NOTE came back as it was left: room_ch1_burning_lane depth 2 health 90 coins 9 boons boon_blood_rush,boon_jizo_bib,boon_ferry_coin,boon_grudge_mark, ward 1 reward 1 enemies 0
SUMMARY 1 s of play, 0 runs, 1 rooms, 0 deaths, 0 fights with boss_gonzo, hidden room not visited, at most 0 bodies at once and 0 with a boss
PASS save: stopped in a fight and after a reward, and went on both times where the game was left
```


What the game said while it played `ch2`:

```
CHEAT begins with a save in which every chapter before this one has been cleared
NOTE plays with the keyboard
NOTE met more than a plain fight in: room_ch2_range goal 1, room_ch2_sugino goal 2
SUMMARY 278 s of play, 1 runs, 10 rooms, 0 deaths, 1 fights with boss_gensai, hidden room not in this chapter, at most 5 bodies at once and 2 with a boss
PASS ch2: ch2 from the ferry to the fall of boss_gensai, in 1 runs
```


What the game said while it played `save_ch2`:

```
CHEAT begins with a save in which every chapter before this one has been cleared
NOTE plays with the keyboard
CHEAT starts the run with two boons: boon_blood_rush takes health and boon_jizo_bib gives a ward in every room that is entered
SUMMARY 37 s of play, 1 runs, 2 rooms, 0 deaths, 0 fights with boss_gensai, hidden room not in this chapter, at most 3 bodies at once and 0 with a boss
PASS save_ch2: quits in the middle of a fight: room_ch2_drill_yard depth 2 health 99 coins 15 boons boon_blood_rush,boon_jizo_bib,boon_grudge_mark, ward 1 reward 0 enemies 2
NOTE came back as it was left: room_ch2_drill_yard depth 2 health 99 coins 15 boons boon_blood_rush,boon_jizo_bib,boon_grudge_mark, ward 1 reward 0 enemies 2
SUMMARY 14 s of play, 0 runs, 1 rooms, 0 deaths, 0 fights with boss_gensai, hidden room not in this chapter, at most 3 bodies at once and 0 with a boss
PASS save_ch2: stops after the reward was taken: room_ch2_drill_yard depth 2 health 99 coins 15 boons boon_blood_rush,boon_jizo_bib,boon_grudge_mark,boon_powder_count, ward 0 reward 1 enemies 0
NOTE came back as it was left: room_ch2_drill_yard depth 2 health 99 coins 15 boons boon_blood_rush,boon_jizo_bib,boon_grudge_mark,boon_powder_count, ward 0 reward 1 enemies 0
NOTE lets the enemies win in this room on purpose, to see a death and the hub after it
SUMMARY 50 s of play, 0 runs, 3 rooms, 1 deaths, 0 fights with boss_gensai, hidden room not in this chapter, at most 4 bodies at once and 0 with a boss
PASS save_ch2: quits at the ferry: no run, 2 runs, 1 deaths, rank 1, 11 flags, 56 lines heard, 2 chapters
NOTE came back as it was left: no run, 2 runs, 1 deaths, rank 1, 11 flags, 56 lines heard, 2 chapters
NOTE plays with the keyboard
SUMMARY 14 s of play, 1 runs, 1 rooms, 0 deaths, 0 fights with boss_gensai, hidden room not in this chapter, at most 0 bodies at once and 0 with a boss
PASS save_ch2: stopped at the ferry, found it as he had left it and set out from there
```


What the game said while it played `ferry_ch2`:

```
CHEAT begins with a save in which every chapter before this one has been cleared
NOTE plays with the keyboard
CHEAT skips the rooms before boss_gensai
CHEAT gets his health back after every blow, until boss_gensai has fallen
NOTE plays with a gamepad
SUMMARY 151 s of play, 2 runs, 3 rooms, 0 deaths, 1 fights with boss_gensai, hidden room not in this chapter, at most 0 bodies at once and 3 with a boss
PASS ferry_ch2: after ch2 back at the ferry, chose ch3 out of 3 chapters there and stands in the first room of it
```


What the game said while it played `ch3`:

```
CHEAT begins with a save in which every chapter before this one has been cleared
NOTE plays with the keyboard
NOTE lets him run to the bell
NOTE met more than a plain fight in: room_ch3_nameless_mound goal 6, room_ch3_ledger_outer goal 3
SUMMARY 393 s of play, 1 runs, 12 rooms, 0 deaths, 1 fights with boss_twins, hidden room visited, at most 6 bodies at once and 3 with a boss
PASS ch3: ch3 from the ferry to the fall of boss_twins, in 1 runs
```


What the game said while it played `save_ch3`:

```
CHEAT begins with a save in which every chapter before this one has been cleared
NOTE plays with the keyboard
CHEAT starts the run with two boons: boon_blood_rush takes health and boon_jizo_bib gives a ward in every room that is entered
SUMMARY 48 s of play, 1 runs, 2 rooms, 0 deaths, 0 fights with boss_twins, hidden room not visited, at most 5 bodies at once and 0 with a boss
PASS save_ch3: quits in the middle of a fight: room_ch3_old_field depth 2 health 108 coins 15 boons boon_blood_rush,boon_jizo_bib,boon_ferry_coin, ward 1 reward 0 enemies 4
NOTE came back as it was left: room_ch3_old_field depth 2 health 108 coins 15 boons boon_blood_rush,boon_jizo_bib,boon_ferry_coin, ward 1 reward 0 enemies 4
SUMMARY 17 s of play, 0 runs, 1 rooms, 0 deaths, 0 fights with boss_twins, hidden room not visited, at most 5 bodies at once and 0 with a boss
PASS save_ch3: stops after the reward was taken: room_ch3_old_field depth 2 health 83 coins 15 boons boon_blood_rush,boon_jizo_bib,boon_ferry_coin,boon_sheath_breath, ward 0 reward 1 enemies 0
NOTE came back as it was left: room_ch3_old_field depth 2 health 83 coins 15 boons boon_blood_rush,boon_jizo_bib,boon_ferry_coin,boon_sheath_breath, ward 0 reward 1 enemies 0
NOTE lets the enemies win in this room on purpose, to see a death and the hub after it
SUMMARY 37 s of play, 0 runs, 2 rooms, 1 deaths, 0 fights with boss_twins, hidden room not visited, at most 5 bodies at once and 0 with a boss
PASS save_ch3: quits at the ferry: no run, 2 runs, 1 deaths, rank 2, 14 flags, 72 lines heard, 3 chapters
NOTE came back as it was left: no run, 2 runs, 1 deaths, rank 2, 14 flags, 72 lines heard, 3 chapters
NOTE plays with the keyboard
SUMMARY 14 s of play, 1 runs, 1 rooms, 0 deaths, 0 fights with boss_twins, hidden room not visited, at most 0 bodies at once and 0 with a boss
PASS save_ch3: stopped at the ferry, found it as he had left it and set out from there
```


What the game said while it played `ferry_ch3`:

```
CHEAT begins with a save in which every chapter before this one has been cleared
NOTE plays with the keyboard
CHEAT skips the rooms before boss_twins
CHEAT gets his health back after every blow, until boss_twins has fallen
NOTE plays with a gamepad
SUMMARY 177 s of play, 2 runs, 3 rooms, 0 deaths, 1 fights with boss_twins, hidden room not visited, at most 0 bodies at once and 3 with a boss
PASS ferry_ch3: after ch3 back at the ferry, chose ch4 out of 4 chapters there and stands in the first room of it
```


What the game said while it played `ch4`:

```
CHEAT begins with a save in which every chapter before this one has been cleared
NOTE plays with the keyboard
NOTE goes on board before the others
NOTE met more than a plain fight in: room_ch4_marching_camp goal 7, room_ch4_ferry goal 5, room_ch4_flag_field with 4 men of his
SUMMARY 330 s of play, 1 runs, 11 rooms, 0 deaths, 1 fights with boss_higaki, hidden room not in this chapter, at most 5 bodies at once and 6 with a boss
PASS ch4: ch4 from the ferry to the fall of boss_higaki, in 1 runs
```


What the game said while it played `save_ch4`:

```
CHEAT begins with a save in which every chapter before this one has been cleared
NOTE plays with the keyboard
CHEAT starts the run with two boons: boon_blood_rush takes health and boon_jizo_bib gives a ward in every room that is entered
NOTE met more than a plain fight in: room_ch4_marching_camp goal 7
SUMMARY 54 s of play, 1 runs, 2 rooms, 0 deaths, 0 fights with boss_higaki, hidden room not in this chapter, at most 5 bodies at once and 0 with a boss
PASS save_ch4: quits in the middle of a fight: room_ch4_red_ridge depth 2 health 117 coins 18 boons boon_blood_rush,boon_jizo_bib,boon_carried_banner, ward 1 reward 0 enemies 3
NOTE came back as it was left: room_ch4_red_ridge depth 2 health 117 coins 18 boons boon_blood_rush,boon_jizo_bib,boon_carried_banner, ward 1 reward 0 enemies 3
SUMMARY 13 s of play, 0 runs, 1 rooms, 0 deaths, 0 fights with boss_higaki, hidden room not in this chapter, at most 4 bodies at once and 0 with a boss
PASS save_ch4: stops after the reward was taken: room_ch4_red_ridge depth 2 health 96 coins 18 boons boon_blood_rush,boon_jizo_bib,boon_carried_banner,boon_cover_breath, ward 0 reward 1 enemies 0
NOTE came back as it was left: room_ch4_red_ridge depth 2 health 96 coins 18 boons boon_blood_rush,boon_jizo_bib,boon_carried_banner,boon_cover_breath, ward 0 reward 1 enemies 0
NOTE lets the enemies win in this room on purpose, to see a death and the hub after it
SUMMARY 31 s of play, 0 runs, 2 rooms, 1 deaths, 0 fights with boss_higaki, hidden room not in this chapter, at most 4 bodies at once and 0 with a boss
PASS save_ch4: quits at the ferry: no run, 2 runs, 1 deaths, rank 3, 17 flags, 96 lines heard, 4 chapters
NOTE came back as it was left: no run, 2 runs, 1 deaths, rank 3, 17 flags, 96 lines heard, 4 chapters
NOTE plays with the keyboard
SUMMARY 15 s of play, 1 runs, 1 rooms, 0 deaths, 0 fights with boss_higaki, hidden room not in this chapter, at most 0 bodies at once and 0 with a boss
PASS save_ch4: stopped at the ferry, found it as he had left it and set out from there
```


What the game said while it played `ferry_ch4`:

```
CHEAT begins with a save in which every chapter before this one has been cleared
NOTE plays with the keyboard
CHEAT skips the rooms before boss_higaki
CHEAT gets his health back after every blow, until boss_higaki has fallen
NOTE plays with a gamepad
NOTE met more than a plain fight in: room_ch4_marching_camp goal 7, room_ch4_flag_field with 4 men of his
SUMMARY 167 s of play, 2 runs, 3 rooms, 0 deaths, 1 fights with boss_higaki, hidden room not in this chapter, at most 0 bodies at once and 6 with a boss
PASS ferry_ch4: after ch4 back at the ferry, chose ch2 out of 4 chapters there and stands in the first room of it
```


What the game said while it played `damage`:

```
NOTE a save that is cut off in the middle: the backup is taken, and the title will say so
NOTE a save that is empty: the backup is taken, and the title will say so
NOTE a save that is full of zeros: the backup is taken, and the title will say so
NOTE a save that is not a save at all: the backup is taken, and the title will say so
NOTE a save that is changed in one place: the backup is taken, and the title will say so
NOTE is at the ferry with what was in the backup, and the damaged file has been kept
NOTE plays with the keyboard
SUMMARY 5 s of play, 1 runs, 1 rooms, 0 deaths, 0 fights with boss_gonzo, hidden room not visited, at most 0 bodies at once and 0 with a boss
PASS damage: damaged in five ways: went on from the backup at the ferry, and without one began anew; every damaged file has been kept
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
OK    Disk space         6765 GB free (our thresholds: 60 GB to build, 150 GB to be comfortable)
OK    Git LFS            git-lfs/3.8.1
OK    CMake              cmake version 4.5.2
doctor: 6 OK, 2 WARN, 0 FAIL
```

Logs: Dist/Reports/20261225T080203Z-Mac-Shipping-logs
