# Ashen Descent: what has come across, and what needs work

## Across
- All 148 hero and armour files (`Content/AshenDescent/Heroes`) and 90 monster and prop files (`Content/AshenDescent/Monsters`).
- In the game now: the male hero in the Mage outfit, moving with the mannequin's animations.
- In the game now: monster models for 16 of the 17 races, and the wolf, lynx and bear pets.
  (Seen in play: skeleton, goblin, dire wolf, cave bat, the wolf pet.)
- Skills, items, monster numbers, floors, towns and saves were rebuilt earlier.

## To fix
### Hero
- [x] Missing hands: the game's sculpted hands added (seen in play).
- [x] Clothing poking through boots and sleeve: trimmed (seen in play, standing still).
- [x] Belt book, pouches and coat sides stretched with the arms: re-tied to the body (measured on the model;
      check while walking and attacking).
- [x] Head warped and body wobbled when hit: replaced by a short flinch, then a stoop and heavy breathing
      below a third of health (tested in the town).
- [x] Black triangles on the coat's shoulder pads: painted back to leather (seen in play).
- [x] "Wings" under the arms: under-layers re-tied, fused sleeve faces cut, torn scrap layer removed
      (checked on the model; watch it while running and attacking). Small ragged edges remain at the armpit.
- [ ] Clipping while walking, attacking and jumping has not been checked.
- [x] The hero wears what is equipped: chest, helmet, shoulders, hands, legs and feet (seen in play on a Warrior).
- [x] Skin through armour: the body is drawn in a little under clothes (check it while moving).
- [ ] Which worn piece goes with which item is chosen by the item's name: check each against your game.
- [x] Capes are added: they hang from the shoulders and swing back when running (seen in play).
- [x] Each class starts in its own colours; Necromancers and Shamans start in robes.
- [x] Gear fit, first pass (standard: the FFXIV video; the fit and finish, not their designs). Whatever a piece covers
      is no longer drawn, so the undersuit and skin do not poke through; unpainted specks filled; torn strands at the
      sides hidden; armour always sharp. 14 outfits photographed in the town, front, back and mid-attack.
- [ ] Gear fit, left over: ragged edges under the arms of coats and robes, dark scraps at the plate elbows, a patchy
      cowl mask, short sleeves on the Battle Tunic (its quilted forearms were rigged to the wrong bone, now hidden).
- [x] Class and item colours from your game: all 56 chest looks, helms, capes, gloves and boots; rarity shifts the metal
      and trim (seen in the town on about 20 outfits, all common pieces: magic, rare and legendary not seen).
- [x] Hats refitted after the FFXIV video: at the brow, wider and taller, with the hair showing beneath.
- [x] Hair style, hair colour and eyebrows by class, as in your game; hair now goes with the head, not the chest.
- [ ] Your items' theme names (Rusty, Gilded, Ember, Void and so on) do not exist here yet, nor their colours.
- [ ] Hood worn over a shawl or mantle: the two overlap in patches. The Ranger's ponytail passes through the cap's brim.
- [x] The player chooses build, face, skin, hair, hair colour and beard when making a hero.
- [x] Capes hang stiffly and all look short: now real cloth that falls, folds and trails (31 December).
- [x] Edges cleaned: no skin under the arms, solid cowl and mask, whole hoods (seen from photographs).
- [ ] Hoods now tuck under mantles, and the dark scraps beside plate are steel coloured: installed, not looked at yet.
- [x] Weapon grip: sword held on the grip, axe head facing down, staff upright (seen standing still).
- [x] Legs keep walking while attacking: swings and blocks now move only the upper body (one mid-stride picture).
- [x] One-handed weapons are held in one hand; greatsword, greataxe, scythe and spear in both, spaced to the grip.
- [x] New guards and three-part swings from weapon-handling research, and stances from the FFXIV jobs video
      (shield high with the sword low, staff upright).
- [x] Drinking a potion: the free hand lifts the flask, the head tips back (seen on Q; E uses the same).
- [ ] Seen step by step through a combo: longsword, greatsword, greataxe, spear, dagger, scythe, staff, longbow, crossbow. Not yet: wand,
      halberd and paired daggers. Swing speed and strength of the poses are to be tuned by feel.
- [ ] Greatsword, scythe and other swapped-look weapons still show "Greataxe: sweep, slam" on screen.
- [ ] Walking, attacking, dodging and jumping were only seen as still pictures: play test them.

### The beginning: menus, town, entering
- [x] Title screen with your logo, stone ring and turning gate; the Vault with three hero files; "Your hero" on a
      candlelit dais; "Choose your calling" with all 31 paths and your descriptions. Clicked through from title to town.
