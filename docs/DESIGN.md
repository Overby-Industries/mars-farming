# Design

## The idea

A glass dome on Mars has to feed a crew from regolith beds. The sun is free, but it is weaker than on Earth and
the planet throws dust storms that dim it for days. The same dust cuts the output of the solar panels, and the
panels are what power the LEDs that would otherwise cover the shortfall: when the light is needed most, there is
the least power to make it. The player decides what to plant, how much to water and feed, how bright to run the
LEDs, when to close the shade screens, and rides out the storms.

It is the sibling of Aevoria Space Station Farming, which has no weather and a fixed power budget. They share the
simulation; this repository adds a sun that follows the hour, a sky, the dust, the solar coupling and a Martian
set of props.

## What exists

**The simulation** (`core/`, plain C++17, tested without Godot; the same code as the station game):

- **Crops** (`species.hpp`): 29, sorted for the pickers into five groups (leafy greens, roots and tubers, fruit and vegetables, grains and
  seeds, beans, peas and lentils). The first four are the original crops (butterhead lettuce, Cherry Belle radish, dwarf tomato, dwarf potato);
  the other 25 follow them in the table, so no id changes: lentil, quinoa, chickpea, soybean, wheat, rice, maize, barley, oats, bean, pea,
  peanut, sweet potato, sunflower, carrot, beet, onion, cabbage, broccoli, pepper, cucumber, zucchini, spinach, kale and strawberry. Their
  food energy, growing time, yield and light come from published figures (USDA FoodData Central, FAOSTAT, growing guides, NASA's dwarf-crop
  trials; the sources and the scaling to a 0.09 m2 slot are in the comment at the top of the file). Each has
  days to mature, preferred light (PPFD, umol/m2/s), a light ceiling, a temperature trapezoid, water use,
  nutrient use, yield and, for the bushes, the grains and the legumes, when flowering and fruiting begin.
- **A plant** (`plant.hpp`) gets four growth factors between 0 and 1 each hour: light, temperature, water,
  nutrients. They multiply, and progress only advances in lit hours. Under ideal conditions on a 16-hour
  photoperiod a plant reaches Ready in exactly `days_to_mature` days; a test pins that down for every crop.
  Shortage of water or nutrients, or the wrong temperature, costs health (a plant with no water dies in about
  three days); good conditions let it recover. Stages: Seed, Sprout, Growing, Flowering, Fruiting, Ready,
  Overripe, Dead. A Ready crop keeps full value for a few days, loses value as it goes Overripe, and spoils
  after three times that window.
- **A bay** (`bay.hpp`) holds beds, a light schedule, LEDs with a power budget (over-demand dims every bed),
  a sun with a dust optical depth and a shade, a day/night temperature swing, a water tank (recycled at 90%),
  a nutrient stock, optional automatic irrigation, and an event list the game turns into signals. It advances in
  steps of at most an hour, deterministically for a given seed.
- Sunlight at the canopy is `sun_peak_ppfd x sin(arc) x exp(-0.5 x max(0, tau - 0.5)) x (1 - shade)`, where `arc`
  runs from sunrise at 06:00 to sunset at 18:00 and `tau` is the dust optical depth (0.5 on a clear day).
- Yield is `yield_kg x health x (0.5 + 0.5 x quality) x freshness`, where quality is the plant's average growth
  factor over its life.

**The dome** (`godot/scenes/dome.tscn`, `godot/scripts/dome.gd`): four regolith beds of eight slots on two
benches, an LED bar over each (hung 1.55 m above the bench, clear of every crop, and faded to a ghost when it would hide a
slot), an ice-melt tank, an airlock and supply crates, and a crew astronaut on the walkway looking over the beds, all inside
a glass dome on a rust plain. Over every slot floats a **button** that says what its plant needs next (`+` to sow, the growth
percentage, Water, Feed, Harvest or Clear) and does it when pressed (`scripts/slot_buttons.gd`; what a button says is one
function of the plant and its bed, `SlotButtons.state_of`, which the tests and the voice read too). HUD: sol and clock, sunlight
and dust, temperature, power, water, nutrient stock, harvest totals, shade, LED brightness, automatic irrigation, a storm button
for testing, time controls from pause to 64x, Ask crew and How to play.

