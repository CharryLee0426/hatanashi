Placeholders for chapter 3. The game never sees them unless it is told to:

    -HataExtraData=<full path of Tests/Data/chapter3>     (builds that are not shipped)
    python3 Tools/QA/validate_data.py --extra Tests/Data/chapter3

`Tests/Core/test_run_chapter3.cpp` loads all of it through the loaders of the game. The numbers are those of `Docs/DESIGN.md` 3.1, 3.2, 4.2,
5.2 and 6; the enemies stand still until package W3b has written their brains, and the twins fight with the common brain until W4b has. The words are only
there so that every scene of the engine is reached.

A real file in `Content/Data` with the same name (`enemies/chapter3.json` and so on) takes the place of the whole file here. Whoever writes it begins
with a copy of the one here, so that no name is lost, and deletes this one when his package is merged.
