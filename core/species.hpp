#pragma once

// The crops the games can grow, as plain data.
//
// Every number here is a DESIGN VALUE, a tuning starting point chosen to sit
// inside the ranges used in controlled-environment growing (light of a few
// hundred umol/m2/s for 16 h a day, 15 to 25 deg C, a month for lettuce and
// nearly three for a dwarf tomato). They have not been validated against
// growth trials and should be tuned by playing, not trusted as agronomy.
//
// Units: light is PPFD in umol/m2/s at the canopy, temperature is deg C,
// water is litres, areas are m2, mass is kg of the product as it is harvested (and eaten), food energy is kcal per kg of it.
//
// A SLOT is a bed position of 0.09 m2 (the bed is 1.2 m by 0.6 m, two rows of four). It holds one plant, or, for the small crops
// and the grains, a stand of plants drawn as one tuft; yield_kg is what the plant or stand gives in one harvest.
//
// WHERE THE NEW CROPS' FIGURES COME FROM (ids 4 and up; the first four are the original design values and are unchanged):
//   kcal_per_kg  USDA FoodData Central, SR Legacy entries, rounded, per kg of the product as harvested: fresh for vegetables, fruit and
//                green peas; dry for grain, pulses, peanuts and sunflower kernels. Datasets differ by a few percent (kale lists 35 to
//                49 kcal per 100 g); a few anchors: lentils 352 (FDC 172420), sunflower kernels 584, peanuts 567, broccoli 34 per 100 g.
//   protein_g_per_kg  The protein of the SAME food entry as kcal_per_kg (so the two agree, for the first four crops as well), in grams per kg
//                (the figure per 100 g, times ten): lentils 24.63 g per 100 g, soybeans 36.49, chickpeas 20.47, hard red spring wheat 15.4
//                (329 kcal), quinoa 14.12, oats 16.89, hulled barley 12.48, yellow maize 9.42, medium-grain brown rice 7.5; peanuts 25.8,
//                sunflower kernels 20.78; dry common beans 22 (black, navy, great northern and pinto entries: 21.4 to 22.3, 340 kcal);
//                green peas 5.42; fresh: spinach 2.86, kale 2.92 (FDC 168421), broccoli 2.82, lettuce (green leaf) 1.36, potato 2.05,
//                sweet potato 1.57, beet 1.61, cabbage 1.28, zucchini 1.21, onion 1.1, red pepper 0.99, carrot 0.93, tomato 0.88, radish
//                0.68, strawberry 0.67, cucumber 0.65. The colony's diet score reads it per 1,000 kcal (colony.hpp): that is high for the
//                leafy greens (spinach 124 g, lettuce 91), soybeans (82) and lentils (70), middling for wheat, oats, peanuts and the
//                tomato (43 to 49), and low for the starchy foods: potato 27, maize 26, brown rice 21, sweet potato 18.
//   days       Seed to harvest in controlled-environment growing and in seed catalogues and extension crop guides. Anchors from NASA's
//                work with dwarf crops: 'USU-Apogee' dwarf wheat (45 to 50 cm tall) ripens in 60 to 70 days under continuous light
//                (Bugbee and Koerner 1997), so 80 days on a 16 h day; 'Hoyt' dwarf soybean (33 to 46 cm) takes about 90 to 100.
//   yield_kg     The crop's typical world-average field yield (FAOSTAT, rounded; the kernel or the shelled share where the product
//                is a kernel), times 1.5 for controlled-environment growing, times the 0.09 m2 of a slot. The crops that give fruit
//                for weeks (cucumber, zucchini, pepper, strawberry) give the first flush of one compact plant, a few fruit, because the
//                game picks a plant once; carrot and beet are pulled at bunching size, two or three to a slot (and kept modest, see
//                the end of this comment). Wheeler's tests at Kennedy Space Center reached edible dry matter of 13 g/m2/day for wheat
//                and 6 for soybean (2006); a slot here gives about 6.5 and 4.2, so half and two thirds of the best trials.
//   ppfd_opt     About 0.5 to 0.6 times the light the crop is reported to saturate at in controlled environments, so that the numbers
//                fit what the LEDs can give (the station's reach about 370 umol/m2/s): leafy greens and roots need the least, then
//                legumes and fruiting crops, and the grains, maize and sunflower the most (they are slow under LEDs, quick in Mars's sun).
//   temperatures The base and the ceiling are the crop guides'. The optimum range is a design value: the games' greenhouses are cool
//                (the station holds 21 deg C; the Mars dome swings from 13 to 25 and is coolest in the dark), and a warm-season crop whose
//                optimum began at the guides' 22 to 25 deg C would sit in the stress band every night and die there (a plant loses
//                health while its temperature factor is below 0.6). So the optimum of the warm-season crops starts at 17 or 18 deg C and
//                the sun and the LEDs set their pace; tests/test_species.cpp grows every crop in both greenhouses.
//   others       water_use, canopy_m2 and nutrient_use follow the size and the biomass of the plant in the same proportions as the first
//                four crops; flower_start and fruit_start are where the plant flowers (grains: heads emerge) and sets fruit or seed.
// The potato stays the best food per slot per day: in ideal conditions it gives 2.7 kcal per slot-day and no new crop gives more
// (maize comes nearest with 2.5, and needs far more light than the station has); tests/test_species.cpp checks.
// The colony stays sensible: the quick, productive vegetables (beet, carrot, zucchini, cucumber) were first written with higher yields
// and less light, and then one of them alone could carry the Difficult colony, as lettuce and potato together were meant to; their yields
// and light are set where no new crop wins Difficult alone, at the station or in the Mars dome (tests/test_colony.cpp pins who wins).

