#!/usr/bin/env python3
"""Tests of the audio tools: the shipped set passes, and every fault planted in a copy is reported and nothing else.

  python3 -m unittest discover -s Tools/Audio          (about 25 seconds; needs numpy and ffmpeg)
"""
import copy
import csv
import json
import re
import shutil
import tempfile
import unittest
from pathlib import Path

import numpy as np

import build_audio
import check_audio as check
import check_mix
import check_rhythm
from synth import SR, clock, limit, loudness, noise, samples, true_peak

ROOT = build_audio.ROOT


def write(path, x, rate=SR):
    x = np.atleast_2d(x)
    pcm = np.round(np.clip(x.T, -1, 1) * 32767).astype("<i2")
    if path.suffix == ".flac":
        path.write_bytes(build_audio.flac_bytes(pcm))
        return
    data = build_audio.wav_bytes(pcm)
    path.write_bytes(data[:24] + rate.to_bytes(4, "little") + data[28:])


class Shipped(unittest.TestCase):
    def test_every_check_passes(self):
        self.assertEqual(check.run(ROOT), [])

    def test_files_match_their_recipes(self):
        self.assertEqual(build_audio.compare(ROOT, build_audio.load_events(ROOT), ()), [])


class FaultyFiles(unittest.TestCase):
    """Faults on disk. Each regular expression must match something, and every reported line must match one of them."""

    def test_faults(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            for folder in ("SourceAudio", "Content/Data", "LICENSES", "Source/HataCore/Public/Hata", "Source/HataCore/Private", "Source/Hatanashi"):
                shutil.copytree(ROOT / folder, root / folder)
            (root / "Docs").mkdir()
            shutil.copy(ROOT / "Docs/DESIGN.md", root / "Docs")                # names the rooms of chapters without data
            shutil.copy(ROOT / "Docs/ARCHITECTURE.md", root / "Docs")          # and this one the states of the last boss
            audio = root / "SourceAudio"
            sound = lambda name: build_audio.read_sound(audio / name)[0].T / 32768.0
            late = np.zeros((1, samples(0.04)))
            river, flesh, cloth = sound("S_AmbRiver_01.flac"), sound("S_HitFlesh_01.wav"), sound("S_HitCloth_01.wav")
            write(audio / "S_HitFlesh_01.wav", flesh * 0.999 / np.abs(flesh).max())
            write(audio / "S_Block_02.wav", sound("S_Block_02.wav") * 0.5)
            write(audio / "S_HitWood_01.wav", sound("S_HitWood_01.wav"), rate=44100)
            write(audio / "S_Dodge_01.wav", np.repeat(sound("S_Dodge_01.wav"), 2, axis=0))
            write(audio / "S_AmbRiver_01.flac", river[:, :-samples(0.21)])
            write(audio / "S_AmbWind_01.flac", sound("S_AmbWind_01.flac")[:1])
            write(audio / "S_SwingLight_02.wav", sound("S_SwingLight_01.wav"))
            write(audio / "S_HitCloth_01.wav", cloth[:, :samples(0.03)])
            write(audio / "S_GuardBreak_01.wav", np.concatenate([late, sound("S_GuardBreak_01.wav")], axis=1))
            hum = np.sin(2 * np.pi * 60 * clock(samples(0.4))) * np.minimum(1, clock(samples(0.4))[::-1] / 0.05)
            write(audio / "S_BodyFall_01.wav", hum * 10 ** ((-27 - loudness(hum, False)) / 20))
            write(audio / "S_Extra_01.wav", cloth)
            fire, heavy, wind = sound("S_AmbFire_01.flac"), sound("S_WarnHeavy_01.wav"), sound("S_AmbWell_01.flac")
            fire[:, samples(5.0):samples(5.5)] = 0                      # half a second of digital silence
            fire[:, samples(9.0)] += 0.25                               # one wrong sample
            write(audio / "S_AmbFire_01.flac", fire)
            heavy[0, samples(0.3)] += 0.08
            write(audio / "S_WarnHeavy_01.wav", heavy)
            seam = samples(0.1)
            wind[:, :seam] *= np.linspace(0, 1, seam)
            wind[:, -seam:] *= np.linspace(1, 0, seam)
            write(audio / "S_AmbWell_01.flac", wind)
            (audio / "S_FootMud_03.wav").unlink()
            events = build_audio.load_events(root)
            wanted = {"SourceAudio/" + build_audio.file_of(root, events, *item).name for item in build_audio.file_names(events)}
            hashes = {name: check.hashlib.sha256((root / name).read_bytes()).hexdigest() for name in wanted if (root / name).exists()}
            build_audio.update_licences(root, hashes, wanted)
            write(audio / "S_UiReward_01.wav", sound("S_UiReward_01.wav") * 0.97)      # changed after its row was written

            expected = [r"S_HitFlesh_01: -\d+\.\d LUFS, the target is -23", r"S_HitFlesh_01: true peak", r"S_Block_02: -\d+\.\d LUFS", r"S_HitWood_01.wav: 44100 Hz",
                        r"S_Dodge_01.wav: 2 channel", r"S_Dodge_01: .* LUFS", r"S_AmbRiver_01: clicks where it repeats", r"S_AmbWind_01.flac: 1 channel", r"S_AmbWind_01: .* LUFS",
                        r"S_AmbWind_01: both channels", r"S_SwingLight_02: the same sound as S_SwingLight_01", r"S_HitCloth_01: does not start and end at silence",
                        r"S_AmbFire_01: a hole at 5\.", r"S_AmbFire_01: clicks at (9\.000|5\.)", r"S_WarnHeavy_01: clicks at 0\.300", r"S_AmbWell_01: a hole at (23\.9|0\.0)",
                        r"S_AmbRiver_01: clicks at 19\.790", r"S_GuardBreak_01: starts 4\d ms late", r"S_BodyFall_01: loses", r"S_Extra_01.wav: no cue", r"S_FootMud_03.wav: missing", r"S_UiReward_01.wav: no row with its SHA-256",
                        r"Warn\w+: only \d\.\d dB louder than S_HitFlesh_01, 6"]
            errors = check.run(root)
            for pattern in expected:
                self.assertTrue(any(re.match(pattern, e) for e in errors), "%s not reported in:\n%s" % (pattern, "\n".join(errors)))
            self.assertEqual([e for e in errors if not any(re.match(p, e) for p in expected)], [])

    def test_lfs_pointer_is_named(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            shutil.copytree(ROOT / "Content/Data", root / "Content/Data")
            (root / "SourceAudio").mkdir()
            shutil.copy(ROOT / "SourceAudio/audio_events.json", root / "SourceAudio")
            (root / "SourceAudio/S_Parry_01.wav").write_text("version https://git-lfs.github.com/spec/v1\n")
            self.assertIn("git lfs pull", check.run(root)[0])


class FaultyWarnings(unittest.TestCase):
    """Faults in memory, each against the one check that must notice it."""

    @classmethod
    def setUpClass(cls):
        cls.good_events, cls.good_moves, cls.good_sounds = build_audio.load_events(ROOT), check.load_moves(ROOT), {}
        for cue, stem in build_audio.file_names(cls.good_events):
            pcm = build_audio.read_sound(build_audio.file_of(ROOT, cls.good_events, cue, stem))[0] / 32768.0
            cls.good_sounds[stem] = pcm.T if pcm.shape[1] == 2 else pcm[:, 0]

    def setUp(self):
        self.events, self.moves, self.sounds = copy.deepcopy(self.good_events), copy.deepcopy(self.good_moves), dict(self.good_sounds)

    def reports(self, errors, pattern):
        errors = list(errors)
        self.assertTrue(any(re.search(pattern, e) for e in errors), "%s not in %s" % (pattern, errors))

    def test_warning_longer_than_the_wind_up(self):
        x = self.sounds["S_WarnProjectile_01"]
        self.sounds["S_WarnProjectile_01"] = np.concatenate([x[:samples(0.2)], x[:samples(0.2)]])
        self.reports(check.check_timing(self.events, self.sounds, self.moves), r"S_WarnProjectile_01: lasts .* after 18 ticks")

    def test_data_with_a_shorter_wind_up(self):
        for _, move in self.moves:
            if move["id"] == "move_ashigaru_slash":
                move["startup"] = 7
            if move["id"] == "move_player_sickle_1":
                move["startup"] = 3
        errors = list(check.check_timing(self.events, self.sounds, self.moves))
        self.reports(errors, r"S_WarnNormal_01: .* after 7 ticks")
        self.reports(errors, r"move_player_sickle_1: SwingLight needs 80 ms")

    def test_moves_without_a_telegraph_are_normal(self):
        moves = list(check.moves_in({"enemies": [{"id": "enemy_x", "moves": [{"id": "move_x", "startup": 6}]}], "phases": [{"moves": ["move_x"]}]}))
        self.assertEqual([(owner, move["telegraph"], move["arcDegrees"]) for owner, move in moves], [("enemy_x", "normal", 90)])
        self.reports(check.check_timing(self.events, self.sounds, moves), r"S_WarnNormal_01: .* after 6 ticks")

    def test_swings_follow_the_warning(self):
        cues = {move["id"]: check.swing_cue(self.events, move) for _, move in self.moves}
        self.assertEqual([cues["move_" + name] for name in ("gonzo_smash", "gonzo_sweep", "gonzo_thrust", "ashigaru_slash", "player_katana_heavy")],
                         ["SwingHeavy", "SwingHeavy", "SwingThrust", "SwingLight", "SwingHeavy"])

    def test_harm_without_a_warning(self):
        for _, move in self.moves:
            if move["id"] == "move_gonzo_smash":
                move["telegraph"] = "none"
        self.reports(check.check_timing(self.events, self.sounds, self.moves), r"move_gonzo_smash: hurts, but promises no warning")

    def test_states_are_read_from_the_code(self):
        code = 'state = far ? "one" : "two";  // state = "no"\nif (state == "three" && phase == "no") m.memory.mechanicState = "four";\nreturn attack(*call, "five", 10);'
        self.assertEqual(check.states_in(code), {"one", "two", "three", "four", "five"})

    def test_states_of_higaki_and_of_the_men_who_sit(self):
        code = ('std::string& State() const { return memory.mechanicState; }\nif (h.State() == "asked" && h.Ticks("no_ticks", 40) > 3) h.State() = last ? "one" : "two";  // h.Do(kRun, 3, "no")\n'
                'h.Do(kCalls, std::max(1, h.Ticks("no_rest", 20)), "three");\nh.Do(kStands, 20, h.Alone() ? "four" : "");\nh.Do(kHalt, 9);\nHaltHigaki(h, 30, "no_cause");\n'
                'std::string_view CombatWorld::Seated(FighterId id) const {\n    return f->seated ? "sits" : "";\n}\nconst char* Other() { return "no_state"; }\n')
        self.assertEqual(check.states_in(code), {"one", "two", "three", "four", "sits"})
        found = {name: check.states_in((ROOT / "Source/HataCore/Private" / name).read_text(encoding="utf-8")) for name in ("BossHigaki.cpp", "Banner.cpp")}
        self.assertEqual(found["Banner.cpp"], {"man_sits", "man_rises", "man_turns"})
        self.assertEqual(found["BossHigaki.cpp"], {"higaki_" + name for name in ("charge", "turns", "halted", "carry", "planted", "calls", "pole", "alone")})
        del self.events["mechanicState"]["higaki_calls"], self.events["mechanicState"]["man_turns"]
        errors = list(check.check_events(ROOT, self.events, self.moves))
        self.reports(errors, r"report the state higaki_calls, which has no entry")
        self.reports(errors, r"report the state man_turns, which has no entry")
        self.assertFalse(any(entry.get("planned") for state, entry in self.good_events["mechanicState"].items() if state.startswith(("higaki_", "drum_", "monk_", "man_"))))

    def test_the_drum(self):
        self.assertEqual(list(check.check_drum(self.events, self.sounds, self.moves)), [])
        good = dict(self.sounds)
        self.sounds["S_DrumBeat_01"] = good["S_WarnHeavy_01"]
        errors = list(check.check_drum(self.events, self.sounds, self.moves))
        self.reports(errors, r"S_DrumBeat_01: too like the warning of a heavy blow")
        self.reports(errors, r"S_DrumBeat_01: its note moves by -")
        self.sounds = dict(good, S_DrumDead_02=good["S_DrumBeat_02"])
        errors = list(check.check_drum(self.events, self.sounds, self.moves))
        self.reports(errors, r"S_DrumDead_02: rings for")
        self.reports(errors, r"S_DrumDead_02: as loud as a beat")
        late = samples(3 / 60)
        self.sounds = dict(good, S_DrumStrokes_01=np.concatenate([np.zeros(late), good["S_DrumStrokes_01"]]), S_DrumStrokes_02=good["S_DrumDead_01"])
        errors = list(check.check_drum(self.events, self.sounds, self.moves))
        self.reports(errors, r"S_DrumStrokes_01: strokes at \d+, 7\d+ ms, they have to fall at 333 and 667")
        self.reports(errors, r"S_DrumStrokes_02: strokes at")
        for _, move in self.moves:
            if move["id"] == "move_drummer_signal":
                move["startup"] = 48                                  # somebody makes him quicker in the data
        errors = list(check.check_drum(self.events, good, self.moves))
        self.reports(errors, r"S_DrumStrokes_01: strokes at .* they have to fall at 267 and 533")
        self.reports(errors, r"S_DrumStrokes_01: still rings when the third stroke falls")

    def test_who_calls_and_who_answers(self):
        self.assertEqual(list(check.check_people(self.events, self.sounds)), [])
        good = dict(self.sounds)
        self.sounds.update({"S_ManAnswersMid_0%d" % i: good["S_ManAnswersLow_0%d" % i] for i in (1, 2, 3, 4)})
        self.sounds.update({"S_ManAnswersHigh_02": good["S_ManAnswersLow_02"], "S_HigakiCallPole_01": good["S_HigakiCall_01"], "S_HigakiNames_01": good["S_HigakiCall_01"], "S_MonkHigh_01": good["S_MonkWide_01"]})
        errors = list(check.check_people(self.events, self.sounds))
        for pattern in (r"ManAnswersLow and ManAnswersMid: \d+ and \d+ Hz", r"ManAnswersHigh: one man with several voices", r"S_HigakiCallPole_01: 2 calls are heard, there have to be 4",
                        r"S_HigakiNames_01: \d calls are heard, there have to be 4", r"the monk: his level cut"):
            self.reports(errors, pattern)

    def test_the_copy_for_the_game_is_current(self):
        with tempfile.TemporaryDirectory() as temp:
            build_audio.write_map(Path(temp), self.events)
            self.assertEqual(list(check.check_runtime(Path(temp), self.events)), [])
            self.events["telegraph"]["Heavy"]["play"] = "WarnNormal"
            self.reports(check.check_runtime(Path(temp), self.events), r"events.json: not what audio_events.json gives")

    def test_bow_string_must_go_quiet(self):
        x = self.sounds["S_BowDraw_01"]
        self.sounds["S_BowDraw_01"] = np.concatenate([x[:samples(0.35)], x[:samples(0.35)]])
        self.reports(check.check_timing(self.events, self.sounds, self.moves), r"S_BowDraw_01: the string")

    def test_kinds_that_sound_alike(self):
        for i in (1, 2, 3):
            self.sounds["S_WarnUnparryable_0%d" % i] = self.sounds["S_WarnNormal_0%d" % i]
        errors = list(check.check_kinds(self.events, self.sounds))
        self.reports(errors, r"WarnNormal and WarnUnparryable: too alike")
        self.reports(errors, r"differ only in nothing")

    def test_warning_that_sounds_like_a_parry(self):
        for i in (1, 2, 3):
            self.sounds["S_WarnUnparryable_0%d" % i] = self.sounds["S_Parry_0%d" % i]
        self.reports(check.check_kinds(self.events, self.sounds), r"S_WarnUnparryable_01: easily mistaken for S_Parry")

    def test_masked_warnings(self):
        for stem in ("S_WarnHeavy_01", "S_WarnNormal_02"):
            self.sounds[stem] = self.sounds[stem] * 10 ** (-15 / 20)
        errors = list(check.check_masking(self.events, self.sounds))
        self.reports(errors, r"WarnHeavy: only .* stands out from one other sound")
        self.reports(errors, r"WarnNormal: only .* stands out from a second warning")

    def test_ducking_is_needed(self):
        for bus in self.events["buses"].values():
            bus["duckDb"] = 0
        self.reports(check.check_masking(self.events, self.sounds), r"WarnCharge: only .* stands out from one other sound")

    def test_event_map(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            shutil.copytree(ROOT / "Content/Data/run", root / "Content/Data/run")
            header, brains = root / "Source/HataCore/Public/Hata/Combat.h", root / "Source/HataCore/Private"
            header.parent.mkdir(parents=True)
            brains.mkdir()
            shutil.copy(ROOT / "Source/HataCore/Private/Enemy.cpp", brains)
            boss = (ROOT / "Source/HataCore/Private/Boss.cpp").read_text(encoding="utf-8")
            (brains / "Boss.cpp").write_text(boss.replace('state = "call_ashigaru"', 'state = "howling"'), encoding="utf-8")
            text = (ROOT / "Source/HataCore/Public/Hata/Combat.h").read_text(encoding="utf-8")
            header.write_text(text.replace("Killed, PostureBroken", "Killed, PostureBroken, GuardShattered"), encoding="utf-8")
            self.assertIn("GuardShattered", header.read_text(encoding="utf-8"))
            self.events["telegraph"]["Sideways"] = {"play": "WarnSideways"}
            self.events["phase"]["Dead"] = {}
            self.events["ambience"]["room_nowhere"] = "AmbWind"
            shutil.copytree(ROOT / "Content/Data/narrative", root / "Content/Data/narrative")
            self.events["ambience"]["line_nobody_speaks"] = "AmbWind"
            screens = root / "Source/Hatanashi/Private"
            screens.mkdir(parents=True)
            (screens / "HataUiNew.cpp").write_text('Ui->Cue(bOpen ? TEXT("confirm") : TEXT("deny"));\nif (Feedback) { Feedback->Ui(TEXT("gong")); }\nUi.Cue(TEXT("reward"));\nUi.Cue(TEXT("brush"));\nUi.Cue(TEXT("paper"));\nUi.Cue(TEXT("thumb"));\n', encoding="utf-8")
            self.events["mechanicState"]["calling"]["silent"] = "too"
            self.events["swing"]["heavyTelegraphs"].append("Massive")
            for state, entry in self.events["mechanicState"].items():         # here nobody has written a word about chapters 2 to 5 yet
                if state.startswith(("musketeer_", "bomber_", "bundle_", "gensai_", "duelist_", "ambusher_", "grappler_", "twin_", "saku_", "nozomi_", "mound_", "bell_", "last_", "ally_", "monk_", "drum_", "higaki_", "man_", "genkei_", "attendant_", "sakichi_")):
                    entry["planned"] = True
            self.events["phase"]["Down"] = {"silent": "the other place where BodyFall is heard"}
            (root / "Docs").mkdir()
            shutil.copy(ROOT / "Docs/DESIGN.md", root / "Docs")
            del self.events["bodyMaterial"]["enemy_archer"]
            errors = list(check.check_events(root, self.events, self.moves))
            for pattern in (r"HitOutcome::GuardShattered has no entry", r"names Sideways, which", r"WarnSideways is not a cue", r"phase\.Dead needs either", r"nothing plays BodyFall",
                            r"unknown room room_nowhere", r"no bodyMaterial for enemy_archer", r"report the state howling, which has no entry", r"names call_ashigaru, which no brain reports",
                            r"mechanicState\.calling needs either", r"heavyTelegraphs names Massive", r"unknown line line_nobody_speaks",
                            r"HataUiNew\.cpp plays the sound gong, which has no row", r"a row horn that no code plays"):
                self.reports(errors, pattern)
            self.assertEqual(len(errors), 14, errors)

            # A brain of chapter 2 may come before its sound and after it: a row that is planned is right with it and without it.
            planned = [state for state, entry in self.events["mechanicState"].items() if entry.get("planned")]
            self.assertIn("musketeer_aim", planned)
            (brains / "EnemyCh2.cpp").write_text('memory.mechanicState = locked ? "musketeer_locked" : "musketeer_aim";\n', encoding="utf-8")
            self.assertEqual(list(check.check_events(root, self.events, self.moves)), errors)
            del self.events["mechanicState"]["musketeer_locked"]
            self.reports(list(check.check_events(root, self.events, self.moves)), r"report the state musketeer_locked, which has no entry")
            (brains / "EnemyCh2.cpp").unlink()
            del self.events["mechanicState"]["musketeer_aim"]["planned"]
            self.reports(list(check.check_events(root, self.events, self.moves)), r"names musketeer_aim, which no brain reports")


    def test_states_that_the_engine_shows(self):
        self.assertLessEqual({"mound_rise", "mound_settle", "bell_ring", "bell_run", "last_words"}, check.shown_in(ROOT))
        del self.events["mechanicState"]["mound_rise"], self.events["mechanicState"]["nozomi_falls"]
        errors = list(check.check_events(ROOT, self.events, self.moves))
        self.reports(errors, r"report the state mound_rise, which has no entry")
        self.reports(errors, r"report the state nozomi_falls, which has no entry")
        self.assertEqual(len(errors), 4, errors)                             # the other two: now nothing plays their cues

    def test_every_sound_of_the_screens_has_a_row(self):
        found = set().union(*(check.ui_sounds_in(path.read_text(encoding="utf-8")) for path in (ROOT / "Source/Hatanashi").rglob("*.cpp")))
        self.assertEqual(found, {"confirm", "deny", "reward", "horn", "brush", "paper", "thumb"})          # an empty search would pass the check as well

    def test_a_state_may_be_announced(self):
        code = '// %s a stand-in plays.\n//   gunner: "load_1", "_2" powder; "aim_high" he waits\n{Archetype::Gunner, nullptr, {"move_x"}}'
        self.assertEqual(check.announced_in(code % "While `think` is nullptr"), {"load_1", "load_2", "aim_high"})
        self.assertEqual(check.announced_in(code % "Nowhere"), set())        # his brain is there: now the row must match it

    def test_rooms_of_a_chapter_without_data(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            (root / "Docs").mkdir()
            (root / "Docs/DESIGN.md").write_text("| `room_ch2_range` | x |\n| `room_ch1_old` | x |\ntext `room_ch2_no_row`\n", encoding="utf-8")
            (root / "Content/Data/run").mkdir(parents=True)
            (root / "Content/Data/run/chapter1.json").write_text('{"chapters": [{"rooms": [{"id": "room_ch1_a"}]}]}', encoding="utf-8")
            self.assertEqual(check.rooms_of(root), {"room_ch1_a", "room_ch2_range"})

    def test_the_game_gets_only_rooms_that_exist(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            run = root / "Content/Data/run"
            run.mkdir(parents=True)
            (run / "chapter1.json").write_text('{"chapters": [{"rooms": [{"id": "room_ch1_dry_well"}]}]}', encoding="utf-8")
            build_audio.write_map(root, self.events)
            read = lambda: json.loads((root / build_audio.RUNTIME).read_text(encoding="utf-8"))
            self.assertEqual({name for name in read()["ambience"] if name.startswith("room_")}, {"room_ch1_dry_well"})
            self.assertNotIn("room_ch2_gun_platform", read()["beatMusic"])
            self.assertEqual(read()["beatMusic"]["roundTicks"], 330)
            (run / "chapter2.json").write_text('{"chapters": [{"rooms": [{"id": "room_ch2_gun_platform"}]}]}', encoding="utf-8")
            self.reports(check.check_runtime(root, self.events), r"run Tools/Audio/build_audio.py --map")      # the merge that brings the rooms is told
            build_audio.write_map(root, self.events)
            self.assertEqual(read()["beatMusic"]["room_ch2_gun_platform"], "MusGensai")

    def test_a_sound_left_to_somebody_who_does_not_play_it(self):
        self.events["mechanicState"]["musketeer_locked"]["play"] = "WarnHeavy"
        self.events["prop"]["Kite"] = {"hit": "HitWood"}
        del self.events["prop"]["Keg"]
        errors = list(check.check_events(ROOT, self.events, self.moves))
        self.reports(errors, r"mechanicState\.musketeer_locked leaves WarnHeavy to 'gun', which does not play it")
        self.reports(errors, r"PropKind::Keg has no entry in 'prop'")
        self.reports(errors, r"'prop' names Kite")

    def test_two_senses(self):
        clap = dict(start="struck", band=1000.0, peak=1000.0, beats=1, growl=False, length=0.2)
        self.assertEqual(check.senses_apart(clap, dict(clap, band=1300.0, peak=1300.0, length=0.25)), [])
        self.assertEqual(check.senses_apart(clap, dict(clap, start="swelling", peak=2000.0, beats=3)), ["start", "band", "rhythm"])
        self.assertEqual(check.senses(self.sounds["S_WarnGun_01"])["start"], "swelling")
        self.assertEqual(check.senses(self.sounds["S_WarnLane_01"])["start"], "struck")
        self.sounds["S_WarnCircle_01"] = self.sounds["S_WarnCharge_01"]
        self.reports(check.check_kinds(self.events, self.sounds), r"S_WarnCharge_0\d and S_WarnCircle_01: of start, band and rhythm only nothing differs")

    def test_a_loud_sound_beside_the_warnings(self):
        self.assertEqual(list(check.check_margins(self.events, self.sounds)), [])
        self.events["mechanicState"]["duelist_lead"]["gainDb"] = -6                        # as soft as a mere help
        self.reports(check.check_margins(self.events, self.sounds), r"WarnLead: only 2\.\d dB louder")
        self.events["mechanicState"]["duelist_lead"]["gainDb"] = -1.5
        self.events["buses"]["Shot"]["duckDb"] = 0
        self.reports(check.check_margins(self.events, self.sounds), r"WarnCircle: only .* dB louder than S_GunNear")

    def test_the_orders(self):
        self.assertEqual(list(check.check_orders(self.events, self.sounds)), [])
        good = dict(self.sounds)
        self.sounds["S_SakichiVolley_01"] = good["S_SakichiCharge_01"]                     # it climbs, and that is another order
        self.sounds["S_GenkeiShield_02"] = good["S_GenkeiVolley_02"]
        self.sounds["S_GenkeiCharge_03"] = good["S_SakichiCharge_03"]                      # the throat of the other
        for i in (1, 2, 3):
            self.sounds["S_GenkeiAskFall_%02d" % i] = good["S_GenkeiAskSweep_%02d" % i]
        errors = list(check.check_orders(self.events, self.sounds))
        for pattern in (r"S_SakichiVolley_01: ends", r"S_GenkeiShield_02: ends", r"orders for the charge: the two who give them sound alike", r"genkei_five_fall and genkei_five_sweep"):
            self.reports(errors, pattern)

    def test_the_three_calls(self):
        self.assertEqual(list(check.check_calls(ROOT, self.events, self.sounds)), [])
        good = dict(self.sounds)
        self.sounds["S_CallLow2_01"] = good["S_CallLow3_01"]                               # says three when it is the second
        self.sounds["S_CallMid1_02"] = np.concatenate([np.zeros(samples(0.03)), good["S_CallMid1_02"]])       # 30 ms late: the count limps
        self.sounds["S_CallHigh1_01"] = good["S_CallMid1_01"]                              # one row with the voice of another
        self.sounds["S_Load3_01"] = np.concatenate([good["S_Load3_01"], good["S_Load3_01"]])
        errors = list(check.check_calls(ROOT, self.events, self.sounds))
        for pattern in (r"S_CallLow2_01: 3 strokes, call 2 must have 2", r"Mid: the calls start 30 ms apart", r"rows Mid and High: the voices are only", r"S_Load3_01: .* ms long, the next call"):
            self.reports(errors, pattern)
        self.assertEqual(len(errors), 4, errors)
        self.events["calls"]["everyTicks"], self.events["beatMusic"]["roundTicks"] = 60, 300
        errors = list(check.check_calls(ROOT, self.events, good))
        self.reports(errors, r"every 60, the round says 42 and 70")
        self.reports(errors, r"beatMusic\.roundTicks is not the length of a round")

    def test_the_round_of_the_boss_is_read_from_his_data(self):
        with tempfile.TemporaryDirectory() as temp:
            folder = Path(temp) / "Content/Data/bosses"
            folder.mkdir(parents=True)
            (folder / "chapter2.json").write_text('{"bosses": [{"tuning": {"ignite_ticks": 78, "volley_ticks": 20, "smoke_ticks": 22, "count_ticks": 64}}]}', encoding="utf-8")
            self.reports(check.check_calls(Path(temp), self.events, self.sounds), r"music\.py: the round is .*70.*, the data of the boss says .*64")

    def test_calls_over_the_next_row(self):
        self.assertEqual(list(check.check_counts(self.events, self.sounds)), [])
        del self.events["buses"]["Shot"]["underCallDb"]                                    # the next volley stays as loud as it is
        self.reports(check.check_counts(self.events, self.sounds), r"Low row: only \d+% of call 2 is heard over the next row in the second phase, 60% is the minimum")

    def test_music_off_the_beat(self):
        self.assertEqual(list(check.check_beat(self.events, self.sounds)), [])
        good = self.sounds["S_MusGensai_01"]
        self.sounds["S_MusGensai_01"] = np.roll(good, samples(0.2), axis=1)
        errors = list(check.check_beat(self.events, self.sounds))
        self.reports(errors, r"no stroke on count 1 of round 1")
        self.reports(errors, r"round \d+ is not quiet while the row fires")
        self.sounds["S_MusGensai_01"] = good[:, :-4800]
        self.reports(check.check_beat(self.events, self.sounds), r"does not hold a whole number of rounds")


    def test_the_signs_of_a_body(self):
        self.assertEqual(set(check.SIGNS), {"Scrape", "Bell", "Lead", "Fixed", "Drop"})
        good = dict(self.sounds)
        for i in (1, 2, 3):
            self.sounds["S_WarnScrape_0%d" % i] = good["S_FootGrass_0%d" % i] * 10 ** (15 / 20)       # somebody walks through grass, loudly
            self.sounds["S_WarnBell_0%d" % i] = good["S_WarnProjectile_0%d" % i]
        errors = list(check.check_kinds(self.events, self.sounds))
        self.reports(errors, r"S_WarnScrape_0\d: easily mistaken for S_FootGrass")
        self.reports(errors, r"WarnProjectile and WarnBell: too alike")
        self.sounds = dict(good, S_WarnFixed_01=np.concatenate([good["S_WarnFixed_01"], good["S_WarnFixed_02"]]), S_WarnLead_02=np.tile(good["S_WarnLead_02"], 2))
        errors = list(check.check_timing(self.events, self.sounds, self.moves))
        self.reports(errors, r"S_WarnFixed_01: lasts .* after 16 ticks")
        self.reports(errors, r"S_WarnLead_02: lasts .* after 24 ticks")

    def test_music_of_the_twins(self):
        self.assertEqual(list(check.check_twins(ROOT, self.events, self.sounds)), [])
        good = dict(self.sounds)
        self.sounds["S_MusTwinsEven_01"] = np.roll(good["S_MusTwinsEven_01"], samples(0.15), axis=1)
        self.sounds["S_MusTwinsLong_01"] = good["S_MusTwinsLong_01"][:, :-samples(0.5)]
        n = good["S_MusTwinsEmpty_01"].shape[1]
        self.sounds["S_MusTwinsEmpty_01"] = good["S_MusTwinsEmpty_01"] + 0.1 * noise(np.random.default_rng(1), n, 1300, 1.5)     # something rustles in the empty beat
        errors = list(check.check_twins(ROOT, self.events, self.sounds))
        for pattern in (r"S_MusTwinsEven_01: no stroke on the blade at tick 0 of round 1", r"S_MusTwinsLong_01: does not hold a whole number",
                        r"S_MusTwinsEmpty_01: only \d+% of the sign for the next blade"):
            self.reports(errors, pattern)
        with tempfile.TemporaryDirectory() as temp:
            folder = Path(temp) / "Content/Data/bosses"
            folder.mkdir(parents=True)
            (folder / "chapter3.json").write_text('{"bosses": [{"tuning": {"beat_even": 50, "beat_short": 30, "beat_long": 60, "rest_ticks": 90}}]}', encoding="utf-8")
            self.assertEqual(list(check.check_twins(Path(temp), self.events, good)), ["music_ch3.py: even is 45 ticks, the data of the boss says 50"])

    def test_steps_that_carry_the_count(self):
        self.assertEqual(list(check.check_steps(self.events, self.sounds)), [])
        self.sounds["S_StepTen2_01"] = self.sounds["S_StepTen3_01"]
        self.assertEqual(list(check.check_steps(self.events, self.sounds)), ["S_StepTen2_01: 3 beads, step 20 must have 2"])

    def test_two_halves_of_a_line(self):
        self.assertEqual(list(check.check_halves(self.events, self.sounds)), [])
        good = dict(self.sounds)
        self.sounds["S_TwinCallSaku_01"] = good["S_TwinAnswerSaku_01"]
        self.reports(check.check_halves(self.events, self.sounds), r"the first half ends at \d+ to \d+ Hz")
        self.sounds = dict(good, S_TwinCallNozomi_01=good["S_TwinCallSaku_01"])
        self.reports(check.check_halves(self.events, self.sounds), r"their voices are too alike")


class Measurements(unittest.TestCase):
    """The rulers themselves, on sounds whose answer is known."""

    def test_loudness_reference(self):
        x = np.sin(2 * np.pi * 997 * clock(2 * SR))                # BS.1770: a full-scale 997 Hz sine in one channel reads -3.01 LUFS
        self.assertAlmostEqual(loudness(x, True), -3.01, delta=0.05)
        with tempfile.TemporaryDirectory() as temp:
            write(Path(temp) / "sine.wav", x * 0.1)
            for loop in (False, True):
                level, peak = check.ffmpeg_levels(Path(temp) / "sine.wav", loop)
                self.assertAlmostEqual(level, -23.0, delta=0.15)
                self.assertAlmostEqual(peak, -20.0, delta=0.15)

    def test_rise_ripples_pitch_and_strongest(self):
        t = clock(samples(0.4))
        tone = np.sin(2 * np.pi * 400 * t)
        self.assertLess(check.rise(tone * np.exp(-t / 0.05)), check.STRUCK)
        self.assertAlmostEqual(check.rise(tone * np.minimum(1, t / 0.2)), 0.16, delta=0.02)
        self.assertEqual(check.ripples(tone), 0)
        self.assertAlmostEqual(check.ripples(tone * (0.6 + 0.4 * np.cos(2 * np.pi * 30 * t))), 12, delta=1)
        voice = sum(np.sin(2 * np.pi * 120 * k * t) / k for k in range(1, 9)) * np.hanning(len(t))
        self.assertAlmostEqual(check.pitch(voice), 120, delta=2)
        self.assertAlmostEqual(check.strongest(np.concatenate([tone * 0.1, tone, tone * 0.1]), 0.1), check.strongest(tone, 0.1), delta=0.1)

    def test_true_peak_between_samples_and_limiter(self):
        x = np.sin(2 * np.pi * SR / 4 * clock(SR) + np.pi / 4)     # samples at 0.707, the wave itself reaches 1
        self.assertAlmostEqual(true_peak(x[2000:-2000] * np.hanning(SR - 4000)), 0.0, delta=0.05)
        rng = np.random.Generator(np.random.PCG64(1))
        self.assertLess(np.abs(limit(noise(rng, SR, 1000, 2) * 0.5, -6.0)).max(), 0.502)

    def test_onset_beats_movement_centroid(self):
        t = clock(samples(0.1))
        ping = lambda f: np.sin(2 * np.pi * f * t) * np.hanning(len(t))
        gap = np.zeros(samples(0.05))
        two = np.concatenate([gap, ping(500), gap, ping(1000), gap])
        self.assertAlmostEqual(check.onset(two), 0.06, delta=0.002)
        self.assertEqual(check.beats(two), 2)
        self.assertAlmostEqual(check.movement(np.concatenate([ping(500), ping(1000)])), 1.0, delta=0.05)
        self.assertAlmostEqual(check.centroid(ping(2000)), 2000, delta=5)


class Mix(unittest.TestCase):
    """check_mix.py on a recording made here: each warning once, a second apart, 40 ms late, over noise."""

    def recording(self, noise_level, late=0.04, silent=None):
        rng, lines = np.random.Generator(np.random.PCG64(3)), ["[2026.01.01-10.00.00:000][ 1]LogHata: Display: HATA_SOUND recording"]
        x = noise(rng, 8 * SR, 1500, 5) * noise_level
        for i, kind in enumerate(sorted(check_mix.KINDS)):
            sound = check_mix.mono(ROOT / "SourceAudio" / ("S_" + kind + "_01.wav"))
            at = samples(1 + i + late)
            if kind != silent:
                x[at:at + len(sound)] += sound
            lines.append("[2026.01.01-10.00.%02d:000][ 1]LogHata: Verbose: HATA_SOUND Warning S_%s_01 from 0 ms at 1.00" % (1 + i, kind))
        return "\n".join(lines), x

    def test_heard_masked_missing_late(self):
        self.assertEqual(check_mix.judge(*self.recording(0.005))[1], [])
        self.assertEqual(len(check_mix.judge(*self.recording(0.8))[1]), 7)             # none of the six survives, and the mix clips
        self.assertRegex(" ".join(check_mix.judge(*self.recording(0.005, silent="WarnHeavy"))[1]), r"^S_WarnHeavy_01 at .* cannot be found[^E]*$")
        self.assertEqual(len(check_mix.judge(*self.recording(0.005, late=0.15))[1]), 6)
        log, x = self.recording(0.005)
        self.assertRegex(check_mix.judge(log.replace("WarnCharge", "WarnNormal"), x)[1][0], r"not in the recording: WarnCharge")

    def test_a_tour_of_everything_records_twice(self):
        log, x = self.recording(0.005)
        whole = "[2026.01.01-09.59.00:000][ 1]LogHata: tour\n%s\n[x]LogHata: Display: HATA_FXTOUR scene mix\n[2026.01.01-10.05.00:000][ 1]LogHata: Display: HATA_SOUND recording\nrounds\n[x]LogHata: Display: HATA_FXTOUR scene rhythm\nend" % log
        self.assertEqual(check_mix.judge(check_mix.scene_of(whole, "mix"), x)[1], [])
        self.assertRegex(check_mix.scene_of(whole, "rhythm"), r"^\[2026.01.01-10.05.00:000\].*recording\nrounds\n[^\n]*$")
        self.assertEqual(check_mix.scene_of(log, "mix"), log)                          # a log that was cut before the scene ended

    def test_the_warnings_of_chapter_2(self):
        log, x = self.recording(0.005)
        self.assertRegex(" ".join(check_mix.judge(log, x, check_mix.KINDS | check_mix.GROUND)[1]), r"^not in the recording: WarnCircle, WarnGun, WarnLane$")

    def test_busy_computer(self):
        def log(frames_per_second, extra=()):
            rows = ["[2026.01.01-10.00.%02d:000][%3d]LogHata: HATA_SOUND %s" % (i, 990 + frames_per_second * i, "Foot S_x_01 from 0 ms at 1" if i else "recording") for i in range(6)]
            rows = [r.replace("[%d]" % (990 + frames_per_second * i), "[%3d]" % ((990 + frames_per_second * i) % 1000)) for i, r in enumerate(rows)]
            return "\n".join(rows[:3] + list(extra) + rows[3:])
        dry = "[2026.01.01-10.00.02:500][  1]LogAudioMixer: Display: Audio Buffer Underrun (starvation) detected. InstanceID=1"
        self.assertEqual(check_mix.disturbed(log(60)), [])                             # the frame counter starts again at 1000
        self.assertEqual(check_mix.disturbed(log(20)), ["only 20 frames per second"])
        self.assertEqual(check_mix.disturbed(log(60, [dry])), ["the sound device ran dry 1 times"])
        self.assertEqual(check_mix.disturbed(dry + "\n" + log(60)), [])               # before the recording it does not matter


class Rhythm(unittest.TestCase):
    """check_rhythm.py on a recording made here: three rounds of the guns, one row after another, 25 ms late, over their music."""

    @classmethod
    def setUpClass(cls):
        cls.events = json.loads((ROOT / "Content/Data/audio/events.json").read_text(encoding="utf-8"))
        cls.files = {}

    def sounds(self, name):
        if name not in self.files:
            self.files[name] = check_mix.mono(check_mix.file_named(name))
        return self.files[name]

    def recording(self, moved=None, rows=check_rhythm.ROWS, music=0.0, skipped=0, every=330):
        """moved: {(row, count): ticks}. skipped: ticks of the second call that the game leaves out because its frame came late."""
        tick, asked = 1 / 60, []
        x = np.zeros(int((2 + (every * (max(3, len(rows)) - 1) + 330) * tick) * SR))

        def add(name, seconds, skip=0.0, gain=1.0):
            at, sound = samples(seconds + 0.025), self.sounds(name)[samples(skip) if skip else 0:]
            sound = sound[:len(x) - at]
            x[at:at + len(sound)] += gain * sound

        add("S_MusGensai_01", 1 + max(music, 0) * tick, max(-music, 0) * tick, 0.8)
        for i, row in enumerate(rows):
            lit = 1 + i * every * tick
            asked.append((lit, "Warning S_WarnLane_01", 0))
            add("S_WarnLane_01", lit)
            add("S_VolleyNear_01", lit + 78 * tick)
            for count in range(3):
                when = lit + (120 + 70 * count + (moved or {}).get((i, count), 0)) * tick
                late = skipped * tick if count == 1 else 0
                name = "S_%s_01" % self.events["calls"][row][count]
                asked.append((when + late, "Call " + name, late * 1000))
                add(name, when + late, late)
        start = check_mix.datetime.datetime(2026, 1, 1, 10)
        stamp = lambda seconds: (start + check_mix.datetime.timedelta(seconds=seconds)).strftime("[%Y.%m.%d-%H.%M.%S:") + "%03d][ 1]LogHata: HATA_SOUND " % (seconds * 1000 % 1000)
        lines = [stamp(0) + "recording", stamp(1) + "Music MusGensai from 0.00 s"] + [stamp(when) + "%s from %.0f ms at 1.00" % (name, skip) for when, name, skip in sorted(asked)]
        return "\n".join(lines), x / max(1, np.abs(x).max())

    def judge(self, **how):
        log, x = self.recording(**how)
        return check_rhythm.judge(log, x, self.events, self.sounds, "threefold" if how.get("every") else "rhythm")

    def test_rows_that_overlap(self):
        """The second phase: the first call of a row comes after the lines of the next one, and must not be measured against them."""
        phase = dict(rows=check_rhythm.ROWS * 3, every=110)
        lines, errors = self.judge(**phase)
        self.assertEqual(errors, [])
        self.assertEqual(len(lines), 30)                       # 27 calls, three rounds of the music
        self.assertRegex(" ".join(self.judge(moved={(4, 1): 4}, **phase)[1]), r"^S_CallMid2_01 comes \+4\.0 ticks off its beat S_CallMid3_01 comes -4\.0 ticks off its beat$")
        self.assertRegex(" ".join(self.judge(rows=check_rhythm.ROWS * 2 + ("Low", "High", "Mid"), every=110)[1]), r"^the rows called .*Low, High, Mid, not low, middle, high$")
        log, x = self.recording(**phase)
        self.assertRegex(" ".join(check_rhythm.judge(log, x, self.events, self.sounds)[1]), r"9 lanes were lit, not 3")

    def test_on_the_beat(self):
        lines, errors = self.judge()
        self.assertEqual(errors, [])
        self.assertEqual(len(lines), 12)                       # nine calls, three rounds of the music
        self.assertLess(max(abs(float(re.search(r"([+-][\d.]+)(?: ticks from the lane)?$", line)[1])) for line in lines), 0.05)

    def test_a_late_frame_that_leaves_out_the_start_of_a_call_keeps_the_beat(self):
        self.assertEqual(self.judge(skipped=2)[1], [])

    def test_every_fault_is_reported(self):
        self.assertRegex(" ".join(self.judge(moved={(1, 1): 4})[1]), r"^S_CallMid2_01 comes \+4\.0 ticks off its beat S_CallMid3_01 comes -4\.0 ticks off its beat$")
        self.assertRegex(" ".join(self.judge(rows=("Low", "High", "Mid"))[1]), r"^the rows called Low, High, Mid, not low, middle, high$")
        self.assertRegex(" ".join(self.judge(rows=("Low", "Mid"))[1]), r"^the rows called Low, Mid, not low, middle, high 2 lanes were lit, not 3$")
        self.assertRegex(" ".join(self.judge(music=8)[1]), r"^the music is \+8\.0 ticks off the guns in round 1 .* in round 2 .* in round 3$")
        log, x = self.recording()
        self.assertEqual(check_rhythm.judge(log.replace("Music MusGensai", "Musik"), x, self.events, self.sounds)[1], ["the music never began"])
        errors = check_rhythm.judge(log, np.concatenate([x[:samples(3)], 0.001 * noise(np.random.Generator(np.random.PCG64(3)), len(x) - samples(3), 1500, 5)]), self.events, self.sounds)[1]
        self.assertRegex(" ".join(errors), r"S_CallLow2_01 at 4\.17 s cannot be found")


class Licences(unittest.TestCase):
    def test_only_own_rows_change(self):
        with tempfile.TemporaryDirectory() as temp:
            root, path = Path(temp), Path(temp) / "LICENSES/assets.csv"
            path.parent.mkdir()
            head = 'path,source_url,author,licence,sha256,date\nZ.jpg,https://a,"B, C",CC0-1.0,1,2026-01-01\n'
            path.write_text(head + "SourceAudio/a.wav,,x,Original,1,2026-01-01\nSourceAudio/old.wav,,x,Original,1,2026-01-01\nA.jpg,,x,Original,1,2026-01-01\n", encoding="utf-8")
            build_audio.update_licences(root, {"SourceAudio/a.wav": "1", "SourceAudio/b.wav": "2"}, {"SourceAudio/a.wav", "SourceAudio/b.wav"})
            text = path.read_text(encoding="utf-8")
            self.assertTrue(text.startswith(head + "SourceAudio/a.wav,,x,Original,1,2026-01-01\nA.jpg,"))
            with open(path, newline="", encoding="utf-8") as handle:
                self.assertEqual([r["path"] for r in csv.DictReader(handle)], ["Z.jpg", "SourceAudio/a.wav", "A.jpg", "SourceAudio/b.wav"])


if __name__ == "__main__":
    unittest.main()