**The crew voice** (`scripts/crew_voice.gd`) turns the same states into words: what to do next (in this order: a harvest waiting, a
dead plant, a dry bed, a hungry bed, the water and nutrient stores, a dust storm or the power budget, news, empty slots, a round of
the plants), a description of whatever is selected, and an answer to Ask crew. It is spoken by the operating system's text-to-speech
and captioned, and the astronaut looks at what it is talking about. The player can pick a male or a female voice (the gender is read from a voice's name, and only the
genders the PC has a voice for are offered). **The training** (`scenes/training.tscn`, `scripts/training.gd`)
hosts the real game with a coach panel (the dust storms are held off) and plays it through in six lessons (sow, grow, dry, harvest,
select, ask), using the same helpers (`scripts/training_driver.gd`) as the test that drives the real scene through those steps
(`tests/crew_ui_test.gd`).

**The weather** (`dome.gd`): a storm rises over 24 hours to a peak optical depth between 2.5 and 5, holds for
1 to 4 days, and clears over 60 hours. The first storm comes between sol 4 and 8 and each next one 8 to 16 sols
after the last, drawn from a seeded generator so a run repeats. While the dust is up, the sun at the canopy falls by
the factor above (at tau 4 it passes 17%), the sky turns the colour of dust and the fog thickens, and the solar
power budget falls by the same factor: 360 W becomes 63 W, which dims the LEDs on every bed.

## Placeholder numbers, and what they give

All of these are design values for a first playable slice, not measurements:

| Value | Where | Set to |
|---|---|---|
| Sun at the canopy at noon, clear, screens open | `SUN_PEAK_PPFD` in `dome.gd` | 650 umol/m2/s |
| Solar power for the LEDs on a clear day | `SOLAR_BUDGET_W` | 360 W |
| LED power per bed, light output | `core/bay.hpp` | 160 W, 2.6 umol/J |
| LED hours | `dome.gd` | 18:00 to midnight, at half brightness |
| Inside temperature | `dome.gd` | 19 C, swinging 6 C either way, warmest at 15:00 |
| Storm: peak, hold, first sol | `dome.gd` | tau 2.5 to 5, 1 to 4 days, sol 4 to 8 |

What the current values do: a dwarf potato, whose design time is 100 days under ideal light, is Ready after about
150 days under a clear sky, because the sun is above the potato's preferred light for only about nine hours around
noon, and the LEDs, at half brightness, give the bed less than the potato wants (about 250 umol/m2/s against 400).
A week-long storm at the start of the crop adds about five days (`dome_test.gd` prints both). Closing the shade
screens costs light: in a trial of two settings the potato took 11 days longer with them at 0.25 than open, and the
lettuce was Ready after 35.3 days either way, so they start open and the slider is there to be explored.

A sol here is 24 hours, as everywhere in the shared core; a real sol is 24 h 39 min.

## The colony: food, hunger, three endings, a score

The bay feeds a colony (`core/colony.hpp`, started with `start_colony(difficulty)`; without one the bay is a sandbox). Food is counted in kcal: each crop has
its energy per kilo in `species.hpp` (lettuce 150, radish 160, tomato 180, potato 770), a harvest adds `kg x kcal_per_kg` to the colony's store, and the
crew eats its day's need a little every hour. With the store empty the crew goes hungry, and a hungry spell ends the moment it eats in full again; hungry
for the whole grace period and the colony fails; kept fed for the goal period and it succeeds.