#include <array>
#include <cstddef>
#include <string_view>

namespace aevoria::farm {

enum class Kind {
    Leafy,     // a rosette or a head of leaves, harvested whole (lettuce, spinach, kale, cabbage, broccoli)
    Root,      // a root or a bulb swelling at the soil line (radish, carrot, beet, onion)
    Tuber,     // a leafy plant with the crop underground (potato, sweet potato, peanut)
    Fruiting,  // a bush that flowers and then carries fruit (tomato, pepper, cucumber, zucchini, strawberry)
    Stalk,     // stalks that end in an ear, a panicle or a head: the grains, quinoa and the sunflower
    Legume,    // a bush of compound leaves that carries pods (lentil, chickpea, soybean, bean, pea)
};

// How a menu sorts the crops (the food groups of a colony's diet): the pickers show one group at a time.
enum class Group { Greens, Roots, Fruits, Grains, Legumes };

struct GroupInfo {
    std::string_view key;    // stable text id
    std::string_view name;   // what the player sees
    std::string_view label;  // the same, short enough for a tab on a phone
};

inline constexpr std::array<GroupInfo, 5> kGroups = {{
    {"greens", "Leafy greens", "Greens"},
    {"roots", "Roots and tubers", "Roots"},
    {"fruit", "Fruit and vegetables", "Fruit"},
    {"grains", "Grains and seeds", "Grains"},
    {"legumes", "Beans, peas and lentils", "Legumes"},
}};

inline const GroupInfo& group_info(Group g) { return kGroups[static_cast<std::size_t>(g)]; }

struct Species {
    int id;                       // index into kSpecies; stable, used in saves
    std::string_view key;         // stable text id, used in recipes and scripts
    std::string_view name;        // what the player sees
    Kind kind;
    double days_to_mature;        // seed to Ready under ideal conditions
    double ppfd_opt;              // light at which growth is no longer light-limited
    double ppfd_max;              // above this, extra light starts to hurt
    double temp_min;              // growth is zero at or below this ...
    double temp_opt_low;          // ... ramps up to full speed here ...
    double temp_opt_high;         // ... stays full speed up to here ...
    double temp_max;              // ... and falls to zero here
    double water_use;             // L per m2 of canopy per day, full size, lights on
    double canopy_m2;             // canopy of one full-size plant
    double nutrient_use;          // share of a bed's nutrient reserve one plant uses per life cycle
    double yield_kg;              // mass of one healthy plant's (or stand's) harvest
    double flower_start;          // progress at which flowering begins (1 = never)
    double fruit_start;           // progress at which fruit begins (1 = never)
    double ready_window_days;     // days a Ready plant keeps full value before it spoils
    double kcal_per_kg;           // food energy of the produce as harvested: what feeds the colony (colony.hpp)
    double protein_g_per_kg;      // grams of protein in a kilo of it, from the same food entry as the energy: what the diet score reads (colony.hpp)
    Group group;                  // which part of a diet it belongs to
};

inline constexpr std::array<Species, 29> kSpecies = {{
    //  id  key        name                    kind          days   ppfd  ppfd   temp:  min  low  high  max  water  canopy  nutr   yield  flower fruit window kcal/kg protein  group
    //                                                       mature opt   max                               use    m2      use    kg     start  start days           g/kg
    {0, "lettuce", "Butterhead lettuce",  Kind::Leafy,    30.0, 250.0, 500.0,  4.0, 16.0, 22.0, 30.0, 2.0, 0.050, 0.020, 0.20, 1.00, 1.00, 5.0,  150.0,  13.6, Group::Greens},
    {1, "radish",  "Cherry Belle radish", Kind::Root,     26.0, 250.0, 500.0,  5.0, 14.0, 20.0, 28.0, 1.5, 0.020, 0.012, 0.03, 1.00, 1.00, 4.0,  160.0,   6.8, Group::Roots},
    {2, "tomato",  "Dwarf tomato",        Kind::Fruiting, 85.0, 450.0, 900.0, 10.0, 18.0, 26.0, 35.0, 3.5, 0.090, 0.060, 0.90, 0.55, 0.72, 7.0,  180.0,   8.8, Group::Fruits},
    // The tuber crop's "flowering" and "fruiting" stages are the flowering and the tuber-bulking phases; the
    // tubers are underground, so the plant's look only changes colour as the foliage ages toward harvest.
    {3, "potato",  "Dwarf potato",        Kind::Tuber,   100.0, 400.0, 800.0,  7.0, 15.0, 21.0, 30.0, 3.0, 0.100, 0.050, 0.35, 0.55, 0.70, 10.0, 770.0,  20.5, Group::Roots},

    // ---- the pulses, grains and seeds the first four lack: dry food that keeps, and the protein of a colony's diet ----
    {4, "lentil",   "Green lentil",       Kind::Legume,   90.0, 320.0, 640.0,  4.0, 14.0, 22.0, 32.0, 2.4, 0.050, 0.018, 0.017, 0.45, 0.60, 15.0, 3520.0, 246.3, Group::Legumes},
    {5, "quinoa",   "Dwarf quinoa",       Kind::Stalk,   100.0, 450.0, 900.0,  4.0, 14.0, 24.0, 34.0, 3.0, 0.060, 0.030, 0.016, 0.55, 0.72, 18.0, 3680.0, 141.2, Group::Grains},
    {6, "chickpea", "Kabuli chickpea",    Kind::Legume,  100.0, 350.0, 700.0,  5.0, 16.0, 26.0, 35.0, 2.6, 0.060, 0.020, 0.016, 0.45, 0.60, 15.0, 3780.0, 204.7, Group::Legumes},
    {7, "soybean",  "Dwarf soybean",      Kind::Legume,   95.0, 420.0, 840.0,  8.0, 18.0, 30.0, 38.0, 3.4, 0.070, 0.035, 0.036, 0.45, 0.60, 14.0, 4460.0, 364.9, Group::Legumes},

    // ---- the grains: dwarf and spring types, the dry grain as harvested ----
    {8, "wheat",    "Dwarf wheat",        Kind::Stalk,    80.0, 500.0, 1000.0, 3.0, 14.0, 22.0, 32.0, 3.5, 0.080, 0.040, 0.047, 0.55, 0.70, 25.0, 3290.0, 154.0, Group::Grains},
    {9, "rice",     "Dwarf rice",         Kind::Stalk,   110.0, 520.0, 1040.0, 10.0, 18.0, 32.0, 40.0, 4.0, 0.080, 0.045, 0.050, 0.55, 0.70, 20.0, 3620.0,  75.0, Group::Grains},
    {10, "maize",   "Dwarf maize",        Kind::Stalk,    95.0, 580.0, 1160.0, 8.0, 18.0, 32.0, 42.0, 4.5, 0.090, 0.070, 0.065, 0.55, 0.70, 25.0, 3650.0,  94.2, Group::Grains},
    {11, "barley",  "Spring barley",      Kind::Stalk,    75.0, 470.0, 940.0,  3.0, 12.0, 22.0, 30.0, 3.2, 0.080, 0.035, 0.040, 0.55, 0.70, 25.0, 3540.0, 124.8, Group::Grains},
    {12, "oats",    "Spring oats",        Kind::Stalk,    85.0, 450.0, 900.0,  3.0, 12.0, 22.0, 30.0, 3.2, 0.080, 0.030, 0.032, 0.55, 0.70, 22.0, 3890.0, 168.9, Group::Grains},

    // ---- more legumes, a tuber and an oil seed ----
    {13, "bean",    "Bush bean",          Kind::Legume,   90.0, 350.0, 700.0,  9.0, 18.0, 26.0, 34.0, 2.8, 0.060, 0.022, 0.020, 0.45, 0.60, 14.0, 3400.0, 220.0, Group::Legumes},
    {14, "pea",     "Garden pea",         Kind::Legume,   65.0, 300.0, 600.0,  3.0, 12.0, 20.0, 28.0, 2.4, 0.050, 0.020, 0.050, 0.45, 0.62,  5.0,  810.0,  54.2, Group::Legumes},
    // The peanut flowers above ground and then pushes its pods into the soil, like the potato's tubers: its look only ages.
    {15, "peanut",  "Bunch peanut",       Kind::Tuber,   115.0, 440.0, 880.0, 12.0, 17.0, 32.0, 40.0, 3.0, 0.060, 0.025, 0.018, 0.45, 0.62, 12.0, 5670.0, 258.0, Group::Legumes},
    {16, "sweet_potato", "Sweet potato",  Kind::Tuber,   110.0, 420.0, 840.0, 12.0, 17.0, 30.0, 38.0, 3.0, 0.100, 0.050, 0.250, 0.60, 0.75, 14.0,  860.0,  15.7, Group::Roots},
    {17, "sunflower", "Dwarf sunflower",  Kind::Stalk,    90.0, 560.0, 1120.0, 6.0, 18.0, 28.0, 36.0, 4.2, 0.070, 0.040, 0.014, 0.55, 0.72, 14.0, 5840.0, 207.8, Group::Grains},

    // ---- vegetables, fresh ----
    {18, "carrot",  "Nantes carrot",      Kind::Root,     70.0, 340.0, 680.0,  4.0, 15.0, 22.0, 30.0, 2.2, 0.040, 0.020, 0.220, 1.00, 1.00, 14.0,  410.0,   9.3, Group::Roots},
    {19, "beet",    "Red beet",           Kind::Root,     60.0, 360.0, 720.0,  4.0, 15.0, 24.0, 32.0, 2.4, 0.050, 0.025, 0.200, 1.00, 1.00, 14.0,  430.0,  16.1, Group::Roots},
    {20, "onion",   "Bulb onion",         Kind::Root,    110.0, 330.0, 660.0,  5.0, 13.0, 24.0, 32.0, 2.0, 0.030, 0.020, 0.200, 1.00, 1.00, 10.0,  400.0,  11.0, Group::Roots},
    {21, "cabbage", "Mini cabbage",       Kind::Leafy,    85.0, 320.0, 640.0,  3.0, 14.0, 22.0, 32.0, 2.8, 0.080, 0.045, 0.450, 1.00, 1.00, 14.0,  250.0,  12.8, Group::Greens},
    {22, "broccoli", "Broccoli",          Kind::Leafy,    85.0, 330.0, 660.0,  3.0, 14.0, 22.0, 30.0, 2.8, 0.070, 0.040, 0.250, 1.00, 1.00,  4.0,  340.0,  28.2, Group::Greens},
    {23, "pepper",  "Sweet pepper",       Kind::Fruiting, 100.0, 420.0, 840.0, 12.0, 17.0, 28.0, 36.0, 3.2, 0.060, 0.050, 0.500, 0.50, 0.65,  8.0,  310.0,   9.9, Group::Fruits},
    {24, "cucumber", "Bush cucumber",     Kind::Fruiting, 60.0, 380.0, 760.0, 12.0, 17.0, 30.0, 38.0, 4.0, 0.080, 0.045, 0.450, 0.45, 0.60,  3.0,  150.0,   6.5, Group::Fruits},
    {25, "zucchini", "Zucchini",          Kind::Fruiting, 55.0, 400.0, 800.0, 10.0, 17.0, 30.0, 38.0, 3.8, 0.090, 0.050, 0.300, 0.40, 0.55,  3.0,  170.0,  12.1, Group::Fruits},
    {26, "spinach", "Spinach",            Kind::Leafy,    40.0, 250.0, 500.0,  2.0, 10.0, 20.0, 30.0, 2.0, 0.040, 0.012, 0.100, 1.00, 1.00,  4.0,  230.0,  28.6, Group::Greens},
    {27, "kale",    "Curly kale",         Kind::Leafy,    55.0, 280.0, 560.0,  3.0, 14.0, 22.0, 32.0, 2.4, 0.060, 0.030, 0.200, 1.00, 1.00,  7.0,  350.0,  29.2, Group::Greens},
    {28, "strawberry", "Strawberry",      Kind::Fruiting, 80.0, 300.0, 600.0,  4.0, 15.0, 24.0, 32.0, 2.6, 0.050, 0.030, 0.250, 0.45, 0.62,  3.0,  320.0,   6.7, Group::Fruits},
}};

inline const Species* find_species(int id) {
    if (id < 0 || static_cast<std::size_t>(id) >= kSpecies.size()) return nullptr;
    return &kSpecies[static_cast<std::size_t>(id)];
}

inline const Species* find_species(std::string_view key) {
    for (const Species& s : kSpecies) {
        if (s.key == key) return &s;
    }
    return nullptr;
}

}  // namespace aevoria::farm