- [ ] Not tried yet: typing a name, dragging to turn the hero, deleting a file.
- [x] Ashen Hollow taken from A.D itself: every street, house, sign, tree and lamp, its evening sky and its people
      (31 townsfolk, 12 of them walking).
- [x] The dungeon gate has A.D's own swirl, in the colours, speed and seed of its town gate. Entering fades out and
      names the floor.
- [ ] Walk the town: only the arrival road, square, market, gate and places to visit were looked at. Check for places
      to get stuck, and doors or steps that block.
- [x] The five later towns have their own looks (28 December, below).
- [x] Eleven walk-in shops, each A.D's own room with its wares, lamps, keeper, tavern guests and kennel animals. F at the
      door goes in; F or walking out of the door leaves.
- [ ] Talking to townsfolk in the street.
- [x] Each kind of floor has its own gate and swirl; the stairs are gone.
- [x] The evening is graded nearer to A.D: deeper shadow, warm lamps that throw shadows, darkened corners.
- [x] The canal has flowing water with rings, glints and foam. Pools and rivers on the floors are not built.
- [x] The camera starts 6.2 m back (wheel: 2.2 to 11 m) and remembers your distance.

### Screen and controls (compared with your screenshots)
- [x] Health and mana orbs, 10-slot bar with Q and E potions, your game's icons, F prompt.
- [x] The web game's keys: 1-0 skills, Q/E potions, F use, I bag, wheel zoom (Space stays jump).
- [x] The bag, character and skills book (C, B or I, K). Return to town moved to T.
- [x] Book: Contracts and Bestiary; monster parts and supplies in the bag. Fellowship (parties) is not built.
- [x] Gear rules from your game: 12 slots, two rings, class limits, two-handed weapons, off-hands, your item
      names. Shields are worn, not toggled (Z and X removed).
- [x] Bag: 24 spaces, auto-equip, sort, salvage one, several or all, rarity toggles, locking, crafting stock.
- [x] Levels, experience and attributes (attributes grow by themselves, as in your latest game).
- [x] Skill tree: 31 paths, 640 skills with your icons, ranks to 15, points, respec, ten-slot bar.
- [ ] Skills behave by their kind (slash, nova, storm, buff and so on): every one casts, but few have been
      watched. Special effects in the descriptions and summoned creatures are simplified.
- [x] Shields, domes and heals: your game's bubble and healing effects ported (Holy Shield, Rime Ward, Mountain
      Aegis, heal and regen seen in play).
- [ ] Other skill effects: waves, falling strikes, chain lines, charged ground and rising blessings are written,
      with a colour for every element (installed, not yet seen in play).
- [x] Summoned skeletons and guardians use their own models.
- [ ] Level, damage and health numbers are fitted to the smaller Unreal values: balance them in play.
- [x] Quivers hang on the back, trap kits at the belt; orbs and books in the hand or at the hip.
- [ ] The weapon cannot be taken off, only swapped (there is no bare-handed fighting yet).
- [x] The book follows your latest layout: red leather and gilt, bag tools down the side, element tabs and
      linked skill nodes.
- [x] Item sets, with their bonuses.
- [x] Heroes, merchant, stash, gate and kennel use the book's leather and gilt (first three seen in play).
- [ ] Chat is not built. (The Folio and settings buttons are in.) (The damage panel is in.)
- [x] Loot messages no longer draw over the open book.
- [ ] Orb runes are dots, and the fonts are not the game's.

### Monsters and pets
- [x] Cave bat: has a skeleton and the web game's flying movement (seen in play; you said it looks good).
- [ ] The bat's attack movement is not in yet.
- [x] The other 15 monster models have skeletons and the web game's standing, walking, striking and dying
      movement (tested in play from screenshots). The wolf and bear pets use the same.
- [x] Fallen monsters lie on the floor: the web game sinks them, so upright ones keel over instead.
- [ ] Watch each in motion: walk pace against ground speed.
- [x] The minotaur attacks (seen, 29 December).
- [x] Monsters hold weapons, chosen by race and role as in A.D; archers shoot arrows. Casters now lift and point the staff.
- [ ] The web game's special moves (pounce, fire pot, ground pound, lunge and so on) are not built.
- [ ] The lynx pet still stands rigid: its movement has not been recorded.
- [x] Ooze has a body of its own.
- [x] The Abomination matches A.D: its own bone weights, relief, bulk and size (half as tall again as the hero). Seen
      standing, walking and fighting.
