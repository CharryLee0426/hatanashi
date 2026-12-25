// Where a sweep meets somebody, in metres: once for the tests (HataFxSweep.h) and once for the picture (GROUND_COLOUR in Tools/Editor/import_fx.py).
// So this has to be C++ and HLSL at the same time. After a change M_FxGround has to be made again: Tools/Editor/import_fx.py.
// In: AtX, AtY from the place where he winds up, X ahead of him; Reach, the range with a body's radius; Inner, the ring in which nobody is met; Run, how far he
// comes forward between the first and the last of the Ticks in which he strikes; HalfCos, HalfSin of half the arc; Body, by how much the sides count wider.
// Out: Edge, how far it is to the edge of all that, negative where he meets somebody; Fill, from 0 at its inner edge to 1 at the outer one.
float Edge = 1000.0f, Nearest = 1000.0f, Farthest = 0.0f, Fill = 0.0f;
float Blade = Reach - Body, Aside = abs(AtY);
for (int Step = 0; Step < int(Ticks) * 4 - 3; ++Step) {                                                // four to a tick, or the ends of the ring look like a saw
    float Ahead = AtX - Run * float(Step) / max(Ticks * 4.0f - 4.0f, 1.0f);
    float Off = sqrt(Ahead * Ahead + Aside * Aside);
    float Along = Ahead * HalfCos + Aside * HalfSin, Beyond = Aside * HalfCos - Ahead * HalfSin;       // on the line that ends the arc, and outside it
    float Past = Along - min(max(Along, 0.0f), Blade), Side = sqrt(Past * Past + Beyond * Beyond);
    if (Beyond < 0.0f) { Side = -min(abs(Beyond), Off); }
    Edge = min(Edge, max(max(Side - Body, Off - Reach), Inner - Off));
    Nearest = min(Nearest, Off);
    Farthest = max(Farthest, Off);
}
Fill = saturate((Farthest - Inner) / max(Farthest - Inner + Reach - Nearest, 0.001f));
