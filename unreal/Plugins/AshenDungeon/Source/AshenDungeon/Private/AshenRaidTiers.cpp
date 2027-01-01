#include "AshenRaid.h"

// The three faces of each raid. The first is Ashen Descent's own; the others are other fights with the same creature:
// another element, a law that holds over the whole field, and moves the first never had.
const TArray<FAshenRaidTier>& FAshenRaidTier::All()
{
	static const TArray<FAshenRaidTier> Tiers = {
		{ TEXT("skarn"), 1, TEXT("the Walking Hill"), TEXT("Earth"), TEXT("FFB24A"), FLinearColor(1.f, 1.f, 1.f), EAshenLaw::None, TEXT(""), TEXT(""), {}, TEXT("The hill as it has always been: slow, patient and very tired of being built on."), {} },
		{ TEXT("skarn"), 2, TEXT("the Kindled Hill"), TEXT("Fire"), TEXT("FF6A2A"), FLinearColor(1.75f, .78f, .5f), EAshenLaw::Embers, TEXT("The ground keeps the fire"), TEXT("Where the hill strikes, the moor goes on burning. Choose where you are struck at."),
			{ TEXT("slams"), TEXT("beam"), TEXT("menhirs"), TEXT("crawl"), TEXT("cleave"), TEXT("tower"), TEXT("seeds"), TEXT("doom") },
			TEXT("Somebody climbed the shoulder and filled the watch lamp with oil. The fire went down the stair, into the barrows, and found the old roots of the hill. It is awake in another way now."),
			{ { TEXT("The Lamp Turns"), TEXT("Beams of the watch lamp sweep the field. Run ahead of them, close in, where they are slowest.") }, { TEXT("Creeping Fire"), TEXT("The ground behind you burns. Draw it round the edge and not across your own path.") }, { TEXT("Fire Seeds"), TEXT("Stamp each one out before it opens.") } } },
		{ TEXT("skarn"), 3, TEXT("the Barrow King"), TEXT("Death"), TEXT("9AFFA8"), FLinearColor(.62f, .95f, .82f), EAshenLaw::Barrow, TEXT("The buried do not stay buried"), TEXT("The dead keep climbing out. Each one still standing makes him stronger."),
			{ TEXT("cleave"), TEXT("doors"), TEXT("kings"), TEXT("slams"), TEXT("mirror"), TEXT("menhirs"), TEXT("seeds"), TEXT("doom") },
			TEXT("There were kings in the hill. They have agreed, at last, about who should wear it."),
			{ { TEXT("Barrow Doors"), TEXT("Everything outside the pale ground dies three times over. Find the open door, and then the next.") }, { TEXT("The Old Guard"), TEXT("Nothing harms the king while his guard stands. Kill them first.") }, { TEXT("Three Kings"), TEXT("Two shades strike with him. Look for the ground all three have missed.") } } },
		{ TEXT("ash"), 1, TEXT("the Sun-Eater"), TEXT("Fire"), TEXT("FF7A3A"), FLinearColor(1.f, 1.f, 1.f), EAshenLaw::None, TEXT(""), TEXT(""), {}, TEXT("The god of the temple cellar, with the noon in its tail."), {} },
		{ TEXT("ash"), 2, TEXT("the Glass Storm"), TEXT("Lightning"), TEXT("FFE95A"), FLinearColor(1.2f, 1.25f, 1.9f), EAshenLaw::Strikes, TEXT("The storm knows where you are"), TEXT("Lightning falls where you stood a moment ago. Never stop for long."),
			{ TEXT("cleave"), TEXT("lanes"), TEXT("burrow"), TEXT("seeds"), TEXT("glass"), TEXT("beam"), TEXT("brood"), TEXT("doom") },
			TEXT("It ate a thunderhead that had wandered over the dunes. The sand about it has been turning to glass ever since, and the glass hums."),
			{ { TEXT("Forked Ground"), TEXT("Lightning runs along lines through where you stand. Step between them.") }, { TEXT("Storm Eggs"), TEXT("Break each before it opens, or take the bolt inside it.") }, { TEXT("Tail of the Storm"), TEXT("Beams turn about it. Run with them.") } } },
		{ TEXT("ash"), 3, TEXT("the Eclipse"), TEXT("Shadow"), TEXT("B07AF0"), FLinearColor(.42f, .3f, .62f), EAshenLaw::Dark, TEXT("There is no more day"), TEXT("Only the drifting pools of light are safe to breathe in. Stay near one, whatever else is happening."),
			{ TEXT("cleave"), TEXT("mirror"), TEXT("crawl"), TEXT("slams"), TEXT("doors"), TEXT("burrow"), TEXT("lanes"), TEXT("doom") },
			TEXT("It has finished the sun. What it has in its tail now is the place where the sun was."),
			{ { TEXT("The Dark"), TEXT("It fills you slowly wherever the light is not. The pools of light move: go with them.") }, { TEXT("Three Shadows"), TEXT("Two of its shadows strike with it.") }, { TEXT("The Hunger"), TEXT("The dark follows your steps. Do not lead it into the light you need.") } } },
		{ TEXT("vhool"), 1, TEXT("of the Black Water"), TEXT("Water"), TEXT("8AD06A"), FLinearColor(1.f, 1.f, 1.f), EAshenLaw::None, TEXT(""), TEXT(""), {}, TEXT("Mother Vhool in her own mire, minding the little ones."), {} },
		{ TEXT("vhool"), 2, TEXT("the Plague Nurse"), TEXT("Nature"), TEXT("B8E04A"), FLinearColor(2.6f, 1.55f, .3f), EAshenLaw::Miasma, TEXT("The air is not for breathing"), TEXT("The miasma fills your lungs. Stand among the lilies to clear them; each patch wilts once it is used."),
			{ TEXT("cleave"), TEXT("seeds"), TEXT("tongue"), TEXT("clutch"), TEXT("crawl"), TEXT("blacktide"), TEXT("doors"), TEXT("doom") },
			TEXT("One of the little ones was sick when it hatched. She has nursed it, and now they are all sick, and so is the water, and the air over the water."),
			{ { TEXT("Miasma"), TEXT("Watch the bar: when your lungs are full you begin to die. Lilies clear it.") }, { TEXT("Spore Pods"), TEXT("Burst each underfoot before it ripens.") }, { TEXT("The Trail"), TEXT("Rot springs up behind you. Keep running, and not in circles.") } } },
		{ TEXT("vhool"), 3, TEXT("the Bride of the Deep"), TEXT("Arcane"), TEXT("7A8CFF"), FLinearColor(.75f, .5f, 3.4f), EAshenLaw::Undertow, TEXT("Everything goes down"), TEXT("The whirlpool in the middle never stops pulling. Do not be careless with your feet."),
			{ TEXT("cleave"), TEXT("lanes"), TEXT("lure"), TEXT("kings"), TEXT("beam"), TEXT("blacktide"), TEXT("tongue"), TEXT("doom") },
			TEXT("Far under the mire there is a sea, and something in it proposed to her. The water has opened to let the wedding party up."),
			{ { TEXT("Undertow"), TEXT("You are always being drawn in, and the middle of the whirlpool drowns.") }, { TEXT("Drowned Sisters"), TEXT("Nothing harms the bride while her sisters live.") }, { TEXT("Lines of the Deep"), TEXT("Arms of the sea break the water in lines through where you stand.") } } },
		{ TEXT("hrim"), 1, TEXT("the Winter Under the Mountain"), TEXT("Ice"), TEXT("8AD8FF"), FLinearColor(1.f, 1.f, 1.f), EAshenLaw::None, TEXT(""), TEXT(""), {}, TEXT("The old dragon, newly woken, on her own snow."), {} },
		{ TEXT("hrim"), 2, TEXT("the Stormwing"), TEXT("Lightning"), TEXT("9AB8FF"), FLinearColor(.95f, .85f, 1.7f), EAshenLaw::Gale, TEXT("The wind takes sides"), TEXT("A gale leans on you, and turns. Watch the snow to see which way."),
			{ TEXT("cleave"), TEXT("flight"), TEXT("lanes"), TEXT("frostbreath"), TEXT("buffet"), TEXT("beam"), TEXT("icefall"), TEXT("doom") },
			TEXT("She remembered that she could fly. The weather came down off the mountain to see it."),
			{ { TEXT("On the Wing"), TEXT("She leaves the ground and comes back along the line she has marked. Get off it, then run in when she lands.") }, { TEXT("Forked Sky"), TEXT("Lightning in lines through where you stand.") }, { TEXT("The Gale"), TEXT("It pushes you all through the fight. Set your back to it before the big moves.") } } },
		{ TEXT("hrim"), 3, TEXT("the Last Winter"), TEXT("Death"), TEXT("C8E0FF"), FLinearColor(1.5f, 1.55f, 1.7f), EAshenLaw::Cold, TEXT("The cold gets in"), TEXT("You freeze slowly wherever there is no fire. The hearths burn low while you warm yourself: share them out."),
			{ TEXT("cleave"), TEXT("doors"), TEXT("deepfreeze"), TEXT("flight"), TEXT("kings"), TEXT("icefall"), TEXT("mirror"), TEXT("doom") },
			TEXT("After this one there is no spring. She told you so quite kindly."),
			{ { TEXT("The Cold"), TEXT("Watch the bar: when it is full you are freezing to death. A hearth thaws you, and burns out in time.") }, { TEXT("White Silence"), TEXT("The whole field freezes but one quarter, three times.") }, { TEXT("The Frozen Court"), TEXT("Nothing harms her while her dead kings stand.") } } } };
	return Tiers;
}

const FAshenRaidTier& FAshenRaidTier::Of(FName Key, int32 Tier)
{
	const FAshenRaidTier* Found = All().FindByPredicate([&](const FAshenRaidTier& Each) { return Key == Each.Key && Each.Tier == FMath::Clamp(Tier, 1, 3); });
	return Found ? *Found : All()[0];
}

const TCHAR* FAshenRaidTier::Rank(int32 Tier)
{
	static const TCHAR* Names[] = { TEXT("Scouting"), TEXT("First Tier"), TEXT("Second Tier"), TEXT("Third Tier") };
	return Names[FMath::Clamp(Tier, 0, 3)];
}