| | Easy | Intermediate | Difficult |
|---|---|---|---|
| Crew | 4 | 8 | 12 |
| Food asked of the bay | 24 kcal a day | 50 | 66 |
| Food in store at the start | 100 days | 60 | 95 |
| Hungry days before it fails | 14 | 10 | 7 |
| Days to keep them fed | 120 | 200 | 300 |
| If it fails | all evacuated home: failed | half taken home, half lost: failed | nowhere to go: extinct |
| Score multiplier | x1 | x1.5 | x2 |

**Every number here is a design value.** One bay of 32 plants grows only 30 to 80 kcal a day (a person eats 2,500), so the colony asks the bay for a
fresh-food share scaled to what it can grow, and the rest of the diet is imagined to come from elsewhere. `tests/test_colony.cpp` plays simple strategies
against each mode and pins down who wins. On the station: doing nothing fails every mode (on days 114, 70 and 102); on Easy any farming with the first four crops wins; on
Intermediate all lettuce fails and two beds of lettuce with two of potato win; on Difficult potatoes are essential (the first harvest is on day 105) and
so is lettuce to carry the colony until then (one bed of lettuce and three of potato win). However large a reserve a game asks for, it is cut so that the
food runs out `kMinFailureMarginDays` before the goal: a colony that grows nothing always fails. The 25 crops added after the first four give the colony more to choose from, but not an easier hard level: a station that grows only wheat, or only lentils, feeds the Easy colony (rice comes too late), only beet, or lettuce with kale, feeds the Intermediate one, no new crop wins Difficult alone or beside a bed of lettuce or of potato, and the colony counts calories only, so a varied diet is no help in surviving; what it does is score (the diet, below). In the dome no crop wins Difficult alone either. `tests/test_colony.cpp` pins all of it. The dome grows less than the station (its potato takes about 150 days under the sun, and storms dim it), so it scales the colony with `demand_scale` and `reserve_scale`: 0.5, 0.6 and 0.6 of the demand and 1.0, 1.6 and 1.6 of the reserve for the three modes (`colony_tuning` in `dome.gd`, calibrated against the same strategies with storms).

**The score** (`Colony::score()`, shown live and ranked on the leaderboard): 3 points for each day the colony has lasted, 0.5 for each kcal grown, 150 for each
different crop harvested (up to 8), 10 for each day of food in store (up to 60), 1,000 for making it, less 40 for each plant lost and 25 for each hungry day,
plus the diet below, times the mode's multiplier, never below zero. The strategies above score about 3,500 for a win on Easy, 7,000 on Intermediate and 17,000 to
19,000 on Difficult, before the diet.

