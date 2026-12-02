#pragma once

// The two greenhouses of the games, as settings of a Bay, for the tests that grow a crop or play a whole colony:
//   the station: four beds under LEDs, a steady 21 deg C, no sun (the Aevoria station game, greenhouse.gd);
//   the Mars dome: four beds under the Martian sun with LEDs for the evening at half power, a cool 19 deg C that swings by 6 either
//   way (13 to 25), solar power for the LEDs, an ice-melt supply, and dust storms that dim the sun and the power (the Mars game, dome.gd
//   and weather.gd). The dome grows less than the station, so its colony is scaled (kDomeDemand and kDomeReserve, the game's
//   colony_tuning): a smaller demand and, on the two harder levels, a larger reserve.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>

#include "bay.hpp"

namespace greenhouse {

using aevoria::farm::Bay;

inline constexpr double kSolarBudgetW = 360.0;   // what the dome's panels give the LEDs on a clear day

// Beds of eight slots (2 by 4, 0.72 m2) with the LEDs at the most the power budget allows: 0.75 of 160 W a bed under 480 W,
// automatic irrigation. (The games start the LED slider lower; the strategy tests use the most light a player can give.)
inline void make_station(Bay& bay, int beds = 4) {
    for (int i = 0; i < beds; ++i) {
        bay.add_bed(2, 4, 0.72);
        bay.bed(i).light_level = 0.75;
    }
    bay.settings.auto_irrigate = true;
}

// A dome as the Mars game builds it. Sun and LEDs: 650 umol/m2/s at noon through the glazing, the LEDs from 18:00 to midnight at 0.5.
inline void make_dome(Bay& bay, int beds = 4) {
    for (int i = 0; i < beds; ++i) {
        bay.add_bed(2, 4, 0.72);
        bay.bed(i).light_level = 0.5;
    }
    bay.settings.auto_irrigate = true;
    bay.settings.sun_peak_ppfd = 650.0;
    bay.settings.temp_c = 19.0;
    bay.settings.temp_swing_c = 6.0;
    bay.settings.light_on_hour = 18.0;
    bay.settings.light_off_hour = 0.0;
    bay.settings.power_budget_w = kSolarBudgetW;
    bay.settings.shade = 0.0;
    bay.settings.tank_resupply_l_day = 0.6;
    bay.tank_capacity_l = 120.0;
    bay.tank_l = 80.0;
}

// The colony's scaling in the dome, by difficulty (Easy, Intermediate, Difficult).
inline constexpr double kDomeDemand[3] = {0.5, 0.6, 0.6};
inline constexpr double kDomeReserve[3] = {1.0, 1.6, 1.6};

// Dust storms as weather.gd makes them: the first on day 4 to 8, then one every 8 to 16 days; each builds over a day to an optical
// depth of 2.5 to 5, holds for one to four days and eases over 60 hours. Seeded: the same storms every game.
class Storms {
public:
    explicit Storms(std::uint64_t seed) : rng_(seed) { next_day_ = uniform(4, 8); }

    // The optical depth for the next `hours` of the given day (0.5 is clear sky).
    double step(int day, double hours) {
        if (!active_ && day >= next_day_) {
            active_ = true;
            t_ = 0.0;
            peak_ = 2.5 + 2.5 * u01();
            hold_ = 24.0 * (1 + uniform(0, 3));
            next_day_ = day + uniform(8, 16);
        }
        if (!active_) return 0.5;
        t_ += hours;
        if (t_ < kRise) return 0.5 + (peak_ - 0.5) * t_ / kRise;
        if (t_ < kRise + hold_) return peak_;
        if (t_ < kRise + hold_ + kFall) return peak_ - (peak_ - 0.5) * (t_ - kRise - hold_) / kFall;
        active_ = false;
        return 0.5;
    }

    // Advance the bay by one hour under the storm: the sun is dimmed and the solar array gives less power.
    void hour(Bay& bay, int day) {
        const double tau = step(day, 1.0);
        bay.settings.dust_tau = tau;
        bay.settings.power_budget_w = kSolarBudgetW * std::exp(-0.5 * std::max(0.0, tau - 0.5));
        bay.advance(1.0);
    }

private:
    static constexpr double kRise = 24.0;
    static constexpr double kFall = 60.0;
    std::mt19937_64 rng_;
    int next_day_ = 6;
    bool active_ = false;
    double t_ = 0.0, peak_ = 3.0, hold_ = 48.0;

    int uniform(int a, int b) { return a + static_cast<int>(rng_() % static_cast<unsigned>(b - a + 1)); }
    double u01() { return static_cast<double>(rng_() >> 11) * (1.0 / 9007199254740992.0); }
};

}  // namespace greenhouse
