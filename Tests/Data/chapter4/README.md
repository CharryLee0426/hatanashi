Placeholders for chapter 4. None is left: its enemies, Higaki, its run and its lines are all in `Content/Data`, and the game plays the chapter from there.

The folder stays because switches and tests name it, and because the next one who needs a stand-in finds the way here:

    -HataExtraData=<full path of Tests/Data/chapter4>     (builds that are not shipped)
    python3 Tools/QA/validate_data.py --extra Tests/Data/chapter4

`Chapter4.h` (`Placeholder4`, `Four`) looks into `Content/Data` first. A file there takes the place of the whole file of the same name here.
