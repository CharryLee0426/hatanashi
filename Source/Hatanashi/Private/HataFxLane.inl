// Where a volley meets somebody, in metres: once for the tests (HataFxLane.h) and once for the picture (GROUND_COLOUR in Tools/Editor/import_fx.py).
// So this has to be C++ and HLSL at the same time. After a change M_FxGround has to be made again: Tools/Editor/import_fx.py.
// In: AlongX, AsideY from the end where it is fired, X towards the other one; Long, Wide, the length of the lane and its width to each side; Stops, up to four
// covers: how far along and aside their middle is, half their width, and 1 if there is one. Behind a cover, as seen from the guns, nobody is met.
// Out: Shade, how far it is to the nearest shade of a cover, negative within; Edge, how far to the edge of what the balls sweep, negative within. Whoever stands
// there with any part of himself is met, unless the middle of him is in the shade.
float Shade = 1000.0f;
for (int Stop = 0; Stop < 4; ++Stop) {
    float Hidden = max(abs(AsideY - Stops[Stop].y) - Stops[Stop].z, Stops[Stop].x - AlongX);
    if (Stops[Stop].w > 0.5f) { Shade = min(Shade, Hidden); }
}
float Edge = max(max(abs(AsideY) - Wide, max(-AlongX, AlongX - Long)), -Shade);