- [x] Companions keep their own places behind and beside the hero, clear of the camera and each other.
- [x] All 16 other monsters share its deeper skin relief (skeletons seen; the rest not yet looked at up close).
- [ ] The Abomination's other heads, arms, hides and legs (his grafts) cannot be swapped yet.
- [ ] Named bosses use their race's model. Some unused files may be their own (to check).
- [ ] Sizes are the files' own, adjusted by role: check each against the web game.
- [ ] Parts files (`_arms_*`, `_head_*`, `_legs_*`, `_hide_*`, `_back_*`) are imported but not assembled.

### Weapons and scenery (in the game)
- [ ] 602 models exported from the game file to `Content/AshenDescent/Packs`.
- [ ] In the code: one style each of longsword, greataxe, daggers and spear, the round shield, town props,
      dungeon floor tiles, wall panels, pillars and clutter.
- [ ] Spear still to be checked when idle.
- [x] The town is rebuilt on your game's plan: walls, gatehouse, streets, fountain, canal, six houses and keepers.
- [x] Each place in the new town offers its F prompt (merchant, chest, gate, crystal, beast pen).
- [x] Staves, wands and orbs: your game's models, casting swings and element-coloured shots (all three cast and
      killed a goblin in play). Already saved staffs switch over.
- [ ] The shot's glow is very large and white next to the hero: shrink it if it looks that way in normal play.
- [ ] Fire, ice and lightning shots (picked from the item's name) have not been seen in play.
- [x] Bows and crossbows are held, drawn and shot as such, with a string that bends.
- [x] Town signs turn to face the camera.
- [x] Weapon and shield styles are chosen by item (133 weapon models, 12 shields).
- [ ] Colours are flat per material and approximate: the game tints per item and per theme.
- [ ] Town props and clutter can be walked through.
- [x] Rocks, mushrooms, trees and the other dungeon pieces are placed, by zone.
- [x] Grey armour and plain dungeon walls: the materials were not marked for animated and repeated meshes
      (not the lighting). Armour colour seen in play; the walls have not been seen since.

### Monsters in play (your note)
- [x] Monsters attack less often: the sample's behaviour idled and circled between swings. Close fighters now
      run at you and swing about every 1.3 s. Archers shoot every 1.8 s, mages every 3 s.
- [x] Fewer monsters: room packs now follow your game (2-3 on floors 1-2, growing with depth).
- [x] Bosses close in and attack on top of their skills (12 hits in 15 s on the first one).

### The big batch of 28 December 2026 (from A.D 3.69)
Brought over:
- [x] Floors by zone: Ruined Halls, Crystal Caverns, Overgrown Temple, Flooded Catacombs, Frostpeak Pass, Bone Crypts, Ember Forge,
      Hollow Depths and the Wildwood, with their own walls, pools, light, fog and weather. Rune circles, checkpoints, Return Scroll.
- [x] Gathering (ore, timber, flowers), tools, treasure chests, rescues. Guardians of every tenth floor. Threat ranks, captains and alphas.
- [x] Working shops: workbench, enhancing, repairs, tools, armourer, apothecary and cauldron, trading post, strongboxes and dice, tavern,
      crystals, enchanting, scabbards, Beast Pen, Charnel House grafts. The guild: quests, ranks, store, bounties.
- [x] Fighting: three-blow chain, path gauges with all 31 finishers, on-hit effects, durability, great blows shown on the ground.
- [x] Sheathing (Z, and by itself), scabbards, quivers. The hero in 3D on the character page.
- [x] The Dragonforge, and dual wielding (Warrior, Rogue, Spellblade: "Off hand" on a one-handed weapon in the bag).
- [x] Every fighter among the monsters holds a weapon (seen: goblin, skeleton, orc, cultist, minotaur, imp).
- [x] Map, quest tracker, blessings, damage a second, the foe's health. Sound and music, from A.D's own formulas.
Built but not played through by hand:
- [ ] Sound and music play, but nobody has listened to them: judge volume and tone.
- [ ] Guardians of the tenth floors, the forge's prices and strengths, and the later zones' difficulty need real play.
- [ ] Dual wielding: the pair in hand was seen; the swings of the second blade need watching.
Still missing, biggest first:
- [x] Floor levels at two heights, stairs and galleries (28 December, below).
- [ ] Elementals, treant and guardian spirit; monster mutations; packs calling for help. (Surrounding, and goblins, imps and wolves fleeing, are in but not watched.)
- [x] Guardian mechanics that must be answered: light, anchors, chants, stagger, with a cast bar (29 December, below).
- [x] Cast times for the hero's own skills.
- [ ] Tomes, relics beyond the feather, fashion looks, fishing.
- [ ] The Abomination's grafts give their numbers but do not show on his body. Training a second companion, manuals.
- [x] Movable panels: Options, Interface, "Move things about" (29 December, below).
- [ ] First-steps guide. Parties, clans and chat.

### Raids (28 December 2026, from A.D 3.69)
- [x] The War Table beside the town's gate: F opens it. All four raids with A.D's words, pictures, relic shelves and marks.
- [x] Skarnhald, Ashkaroth, Mother Vhool and Hrimvald, on A.D's own bones, skin weights and poses, each on a field of its own.
- [x] Every move of theirs: five phases, stagger, chants to break, stones to hide behind, light to stand in, watchmen and broods.
- [x] Fourteen relics, the four sets of regalia, marks to buy them with. Falling costs only the attempt.
- [x] A bar for the boss: phases, stagger, what it is casting and what to do about it.
- [x] Changed from A.D: there one or two heroes may only scout, and relics take three. Until there are parties, the table also
      offers a full-strength fight for one hero, with relics. You chose to keep this (28 December).
- [ ] Difficulty and length want your hands: a test hero who never missed a beat scouted Skarnhald in two minutes. The other
      three were tested move by move, not fought through.
- [ ] Bigger groups: sharing the tower's ring, strength by number of heroes, finding a group.

### The Wilds, the towns' rhythm and the water (28 December 2026)
- [x] The open-air Wilds, from A.D: the Windswept Moor (floors 2, 4, 26), the Drowned Mire (6, 8, 22), the Frozen Reach (11, 16, 29)
      and the Red Dunes (12, 18, 23, 28), and round again below floor 29. A.D's own trees, reeds, pines and cliffs, land, sky and weather.
- [x] The Marsh Crocodile, only in the mire: it lunges in a straight line, and if it catches you it rolls and slows you.
      Wolves, bats and oozes have coats and colours for where they live.
- [x] A.D's rhythm (your note): floors 1 to 4, town, 5 to 9, town, the Guardian on 10, town, and round again. No boss at the end
      of every floor any more: the gate opens when 70 in 100 of the monsters are dead, and the count stands under the map.
- [x] Named ones (Fenrath, Skritch and the others) now lurk now and then in a middle room, and each is met only until it falls.
- [x] The Guardian's floor is short: a hall, then his great chamber. The gate that leads toward him glows red.
- [x] Water you can see into, everywhere (your note): the lines and circles are gone from the canal, the fountain and the pools.
- [x] More detail: grass, ferns and rubble in the halls; lawns, wall tufts, reeds and lilies in town; leaves cut into leaflets.
      Timber to fell is now a living tree, and leaves a stump.
- [ ] The Wilds' difficulty, and the crocodile's, want your hands. The Drowned King (the crocodile boss) was not met in a test.
- [x] Checked in play by test: every way leads to its gate, felling trees, the crocodile, floors 1, 4, 9 and 10 walked out of.
- [ ] The moor is bright: say if you want it moodier.

### The fountain, stairs and heights (28 December 2026)
- [x] The healing fountain's floating water, live as in A.D (your note): a wobbling ball of water with currents inside, held in a ward of
      six-sided cells; threads that circle it, streams that wind up out of the basin, falling drops, and the four signs.
- [x] It heals: health and mana come back while you stay near, faster at rest. F drinks. A thread of water reaches out to you meanwhile.
- [x] Halls and caves at two heights, as in A.D: whole rooms stand high or low, with a stairway in the corridor between. Guardians' floors stay level.
- [x] Galleries along the walls of stone halls: a stair, a walkway with a balustrade, a door. In A.D they were only to look at; here you
      can climb them, monsters follow, and a chest often waits at the far end.
- [x] The map shows stairs pale and high ground lighter.

### Portals, the save crystal, the later towns, hair and women (28 December 2026)
- [x] The portal, made anew (your note): a ring of rune-cut stones on a dais, iron claws holding the swirl, a watching keystone,
      chained pylons, braziers and floating splinters. In town, and at both ends of every floor. Shut, its signs are dark; when the
      floor is won they wake one after another and the swirl tears open.
- [x] The save crystal in a gazebo of its own (your note): copper roof, lanterns, benches and creeper in flower. F saves: rings of
      light run out, a shaft goes up through the roof and the motes go to the hero. Then the heroes' page opens.
- [x] A.D's five later towns, one every twenty floors: Rimehold, Cinderreach, Mirefen, Tidewreck and Starfall Sanctum, with their own
      streets, trees, sky, light, weather and folk's clothes, and all eleven shops of each inside, with their own keepers and names.
- [x] Hair, beards and brows in fine strands (your note), every style.
- [x] Women heroes: body, six faces, brows, and every chest piece cut for them. "Body" on the page where a hero is shaped.
- [ ] Hair stirs in the wind but does not swing with the hero yet.
- [ ] One leaf-green speck is left on Cinderreach's lava.

### The night of 29 December 2026
Boss attacks to be answered
- [x] All twelve Guardians have moves of their own in turn: cleaves, slams, rings, beams, marks, charges, pulls, helpers.
- [x] A cast bar says what is coming and what to do. Chants are broken by damage, anchors must be destroyed, light must be stood in.
- [x] Stagger bar: full, the boss falls and takes more. Named bosses chant too, and a stunning skill breaks it.
- [ ] Strengths are A.D's, scaled: they want your hands.
Foliage and nature (your notes)
- [x] Towns are kept: mown lawn, beds and planted trees. No wild grass, and no moss except in Mirefen.
- [x] Grass, ferns and trees grow only in forests and the Wilds. In halls and caves, timber to gather is a felled log.
- [x] 36 new trees, bushes, ferns, rocks and cliffs, each grown or carved as one piece, with bark, single leaves and wind.
Weight (your notes)
- [x] The bouncing: the template threw the hero up at every blow, whatever struck. That is gone.
- [x] Every monster, class and armour has a weight. Small ones do not move you. Bears, minotaurs and golems push you back, also
      through a block; a shield and plate hold better. Your own blows push light monsters more than heavy ones.
- [x] The limp is softer, a flinch goes by how hard the blow was, and heavy blows shake the picture (can be turned off).
Spells (your notes)
- [x] Made with Niagara: sparks, simulated fire, smoke, water, frost and wind, and cords of light, root or water.
- [x] All 640 skills have a look of their own: checked by the game itself, no two alike. A dozen were looked at in play.
- [ ] Look at more of them with your own eyes: say which feel wrong for their name.
Heroes and movement (your notes)
- [x] New heads and hands from Unreal's MetaHuman: six men, six women, with skin, eyes, lashes, lips, freckles and stubble.
- [x] Blows are one unbroken movement: draw back, step in, cut through, recover, feet planted. Monsters gather, strike and settle.
- [ ] The bare body under the clothes is still A.D's shape.
Townsfolk, brows and blows (29 December, in the day)
- [x] Townsfolk have the heroes' heads, hands and hair: 96 women and 92 men in the six towns, each with a face, skin, hair, height and build.
      Keepers named Mother, Sister, Lady and so on are women. My guesses, say if wrong: Captain Sable, Dagra, Lisle and Whisper-in-the-Veil as women.
- [x] New brows of separate fine hairs, shaped to each of the twelve faces.
- [x] Skeletons, goblins, orcs, cultists, wraiths and golems had no blow of their own, they only lunged. Now they chop, sweep, thrust,
      slam, cast and shoot by what they hold, long weapons in both hands.
- [x] The minotaur uses its weapon and not its empty fist. The bear rears on its hind feet and no longer floats. The gobtaur has its goblin.
- [x] A monster's blow is seen to land when it hurts (it came a fifth of a second too early).
- [x] One blow of a combo comes out of the last, with no going back to the guard between them.
Also
- [x] Arriving on a floor, the camera no longer sits inside the portal behind you.
- [x] An aim marker lies on the ground where a skill would go (Options, Interface: shape, colour, size, or off).
Options (O), from A.D, six tabs
- [x] Graphics, Screen, Sound, Gameplay, Interface and Keys. Every key can be changed, and every panel moved.
- [x] Left out because they mean nothing here: the 3D view switch, touch buttons, screen rotation, the error log, the minion window.
- [ ] Full screen and window choice act only when the game runs by itself, not inside Unreal.

### Your notes of the evening of 29 December 2026
Written and modelled that evening. A box is ticked only once the thing has been seen working in the game.
- [x] The left hand was mirrored the wrong way round, so it sat rolled over at the wrist, on heroes and townsfolk alike. Both left hands remade.
- [x] Skills: one mark for one hit. The name says what kind of blow it is (a cut, a wide sweep, overhead, a thrust, a bash, claws, a rolling
      front, a lash, a touch); the element says what it is made of. Skills that hit twice or three times are seen to, from side to side.
- [x] Rune casting from A.D (your note): the element's rune under whoever casts, eight designs by kind of spell; runes over a blessed hero;
      mark skills write the hunter's rune on the ground.
- [x] Totems (your note): seven carved totems that are planted, stand and beat. Treant, stone elemental and guardian have bodies of their own;
      the raised dead carry what their names say (bows, staves, shields), and priests mend.
- [x] Enemies: weapon trails, a step into the blow, casters trace a rune before the shot, and one great move for each of sixteen kinds, marked on
      the ground first.
- [x] Raid bosses: feet planted, steps with weight, head and tail follow, and blows timed to the ground going off. Harder.
- [x] Three faces to each raid (your note), each another element, another law on the field and other moves. The next opens with a victory.
- [x] War camp west of the gate: a pavilion, a round table with the continent of Caldrath in relief, and a piece for each boss where it lives.
      A.D's own war table, which was still there as well, is taken out.
- [x] Town: the market no longer crowds the plaza; the save crystal has its old square. The artisans' court is east of the gate.
- [x] All eleven shop rooms built anew, smaller and full, with benches that open their own page (your note).
- [x] The five trades: logging, mining, herbs, fishing and cooking, with levels, a bar for the work in hand, and tools in the hand.
      Fishing at any water, the canal, the harbour and dungeon pools too; where the water stirs, rare fish are likelier. A.D's eleven fish and dishes, and four of ours from the market.
- [x] A.D's shop windows: see 30 December, below.
- [x] Danger zones drawn as one clean shape instead of many overlapping circles, for enemies and raid bosses; a light on the raid boss; the camera
      further back in raids.
- [x] Skarnhald's stone no longer stretches like cloth between arm and hip when it lifts its arms.
- [x] The save crystal stood in a ring of stalls (your note): they were A.D's, half taken away. It has an open square now, with benches and flowers, in
      all six towns. The stallholders moved to the Lantern Market, a street of eight stalls with an arch, and signposts at five crossings point to the nearest places.

### Your notes of 30 December 2026
Seen working in the test copy unless a box is empty.
- [x] The skill bar could not be changed (your note): it was full, and "Put on the bar" quietly did nothing. Now the Skills page (K) shows the ten keys:
      click one to choose its skill, drag skills onto it and between keys, right-click to empty one.
- [x] Shop windows as in A.D (your note): the keeper speaks first; then a ledger beside the room with search, kinds, sorting, prices, the counter with
      everything about the piece, and your bag. Buy 5, Buy max, Buy + Equip, Sell all, Lock. A.D's own pictures for potions, materials and monster parts. Money is Cinders.
- [x] The workbench as A.D's blueprint table (your note): every part and what it can be made of at once, the piece in chalk on blue paper, rarity and quality bars.
- [x] The Quest Board as pinned notices by stars. Monster parts can be sold at the Trading Post.
- [x] The Guild Shop from A.D, which was missing: gear and provisions by guild rank.
- [x] The Rekindling Table and The Last Ember (1 January 2027, below).
- [ ] Still missing from A.D's shops: training a second companion, training manuals, the material bag's upgrades (materials have no limit here).
- [x] Raid attacks (your note): each has something of its own that lands. Slabs burst up, boulders roll, a tide comes in, a tongue lashes, icicles fall, glass and
      thorns break out, claws tear furrows, a door stands in the one safe quarter, the chant gathers overhead. The red on the ground is softer.
- [x] Hero skills: heavy ones leave solid stone, ice, thorns or black glass standing for a moment, each its own number and size, and the ground is felt.
- [x] The dragon made over (your note): greater wings, head and paws, its scales in relief, horns, brow, cheek frill, plates down the back, fire at the throat, a bladed tail.
- [x] Fourteen other monsters given features of their own (your note): wolf, bear, spider, crab, crocodile, minotaur, gobtaur, imp, goblin, orc, skeleton, cultist, wraith, golem.
- [ ] Bats, slimes and the named Guardians have not had this yet.

### Your notes of the evening of 30 December 2026
Built, not yet seen running and not yet installed.
- [x] Stairs that ran into buildings (your note): the two ramps from the terraces by the gate are gone; every stair left leads along a street.
- [x] The town laid out again (your note), all six towns: a clear plaza round the fountain, streets that run right through, tavern and bank side by side
      facing the plaza, the save crystal by the Apothecary, the Lantern Market by the Trading Post, artisans east of the gate, homes in rows by the walls.
- [x] Places one gets stuck (your note): the fountain is a smooth round with a low step. Worked out from the shapes, every street and shop door in all six
      towns can be reached; still to be walked in the game.
- [x] The War Table seen from above (your note): wheel to lean in, drag to look along, point at a beast or a town for its details, click a beast to plan.
- [x] Skills that move the hero do what their name says (your note): Meteor Leap and Thornclaw Pounce jump, Disengage leaps back, Updraft glides, blinks vanish
      and appear, charges run foes down, slams come down from a hop, whirls go round, Blade Dance goes from foe to foe.
- [x] New sounds (your note), 243 of them: footsteps for stone, wood, grass, dirt, snow, sand and water; cloth, leather, mail and plate; hits by what is struck;
      a voice for each kind of creature; spells by element; the air of each place. Two new sliders under Options, Sound.

- [x] Hand gear on the hands (your note): cloth gloves, stitched leather, mail, jointed gauntlets, wraps and fingerless bracers, in the class's colours. Before, only a
      cuff at the wrist was shown and the hand stayed bare.
- [x] Scabbards and shields on the back lie over the cape and move with it (your note), instead of the cape cutting through them.
- [x] Monster extras by standing (your note): skulls, antlers, crowns, banners and the like belong to leaders, brutes have some, ordinary ones few or none.

- [x] A.D's monster scaling (your note): each floor has a level (three to a floor) and a home rank, F to SS; every monster rolls its own rank about it. Health, harm, level and
      experience follow the rank; being over or under level counts; strength beyond the floor helps by its square root. Traits from rank D: Armoured, Warded, Swift, Vampiric,
      Volatile, Shielding, Frenzied. "Monsters take" under Options, Gameplay: fewer blows, a fair number (14, the start), or A.D's own 26.
- [ ] Still to come from A.D's ranks: cast bars and signature moves from C and B, a second phase from A, named foes from S, stagger bars at SS, and the SSS hunts.
- [x] Treasure chests made over (your note): wooden, iron-bound and gilded, with lids that swing open on what is inside; the finer the chest, the better the find.
- [x] The forest halls' roof (your note): leaves only, on boughs that reach out from the trees. The odd hanging trunks were the stems of bushes hung up there.
- [x] A.D's pictures for materials and supplies (your note) in the bag, on supplies and salvage, and in a list down the left of the screen for what you pick up.

- [x] The dragon's wings no longer fold through themselves (your note): the middle joint had stayed where the smaller wing had it, and the wing closed too far for its skin.

### Your notes of the night of 30 December 2026

- [x] A.D gone through module by module, with everything still missing listed here.
- [x] Buff bar, a damage-per-second panel, and floating combat numbers.
- [x] Professions tab in the bag for fish, ore, timber and herbs.
- [x] Slimes like A.D's: see-through gel, with Lash, Slam and Spit, and acid pools that slow and burn.
- [x] The Elementals (fire, ice, stone, water, storm, wind), and any other creature still missing.
- [x] A.D's elemental variants of the monsters.
- [x] M opens a full map; the minimap drawn with smooth walls instead of blocks.
- [x] The camera never shows a wall in place of the hero.
- [x] Raid boss arenas a little bigger.
- [x] Open-air dungeons less like paths, with heights besides stairs, and a mountain climbed from base to peak.
- [ ] The Unreal version in the launcher in A.D's place. A trial standalone (3 GB) was built on 31 December and runs without Unreal: title screen and a floor seen. The launcher can already start such programs. Left to do: the final (Shipping) build, carrying the save over, handing it to the launcher, and your word before A.D is replaced. Leave out the unused draft `Effects/Flow/NS_FlowFlat`, which crashes the packing.

### A.D, gone through part by part (night of 30 December 2026)

A.D is made of some 130 parts. Everything not listed here was found in the Unreal version, at least in its first form.

- [x] Every rank fights its own way: marked ground, spells that break, second wind, names, helpers, stagger bars.
- [x] Cast times and a cast bar for the hero's bigger spells. Here one walks slowly while casting, where A.D breaks the spell off.
- [x] The wolf's, bear's and lynx's three skills each.
- [x] Dodges that fit the way one goes: a roll ahead, a backflip or a hop back, a cartwheel or a leap aside, by the weight of what is worn.
- [x] The SSS hunts: a sleeping terror in its lair, with the best hoard in the game.
- [x] The Guardian Spirit summon: a suit of armour with nothing in it but light, which draws the foe.
- [x] The Rekindling Table and The Last Ember, from floor 60.
- [ ] More armour and helm looks for each class (A.D's fashion).
- [x] The Abomination's grafts seen on his body, and A.D's other fifteen, legs too. Only the second pair of arms is left out.
- [x] Elemental kinds in the bestiary.
- [x] A first-steps guide, for new heroes up to level 5.
- [ ] Parties, clans and chat: these need the launcher's lobby.

### Your notes of 31 December 2026
- [x] Townsfolk walk, stand and look about with a real person's motion, and talk with small gestures of their hands.
- [x] The line that flashed over the ground: paving lay in sheets a hair apart all over the six towns. Each slab now lies clear of the one below.
- [x] A sword belt with hangers and buckles holds the scabbard at the hip; a baldric across the chest holds what is on the back. Both are cut to whatever is worn.
- [x] The axe that stood in the shoulder: short ones hang head up at the belt, longer ones go on the back.
- [x] Steel, leather, mail and cloth each have a grain, wear and grime of their own.
- [x] New greathelm, sallet, open helm, wizard hat, wide hat, cap, face mask and plague mask, cut round the game's own heads.
- [ ] Hoods, pelts, circlets and crowns keep their old shape.
- [x] Folio and settings buttons at the bottom right (hold Alt for the pointer); A.D's lettering; gilt frames; the key reminders are gone.
- [x] Softer sheathe and draw. Steps on ice, rock, snow and grass differ, and are quieter. Nobody has listened to them yet.
- [x] Hit boxes measured from each body: long, broad and high as it is. Nobody walks through the flank of a great beast.
- [x] Threat: monsters go after whoever angers them most, tank paths build it three times as fast, taunts hold, and companions can be hurt.
- [ ] Raid bosses and Guardians keep to the hero: a taunt only weakens their blows.
- [x] Raids and Guardians hit harder, act sooner and last longer, with a choice of three in the options. Both grow with the number of heroes.
- [ ] That strength wants your hands.
- [x] Hrimvald: twice the ground, breath aimed over her shoulder, and two attacks from the air, from her first tier.
- [x] The four raid bosses have four times the detail, and a hide of their own.
- [ ] Playing together over the internet: not begun.

### The night of 31 December 2026 to 1 January 2027
- [x] The launcher opens the Unreal version, with your newest save. A.D is still installed beside it.
- [x] The Unreal version is on GitHub, branch `unreal`.
- [x] The Last Ember: every hero carries one. With no Phoenix Feather left it burns out and you rise where you fell. Another is lit at the
      Rekindling Table, in the Apothecary of floor 60's town and every other town after.
- [x] The Beast Pen trains a second companion, each companion has a level of its own, and Training Manuals teach them for good.
- [x] The lynx moves, on the wolf's bones.
- [x] A circlet, a crown of bone and a laurel wreath cut round the game's heads. Hoods, pelts and the crowns of fashion keep their old shape.
- [x] The first three floors are kinder to heroes below level 6, as in A.D.
- [ ] The Abomination's second pair of arms, and the weapons they hold.
- [ ] Parties of 1 to 5: under way, by way of A.D's own party codes.

### 1 January 2027: your notes from the launcher
- [x] Health and damage are shown on A.D's own scale (eight times what was shown); the fights themselves are the same.
- [x] Heads no longer come through helms.
- [x] Shield, axe, sword and bow lie against the back or the cape, whatever is worn.
- [x] The Artisans' Hall: one roof over the sawmill, herb bench, kitchen and smelter, in every town.
- [x] Each raid boss has a body of its own at the second and third tier.
- [x] Hrimvald wheels, banks, climbs and stoops instead of jumping from place to place.
- [x] The plaza's black floor: undersides of paving lay on top of it. Laid afresh in all six towns.
- [x] Snowflakes no longer swell up against the eye.
- [x] The skill tree drawn as a tree, all of a path's skills at once.
- [x] The Folio: a cover in its class's leather, turning pages, a way to the next chapter, fuller numbers. Pages can be set not to turn.
- [ ] The Folio's sixth chapter, Fellowship: comes with parties.

### General
- [x] Tall shields (kite, tower) were held on their side: now upright, point down.
- [x] Dungeons brighter, torches less orange, and a soft light goes with the hero.
- [x] Equipping a shield turns the main-hand weapon upside down and at an odd angle (your note, 27 December).
- [x] Some enemies spawn with empty hands though they pose as if holding something (your note, 27 December): give each its
      weapon, as A.D does by race and role.
- [x] Dungeon walls are twice as high, with ceilings sized to each room.
- [x] Dungeon stone has a proper weathered surface; the green and pink patchwork is gone.
- [x] Options page (O): globe or ring vessels, your ten health and mana colours, orb numbers; red and blue globes
      by default (page seen; changing each choice not yet tried).
- [x] Orb signs redrawn: a red heart on health, a blue drop on mana.
- [x] The rest of your options: every vessel shape, class colours, round map and more (29 December, below).
- [ ] Models are heavy on graphics memory (importing them all with the editor open crashed it): shrink textures.
- [x] `Content/AshenDescent` is set to always cook, and the plugin's own files go along.