**The diet** (`kDietBalanceBonus`, `kDietProteinBonus`, `kGroupShare` and `kProtein*` in `core/colony.hpp`): survival counts calories only, but the score also
rewards what the farm grew, in two bonuses that are shares of the food points, so they grow with the harvest and with the difficulty multiplier: up to 30% for a
balanced menu and up to 10% for enough protein, so a complete diet makes the food worth 40% more. *Balance*: each of the five food groups (greens, roots, fruit,
grains, legumes) is asked for a share of the energy grown (5%, 10%, 5%, 20% and 10%; the other half is free), earns up to that share, and the bonus is scaled by
the average of the five. *Protein*: grams of protein per 1,000 kcal of everything grown, nothing at 15 g or less and in full at 30 g (about 12% of the energy).
Only crops of at least 600 kcal a kilo count towards it (the potato, the sweet potato and every grain, pulse and seed), because lettuce holds a lot of protein for its
calories but nobody can live on its calories; the energy of every crop still counts in what the protein is divided by. Each crop carries its protein
(`protein_g_per_kg`) from the same USDA entry as its energy. Both bonuses are worked out on what the farm grew, not on what the crew ate, and neither decides
whether the colony lives. On screen: the ending lists them and says what would have scored more, hovering over the score in the bar shows the menu so far, and
the crew remarks on a lopsided menu (once the farm has grown ten days of the crew's food, and at most every five minutes). `tests/test_colony.cpp` pins how they
work. A run scores more now than it would have before the diet existed, so older entries on the leaderboard are not comparable.

**The leaderboard** (`scripts/leaderboard.gd`): the ten best runs for each mode, in `user://leaderboard.json` on this PC only; nothing is sent anywhere. An
online board would need a server to send scores to, and `submit()` and `entries()` are all the game calls.

## The settlement: more domes, and the air

The colony's food buys it room, and the rules are in `core/colony.hpp` (all design values, pinned by `tests/test_colony.cpp`):

| | |
|---|---|
| Housing | each dome houses `ceil(crew x 1.5)` people: 6, 12 or 18 |
| Expansion offered | the store holds 30 days of food, the farm has grown at least 10 days of the crew's food, nobody is hungry, and a site is free (six, and two more once the air allows open-air farming) |
| What building costs | 10 days of the crew's food. The new dome is a bay linked to the first (`Bay::link_colony`): what it harvests and the plants it loses count for the same colony, and the colony's clock and the air are the first bay's alone |
| Arrivals | every 6 days of plenty: the store holds 40 days or more, the colony is at least 20 days old, and what the farm grew over the last 105 days (a growing season) is 1.5 times what the crew needed over them, and would still be counting the newcomers' appetite. As many as the housing allows, in batches of 2, 3 or 4 |
| Score | 20 points a colonist who has arrived, 400 a dome built, 1,000 for establishing the colony, 5,000 for terraforming Mars |

Why it is built like this. The first version let people arrive whenever the store was large, and the colony died of it: the reserve it starts with counts as plenty, so the
crew grew until the food ran out. Counting only what the farm itself has grown, over a whole growing season, and only for as many people as that harvest would still have fed, keeps
the calibrated strategies winning as they did, and building is how a colony wins what one dome cannot.

**Terraforming** (`core/terraform.hpp`, the special mechanic of this game). Each hour the bays report the leaf area at work in the light (`StepResult::leaf_m2`, the canopy area times
the plant's size times its light factor); the air index gains `0.0013` for each square metre of leaf, each day, and the thin air takes back `0.5%` of it each day, so with `L` m2 of leaf at
work it settles at `0.26 x L`. The stages are 0.2, 0.5, 0.8 and 1.0. The numbers were set by playing strategies through a dome under the Martian sun (a scratch program run against the core): the mean leaf
area of a dome over a long game is 0.53 m2 for lettuce, 0.55 for tomato and 0.71 for potato, so one dome settles it at 0.14 to 0.19; four domes at 0.56 to 0.75 (open-air farming), six at 0.83 to 1.13
(only potato finishes it), eight at 1.11 to 1.5, which is why eight domes are the way to win comfortably, and why the two garden sites that open at 0.5 matter. The harvests come in waves, so the
air wobbles about a threshold: a stage is announced once (`Terraform::best_stage()`), and the sites it opened stay open. An **established** colony (`Colony::set_continue_after_goal`) is one that
reached its goal days and goes on: its success is banked, hunger no longer ends it, and the run ends when the air is breathable (`Outcome::Terraformed`) or the player says so.

**The weather is shared** (`scripts/weather.gd`): one object holds the dust, the storm schedule and the solar power, and the settlement moves it with the clock whichever scene is on show, pushing the
dust and the power onto every dome's bay. The dome scene keeps `tau`, `storm_active`, `start_storm()` and `advance_world()` as they were, forwarding to it.

**The overview** (`scenes/settlement.tscn`, `scripts/settlement_view.gd` and the game's `scripts/settlement_look.gd`) draws the hub, the corridors, the sites, and a land that follows the air. `tests/settlement_test.gd` plays the
overview through; `tests/terraform_test.gd` plays the whole game with a scripted player, to the ending.

## What does not exist yet

Dust settling on the panels and the glass, equipment
faults and events, an online leaderboard, pressure and radiation, crops picked for Mars, regolith that has to be washed, a save file,
sound effects and music (the crew speaks, but nothing else makes a noise), and any tuning beyond a first guess. The two farming games share no library yet; `core/` is a copy.
