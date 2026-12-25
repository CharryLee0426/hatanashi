# Hatanashi package report

**Result: INCOMPLETE: an older package was tested, nothing was built or checked before it**

- Commit: aafb305d23778f8af1bee7e11e0d80f80a547dba, 0 uncommitted files (read at the start; packaging was not reached)
- Target: Mac arm64, Shipping
- Machine: Apple M4 Pro (Mac16,11), 64 GB, macOS 27.0.1
- Started (UTC): 2026-12-25 20:21:29
- Engine: not found
- Game binary: Dist/Mac-Shipping/Hatanashi-Mac-Shipping.app/Contents/MacOS/Hatanashi-Mac-Shipping, arm64, SHA-256 33b4c377b76ebda4c7c7be58a936bf88683a3b5bb13206d41c120a43f7f11c6d

Flow check: NOT RUN. Only a Development package has it, see --flow-check.

| Step | Result | Detail | Seconds |
|---|---|---|---|
| smoke test | PASS | the packaged game reported HATA_SMOKE PASS and sent a picture that is not a single colour | 4.0 |
| autoplay game | PASS | without a screen, faster than real time, 0 pictures | 45.7 |
| autoplay ch5 | PASS | without a screen, faster than real time, 0 pictures | 8.7 |
| autoplay ch4 | PASS | without a screen, faster than real time, 0 pictures | 6.7 |

What the game said while it played `game`:

```
NOTE plays with the keyboard
NOTE lets the enemies win in this room on purpose, to see a death and the hub after it
NOTE plays with a gamepad
NOTE lets him run to the bell
NOTE goes for the man who runs to the bell
NOTE finds no way from (743, -147) to (180, 20): 5.9 m short
NOTE is held up at (713, -103, 0) on the way to (180, 20), 1 points left, by HataRoomScatter_3
NOTE finds no way from (310, -43) to (600, 760): 8.5 m short
NOTE is held up at (333, 13, 1) on the way to (600, 760), 0 points left, by nothing
NOTE goes on board before the others
NOTE is held up at (638, 44, 19) on the way to (663, 23), 4 points left, by HataRoomScatter_1
NOTE at the ferry now: 搬来的孩子, 阿铃
NOTE met more than a plain fight in: room_ch2_range goal 1, room_ch2_sugino goal 2, room_ch3_nameless_mound goal 6, room_ch3_ledger_outer goal 3, room_ch3_nameless_mound goal 6, room_ch3_ledger_outer goal 3, room_ch3_ledger_outer goal 3, room_ch3_nameless_mound goal 6, room_ch3_ledger_outer goal 3, room_ch4_marching_camp goal 7, room_ch4_ferry goal 5, room_ch4_flag_field with 4 men of his
SUMMARY 2406 s of play, 8 runs, 79 rooms, 3 deaths, 7 fights with the last ones of the chapters, hidden room not in this chapter, at most 7 bodies at once and 6 with a boss
PASS game: the whole game in one sitting: 5 chapters from a new save to the end, 8 runs, 3 deaths, and back to the ferry
```


What the game said while it played `ch5`:

```
CHEAT begins with a save in which every chapter before this one has been cleared
NOTE plays with the keyboard
SUMMARY 387 s of play, 1 runs, 10 rooms, 0 deaths, 1 fights with boss_genkei, hidden room not in this chapter, at most 7 bodies at once and 6 with a boss
PASS ch5: ch5 from the ferry to the fall of boss_genkei, in 1 runs; his last words come next
```


What the game said while it played `ch4`:

```
CHEAT begins with a save in which every chapter before this one has been cleared
NOTE plays with the keyboard
NOTE finds no way from (743, -147) to (180, 20): 5.9 m short
NOTE is held up at (704, -100, 0) on the way to (180, 20), 1 points left, by HataRoomScatter_3
NOTE finds no way from (316, -32) to (600, 760): 8.4 m short
NOTE is held up at (316, 28, 1) on the way to (600, 760), 0 points left, by nothing
NOTE goes on board before the others
NOTE met more than a plain fight in: room_ch4_marching_camp goal 7, room_ch4_ferry goal 5, room_ch4_flag_field with 4 men of his
SUMMARY 340 s of play, 1 runs, 11 rooms, 0 deaths, 1 fights with boss_higaki, hidden room not in this chapter, at most 6 bodies at once and 6 with a boss
PASS ch4: ch4 from the ferry to the fall of boss_higaki, in 1 runs
```


What the packaged game drew, reduced to at most 320 pixels in width:

![picture](20261225T202129Z-Mac-Shipping-picture.png)

The smoke test covers start-up, one picture, data loading and one save round trip. A script that passed shows that the game can be finished by a program with quick reactions, not that it is fun or fair.

```

```

Logs: Dist/Reports/20261225T202129Z-Mac-Shipping-logs
