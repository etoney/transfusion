#pragma once
// Factory presets. A preset changes everything except the settings that belong to your guitar and your mix:
// Pickup, Output, Level Match and Hear Raw stay where you put them. Anything not listed goes to its default.
#include <utility>
#include <vector>

namespace tf
{
struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
inline const std::vector<Preset>& factoryPresets()
{
    // guitar: 0 Dreadnought spruce, 1 Dreadnought mahogany, 2 Slope shoulder, 3 Jumbo, 4 Orchestra, 5 Grand auditorium,
    //         6 Parlor, 7 Twelve-fret, 8 All mahogany, 9 Jumbo twelve-string, 10 Classical, 11 Resonator
    static const std::vector<Preset> p {
        { "Full Strum",       { { "guitar", 0 },  { "quack", .50f }, { "pick", .25f }, { "amount", .80f }, { "mix", .15f }, { "width", .40f } } },
        { "Strum in a Mix",   { { "guitar", 5 },  { "quack", .55f }, { "pick", .15f }, { "amount", .70f }, { "ring", .35f }, { "position", .75f }, { "air", 1.5f }, { "mix", .06f }, { "width", .55f } } },
        { "Fingerpicked",     { { "guitar", 4 },  { "quack", .45f }, { "pick", .50f }, { "amount", .85f }, { "ring", .60f }, { "position", .45f }, { "air", 1.5f }, { "mix", .20f }, { "width", .45f } } },
        { "Acoustic Lead",    { { "guitar", 6 },  { "quack", .60f }, { "pick", .30f }, { "amount", .75f }, { "ring", .55f }, { "position", .55f }, { "air", 1.0f }, { "mix", .22f }, { "width", .25f } } },
        { "Dark Intro",       { { "guitar", 8 },  { "quack", .70f }, { "pick", .45f }, { "amount", .90f }, { "size", .25f }, { "ring", .70f }, { "position", .25f }, { "air", -2.0f }, { "mix", .48f }, { "width", .70f } } },
        { "Fix Harsh Piezo",  { { "guitar", 7 },  { "quack", .95f }, { "pick", .55f }, { "amount", .50f }, { "ring", .40f }, { "position", .35f }, { "air", -1.0f }, { "mix", .08f }, { "width", .25f } } },
        { "Old Parlor",       { { "guitar", 6 },  { "quack", .55f }, { "pick", .35f }, { "amount", .95f }, { "size", -.20f }, { "ring", .45f }, { "position", .40f }, { "air", -3.0f }, { "mix", .18f }, { "width", .15f } } },
        { "Nylon Style",      { { "guitar", 10 }, { "quack", .75f }, { "pick", .80f }, { "amount", 1.0f }, { "ring", .50f }, { "position", .45f }, { "air", -2.0f }, { "mix", .20f }, { "width", .35f } } },
    };
    return p;
}
} // namespace tf
