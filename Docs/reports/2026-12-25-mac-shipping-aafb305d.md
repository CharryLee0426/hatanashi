# Hatanashi package report

**Result: PASS**

- Commit: aafb305d23778f8af1bee7e11e0d80f80a547dba, 0 uncommitted files (read when BuildCookRun started)
- Target: Mac arm64, Shipping
- Machine: Apple M4 Pro (Mac16,11), 64 GB, macOS 27.0.1
- Started (UTC): 2026-12-25 20:07:14
- Engine: 5.8.4 at /Users/Shared/Epic Games/UE_5.8
- Game binary: Dist/Mac-Shipping/Hatanashi-Mac-Shipping.app/Contents/MacOS/Hatanashi-Mac-Shipping, arm64, SHA-256 33b4c377b76ebda4c7c7be58a936bf88683a3b5bb13206d41c120a43f7f11c6d

Flow check: NOT RUN. Only a Development package has it, see --flow-check.

| Step | Result | Detail | Seconds |
|---|---|---|---|
| doctor | PASS | no failures, 2 warnings | 1.3 |
| core tests | PASS | 622 tests | 593.4 |
| data check | PASS | data: PASS, 0 errors, 0 warnings | 0.4 |
| licence check | PASS | licences: PASS, 7111 binary files, 0 errors | 0.2 |
| editor build | PASS | exit code 0 | 17.4 |
| boot map | PASS | already present | 0.0 |
| package | PASS | exit code 0 | 180.9 |
| smoke test | PASS | the packaged game reported HATA_SMOKE PASS and sent a picture that is not a single colour | 18.0 |
| autoplay slice | PASS | without a screen, faster than real time, 0 pictures | 5.6 |
| autoplay save | PASS | without a screen, faster than real time, 0 pictures | 3.0 |
| autoplay death | PASS | without a screen, faster than real time, 0 pictures | 1.6 |
| autoplay damage | PASS | without a screen, faster than real time, 0 pictures | 1.3 |
| autoplay save_ch5 | PASS | without a screen, faster than real time, 0 pictures | 7.0 |
| autoplay ferry_ch5 | PASS | without a screen, faster than real time, 0 pictures | 5.7 |
| autoplay ending | PASS | without a screen, faster than real time, 0 pictures | 3.1 |

What the game said while it played `slice`:

```
NOTE plays with the keyboard
NOTE lets the enemies win in this room on purpose, to see a death and the hub after it
NOTE plays with a gamepad
SUMMARY 307 s of play, 2 runs, 12 rooms, 1 deaths, 1 fights with boss_gonzo, hidden room visited, at most 5 bodies at once and 4 with a boss
PASS slice: chapter 1 from a new game to the promotion, with a death and the hidden well
```


What the game said while it played `save`:

```
NOTE plays with the keyboard
CHEAT starts the run with two boons: boon_blood_rush takes health and boon_jizo_bib gives a ward in every room that is entered
SUMMARY 22 s of play, 1 runs, 2 rooms, 0 deaths, 0 fights with boss_gonzo, hidden room not visited, at most 4 bodies at once and 0 with a boss
PASS save: quits in the middle of a fight: room_ch1_threshing_floor depth 2 health 84 coins 9 boons boon_blood_rush,boon_jizo_bib,boon_shadow_counter, ward 1 reward 0 enemies 3
NOTE came back as it was left: room_ch1_threshing_floor depth 2 health 84 coins 9 boons boon_blood_rush,boon_jizo_bib,boon_shadow_counter, ward 1 reward 0 enemies 3
SUMMARY 16 s of play, 0 runs, 1 rooms, 0 deaths, 0 fights with boss_gonzo, hidden room not visited, at most 4 bodies at once and 0 with a boss
PASS save: stops after the reward was taken: room_ch1_threshing_floor depth 2 health 84 coins 9 boons boon_blood_rush,boon_jizo_bib,boon_shadow_counter,boon_rooted, ward 0 reward 1 enemies 0
NOTE came back as it was left: room_ch1_threshing_floor depth 2 health 84 coins 9 boons boon_blood_rush,boon_jizo_bib,boon_shadow_counter,boon_rooted, ward 0 reward 1 enemies 0
SUMMARY 1 s of play, 0 runs, 1 rooms, 0 deaths, 0 fights with boss_gonzo, hidden room not visited, at most 0 bodies at once and 0 with a boss
PASS save: stopped in a fight and after a reward, and went on both times where the game was left
```


What the game said while it played `death`:

