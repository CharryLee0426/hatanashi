# Hatanashi package report

**Result: INCOMPLETE: an older package was tested, nothing was built or checked before it**

- Commit: aafb305d23778f8af1bee7e11e0d80f80a547dba, 0 uncommitted files (read at the start; packaging was not reached)
- Target: Mac arm64, Shipping
- Machine: Apple M4 Pro (Mac16,11), 64 GB, macOS 27.0.1
- Started (UTC): 2026-12-25 20:21:31
- Engine: not found
- Game binary: Dist/Mac-Shipping/Hatanashi-Mac-Shipping.app/Contents/MacOS/Hatanashi-Mac-Shipping, arm64, SHA-256 33b4c377b76ebda4c7c7be58a936bf88683a3b5bb13206d41c120a43f7f11c6d

Flow check: NOT RUN. Only a Development package has it, see --flow-check.

| Step | Result | Detail | Seconds |
|---|---|---|---|
| smoke test | PASS | the packaged game reported HATA_SMOKE PASS and sent a picture that is not a single colour | 6.1 |
| autoplay ch2 | PASS | without a screen, faster than real time, 0 pictures | 6.3 |
| autoplay ch3 | PASS | without a screen, faster than real time, 0 pictures | 13.2 |
| autoplay save_ch2 | PASS | without a screen, faster than real time, 0 pictures | 5.6 |
| autoplay save_ch3 | PASS | without a screen, faster than real time, 0 pictures | 5.7 |
| autoplay save_ch4 | PASS | without a screen, faster than real time, 0 pictures | 5.2 |
| autoplay ferry_ch2 | PASS | without a screen, faster than real time, 0 pictures | 3.1 |
| autoplay ferry_ch3 | PASS | without a screen, faster than real time, 0 pictures | 3.1 |
| autoplay ferry_ch4 | PASS | without a screen, faster than real time, 0 pictures | 4.1 |

What the game said while it played `ch2`:

```
CHEAT begins with a save in which every chapter before this one has been cleared
NOTE plays with the keyboard
NOTE met more than a plain fight in: room_ch2_range goal 1, room_ch2_sugino goal 2
SUMMARY 307 s of play, 1 runs, 10 rooms, 0 deaths, 1 fights with boss_gensai, hidden room not in this chapter, at most 5 bodies at once and 3 with a boss
PASS ch2: ch2 from the ferry to the fall of boss_gensai, in 1 runs
```


What the game said while it played `ch3`:

```
CHEAT begins with a save in which every chapter before this one has been cleared
NOTE plays with the keyboard
NOTE lets him run to the bell
NOTE plays with a gamepad
NOTE goes for the man who runs to the bell
NOTE met more than a plain fight in: room_ch3_nameless_mound goal 6, room_ch3_ledger_outer goal 3, room_ch3_nameless_mound goal 6, room_ch3_ledger_outer goal 3
SUMMARY 705 s of play, 2 runs, 24 rooms, 1 deaths, 2 fights with boss_twins, hidden room visited, at most 6 bodies at once and 3 with a boss
PASS ch3: ch3 from the ferry to the fall of boss_twins, in 2 runs
```


What the game said while it played `save_ch2`:

