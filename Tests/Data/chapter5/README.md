Placeholders for chapter 5. The game never sees them unless it is told to:

    -HataExtraData=<full path of Tests/Data/chapter5>     (builds that are not shipped)
    python3 Tools/QA/validate_data.py --extra Tests/Data/chapter5

`Chapter5.h` (`Placeholder5`, `Five`) loads all of it through the loaders of the game, and `test_ch5_walk.cpp` walks it from the ferry to the last stroke. The numbers are those of
`Docs/DESIGN.md` 4.4. 严景 is no placeholder any more: his data is `Content/Data/bosses/chapter5.json`, his brain `BossGenkei.cpp`. The words are
only there so that every scene of `Docs/ARCHITECTURE.md` 14.1 is reached.

A real file in `Content/Data` with the same name (`bosses/chapter5.json` and so on) takes the place of the whole file here. Whoever writes it begins with a copy of the one here, so that no
name is lost, and deletes this one when his package is merged. `run/chapter5.json`, `enemies/chapter5.json`, `enemies/allies.json` and
`bodies/chapter5.json` are real already; the bodies borrow meshes and clips until their own are made.