```
NOTE plays with the keyboard
NOTE lets the enemies win in this room on purpose, to see a death and the hub after it
NOTE plays with a gamepad
SUMMARY 44 s of play, 2 runs, 2 rooms, 1 deaths, 0 fights with boss_gonzo, hidden room not visited, at most 4 bodies at once and 0 with a boss
PASS death: died once, went through the hub and stands in the first room of the next run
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


What the game said while it played `save_ch5`:

```
CHEAT begins with a save in which every chapter before this one has been cleared
NOTE plays with the keyboard
CHEAT starts the run with two boons: boon_blood_rush takes health and boon_jizo_bib gives a ward in every room that is entered
SUMMARY 75 s of play, 1 runs, 2 rooms, 0 deaths, 0 fights with boss_genkei, hidden room not in this chapter, at most 7 bodies at once and 0 with a boss
PASS save_ch5: quits in the middle of a fight: room_ch5_shut_town depth 2 health 109 coins 24 boons boon_blood_rush,boon_jizo_bib,boon_ferry_coin, ward 1 reward 0 enemies 4
NOTE came back as it was left: room_ch5_shut_town depth 2 health 109 coins 24 boons boon_blood_rush,boon_jizo_bib,boon_ferry_coin, ward 1 reward 0 enemies 4
SUMMARY 23 s of play, 0 runs, 1 rooms, 0 deaths, 0 fights with boss_genkei, hidden room not in this chapter, at most 7 bodies at once and 0 with a boss
PASS save_ch5: stops after the reward was taken: room_ch5_shut_town depth 2 health 109 coins 24 boons boon_blood_rush,boon_jizo_bib,boon_ferry_coin,boon_rooted, ward 1 reward 1 enemies 0
NOTE came back as it was left: room_ch5_shut_town depth 2 health 109 coins 24 boons boon_blood_rush,boon_jizo_bib,boon_ferry_coin,boon_rooted, ward 1 reward 1 enemies 0
NOTE lets the enemies win in this room on purpose, to see a death and the hub after it
SUMMARY 52 s of play, 0 runs, 2 rooms, 1 deaths, 0 fights with boss_genkei, hidden room not in this chapter, at most 5 bodies at once and 0 with a boss
PASS save_ch5: quits at the ferry: no run, 2 runs, 1 deaths, rank 4, 20 flags, 114 lines heard, 5 chapters
NOTE came back as it was left: no run, 2 runs, 1 deaths, rank 4, 20 flags, 114 lines heard, 5 chapters
NOTE plays with the keyboard
SUMMARY 22 s of play, 1 runs, 1 rooms, 0 deaths, 0 fights with boss_genkei, hidden room not in this chapter, at most 0 bodies at once and 0 with a boss
PASS save_ch5: stopped at the ferry, found it as he had left it and set out from there
```


What the game said while it played `ferry_ch5`:

```
CHEAT begins with a save in which every chapter before this one has been cleared
NOTE plays with the keyboard
CHEAT skips the rooms before boss_genkei
CHEAT gets his health back after every blow, until boss_genkei has fallen
NOTE is held up at (643, 58, 26) on the way to (663, 23), 4 points left, by HataRoomScatter_1
NOTE at the ferry now: 搬来的孩子, 阿铃
NOTE plays with a gamepad
SUMMARY 291 s of play, 2 runs, 3 rooms, 0 deaths, 1 fights with boss_genkei, hidden room not in this chapter, at most 0 bodies at once and 6 with a boss
PASS ferry_ch5: after ch5 back at the ferry, chose ch2 out of 5 chapters there and stands in the first room of it
```


What the game said while it played `ending`:

```
CHEAT begins with a save in which every chapter before this one has been cleared
CHEAT begins with a save in which boss_genkei has just fallen, and he knows all of those at the ferry
NOTE is held up at (643, 58, 26) on the way to (663, 23), 4 points left, by HataRoomScatter_1
NOTE at the ferry now: 搬来的孩子, 阿铃
SUMMARY 134 s of play, 0 runs, 0 rooms, 0 deaths, 0 fights with boss_genkei, hidden room not in this chapter, at most 0 bodies at once and 0 with a boss
PASS ending: from the fall of boss_genkei to the title, all five steps, and back to the ferry
```


What the packaged game drew, reduced to at most 320 pixels in width:

![picture](20261225T200714Z-Mac-Shipping-picture.png)

The smoke test covers start-up, one picture, data loading and one save round trip. A script that passed shows that the game can be finished by a program with quick reactions, not that it is fun or fair.

```
OK    Unreal Engine      5.8.4 (CL 58902052) at /Users/Shared/Epic Games/UE_5.8
WARN  macOS              27.0.1 on Apple Silicon, newer than the macOS 15 that Epic recommends for 5.8
WARN  Xcode              27.3.0 is newer than anything Epic lists for 5.8, support unknown; accepted by Apple_SDK.json
                         -> engine 5.8.4 or later is needed on macOS 27; if the build fails, install Xcode 26.1.1, or 26.6 on macOS 27, next to this one (Apple sign-in needed) and set DEVELOPER_DIR to its Contents/Developer
OK    Metal toolchain    Apple metal version 32023.928 (metalfe-32023.928.1)
OK    Python             3.9.6
OK    Disk space         6671 GB free (our thresholds: 60 GB to build, 150 GB to be comfortable)
OK    Git LFS            git-lfs/3.8.1
OK    CMake              cmake version 4.5.2
doctor: 6 OK, 2 WARN, 0 FAIL
```

Logs: Dist/Reports/20261225T200714Z-Mac-Shipping-logs