```
CHEAT begins with a save in which every chapter before this one has been cleared
NOTE plays with the keyboard
CHEAT starts the run with two boons: boon_blood_rush takes health and boon_jizo_bib gives a ward in every room that is entered
SUMMARY 39 s of play, 1 runs, 2 rooms, 0 deaths, 0 fights with boss_gensai, hidden room not in this chapter, at most 4 bodies at once and 0 with a boss
PASS save_ch2: quits in the middle of a fight: room_ch2_drill_yard depth 2 health 86 coins 15 boons boon_blood_rush,boon_jizo_bib,boon_cover_breath, ward 1 reward 0 enemies 3
NOTE came back as it was left: room_ch2_drill_yard depth 2 health 86 coins 15 boons boon_blood_rush,boon_jizo_bib,boon_cover_breath, ward 1 reward 0 enemies 3
SUMMARY 15 s of play, 0 runs, 1 rooms, 0 deaths, 0 fights with boss_gensai, hidden room not in this chapter, at most 4 bodies at once and 0 with a boss
PASS save_ch2: stops after the reward was taken: room_ch2_drill_yard depth 2 health 86 coins 15 boons boon_blood_rush,boon_jizo_bib,boon_cover_breath,boon_follow_through, ward 0 reward 1 enemies 0
NOTE came back as it was left: room_ch2_drill_yard depth 2 health 86 coins 15 boons boon_blood_rush,boon_jizo_bib,boon_cover_breath,boon_follow_through, ward 0 reward 1 enemies 0
NOTE lets the enemies win in this room on purpose, to see a death and the hub after it
SUMMARY 48 s of play, 0 runs, 3 rooms, 1 deaths, 0 fights with boss_gensai, hidden room not in this chapter, at most 4 bodies at once and 0 with a boss
PASS save_ch2: quits at the ferry: no run, 2 runs, 1 deaths, rank 1, 14 flags, 59 lines heard, 2 chapters
NOTE came back as it was left: no run, 2 runs, 1 deaths, rank 1, 14 flags, 59 lines heard, 2 chapters
NOTE plays with the keyboard
SUMMARY 14 s of play, 1 runs, 1 rooms, 0 deaths, 0 fights with boss_gensai, hidden room not in this chapter, at most 0 bodies at once and 0 with a boss
PASS save_ch2: stopped at the ferry, found it as he had left it and set out from there
```


What the game said while it played `save_ch3`:

```
CHEAT begins with a save in which every chapter before this one has been cleared
NOTE plays with the keyboard
CHEAT starts the run with two boons: boon_blood_rush takes health and boon_jizo_bib gives a ward in every room that is entered
SUMMARY 47 s of play, 1 runs, 2 rooms, 0 deaths, 0 fights with boss_twins, hidden room not visited, at most 5 bodies at once and 0 with a boss
PASS save_ch3: quits in the middle of a fight: room_ch3_old_field depth 2 health 108 coins 15 boons boon_blood_rush,boon_jizo_bib,boon_ferry_coin, ward 1 reward 0 enemies 4
NOTE came back as it was left: room_ch3_old_field depth 2 health 108 coins 15 boons boon_blood_rush,boon_jizo_bib,boon_ferry_coin, ward 1 reward 0 enemies 4
SUMMARY 16 s of play, 0 runs, 1 rooms, 0 deaths, 0 fights with boss_twins, hidden room not visited, at most 5 bodies at once and 0 with a boss
PASS save_ch3: stops after the reward was taken: room_ch3_old_field depth 2 health 108 coins 15 boons boon_blood_rush,boon_jizo_bib,boon_ferry_coin,boon_rooted, ward 1 reward 1 enemies 0
NOTE came back as it was left: room_ch3_old_field depth 2 health 108 coins 15 boons boon_blood_rush,boon_jizo_bib,boon_ferry_coin,boon_rooted, ward 1 reward 1 enemies 0
NOTE lets the enemies win in this room on purpose, to see a death and the hub after it
SUMMARY 59 s of play, 0 runs, 3 rooms, 1 deaths, 0 fights with boss_twins, hidden room not visited, at most 5 bodies at once and 0 with a boss
PASS save_ch3: quits at the ferry: no run, 2 runs, 1 deaths, rank 2, 16 flags, 83 lines heard, 3 chapters
NOTE came back as it was left: no run, 2 runs, 1 deaths, rank 2, 16 flags, 83 lines heard, 3 chapters
NOTE plays with the keyboard
SUMMARY 14 s of play, 1 runs, 1 rooms, 0 deaths, 0 fights with boss_twins, hidden room not visited, at most 0 bodies at once and 0 with a boss
PASS save_ch3: stopped at the ferry, found it as he had left it and set out from there
```


What the game said while it played `save_ch4`:

