# Your game's bag and menus: what the Unreal version has to match

Read from the game's code and seen on screen with a new Warrior (Guardian).

## The Folio (the book)
Opened by the Folio button, or C (Character), B (Satchel), K (Skills), L (Contracts), O (Fellowship).
A class-coloured leather cover opens into two pages. Left page: class emblem, class, subclass, level, elements,
the six chapters (each with a count), "Waymarks" (Rune Index, Gallery), gold and floor. Right page: the chapter.

| Chapter | On the page | What Unreal has today |
|---|---|---|
| I Character | Gear slots around the hero: Head, Shoulder, Amulet, Cape, Chest, Hands, two Rings, Legs, Feet, Weapon, Offhand, Magic Bag, Trinket. Then combat numbers, five attributes (Strength, Dexterity, Vitality, Energy, Luck), skill bar | 4 slots (Weapon, Armor, Helm, Ring). Totals for health, mana, damage, armor, crit, speed. No levels or attributes |
| II Satchel | Potion belt (Q, E), 24 spaces, tabs Gear / Materials / Crafting, sort and rarity filters, item icons | A 30-space bag as a text list. No materials, crafting or icons |
| III Skills | Tabs: main element, second element, two attributes, tomes. Skill tree columns with level locks and ranks out of 15 | Five fixed test skills. The game's skill data is already in `DT_Skills`, unused by the screen |
| IV Contracts | Guild quests in hand | Nothing |
| V Bestiary | Monster manual: unknown creatures fill in as they are hunted | Only a total kill count |
| VI Fellowship | Friend code, friends, who is in camp | Nothing; needs online play |

## Item pop-up
Name in rarity colour, type, hand, class, required level, stats, comparison with the worn item (green or red),
enhance level, sell value, durability, weapon speed. Clicking an item gives Equip, Salvage, Discard, Close.

## Shop screens
Keeper's name and a line of speech, gold and bag count, search, sort, category filters, a list with icon,
level and price. "Other stalls" and "Back to camp" along the bottom.

## Settings (cog by the Folio button)
View, graphics, music, sound, fullscreen, auto-attack, aim, move or reset the HUD, all options.

## Also on screen
DPS meter, floor and gold panel, chat box, experience beads, level and experience.

## Suggested build order
1. The book itself, with Character, Satchel (icons, pop-up, equip and discard) and Skills.
2. Shop, stash and hero screens in the same style.
3. Levels, experience and attributes, then the remaining gear slots (with the gear step).
4. Bestiary, then Contracts. Fellowship only if online play is wanted.
