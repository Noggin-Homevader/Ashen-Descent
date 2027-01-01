#include "AshenRaid.h"

// The four raids, word for word from Ashen Descent's War Table.
const TArray<FAshenRaidDef>& FAshenRaidDef::All()
{
	static const TArray<FAshenRaidDef> Raids = {
		{ TEXT("skarn"), TEXT("Skarnhald"), TEXT("the Walking Hill"), TEXT("The Broken Moor"), TEXT("Earth"), TEXT("FFB24A"), TEXT("Hillstone"), TEXT("the hill"), TEXT("lies down"),
			TEXT("I lay down when the world was young. You built on me. You dug in me. Now I am standing up."),
			TEXT("A giant old enough to have been mistaken for a hill. People grazed sheep on its back, buried their kings in its side and raised a watchtower on its shoulder. The lamp in the tower is still lit."), 10,
			{ TEXT("cleave"), TEXT("menhirs"), TEXT("slams"), TEXT("tower"), TEXT("watch"), TEXT("landslide"), TEXT("rings"), TEXT("doom") },
			{ { TEXT("Standing Stones"), TEXT("It hurls menhirs, then howls. Get a stone between you and the howl.") }, { TEXT("The Tower Falls"), TEXT("Share the blow: stand in the marked ring.") },
				{ TEXT("Lamps of the Watch"), TEXT("The tower garrison climbs down. Kill them before they relight the lamp.") }, { TEXT("Landslide"), TEXT("The hill comes at you in waves. Find the gap and run through it.") } }, 4.6f },
		{ TEXT("ash"), TEXT("Ashkaroth"), TEXT("the Sun-Eater"), TEXT("The Red Dunes"), TEXT("Fire"), TEXT("FF7A3A"), TEXT("Sunshard"), TEXT("the dunes"), TEXT("goes dark"),
			TEXT("They built me a temple and fed me lamps. Then candles. Then the noon. I am still hungry."),
			TEXT("The dune people kept a god in the cellar of their sun temple, a small one, and fed it light. It grew. On its last feast day it climbed the stairs and ate the sun out of the sky above the roof. It keeps it in its tail."), 20,
			{ TEXT("cleave"), TEXT("lastlight"), TEXT("slams"), TEXT("burrow"), TEXT("brood"), TEXT("glass"), TEXT("sinking"), TEXT("doom") },
			{ { TEXT("The Last Light"), TEXT("It swallows the day. Stand in the pools of light, and stay in as they shrink.") }, { TEXT("It Goes Under"), TEXT("It dives into the sand and hunts footsteps. Leave the marked ground before it comes up.") },
				{ TEXT("Its Young"), TEXT("Kill the brood before it eats them and heals. They burst: do not stand in it.") }, { TEXT("Sea of Glass"), TEXT("The sand melts in stripes. Step across to the stripe that has just burned.") },
				{ TEXT("Sinking Sands"), TEXT("The ground runs toward it. Pull free, then get well clear.") } }, 4.4f },
		{ TEXT("vhool"), TEXT("Mother Vhool"), TEXT("of the Black Water"), TEXT("The Drowned Mire"), TEXT("Water"), TEXT("8AD06A"), TEXT("Caulpearl"), TEXT("the mire"), TEXT("sinks"),
			TEXT("Hush. You will wake the little ones. Come closer to the light, where I can see how much of you there is."),
			TEXT("The mire folk left her their dead, and then their old, and then whoever lost the draw. She took them all down and nursed them. What she laid afterwards has their hands."), 20,
			{ TEXT("cleave"), TEXT("blacktide"), TEXT("slams"), TEXT("lure"), TEXT("clutch"), TEXT("tongue"), TEXT("doom") },
			{ { TEXT("The Black Tide"), TEXT("The water rises in bands. Find the dry gap and run through it.") }, { TEXT("Come to the Light"), TEXT("Her lamp draws you in. Fight the pull, then get well clear.") },
				{ TEXT("The Clutch"), TEXT("Break the eggs-born before they reach her: she eats them and heals.") }, { TEXT("Her Tongue"), TEXT("It hunts whoever stands still. Keep moving.") } }, 4.1f },
		{ TEXT("hrim"), TEXT("Hrimvald"), TEXT("the Winter Under the Mountain"), TEXT("The Frozen Reach"), TEXT("Ice"), TEXT("8AD8FF"), TEXT("Rimeheart"), TEXT("the reach"), TEXT("goes still"),
			TEXT("You walked a long way on my snow. Everything on it is mine, little fire. Let us see how long you stay warm."),
			TEXT("She slept under the mountain while three kingdoms were founded and two of them fell. Something woke her. She has not said what, and she is not going back to sleep."), 30,
			{ TEXT("cleave"), TEXT("frostbreath"), TEXT("snapbreath"), TEXT("flight"), TEXT("buffet"), TEXT("skybreath"), TEXT("deepfreeze"), TEXT("icefall"), TEXT("doom") },
			{ { TEXT("Frost Breath"), TEXT("She sweeps the snow with it. Run round behind the sweep.") }, { TEXT("Over Her Shoulder"), TEXT("Her neck is long. Her flank is not safe: watch where her head goes, and cross in front of it.") },
				{ TEXT("On the Wing"), TEXT("She leaves the ground, and comes back along the line she has marked.") }, { TEXT("Winter from Above"), TEXT("She rakes the field from the air and leaves it frozen. Do not stand on the ice.") },
				{ TEXT("Wing Buffet"), TEXT("The gale throws you to the rim, where the ice is. Fight your way in.") }, { TEXT("Deep Freeze"), TEXT("Put a spire of ice between you and her, or be part of the field.") } }, 4.3f } };
	return Raids;
}

const FAshenRaidDef* FAshenRaidDef::Of(FName Key)
{
	return All().FindByPredicate([Key](const FAshenRaidDef& Each) { return Key == Each.Key; });
}