```
CHEAT begins with a save in which every chapter before this one has been cleared
NOTE plays with the keyboard
CHEAT starts the run with two boons: boon_blood_rush takes health and boon_jizo_bib gives a ward in every room that is entered
NOTE met more than a plain fight in: room_ch4_marching_camp goal 7
SUMMARY 53 s of play, 1 runs, 2 rooms, 0 deaths, 0 fights with boss_higaki, hidden room not in this chapter, at most 5 bodies at once and 0 with a boss
PASS save_ch4: quits in the middle of a fight: room_ch4_red_ridge depth 2 health 117 coins 18 boons boon_blood_rush,boon_jizo_bib,boon_follow_through, ward 1 reward 0 enemies 2
NOTE came back as it was left: room_ch4_red_ridge depth 2 health 117 coins 18 boons boon_blood_rush,boon_jizo_bib,boon_follow_through, ward 1 reward 0 enemies 2
SUMMARY 12 s of play, 0 runs, 1 rooms, 0 deaths, 0 fights with boss_higaki, hidden room not in this chapter, at most 3 bodies at once and 0 with a boss
PASS save_ch4: stops after the reward was taken: room_ch4_red_ridge depth 2 health 117 coins 18 boons boon_blood_rush,boon_jizo_bib,boon_follow_through,boon_name_thread, ward 1 reward 1 enemies 0
NOTE came back as it was left: room_ch4_red_ridge depth 2 health 117 coins 18 boons boon_blood_rush,boon_jizo_bib,boon_follow_through,boon_name_thread, ward 1 reward 1 enemies 0
NOTE lets the enemies win in this room on purpose, to see a death and the hub after it
SUMMARY 31 s of play, 0 runs, 2 rooms, 1 deaths, 0 fights with boss_higaki, hidden room not in this chapter, at most 5 bodies at once and 0 with a boss
PASS save_ch4: quits at the ferry: no run, 2 runs, 1 deaths, rank 3, 17 flags, 96 lines heard, 4 chapters
NOTE came back as it was left: no run, 2 runs, 1 deaths, rank 3, 17 flags, 96 lines heard, 4 chapters
NOTE plays with the keyboard
SUMMARY 15 s of play, 1 runs, 1 rooms, 0 deaths, 0 fights with boss_higaki, hidden room not in this chapter, at most 0 bodies at once and 0 with a boss
PASS save_ch4: stopped at the ferry, found it as he had left it and set out from there
```


What the game said while it played `ferry_ch2`:

```
CHEAT begins with a save in which every chapter before this one has been cleared
NOTE plays with the keyboard
CHEAT skips the rooms before boss_gensai
CHEAT gets his health back after every blow, until boss_gensai has fallen
NOTE plays with a gamepad
SUMMARY 128 s of play, 2 runs, 3 rooms, 0 deaths, 1 fights with boss_gensai, hidden room not in this chapter, at most 0 bodies at once and 3 with a boss
PASS ferry_ch2: after ch2 back at the ferry, chose ch3 out of 3 chapters there and stands in the first room of it
```


What the game said while it played `ferry_ch3`:

```
CHEAT begins with a save in which every chapter before this one has been cleared
NOTE plays with the keyboard
CHEAT skips the rooms before boss_twins
CHEAT gets his health back after every blow, until boss_twins has fallen
NOTE plays with a gamepad
SUMMARY 182 s of play, 2 runs, 3 rooms, 0 deaths, 1 fights with boss_twins, hidden room not visited, at most 0 bodies at once and 3 with a boss
PASS ferry_ch3: after ch3 back at the ferry, chose ch4 out of 4 chapters there and stands in the first room of it
```


What the game said while it played `ferry_ch4`:

```
CHEAT begins with a save in which every chapter before this one has been cleared
NOTE plays with the keyboard
CHEAT skips the rooms before boss_higaki
CHEAT gets his health back after every blow, until boss_higaki has fallen
NOTE plays with a gamepad
NOTE met more than a plain fight in: room_ch4_marching_camp goal 7, room_ch4_flag_field with 4 men of his
SUMMARY 194 s of play, 2 runs, 3 rooms, 0 deaths, 1 fights with boss_higaki, hidden room not in this chapter, at most 0 bodies at once and 6 with a boss
PASS ferry_ch4: after ch4 back at the ferry, chose ch5 out of 5 chapters there and stands in the first room of it
```


What the packaged game drew, reduced to at most 320 pixels in width:

![picture](20261225T202131Z-Mac-Shipping-picture.png)

The smoke test covers start-up, one picture, data loading and one save round trip. A script that passed shows that the game can be finished by a program with quick reactions, not that it is fun or fair.

```

```

Logs: Dist/Reports/20261225T202131Z-Mac-Shipping-logs
