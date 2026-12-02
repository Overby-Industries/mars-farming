// The species table is data, and bad data breaks the model quietly: a trapezoid with its corners in the
// wrong order, a flowering threshold after the fruit threshold. These checks keep the table honest.

#include <array>
#include <set>
#include <string>

#include "bay.hpp"
#include "check.hpp"
#include "greenhouses.hpp"
#include "plant.hpp"   // for kSproutEnd; it includes species.hpp

using namespace aevoria::farm;

namespace {

// The four original crops, as they were before the others were added. The colony strategy tests, the saved games and the tutorials
// depend on them, so they must never change: new crops go at the end of the table.
struct Original {
    int id;
    const char* key;
    const char* name;
    Kind kind;
    double days, ppfd_opt, ppfd_max, t_min, t_low, t_high, t_max, water, canopy, nutrient, yield, flower, fruit, window, kcal;
    Group group;
};

const Original kOriginal[4] = {
    {0, "lettuce", "Butterhead lettuce", Kind::Leafy, 30.0, 250.0, 500.0, 4.0, 16.0, 22.0, 30.0, 2.0, 0.050, 0.020, 0.20, 1.00, 1.00, 5.0, 150.0, Group::Greens},
    {1, "radish", "Cherry Belle radish", Kind::Root, 26.0, 250.0, 500.0, 5.0, 14.0, 20.0, 28.0, 1.5, 0.020, 0.012, 0.03, 1.00, 1.00, 4.0, 160.0, Group::Roots},
    {2, "tomato", "Dwarf tomato", Kind::Fruiting, 85.0, 450.0, 900.0, 10.0, 18.0, 26.0, 35.0, 3.5, 0.090, 0.060, 0.90, 0.55, 0.72, 7.0, 180.0, Group::Fruits},
    {3, "potato", "Dwarf potato", Kind::Tuber, 100.0, 400.0, 800.0, 7.0, 15.0, 21.0, 30.0, 3.0, 0.100, 0.050, 0.35, 0.55, 0.70, 10.0, 770.0, Group::Roots},
};

double kcal_per_slot_day(const Species& s) { return s.yield_kg * s.kcal_per_kg / s.days_to_mature; }

}  // namespace

