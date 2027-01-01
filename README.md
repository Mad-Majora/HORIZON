# HORIZON

A single-player high-fantasy open world where every person has a name, a home, a job, a memory and an opinion.

## What is here

| Folder | What it is | State |
| --- | --- | --- |
| `Simulation/` | The living world, in plain C++20 with no dependencies. A region: one city, three towns and six villages, with roads, trade, travellers and news between them. | Built and tested |
| `Simulation/web/` | A map viewer that runs the same C++ in a browser or on a phone. | Working |
| `Unreal/` | An Unreal Engine 5 project with a plugin that runs `Simulation/` inside the game. | Compiles and passes its test in Unreal 5.8 on Linux, with no graphics. Not yet opened on Windows. |

The simulation knows nothing about Unreal. Unreal asks it who is where, what they are doing and what they say, and draws the answer.

## Build and test the simulation

```sh
cmake -S Simulation -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

`hzrun [seed] [years] [people]` prints how a town turns out. `hzstory [seed] [years] [person]` prints one person's life. `hzregion [seed] [days] [m]` grows a whole region and prints how each settlement is doing, with a map.

`Town` runs one settlement and can be used alone. `Region` (`horizon/region.h`) runs ten of them in step and moves people, goods and news along the roads.

`History` (`horizon/history.h`) lives out the centuries before play, one year at a time: founders, families, rulers, wars, plagues, feuds and ruins. People alive today descend from it, and tell its stories their own way. `hzhistory [seed] [weight]` prints a region's chronicle.

`Powers` (`horizon/power.h`) are the great houses, guilds, temple orders and outlaws who hold territory, scheme, tax and fight. Their members are ordinary people in the towns. The player can join, serve, betray or lead one. `hzpower [seed] [days]` prints a region's politics.

`Wilds` (`horizon/wild.h`) are the herds, packs and monsters between the settlements. They graze, hunt, breed and starve, raid farms and waylay travellers. Towns put a price on the worst of them, and the player can hunt. `hzwild [seed] [days]` prints what lived, and what it did.

`Depths` (`horizon/deep.h`) turn every ruin, barrow, lair, holy house and fort on the map into a place with rooms, laid out by who built it and what happened there. They hold traps, locked doors, belongings of the region's real dead, and whatever moved in since. Townspeople go in too, and do not always come out. `hzdeep [seed] [days]` prints what is down there.

`Magic` (`horizon/magic.h`) is ten schools that anyone can learn: mending, the sight, weather-calling, speaking with the dead, cursing, fire, enchanting, warding, growing and glamour. About one adult in ten has tried, one in a hundred is any good, and one in a thousand is a proper mage. Every use costs them something, and pulls `Magic::mana` towards the Light or the Dark for the whole region, which makes that kind of magic stronger. The player learns from teachers or books (`Region::study`), binds a school into something they made (`enchant`), and makes spells of their own (`invent`, `castSpell`). Each settlement has a temper of its own, from its past and from what it has seen, and a frightened one accuses people, hears the case and sometimes drives them out, often the wrong ones. The exiles live at old places on the map and may be let back. Some of the dead stay until somebody listens. The player can be taught, can be seen, and can be made to answer for it. `hzmagic [seed] [days]` prints a year of it.

`Hearth` and `Life` (`horizon/own.h`, `src/own.cpp`) are the player's own life. They can rent a room or buy a house, work shifts or keep regular hours, buy a shop and hire for it, walk out with somebody who has their own opinion of them, marry, have or adopt children and teach them. Past about fifty-five the end can come; a few days' warning is given, and then the player goes on as whoever they named, or as a cousin with the name if there is nobody. `Region::passOn` does the exchange: the old player becomes an ordinary person on record in every town, living or dead, and the heir's record becomes the player's. In a region call `Region::takeHome` and `Region::suit`, which know about the other towns, and call `sync()` after anything done through a `Town`.

`Landmark` (`horizon/landmark.h`, `src/landmark.cpp`) is what people steer by. `Region::landmarks()` lists them: kind, name, map cell, who built it and after what, whether it is ruined, and how far off it can be seen. The first entries are the old places, with the same numbers as `History::marks`. Every settlement has one of a kind no other settlement has, and at least one can be seen from anywhere on the mainland. The simulation says what stands where; its exact spot, size and shape are up to whoever draws it. `Region::inSight(cell)` gives the ones near enough to see, and `placeOutside` marks one as seen when the player stands there. `hzlandmark [seed]` prints them all.

`Thing` (`horizon/matter.h`, `src/matter.cpp`, `src/craft.cpp`) is anything the player finds or makes. There are no recipes. Every material has properties (`Matter`: hardness, melting heat, sweetness, poison, fibre and so on), and `workOn()` applies one of 18 actions to any combination, decides from the properties what happens, and only then names the result. So charcoal in iron makes steel, tin in copper makes bronze, honey water left alone becomes mead, and salt keeps fish. `Region::gather()` finds what grows nearby in this season, `glean()` takes what only one kind of landmark has, and `offers()`, `buyStuff()` and `sellThing()` trade it. `make()` works on things by id (0 is water) where the player stands, if there is a fire, forge or loom that they may use; `whyNotMake()` says what is missing. `useThing()` eats, drinks, wears, wields, lights or plays it, and what is worn and wielded counts in fights. `giveThing()` gives it to somebody with their own taste (`Town::delight()`, `Topic::Tastes`). `thingColour()` gives the colour it should be drawn in. New materials go in the table at the top of `matter.cpp`, and in `Stuff`.

`Homestead` (`horizon/house.h`, `src/house.cpp`) is the player's own building. `Region::buyPlot()` buys an empty house plot, `planHouse()` sets the rooms, the cellar and what the walls and roof are made of, `bringStuff()` and `haulStuff()` bring materials, and `buildShift()` is four hours of work. Hired hands and friends add hours every working day. When the last hour is done the `Place` gets its rooms from the plan, and `Homestead::changes` goes up. Anything that has built a mesh from a `Place` must watch that number and build it again, because `changeRoom()` alters rooms later too. A place with `yours` set is left alone by the town's builders and by families looking for a home.

`Realm` (`horizon/colony.h`, `src/colony.cpp`) holds the settlements the player has started. `Region::whyNotFound()` says whether a cell will do, and `found()` turns it into one more `Town`, with its own `Site`, road and landmark, so `size()`, `sites()` and `roads()` all grow during play. Its map is laid out from the first day but nothing on it is built: every indoor `Place` starts with `built` false, so shops and temples can be unbuilt here, not only houses. Settlers raise one project at a time (`Act::Build`), `lendHand()` is the player's share, and the common chest is the town treasury. People come through the same journeys as everyone else, by `invite()`, `callSettlers()`, `bringFamily()` or because they heard about it. Whenever a building opens, a road is made or a camp becomes a hamlet, `Realm::changes` goes up. If the settlers come to dislike the player enough, they choose their own leader and `Colony::led` turns false for good.

`horizon/world.h` and `src/world.cpp` hold every name that comes from the lore workbook: the land, its towns, houses, gods, orders and old tales. Change a name there and it changes everywhere. Play starts in Year 227 of the Concord, in the Vale of Embers.

`Person::god` is who somebody really prays to, and `Town::shownGod()` is who they say they pray to (`src/faith.cpp`).

`Folk` (`horizon/folk.h`, `src/folk.cpp`) is which people somebody belongs to: thirteen of them, each with its own names, lifespan, looks and leanings. `Town::age()` is how old their body is in a human's years, which is what almost everything should use, and `trueAge()` is how long ago they were born. `childFolk()` decides what the child of two peoples is.

`Strife` (`horizon/strife.h`, `src/strife.cpp`) is the quarrel over the crown of Bretonnia. The Queen dies in her own time, and an heir is named, married, yielded to or fought for. Soldiers are townspeople who leave, and come home or do not. `Region::speakFor()` and `fund()` let the player push it.

`Region::begin()` (`src/origin.cpp`) settles who the player was before the game: one of nine `Origin`s, with a people, a town, an age and a name. It makes real parents, friends, debts, houses and enemies, and returns the first morning as text. `beginRefusal()` says why a choice can't be had. Each beginning also has one thing nobody can explain, which is the first clue to the great mystery.

`Campaign` (`horizon/campaign.h`, `src/campaign.cpp`) is that war when it comes to the Vale. Each house sends one army, which marches by road, eats what the towns have, and asks them to open their gates. A town that refuses is besieged: its roads are shut until the wall falls, the food runs out or the army leaves. `Region::warDeeds()` lists what the player can do where they stand, `warRefusal()` says why not now, and `warDeed()` does it.

`Justice` (`horizon/justice.h`, `src/justice.cpp`) is what happens after a crime. Whoever did it leaves clues, a `Case` is opened, and the watch looks for somebody who fits, and is sometimes wrong. Trials are held in the High Hall two days after an arrest. `Region::examine()`, `question()`, `accuse()`, `testify()` and `standTrial()` are the player's side of it. `Case::culprit` is the truth, and the game must not show it.

`Customs` (`horizon/custom.h`, `src/custom.cpp`) is how people do things. Each people keeps the ways of the land it came from: what they say at the door, what happens when a child is born or comes of age, and how they marry. Festivals hold contests. `Region::invitations()`, `attend()`, `compete()`, `perform()`, `dice()` and `swearKin()` are the player's side of it. What a festival or a custom is belongs to the lore workbook, so change `kWays` only to match it.

`Guilds` (`horizon/guild.h`, `src/guild.cpp`) is the Five Hands: thieves, assassins, mercenaries, mages and merchants, each a handful of real people in real towns. Contracts come from things that happened: a debt, a theft, an illness, a hatred. The client pays when the contract is posted, members take on whatever the player leaves, and what they do is seen, remembered and tried like any other crime. `Region::jobsHere()`, `takeJob()`, `workJob()`, `seekHand()`, `joinHand()`, `warnOf()` and `turnIn()` are the player's side of it. A wronged Hand sends somebody at night.

`Animals` (`horizon/kept.h`, `src/kept.cpp`) are the ones that live with people. Every dog, cat and horse has a name, a nature and an owner, and a dog whose owner dies waits until somebody takes it in. The player can buy one, win over a wild band a little at a time with `approach()`, take one by rope, or raise a gryphon from an egg. Trust makes them useful and cruelty is paid back later. `ride()` makes every journey quicker: a game that moves the player itself should multiply their speed by `ridePace()`. `animalPlace()` says where to draw one.

The same seed always gives the same world, on every compiler and in the browser. Keep it that way: take all randomness from the town's own `Rng`, never draw from it twice inside one call or expression (compilers differ on the order), and add any new state to `serialize()` in `save.cpp`.

## Build the browser viewer

With [Emscripten](https://emscripten.org) on your PATH, run `sh Simulation/web/build.sh`, then serve `Simulation/web/dist`.

## Open it in Unreal

1. Install Unreal Engine 5 and Visual Studio with the C++ game development workload.
2. Open `Unreal/HORIZON.uproject` and let it build the missing modules.
3. Press Play. The project starts in the air above the town. Look with the mouse and fly with W, A, S, D, E and Q.

A full day and night last two real hours. To change that, edit `HoursPerDay` in `Unreal/Config/DefaultGame.ini`.

Keep the `Simulation` and `Unreal` folders side by side. The plugin compiles the simulation's source from there.

## Build Unreal without a PC

`.github/workflows/unreal.yml` compiles the Unreal project with Epic's own engine image on GitHub and runs the tests named `Horizon.*` with no window. It cannot judge looks or speed, because it has no graphics card, and it builds for Linux, so Windows still needs its own check.

It needs a repository secret named `UNREAL_TOKEN`: a GitHub classic token with only `read:packages`, from an account that has joined the EpicGames organization. Until it is set, the workflow shows a "NOT TESTED" warning and compiles nothing. The engine may not be shared publicly, so never upload it from the workflow.