void runSpeciesTests() {
    std::set<std::string> keys;
    for (std::size_t i = 0; i < kSpecies.size(); ++i) {
        const Species& s = kSpecies[i];
        const std::string who(s.key);
        CHECK_WHO(s.id == static_cast<int>(i), who);                    // the id is the index
        CHECK_WHO(!s.key.empty() && !s.name.empty(), who);
        CHECK_WHO(keys.insert(who).second, who);                        // keys are unique
        CHECK_WHO(find_species(s.id) == &s, who);
        CHECK_WHO(find_species(s.key) == &s, who);

        CHECK_WHO(s.days_to_mature > 0.0, who);
        CHECK_WHO(s.ppfd_opt > 0.0 && s.ppfd_max > s.ppfd_opt, who);
        CHECK_WHO(s.temp_min < s.temp_opt_low && s.temp_opt_low < s.temp_opt_high && s.temp_opt_high < s.temp_max, who);
        CHECK_WHO(s.water_use > 0.0 && s.canopy_m2 > 0.0 && s.nutrient_use > 0.0 && s.yield_kg > 0.0, who);
        CHECK_WHO(s.canopy_m2 <= 0.10, who);                            // a plant fits its slot (and gives the air no more than the potato does)
        CHECK_WHO(s.kcal_per_kg > 100.0 && s.kcal_per_kg < 6500.0, who);        // fresh vegetables: 150 to 900 kcal per kg; dry grain, pulses, nuts, seeds: 3,300 to 5,900
        CHECK_WHO(s.protein_g_per_kg > 5.0 && s.protein_g_per_kg < 400.0, who);  // fresh: 6 to 29 g per kg; dry grain, pulses, seeds: 75 to 365
        CHECK_WHO(4.0 * s.protein_g_per_kg < s.kcal_per_kg, who);                // protein gives 4 kcal a gram: it cannot hold more than all the food's energy
        CHECK_WHO(s.ready_window_days > 0.0, who);
        CHECK_WHO(static_cast<std::size_t>(s.group) < kGroups.size(), who);

        // flowering and fruiting thresholds: absent (1.0) for crops that never flower on screen,
        // ordered and past the sprout stage for the ones that do
        CHECK_WHO(s.flower_start <= s.fruit_start && s.fruit_start <= 1.0, who);
        if (s.kind == Kind::Leafy || s.kind == Kind::Root) {
            CHECK_WHO(s.flower_start == 1.0 && s.fruit_start == 1.0, who);
        } else {
            CHECK_WHO(s.flower_start > kSproutEnd && s.flower_start < s.fruit_start && s.fruit_start < 1.0, who);
        }
    }
    CHECK(find_species(-1) == nullptr);
    CHECK(find_species(static_cast<int>(kSpecies.size())) == nullptr);
    CHECK(find_species(std::string_view("no-such-crop")) == nullptr);

    // ---- the first four never change; the others come after them, the first four of those in the order they were asked for ----
    for (const Original& o : kOriginal) {
        const Species& s = kSpecies[static_cast<std::size_t>(o.id)];
        CHECK(s.id == o.id && s.key == o.key && s.name == o.name && s.kind == o.kind && s.group == o.group);
        CHECK_NEAR(s.days_to_mature, o.days, 0.0);
        CHECK_NEAR(s.ppfd_opt, o.ppfd_opt, 0.0);
        CHECK_NEAR(s.ppfd_max, o.ppfd_max, 0.0);
        CHECK_NEAR(s.temp_min, o.t_min, 0.0);
        CHECK_NEAR(s.temp_opt_low, o.t_low, 0.0);
        CHECK_NEAR(s.temp_opt_high, o.t_high, 0.0);
        CHECK_NEAR(s.temp_max, o.t_max, 0.0);
        CHECK_NEAR(s.water_use, o.water, 0.0);
        CHECK_NEAR(s.canopy_m2, o.canopy, 0.0);
        CHECK_NEAR(s.nutrient_use, o.nutrient, 0.0);
        CHECK_NEAR(s.yield_kg, o.yield, 0.0);
        CHECK_NEAR(s.flower_start, o.flower, 0.0);
        CHECK_NEAR(s.fruit_start, o.fruit, 0.0);
        CHECK_NEAR(s.ready_window_days, o.window, 0.0);
        CHECK_NEAR(s.kcal_per_kg, o.kcal, 0.0);
    }
    CHECK(kSpecies.size() == 29);
    CHECK(kSpecies[4].key == "lentil" && kSpecies[5].key == "quinoa" && kSpecies[6].key == "chickpea" && kSpecies[7].key == "soybean");

    // ---- a menu of this many crops needs sorting: every group has crops, and the crops of a kind look alike ----
    {
        std::array<int, kGroups.size()> per_group{};
        std::set<int> kinds;
        for (const Species& s : kSpecies) {
            ++per_group[static_cast<std::size_t>(s.group)];
            kinds.insert(static_cast<int>(s.kind));
        }
        for (const int n : per_group) CHECK(n >= 4 && n <= 8);        // a group fits one row or two of a picker
        CHECK(kinds.size() == 6);                                      // every kind of plant is used
        for (const GroupInfo& g : kGroups) CHECK(!g.key.empty() && !g.name.empty() && !g.label.empty() && g.label.size() <= 8);
        CHECK(group_info(Group::Grains).key == "grains" && group_info(Group::Legumes).label == "Legumes");
        // the diet the colony was asked for: grains, legumes, vegetables, a tuber, fruit, an oil seed and greens
        CHECK(find_species("wheat")->group == Group::Grains && find_species("sunflower")->group == Group::Grains);
        CHECK(find_species("peanut")->group == Group::Legumes && find_species("sweet_potato")->group == Group::Roots);
        CHECK(find_species("strawberry")->group == Group::Fruits && find_species("kale")->group == Group::Greens);
    }

    // ---- the tutorials grow the quickest crop, the radish: no other crop may be as quick ----
    {
        const Species* quickest = &kSpecies[0];
        for (const Species& s : kSpecies) {
            if (s.days_to_mature < quickest->days_to_mature) quickest = &s;
        }
        CHECK(quickest->key == "radish" && quickest->days_to_mature == 26.0);
        for (const Species& s : kSpecies) {
            if (s.key != "radish") CHECK_WHO(s.days_to_mature >= 30.0, std::string(s.key));   // the next quickest is the lettuce, a month
        }
    }

    // ---- no free lunch: the potato is still the best food per slot per day (the colony's difficulty was tuned on it) ----
    {
        const double potato = kcal_per_slot_day(kSpecies[3]);
        CHECK(potato > 2.6 && potato < 2.8);
        for (const Species& s : kSpecies) {
            if (s.key != "potato") CHECK_WHO(kcal_per_slot_day(s) < potato, std::string(s.key));
        }
        // and the calories are real: dry staples carry 3,300 to 5,900 kcal per kg, fresh vegetables far less
        CHECK_NEAR(find_species("lentil")->kcal_per_kg, 3520.0, 0.0);      // USDA FoodData Central, lentils raw: 352 kcal per 100 g
        CHECK(find_species("wheat")->kcal_per_kg > 3000.0 && find_species("peanut")->kcal_per_kg > 5000.0);
        CHECK(find_species("spinach")->kcal_per_kg < 300.0 && find_species("cucumber")->kcal_per_kg < 200.0);
    }

    // ---- protein: from the same USDA entries as the energy (species.hpp), and the facts the colony's diet score leans on ----
    {
        CHECK_NEAR(find_species("lentil")->protein_g_per_kg, 246.3, 0.0);       // lentils raw: 24.63 g per 100 g (and the 352 kcal above)
        CHECK_NEAR(find_species("soybean")->protein_g_per_kg, 364.9, 0.0);      // soybeans raw: 36.49 g (446 kcal)
        CHECK_NEAR(find_species("wheat")->protein_g_per_kg, 154.0, 0.0);        // hard red spring wheat: 15.4 g (329 kcal)
        CHECK_NEAR(find_species("potato")->protein_g_per_kg, 20.5, 0.0);        // flesh and skin, raw: 2.05 g (77 kcal)
        CHECK_NEAR(find_species("lettuce")->protein_g_per_kg, 13.6, 0.0);       // green leaf, raw: 1.36 g (15 kcal)
        const auto per_1000_kcal = [](const char* key) {
            const Species* s = find_species(std::string_view(key));
            return 1000.0 * s->protein_g_per_kg / s->kcal_per_kg;
        };
        // for their energy the leafy greens hold the most protein (spinach 124 g per 1,000 kcal, lettuce 91), then the soybean (82); the
        // starchy foods hold the least (potato 27, rice 21, sweet potato 18): which is why the diet score counts only the crops that carry
        // energy, and counts what they hold against all the food grown
        CHECK(per_1000_kcal("spinach") > 120.0 && per_1000_kcal("lettuce") > 90.0 && per_1000_kcal("soybean") > 80.0);
        CHECK(per_1000_kcal("potato") < 27.0 && per_1000_kcal("rice") < 22.0 && per_1000_kcal("sweet_potato") < 20.0);
        // among the crops that count, exactly four fall short of the 30 g per 1,000 kcal the diet asks for: the starches
        std::set<std::string> short_of_protein;
        for (const Species& s : kSpecies) {
            if (Colony::counts_for_protein(s) && 1000.0 * s.protein_g_per_kg / s.kcal_per_kg < kProteinTargetG) short_of_protein.insert(std::string(s.key));
        }
        CHECK((short_of_protein == std::set<std::string>{"potato", "maize", "rice", "sweet_potato"}));
    }

    // ---- every crop has to grow in BOTH greenhouses, not only in the ideal conditions the table is written for ----
    // The station holds a steady 21 deg C under LEDs; the Mars dome swings from 13 to 25 deg C and has the sun. A crop whose temperatures
    // or light ask for more than a greenhouse gives would die on the way, or never ripen, and a player could sow it for nothing.
    // A bed of eight, water and nutrients plentiful: the whole stand must ripen, on time and in good health, and the harvest is counted.
    for (const Species& s : kSpecies) {
        for (int dome = 0; dome < 2; ++dome) {
            const std::string who = std::string(s.key) + (dome != 0 ? " in the dome" : " at the station");
            Bay bay(11);
            if (dome != 0) {
                greenhouse::make_dome(bay, 1);
            } else {
                greenhouse::make_station(bay, 1);
            }
            bay.tank_l = bay.tank_capacity_l = 1000.0;
            bay.nutrient_stock = 1000.0;
            for (int slot = 0; slot < 8; ++slot) CHECK_WHO(bay.plant(0, slot, s.id), who);
            int day = 0, harvested = 0;
            double kg = 0.0;
            while (harvested < 8 && day < static_cast<int>(2.2 * s.days_to_mature)) {     // the plants ripen a few days apart: pick each as it is ready
                ++day;
                if (bay.bed(0).nutrient < 0.5) bay.feed(0, 3.0);
                bay.advance(24.0);
                for (int slot = 0; slot < 8; ++slot) {
                    if (bay.plant_at(0, slot).stage != Stage::Ready) continue;
                    CHECK_WHO(bay.plant_at(0, slot).health > 0.6, who);     // the cold nights and the dim hours did not wear it out
                    const auto h = bay.harvest(0, slot);
                    CHECK_WHO(h.has_value(), who);
                    if (!h) continue;
                    CHECK_WHO(h->species == s.id && h->kg > 0.55 * s.yield_kg && h->kg <= s.yield_kg, who);
                    kg += h->kg;
                    ++harvested;
                }
            }
            CHECK_WHO(harvested == 8, who);                                 // none died, none was still growing at 2.2 times its days
            CHECK_WHO(std::fabs(bay.harvested_by_species[static_cast<std::size_t>(s.id)] - kg) < 1e-9, who);
            CHECK_WHO(std::fabs(bay.harvested_kg - kg) < 1e-9, who);
            // and what it grew feeds a colony: the calories are the harvest times the crop's food energy, and it counts as a crop
            Colony c;
            c.start(Difficulty::Easy);
            c.add_harvest(s.id, kg);
            CHECK_WHO(std::fabs(c.harvested_kcal() - kg * s.kcal_per_kg) < 1e-6, who);
            CHECK_WHO(c.crops_grown() == 1, who);
        }
    }
}
