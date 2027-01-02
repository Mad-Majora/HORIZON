#include "HorizonPhotographer.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "EngineUtils.h"
#include "HorizonCountry.h"
#include "HorizonCountryside.h"
#include "HorizonFeast.h"
#include "HorizonMages.h"
#include "HorizonSpell.h"
#include "HorizonTownSubsystem.h"
#include "HorizonKept.h"
#include "HorizonReactor.h"
#include "HorizonSky.h"
#include "HorizonBeasts.h"
#include "HorizonCompany.h"
#include "HorizonHosts.h"
#include "HorizonWork.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"
#include "horizon/justice.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

namespace
{
// Bounced light builds up over many frames, so let each view settle before taking the picture.
constexpr int32 SettleFrames = 24, SaveFrames = 4;

// Some pictures go looking for their subject. Then the offset is how far away and how high to stand.
// For a landmark that is in metres, and the second number is its kind.
enum class EFind : uint8 { Nothing, Street, Indoors, Deer, Aurochs, Sight, Glow, Camp, Peoples, Hall, Wood, Feast, Anvil, Trial, Pets, Flight, Serpent, Blaze, Army, Line, Ladders, Rank, Road, Gate, Wolves, Bear, Crime, Trail, Mage };
struct FView { const TCHAR* Name; float Hour; FVector Offset; float Pitch; float Turn; FHorizonWeather Weather; bool bFire = false; bool bCountry = false; float Yaw = 0.f; EFind Find = EFind::Nothing; float Autumn = 0.f; float Mana = 0.f; int32 Spell = -1; float Moment = 0.f; };
FHorizonWeather Sky(float Cloud, float Wind, float Rain = 0.f, bool bSnow = false)
{
	FHorizonWeather Out;
	Out.Cloud = Cloud;
	Out.Wind = Wind;
	Out.Rain = Rain;
	Out.bSnow = bSnow;
	Out.Temperature = bSnow ? -3.f : 12.f;
	return Out;
}
// Offsets are from the start spot in the street: forward to the tavern door, right, and up, in centimetres.
// Out in the country they are metres east and south of the middle of town, and centimetres above the ground there.
const FView Views[] = {
	{ TEXT("1-town-from-the-hill"), 7.6f, FVector(-250, 150, 4200), -9.f, 0.f, Sky(0.25f, 0.2f), false, true, -28.f },
	{ TEXT("2-street-at-dusk"), 19.2f, FVector(-600, 0, 190), 5.f, 0.f, Sky(0.2f, 0.3f) },
	{ TEXT("3-the-other-way"), 10.f, FVector(-500, 0, 260), 9.f, 180.f, Sky(0.3f, 0.3f) },
	{ TEXT("7-peoples"), 12.3f, FVector(330, 0, 165), -5.f, 0.f, Sky(0.3f, 0.2f), false, false, 0.f, EFind::Peoples },
	{ TEXT("4-autumn-woods"), 9.f, FVector(0, 0, 230), 5.f, 0.f, Sky(0.3f, 0.3f), false, false, 60.f, EFind::Wood, 1.f },
	{ TEXT("6-two-moons"), 20.6f, FVector(-210, -90, 700), 15.f, 0.f, Sky(0.2f, 0.2f), false, true, 25.f },
	{ TEXT("t-no-moons"), 22.5f, FVector(-210, -90, 700), 6.f, 0.f, Sky(0.15f, 0.2f), false, true, 25.f },
	{ TEXT("5-glowgrass"), 21.5f, FVector(0, 0, 190), 2.f, 0.f, Sky(0.15f, 0.2f), false, false, 20.f, EFind::Glow },
	// Kind of place, and kind of hall.
	{ TEXT("9-cave-pool"), 11.f, FVector(2, 26, 165), -9.f, 0.f, Sky(0.2f, 0.2f), false, false, 0.f, EFind::Hall },
	{ TEXT("x-spiders"), 11.f, FVector(2, 26, 165), -12.f, 0.f, Sky(0.2f, 0.2f), false, false, 0.f, EFind::Hall },
	{ TEXT("a-deep-tomb"), 11.f, FVector(1, 22, 165), -9.f, 0.f, Sky(0.2f, 0.2f), false, false, 0.f, EFind::Hall },
	{ TEXT("b-old-street"), 15.5f, FVector(0, 1, 165), -3.f, 0.f, Sky(0.3f, 0.2f), false, false, 0.f, EFind::Hall },
	// People who have come along, underground and above it.
	{ TEXT("D-down-together"), 11.f, FVector(1, 22, 165), -7.f, 0.f, Sky(0.2f, 0.2f), false, false, 0.f, EFind::Hall },
	{ TEXT("B-on-the-way"), 17.2f, FVector(-350, 250, 165), -4.f, 0.f, Sky(0.35f, 0.25f), false, true, 25.f, EFind::Nothing },
	// Magic, a moment after it is cast, and a morning when the Mana has gone Dark.
	{ TEXT("c-mending"), 17.3f, FVector(330, 0, 165), -5.f, 0.f, Sky(0.3f, 0.2f), false, false, 0.f, EFind::Peoples, 0.f, 0.f, 0, 2.7f },
	{ TEXT("d-curse"), 17.3f, FVector(330, 0, 165), -5.f, 0.f, Sky(0.3f, 0.2f), false, false, 0.f, EFind::Peoples, 0.f, 0.f, 4, 1.2f },
	{ TEXT("e-ward"), 21.f, FVector(-350, 250, 400), 2.f, 0.f, Sky(0.2f, 0.2f), false, true, 25.f, EFind::Nothing, 0.f, 0.f, 7, 3.4f },
	{ TEXT("f-dark-mana"), 7.6f, FVector(-250, 150, 4200), -4.f, 0.f, Sky(0.25f, 0.2f), false, true, 8.f, EFind::Nothing, 0.f, -0.9f },
	// Work done by hand, in the middle of a stroke.
	{ TEXT("h-at-the-anvil"), 17.5f, FVector(95, 0, 160), -38.f, 0.f, Sky(0.3f, 0.2f), false, false, 0.f, EFind::Anvil },
	// The next trial, from just inside the door of the hall.
	{ TEXT("i-trial"), 10.3f, FVector(0, 0, 215), -14.f, 0.f, Sky(0.35f, 0.2f), false, false, 0.f, EFind::Trial },
	// Animals that live with people, a gryphon over the town, and a serpent in its river.
	{ TEXT("j-animals"), 9.5f, FVector(-520, -60, 150), -6.f, 0.f, Sky(0.25f, 0.2f), false, false, 0.f, EFind::Pets },
	{ TEXT("0-black-dog"), 20.1f, FVector(470, 0, 150), -4.f, 0.f, Sky(0.1f, 0.2f), false, false, 0.f, EFind::Peoples },
	{ TEXT("k-gryphon"), 7.9f, FVector(-250, 150, 5200), -13.f, 0.f, Sky(0.3f, 0.2f), false, true, -28.f, EFind::Flight },
	{ TEXT("l-serpent"), 8.2f, FVector(1100, 0, 230), 0.f, 0.f, Sky(0.35f, 0.15f), false, false, 0.f, EFind::Serpent },
	// A broken lamp, a burning crate and a spilt jug.
	{ TEXT("m-spilt-oil"), 20.6f, FVector(-560, -40, 165), -14.f, 0.f, Sky(0.2f, 0.2f), false, false, 0.f, EFind::Blaze },
	// A war: an army in camp, two in a field, one at the wall and one on the road, and a gate shut against them. Turn is where the camera stands.
	{ TEXT("n-army-camp"), 17.7f, FVector(-4600, 1500, 900), -11.f, 0.f, Sky(0.3f, 0.25f), false, false, 0.f, EFind::Army },
	{ TEXT("o-battle"), 10.2f, FVector(-900, 3300, 520), -9.f, 0.f, Sky(0.45f, 0.3f), false, false, 0.f, EFind::Line },
	{ TEXT("p-over-the-wall"), 10.2f, FVector(3600, 1300, 420), -3.f, 0.f, Sky(0.5f, 0.3f), false, false, 0.f, EFind::Ladders },
	{ TEXT("z-on-the-wall"), 10.2f, FVector(0, 0, 0), -24.f, 0.f, Sky(0.4f, 0.3f), false, false, 0.f, EFind::Ladders },
	{ TEXT("S-over-the-wall"), 10.2f, FVector(0, 0, 0), -6.f, 0.f, Sky(0.4f, 0.3f), false, false, 0.f, EFind::Ladders },
	{ TEXT("u-in-the-line"), 10.2f, FVector(-330, 250, 168), -4.f, 0.f, Sky(0.4f, 0.3f), false, false, 0.f, EFind::Rank },
	// Horsemen going through the end of the line.
	{ TEXT("A-horses-charge"), 10.2f, FVector(0, 0, 190), -3.f, 0.f, Sky(0.4f, 0.3f), false, false, 0.f, EFind::Line },
	// Something has come out of the long grass.
	{ TEXT("v-wolves"), 16.6f, FVector(0, 0, 168), -9.f, 0.f, Sky(0.35f, 0.3f), false, false, 0.f, EFind::Wolves },
	{ TEXT("w-bear"), 8.4f, FVector(0, 0, 168), -6.f, 0.f, Sky(0.3f, 0.25f), false, false, 0.f, EFind::Bear },
	{ TEXT("y-robbers"), 8.4f, FVector(0, 0, 168), -6.f, 0.f, Sky(0.3f, 0.25f), false, false, 0.f, EFind::Bear },
	{ TEXT("q-army-on-the-road"), 9.f, FVector(1100, 420, 260), -6.f, 0.f, Sky(0.3f, 0.3f), false, false, 0.f, EFind::Road },
	{ TEXT("r-shut-gate"), 16.5f, FVector(1300, 380, 190), 4.f, 0.f, Sky(0.35f, 0.25f), false, false, 0.f, EFind::Gate },
	// The busiest room in town, of an evening.
	{ TEXT("s-indoors"), 18.9f, FVector(360, 0, 185), -12.f, 0.f, Sky(0.3f, 0.2f), false, false, 0.f, EFind::Indoors },
	// The next festival in the square, with dusk coming on.
	{ TEXT("g-festival"), 18.7f, FVector(1250, 0, 430), -11.f, 0.f, Sky(0.25f, 0.2f), false, false, 0.f, EFind::Feast },
	// The room at the top of the Lantern Spire, on a night when it is dark.
	{ TEXT("_top-of-the-spire"), 19.3f, FVector(2.3, 1.1, 2.0), -13.f, 0.f, Sky(0.35f, 0.25f), false, true, 0.f },
	// What somebody left on the floor of a quiet house. Capital letters are not the same as small ones here.
	{ TEXT("C-what-was-left"), 10.5f, FVector(0, 0, 160), -38.f, 0.f, Sky(0.25f, 0.2f), false, false, 0.f, EFind::Crime },
	{ TEXT("T-tracks"), 8.2f, FVector(-250, 0, 165), -24.f, 0.f, Sky(0.3f, 0.25f), false, false, 0.f, EFind::Trail },
	// Somebody of the town, with their hands full of Mana.
	{ TEXT("M-somebody-casting"), 16.8f, FVector(300, 0, 150), -3.f, 0.f, Sky(0.3f, 0.2f), false, false, 0.f, EFind::Mage },
	{ TEXT("8-first-camp"), 19.f, FVector(1900, 0, 420), -8.f, 0.f, Sky(0.2f, 0.25f), false, false, 0.f, EFind::Camp },  // last, because it changes the country
};
}

AHorizonPhotographer::AHorizonPhotographer() { PrimaryActorTick.bCanEverTick = true; }

bool AHorizonPhotographer::Wanted()
{
	FString Unused;
	return FParse::Value(FCommandLine::Get(), TEXT("HorizonPhotos="), Unused);
}

int32 AHorizonPhotographer::Pick(int32 From) const
{
	for (int32 I = From; I < UE_ARRAY_COUNT(Views); ++I) { if (Only.IsEmpty() || Only.Contains(FString::Chr(Views[I].Name[0]), ESearchCase::CaseSensitive)) { return I; } }
	return -1;
}

bool AHorizonPhotographer::SetUpShot()
{
	UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	FVector Feet;
	FRotator Facing;
	if (!Sim || !Player || !Sim->GetStart(Feet, Facing)) { return false; }
	const FView& View = Views[Shot];
	if (Sim->IsInside())
	{
		// Out of whatever old place the last picture was of, and back to town.
		// Nothing that lives there is going to stand in the way.
		for (TActorIterator<AHorizonBeasts> Beasts(GetWorld()); Beasts; ++Beasts) { Beasts->SetPeace(true); Beasts->Forget(); }
		for (int32 Try = 0; Try < 30 && Sim->IsInside(); ++Try)
		{
			if (!Sim->GetThreat().IsEmpty()) { Sim->FaceThreat(Try % 2 ? EHorizonStance::Hide : EHorizonStance::Run); continue; }
			const TArray<FHorizonSheet> Sheets = Sim->GetDoings(-1, -1, Feet);
			for (int32 S = 0; S < Sheets.Num() && Sim->IsInside(); ++S)
			{
				if (const int32 Out = Sheets[S].Labels.Find(TEXT("Go back out the way you came")); Out != INDEX_NONE) { Sim->DoThis(S, Out); break; }
			}
		}
		if (Sim->IsInside()) { UE_LOG(LogTemp, Warning, TEXT("Still in an old place, so the pictures after this one are wrong")); }
		Sim->PlacePlayer(Feet);
	}
	for (TActorIterator<AHorizonCompany> Company(GetWorld()); Company; ++Company) { Company->ClearStage(); }
	if (Sim->GetRegion()->companyOut()) { Sim->PlacePlayer(Feet); }
	const bool bTogether = View.Name[0] == TEXT('D') || View.Name[0] == TEXT('B');
	if (bTogether)
	{
		Sim->SkipToHour(View.Hour);
		Sim->PlacePlayer(Feet);
		hz::Region& Whole = const_cast<hz::Region&>(*Sim->GetRegion());
		const hz::Town& Home = Whole.town(Whole.playerTown());
		const_cast<hz::Household&>(Home.households()[static_cast<size_t>(Home.people()[static_cast<size_t>(Home.player())].household)]).coin += 200.f;
		for (size_t I = 0; I < Home.people().size() && Whole.company().size() < 3; ++I) { Whole.askAlong(static_cast<hz::Id>(I)); }
	}
	if (View.bFire)
	{
		Sim->SkipToHour(View.Hour - 0.05f);
		Sim->Ignite(Feet + Facing.Vector() * 600.0);
	}
	Sim->SkipToHour(View.Hour);
	Sim->ForceWeather(View.Weather);
	Sim->ForceAutumn(View.Autumn);
	Sim->ForceMana(View.Mana);
	// Full moons for every picture, except the one that is about having none.
	for (TActorIterator<AHorizonSky> Above(GetWorld()); Above; ++Above) { Above->ForceStage(View.Name[0] == TEXT('t') ? 0.02f : 0.46f); }
	FVector Subject = FVector::ZeroVector;
	int32 Caster = -1;
	int32 Place = -1;  // where somebody is at work
	if (Player->GetHUD()) { Player->GetHUD()->bShowHUD = false; }
	FVector Where = Feet + FRotationMatrix(Facing).TransformVector(View.Offset);
	if (View.bCountry)
	{
		Where = FVector(16600.0 + View.Offset.X * 100.0, 16600.0 + View.Offset.Y * 100.0, 0);
		Where.Z = FMath::Max(Sim->GetLandHeight(Where), Sim->GetWaterHeight(Where)) + View.Offset.Z;
		for (TActorIterator<AHorizonCountryside> Land(GetWorld()); Land; ++Land) { Land->Settle(Where); }
	}
	FRotator Aim(View.Pitch, View.bCountry ? View.Yaw : Facing.Yaw + View.Turn, 0);
	if (View.Find == EFind::Pets || View.Find == EFind::Blaze)
	{
		// To one side or the other, until no wall is in the way.
		const FVector Ahead = FRotator(0, Aim.Yaw, 0).Vector(), Aside(-Ahead.Y, Ahead.X, 0), Middle = Where;
		for (int32 K = 0; K < 17; ++K)
		{
			const FVector Stand = Middle + Aside * ((K % 2 ? 60.0 : -60.0) * ((K + 1) / 2));
			bool bClear = true;
			for (int32 Side = -2; Side <= 2; ++Side) { FHitResult Hit; bClear = bClear && !GetWorld()->LineTraceSingleByChannel(Hit, Stand + Aside * (Side * 90.0) - Ahead * 50.0, Stand + Aside * (Side * 90.0) + Ahead * 600.0, ECC_Visibility); }
			if (bClear) { Where = Stand; break; }
		}
	}
	if (View.Find == EFind::Street || View.Find == EFind::Indoors || View.Find == EFind::Peoples)
	{
		// Whoever has the most company, seen from wherever nothing is in the way.
		TArray<int32> Ids;
		TArray<FVector> At;
		Sim->GetResidentLocations(Ids, At);
		int32 Most = -1;
		for (int32 I = 0; I < At.Num(); ++I)
		{
			const bool bInside = At[I].Z > -5.0;
			if (bInside != (View.Find == EFind::Indoors) || At[I].Z > 100.0 || At[I].Z < -50.0 || Sim->GetResident(Ids[I]).bAsleep) { continue; }
			int32 Company = 0;
			for (int32 K = 0; K < At.Num(); ++K)
			{
				if (FVector::Dist(At[K], At[I]) > 450.0) { continue; }
				// Humans are the most common, and the least of a surprise.
				Company += View.Find == EFind::Peoples && Sim->GetTown()->people()[static_cast<size_t>(Ids[K])].folk != hz::Folk::Human ? 6 : 1;
			}
			if (Company <= Most) { continue; }
			for (int32 Turn = 0; Turn < 360; Turn += 15)
			{
				const FVector Out = FRotator(0, Turn, 0).Vector(), Stand = At[I] + Out * View.Offset.X + FVector(0, 0, View.Offset.Z);
				FHitResult Hit;
				if (GetWorld()->LineTraceSingleByChannel(Hit, At[I] + FVector(0, 0, 140), Stand + Out * 40.0, ECC_Visibility)) { continue; }
				// Not from inside somebody's house, looking out of the window.
				if (View.Find != EFind::Indoors && GetWorld()->LineTraceSingleByChannel(Hit, Stand, Stand + FVector(0, 0, 3000), ECC_Visibility)) { continue; }
				const FVector Aside(-Out.Y * 45.0, Out.X * 45.0, 0);
				if (GetWorld()->LineTraceSingleByChannel(Hit, At[I] + FVector(0, 0, 90) + Aside, Stand + Aside, ECC_Visibility) || GetWorld()->LineTraceSingleByChannel(Hit, At[I] + FVector(0, 0, 90) - Aside, Stand - Aside, ECC_Visibility)) { continue; }
				Most = Company;
				Where = Stand;
				Subject = At[I];
				Aim.Yaw = Turn + 180.0;
				break;
			}
		}
	}
	else if (View.Find == EFind::Hall)
	{
		// Go into the first old place of that kind, and look along the hall with a torch in hand.
		const hz::Region* Region = Sim->GetRegion();
		for (size_t M = 0; M < Region->history().marks.size() && !Sim->IsInside(); ++M)
		{
			if (static_cast<int32>(Region->history().marks[M].kind) != FMath::RoundToInt32(View.Offset.X)) { continue; }
			const hz::Country::Landmark& L = Sim->GetCountry()->landmarks[M];
			const FVector Spot = FVector(L.x + L.flat * 0.5f, L.y, L.z) * 100.0;
			Sim->PlacePlayer(Spot);
			for (int32 K = 0; K < 6 && !Sim->GetThreat().IsEmpty(); ++K) { Sim->FaceThreat(EHorizonStance::Run); }
			const TArray<FHorizonSheet> Sheets = Sim->GetDoings(-1, -1, Spot);
			for (int32 S = 0; S < Sheets.Num() && !Sim->IsInside(); ++S)
			{
				const int32 In = Sheets[S].Labels.IndexOfByPredicate([](const FString& Label) { return Label.StartsWith(TEXT("Go inside")); });
				if (In != INDEX_NONE) { Sim->DoThis(S, In); break; }
			}
		}
		if (Sim->IsInside())
		{
			const std::vector<hz::Hall>& Halls = Region->depths().delves[static_cast<size_t>(Region->depths().inside)].halls;
			for (size_t H = 0; H < Halls.size(); ++H)
			{
				FVector Middle;
				FVector2D Size;
				if (static_cast<int32>(Halls[H].kind) != FMath::RoundToInt32(View.Offset.Y) || !Sim->GetHall(static_cast<int32>(H), Middle, Size)) { continue; }
				const bool bLong = Size.X >= Size.Y;
				Where = Middle + FVector(bLong ? Size.X * -0.42 : Size.X * 0.12, bLong ? Size.Y * 0.12 : Size.Y * -0.42, View.Offset.Z);
				Aim.Yaw = bLong ? -6.0 : 84.0;
				if (View.Name[0] == TEXT('x'))
				{
					// And something has noticed.
					hz::Depths& Dark = const_cast<hz::Depths&>(Region->depths());
					hz::Delve& Den = Dark.delves[static_cast<size_t>(Dark.inside)];
					if (Den.haunts.empty()) { Den.haunts.push_back({}); }
					hz::Haunt& Who = Den.haunts[0];
					Who.kind = hz::HauntKind::Spiders;
					Who.count = 3;
					Who.hall = Dark.at = static_cast<int16_t>(H);
					Who.gone = false;
					Dark.haunt = 0;
				}
				break;
			}
		}
	}
	else if (View.Find == EFind::Anvil)
	{
		// Wherever there is room to stand in front of it, looking into the shop.
		const hz::Town* Town = Sim->GetTown();
		double Most = 0.0;
		for (const hz::Business& B : Town->businesses())
		{
			if (B.kind != hz::BizKind::Smithy || B.place < 0) { continue; }
			for (const hz::Furn& F : Town->places()[static_cast<size_t>(B.place)].furniture)
			{
				if (F.kind != hz::FurnKind::Anvil) { continue; }
				const FVector On = Sim->GetTownOrigin(Sim->GetTownIndex()) + FVector(F.x + F.w / 2, F.y + F.h / 2, 0.8f) * 100.0;
				for (int32 Turn = 0; Turn < 360; Turn += 15)
				{
					const FVector Out = FRotator(0, Turn, 0).Vector(), Stand = On - Out * View.Offset.X + FVector(0, 0, View.Offset.Z - 80.0);
					FHitResult Hit;
					if (GetWorld()->LineTraceSingleByChannel(Hit, Stand, On + FVector(0, 0, 12), ECC_Visibility) || GetWorld()->LineTraceSingleByChannel(Hit, Stand, Stand - Out * 30.0, ECC_Visibility)) { continue; }
					const double Deep = GetWorld()->LineTraceSingleByChannel(Hit, Stand, Stand + Out * 900.0, ECC_Visibility) ? Hit.Distance : 900.0;
					if (Deep > Most) { Most = Deep; Where = Stand; Aim.Yaw = Turn; Subject = On; }
				}
			}
			if (Most > 0.0) { Sim->PlacePlayer(Where - FVector(0, 0, View.Offset.Z)); Place = B.place; break; }
		}
	}
	else if (View.Find == EFind::Mage)
	{
		// Whoever stands out of doors, with room in front of them for a camera.
		for (const FHorizonStanding& P : Sim->GetStanding())
		{
			FHitResult Hit;
			const FVector Chest = P.Location + FVector(0, 0, 130);
			if (P.bWalking || !AHorizonMages::IsGrown(*Sim, P.Id) || GetWorld()->LineTraceSingleByChannel(Hit, Chest, Chest + FVector(0, 0, 1500), ECC_Visibility)) { continue; }
			for (int32 Turn = 0; Turn < 360 && Caster < 0; Turn += 45)
			{
				const FVector At = P.Location + FRotator(0, Turn, 0).Vector() * View.Offset.X + FVector(0, 0, View.Offset.Z);
				if (GetWorld()->LineTraceSingleByChannel(Hit, Chest, At, ECC_Visibility) || GetWorld()->LineTraceSingleByChannel(Hit, At, At + FVector(0, 0, 1500), ECC_Visibility)) { continue; }
				// Nor anybody else in the way.
				bool bHidden = false;
				for (const FHorizonStanding& Other : Sim->GetStanding()) { bHidden |= Other.Id != P.Id && FMath::PointDistToSegment(FVector(Other.Location.X, Other.Location.Y, 0), FVector(At.X, At.Y, 0), FVector(P.Location.X, P.Location.Y, 0)) < 75.0; }
				if (bHidden) { continue; }
				Caster = P.Id;
				Where = At;
				Aim.Yaw = (P.Location - At).Rotation().Yaw;
			}
			if (Caster >= 0) { break; }
		}
	}
	else if (View.Find == EFind::Trail)
	{
		for (const hz::Band& B : Sim->GetRegion()->wilds().bands)
		{
			const FVector Spot = Sim->GetBandSpot(B.id), From = Spot + FVector(12000, 4000, 0);
			if (B.kind != hz::Beast::Deer || Sim->GetDistanceToTown(Spot) < 15000.f || Sim->GetDistanceToTown(From) < 3000.f) { continue; }
			Sim->PlacePlayer(From);
			Sim->Track(B.id);
			FVector On;
			if (!Sim->GetTrailAhead(On) || Sim->GetWaterHeight(On) > Sim->GetLandHeight(On)) { continue; }
			Aim.Yaw = (Spot - On).Rotation().Yaw;
			Where = On + FRotator(0, Aim.Yaw, 0).Vector() * View.Offset.X;
			Where.Z = Sim->GetLandHeight(Where) + View.Offset.Z;
			for (TActorIterator<AHorizonCountryside> Land(GetWorld()); Land; ++Land) { Land->Settle(Where); }
			break;
		}
	}
	else if (View.Find == EFind::Crime)
	{
		for (const hz::Place& Pl : Sim->GetTown()->places())
		{
			if (Pl.kind != hz::PlaceKind::House || !Pl.usable() || Pl.occupants.size() > 1) { continue; }
			const hz::Door* In = nullptr;
			for (const hz::Door& Door : Pl.doors) { if (Door.b == hz::None && !In) { In = &Door; } }
			if (!In) { continue; }
			hz::Case Theft;
			Theft.id = 90001;
			Theft.town = static_cast<int16_t>(Sim->GetTownIndex());
			Theft.place = Pl.id;
			Theft.culprit = Pl.id == 0 ? 1 : 0;
			Theft.when = static_cast<hz::Minute>(Sim->GetMinutes());
			Theft.opened = static_cast<int32_t>(Theft.when / hz::kDay);
			Theft.clues = { { hz::ClueKind::Tread, 2 }, { hz::ClueKind::Habit, 0 }, { hz::ClueKind::Habit, 5 }, { hz::ClueKind::Trade, 2 } };
			const_cast<hz::Justice&>(Sim->GetRegion()->justice()).list.push_back(Theft);
			FVector Middle = FVector::ZeroVector;
			int32 Count = 0;
			for (const FHorizonLeft& L : Sim->GetLeft()) { if (L.Case == Theft.id) { Middle += L.At; ++Count; } }
			if (Count == 0) { break; }
			Where = Sim->GetTownOrigin(Sim->GetTownIndex()) + FVector(In->x, In->y, 0) * 100.0;
			Sim->PlacePlayer(Where + (Middle / Count - Where).GetSafeNormal2D() * 60.0);
			Where.Z += View.Offset.Z;
			Aim = (Middle / Count - Where).Rotation();
			break;
		}
	}
	else if (View.Find == EFind::Trial)
	{
		for (int32 Day = 0; Day < 60 && Sim->GetCourt() < 0; ++Day) { Sim->SkipToHour(View.Hour); }
		if (const int32 Court = Sim->GetCourt(); Court >= 0)
		{
			const hz::Place& Hall = Sim->GetTown()->places()[static_cast<size_t>(Court)];
			for (const hz::Door& Door : Hall.doors)
			{
				if (Door.b != hz::None) { continue; }
				const FVector In = Hall.facing == 0 ? FVector(0, -1, 0) : Hall.facing == 1 ? FVector(1, 0, 0) : Hall.facing == 2 ? FVector(0, 1, 0) : FVector(-1, 0, 0);
				const FVector Aside(-In.Y, In.X, 0), Step = Sim->GetTownOrigin(Sim->GetTownIndex()) + FVector(Door.x, Door.y, 0) * 100.0;
				Sim->PlacePlayer(Step + In * 100.0);
				// From the side of the door, looking across to the judge.
				Where = Step + In * 45.0 + Aside * 430.0 + FVector(0, 0, View.Offset.Z);
				Aim.Yaw = (Step + In * 430.0 - Aside * 60.0 - Where).Rotation().Yaw;
				break;
			}
		}
		Sim->ForceWeather(View.Weather);
	}
	else if (View.Find == EFind::Feast)
	{
		hz::feast::Ground Square;
		for (int32 Try = 0; Try < 3 && !Sim->GetFeast(Square); ++Try)
		{
			Sim->SkipToHour(6.f);
			Sim->SkipDays(FMath::Max(Sim->GetDaysToFestival(), Try > 0 ? 1 : 0));
		}
		Sim->SkipToHour(View.Hour);
		Sim->ForceWeather(View.Weather);
		const FVector Middle = Sim->GetTownOrigin(Sim->GetTownIndex()) + FVector(Square.x, Square.y, 0) * 100.0;
		// Along the square, from between the tables.
		Where = Middle + FVector(-View.Offset.X, View.Offset.X * 0.18, View.Offset.Z);
		Aim.Yaw = -10.0;
	}
	else if (View.Find == EFind::Camp)
	{
		// It costs money, which a traveller has little of.
		const hz::Town& Home = Sim->GetRegion()->town(Sim->GetRegion()->playerTown());
		const_cast<hz::Household&>(Home.households()[static_cast<size_t>(Home.people()[static_cast<size_t>(Home.player())].household)]).coin += 500.f;
		// Start a settlement at the first spot that will do, and come back when a few people have followed.
		const int32 New = Sim->GetTownCount();
		for (int32 I = 0; I < 400 && Sim->GetTownCount() == New; ++I)
		{
			const FVector Spot = Sim->KeepInside(FRotator(0, I * 137.5, 0).Vector() * (60000.0 + I * 500.0));
			if (Sim->GetDistanceToTown(Spot) < 2000.f) { continue; }
			Sim->PlacePlayer(Spot);
			const TArray<FHorizonSheet> Sheets = Sim->GetDoings(-1, -1, Spot);
			const int32 Start = Sheets.IndexOfByPredicate([](const FHorizonSheet& S) { return S.Title.StartsWith(TEXT("Start a settlement")); });
			if (Start != INDEX_NONE) { Sim->DoThis(Start, 0); }
		}
		if (Sim->GetTownCount() > New)
		{
			Sim->SkipDays(11);
			Sim->SkipToHour(View.Hour);
			Sim->ForceWeather(View.Weather);
			for (const hz::Place& Pl : Sim->GetTown(New)->places())
			{
				if (Pl.kind != hz::PlaceKind::Square) { continue; }
				const FVector Fire = Sim->GetTownOrigin(New) + FVector((Pl.tx + Pl.tw / 2.0) * hz::kTile, (Pl.ty + Pl.th / 2.0) * hz::kTile, 0) * 100.0;
				Sim->PlacePlayer(Fire);  // so that the people there are drawn
				Aim.Yaw = 215.0;
				Where = Fire - FRotator(0, Aim.Yaw, 0).Vector() * View.Offset.X + FVector(0, 0, View.Offset.Z);
				break;
			}
			for (TActorIterator<AHorizonCountryside> Land(GetWorld()); Land; ++Land) { Land->Settle(Where); }
		}
	}
	else if (View.Find == EFind::Glow)
	{
		// The widest shining meadow within reach of town.
		float Most = -1.f;
		for (int32 I = 0; I < 900; ++I)
		{
			const FVector Spot = FVector(Feet.X, Feet.Y, 0) + FRotator(0, I * 137.5, 0).Vector() * 10000.0 * FMath::Sqrt(double(I));
			float Shine = 0.f;
			for (int32 K = 1; K < 9; ++K) { for (int32 Side = -1; Side <= 1; ++Side) { Shine += Sim->GetMeadowGlow(Spot + FRotator(0, View.Yaw + Side * 25, 0).Vector() * K * 350.0) / K; } }
			if (Shine > Most) { Most = Shine; Where = Spot; }
		}
		Where.Z = Sim->GetLandHeight(Where) + View.Offset.Z;
		Aim.Yaw = View.Yaw;
		for (TActorIterator<AHorizonCountryside> Land(GetWorld()); Land; ++Land) { Land->Settle(Where); }
	}
	else if (View.Find == EFind::Wood)
	{
		// The edge of the thickest wood: open where you stand, and trees all across the view.
		float Most = -1e9f;
		for (int32 I = 60; I < 1500; ++I)
		{
			const FVector Spot = FVector(Feet.X, Feet.Y, 0) + FRotator(0, I * 137.5, 0).Vector() * 6000.0 * FMath::Sqrt(double(I));
			float Trees = -12.f * Sim->GetTreeChance(Spot);
			for (int32 K = 1; K < 6; ++K) { for (int32 Side = -1; Side <= 1; ++Side) { Trees += Sim->GetTreeChance(Spot + FRotator(0, View.Yaw + Side * 30, 0).Vector() * (600.0 + K * 900.0)); } }
			if (Trees > Most && Sim->GetLandHeight(Spot) > Sim->GetWaterHeight(Spot) + 50.f) { Most = Trees; Where = Spot; }
		}
		Where.Z = Sim->GetLandHeight(Where) + View.Offset.Z;
		Aim.Yaw = View.Yaw;
		for (TActorIterator<AHorizonCountryside> Land(GetWorld()); Land; ++Land) { Land->Settle(Where); }
	}
	else if (View.Find == EFind::Sight)
	{
		const hz::Country::Landmark* Best = nullptr;
		double Least = 1e12;
		for (const hz::Country::Landmark& L : Sim->GetCountry()->landmarks)
		{
			const double Away = FVector2D::Distance(FVector2D(L.x, L.y) * 100.0, FVector2D(Feet));
			if (L.kind == FMath::RoundToInt32(View.Offset.Y) && Away < Least) { Least = Away; Best = &L; }
		}
		if (Best)
		{
			// Somewhere a little higher than its foot, with the sun not behind it.
			const FVector Foot = FVector(Best->x, Best->y, Best->z) * 100.0;
			double Good = -1e12;
			for (int32 Turn = 0; Turn < 360; Turn += 15)
			{
				FVector Stand = Foot + FRotator(0, Turn, 0).Vector() * View.Offset.X * 100.0;
				Stand.Z = Sim->GetLandHeight(Stand) + View.Offset.Z;
				double Score = 0.0;
				const double Side = FMath::Cos(FMath::DegreesToRadians(Turn - (View.Hour < 12.f ? 40.0 : 140.0))) * 500.0, Front = View.Offset.Y == 8.0 ? FMath::Cos(FMath::DegreesToRadians(Turn) - Best->turn) * 3000.0 : 0.0;
				Score = FMath::Min(Stand.Z - Foot.Z, 900.0) + Side + Front;
				// Not from behind a wood.
				double Hidden = 0.0;
				for (int32 Step = 0; Step < 12; ++Step) { Hidden += Sim->GetTreeChance(FMath::Lerp(Stand, Foot, Step / 14.0)); }
				Score -= Hidden * 1200.0;
				if (Score > Good) { Good = Score; Where = Stand; Aim.Yaw = Turn + 180.0; }
			}
			for (TActorIterator<AHorizonCountryside> Land(GetWorld()); Land; ++Land) { Land->Settle(Where); }
		}
	}
	else if (View.Find == EFind::Deer || View.Find == EFind::Aurochs || View.Find == EFind::Serpent ? Sim->FindBeasts(View.Find == EFind::Deer ? 1 : View.Find == EFind::Serpent ? 11 : 4, Feet, Where) : false)
	{
		const FVector Beast = Where;
		// From a side where no house is in the way, nor over the camera.
		for (int32 Turn = 0; Turn < 360; Turn += 30)
		{
			Where = Beast + FRotator(0, 143 + Turn, 0).Vector() * View.Offset.X;
			const FVector Eye(Where.X, Where.Y, FMath::Max(Sim->GetLandHeight(Where), Sim->GetWaterHeight(Where)) + View.Offset.Z);
			FHitResult Hit;
			if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Beast + FVector(0, 0, 150), ECC_Visibility) && !GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + FVector(0, 0, 2000), ECC_Visibility)) { break; }
		}
		Where.Z = FMath::Max(Sim->GetLandHeight(Where), Sim->GetWaterHeight(Where)) + View.Offset.Z;
		Aim = (Beast + FVector(0, 0, 80) - Where).Rotation();
		for (TActorIterator<AHorizonCountryside> Land(GetWorld()); Land; ++Land) { Land->Settle(Where); }
	}
	for (TActorIterator<AHorizonHosts> Hosts(GetWorld()); Hosts; ++Hosts)
	{
		Hosts->StopPretending();
		FApp::SetUseFixedTimeStep(false);
		if (View.Find < EFind::Army || View.Find > EFind::Gate) { continue; }
		const int32 Town = Sim->GetHomeIndex();
		hz::Campaign War;
		War.holds.resize(static_cast<size_t>(Sim->GetTownCount()));
		for (int32 Side = 0; Side < 2; ++Side)
		{
			hz::Host Host;
			Host.side = static_cast<int8_t>(Side);
			Host.men = Side ? 190.f : 230.f;
			Host.guns = 2;
			Host.at = static_cast<int16_t>(Town);
			if (Side == 0 || View.Find == EFind::Line || View.Find == EFind::Rank) { War.hosts.push_back(Host); }
		}
		hz::Hold& Hold = War.holds[static_cast<size_t>(Town)];
		float Turn = 0.f;
		const FVector Field = Hosts->GetField(Town, Turn);
		auto Look = [&](const FVector& At, double Yaw)
		{
			Where = At + FRotator(0, Yaw, 0).RotateVector(FVector(View.Offset.X, View.Offset.Y, 0));
			Where.Z = FMath::Max<double>(Sim->GetLandHeight(Where), At.Z - 200.0) + View.Offset.Z;
			Aim.Yaw = (At - Where).Rotation().Yaw;
		};
		float Minute = 0.f;
		// Nobody gallops in a still moment, so for that picture time goes by as it would in play.
		const bool bCharge = View.Name[0] == TEXT('A');
		FApp::SetUseFixedTimeStep(bCharge);
		if (bCharge) { FApp::SetFixedDeltaTime(1.0 / 30.0); }
		if (View.Find == EFind::Army) { War.hosts[0].doing = hz::March::Siege; Look(Hosts->GetCamp(Town, 0), (Sim->GetTownOrigin(Town) + FVector(26800, 26800, 0) - Hosts->GetCamp(Town, 0)).Rotation().Yaw); }
		if (View.Find == EFind::Line || View.Find == EFind::Rank || View.Find == EFind::Ladders)
		{
			hz::Clash Clash;
			Clash.town = static_cast<int16_t>(Town);
			Clash.storm = View.Find == EFind::Ladders;
			Clash.at = static_cast<hz::Minute>(Sim->GetMinutes());
			War.clashes.push_back(Clash);
			Minute = Clash.storm ? 17.f : 14.f;
			Look(Field, Turn);
			if (View.Name[0] == TEXT('z')) { War.part = static_cast<int8_t>(hz::WarDeed::Line); War.partSide = static_cast<int8_t>(1 - Clash.side); Minute = 15.f; }
			if (View.Name[0] == TEXT('S')) { War.sworn = War.partSide = Clash.side; War.part = static_cast<int8_t>(hz::WarDeed::Line); Minute = 11.f; }
			if (bCharge)
			{
				Minute = 8.68f - static_cast<float>(SettleFrames / 30.0 * Sim->MinutesPerSecond);
				const FRotator Across(0, Turn, 0);
				Where = Field + Across.RotateVector(FVector(-1500, 1950, 0));
				Where.Z = Sim->GetLandHeight(Where) + View.Offset.Z;
				Aim.Yaw = (Field + Across.RotateVector(FVector(-300, 2500, 0)) - Where).Rotation().Yaw;
			}
			if (View.Find == EFind::Rank) { War.sworn = War.partSide = 0; War.part = static_cast<int8_t>(hz::WarDeed::Line); Minute = 9.f; }
		}
		if (View.Find == EFind::Road)
		{
			hz::Host& Host = War.hosts[0];
			Host.doing = hz::March::Road;
			Host.to = static_cast<int16_t>(Town == 0 ? 1 : 0);
			Host.departT = static_cast<hz::Minute>(Sim->GetMinutes()) - 120;
			Host.arriveT = Host.departT + 400;
			const FVector Head = Hosts->GetHead(Host, Sim->GetMinutes() - 14.0);
			Look(Head, (Hosts->GetHead(Host, Sim->GetMinutes()) - Head).Rotation().Yaw);
		}
		if (View.Find == EFind::Gate) { Hold.shut = true; Hold.banner = 1; War.hosts[0].doing = hz::March::Siege; }
		Hosts->Pretend(War, Minute);
		Hosts->Tick(0.01f);
		if (View.Find == EFind::Gate && Hosts->GetGateCount() > 0) { FVector At, Out; Hosts->GetGate(0, At, Out); Look(At + FVector(0, 0, 200), Out.Rotation().Yaw); }
		if (FVector Post, Base, Out; View.Name[0] == TEXT('z') && Hosts->GetPost(Post) && Hosts->GetLadder(Base, Out))
		{
			// Beside the head of a ladder, looking down it.
			Where = Post + FVector(-Out.Y, Out.X, 0) * 260.0 + FVector(0, 0, 165);
			Aim.Yaw = (Post + Out * 420.0 - Where).Rotation().Yaw;
		}
		else if (View.Name[0] == TEXT('S') && Hosts->GetPost(Post) && Hosts->GetLadder(Base, Out))
		{
			// Just over the edge, looking along the wall at whoever holds it.
			Where = Post - FVector(-Out.Y, Out.X, 0) * 170.0 + FVector(0, 0, 175);
			Aim.Yaw = FVector(-Out.Y, Out.X, 0).Rotation().Yaw - 4.f;
		}
		else if (View.Find == EFind::Ladders) { FVector At, Turned; if (Hosts->GetLadder(At, Turned)) { Look(At, Turned.Rotation().Yaw); } }
		for (TActorIterator<AHorizonCountryside> Land(GetWorld()); Land; ++Land) { Land->Settle(Where); }
	}
	for (TActorIterator<AHorizonBeasts> Beasts(GetWorld()); Beasts; ++Beasts)
	{
		Beasts->SetPeace(true);
		Beasts->Forget();
		if (View.Name[0] == TEXT('x')) { Beasts->SetPeace(false); }
		if (View.Find != EFind::Wolves && View.Find != EFind::Bear) { continue; }
		float Turn = 0.f;
		for (TActorIterator<AHorizonHosts> Hosts(GetWorld()); Hosts; ++Hosts) { Where = Hosts->GetField(Sim->GetHomeIndex(), Turn); }
		Aim.Yaw = Turn;
		const FVector On = Where + Aim.Vector().GetSafeNormal2D() * (View.Find == EFind::Bear ? 420.0 : 620.0);
		Where.Z = Sim->GetLandHeight(Where) + View.Offset.Z;
		for (TActorIterator<AHorizonCountryside> Land(GetWorld()); Land; ++Land) { Land->Settle(Where); }
		hz::Craft& Made = const_cast<hz::Craft&>(Sim->GetRegion()->craft());
		hz::Thing Sword;
		Sword.id = 999999;
		Sword.form = hz::Form::Sword;
		Sword.parts.push_back({ hz::Stuff::IronOre, 1.f });
		Made.things.push_back(Sword);
		Made.wield = Sword.id;
		if (View.Name[0] == TEXT('y')) { Beasts->Stage(hz::fray::kToughs, 3, On, 130.f); }
		else { Beasts->Stage(static_cast<int32>(View.Find == EFind::Bear ? hz::Beast::Bear : hz::Beast::Wolf), View.Find == EFind::Bear ? 1 : 5, On); }
	}
	if (FTransform Spire; View.Name[0] == TEXT('_') && Sim->GetSpire(Spire))
	{
		const_cast<hz::Vigil&>(Sim->GetRegion()->vigil()).stage = hz::SpireStage::Dark;
		Where = Spire.TransformPosition(FVector(View.Offset.X, View.Offset.Y, 64.3 + View.Offset.Z));
		Aim.Yaw = Spire.TransformVectorNoScale(FVector(-4.6, -1.7, 0)).Rotation().Yaw;
		for (TActorIterator<AHorizonCountryside> Land(GetWorld()); Land; ++Land) { Land->Settle(Where); }
	}
	ACameraActor* Camera = GetWorld()->SpawnActor<ACameraActor>(Where, Aim);
	if (!Camera) { return false; }
	Camera->GetCameraComponent()->SetFieldOfView(80.f);
	Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
	// The eye would need seconds to get used to a new hour, and each frame here is slow.
	FPostProcessSettings& Eye = Camera->GetCameraComponent()->PostProcessSettings;
	Eye.bOverride_AutoExposureSpeedUp = Eye.bOverride_AutoExposureSpeedDown = true;
	Eye.AutoExposureSpeedUp = Eye.AutoExposureSpeedDown = 20.f;
	if (View.Find == EFind::Hall)
	{
		UPointLightComponent* Torch = NewObject<UPointLightComponent>(Camera);
		Torch->SetupAttachment(Camera->GetCameraComponent());
		Torch->SetRelativeLocation(FVector(35.f, 30.f, -35.f));
		Torch->SetIntensityUnits(ELightUnits::Lumens);
		Torch->SetIntensity(1100.f);
		Torch->SetLightColor(FLinearColor(1.f, 0.6f, 0.3f));
		Torch->RegisterComponent();
	}
	Player->SetViewTarget(Camera);
	if (View.Find == EFind::Blaze)
	{
		const FRotationMatrix Turned(FRotator(0, Aim.Yaw, 0));
		for (TActorIterator<AHorizonReact> React(GetWorld()); React; ++React)
		{
			React->Spill(Where + Turned.TransformVector(FVector(360, -50, -100)), hz::react::Fill::Oil, 3.f, true);
			React->Spill(Where + Turned.TransformVector(FVector(300, 130, -100)), hz::react::Fill::Water, 4.f);
		}
	}
	for (TActorIterator<AHorizonKept> Kept(GetWorld()); Kept; ++Kept)
	{
		Kept->ClearStage();
		const FRotator Turned(0, Aim.Yaw, 0);
		auto Put = [&](int32 Shape, int32 Coat, double Ahead, double Right, double Turn, float Graze, bool bSaddle) { Kept->Stage(Shape, Coat, FTransform(FRotator(0, Aim.Yaw + Turn, 0), Where + Turned.RotateVector(FVector(Ahead, Right, -View.Offset.Z))), Graze, bSaddle); };
		if (View.Find == EFind::Pets)
		{
			Put(hz::figure::kHorse, 0, 420, 130, 205, 0.f, true);
			Put(hz::figure::kHorse, 1, 560, -60, 60, 1.f, false);
			Put(hz::figure::kDog, 1, 240, 20, 150, 0.f, false);
			Put(hz::figure::kDog, 2, 300, -130, 60, 0.f, false);
			Put(hz::figure::kCat, 0, 190, 90, 230, 0.f, false);
			Put(hz::figure::kFalcon, 0, 130, -45, 140, 0.f, false);
		}
		if (View.Name[0] == TEXT('0') && !Subject.IsZero()) { Kept->Stage(hz::figure::kDog, -1, FTransform(FRotator(0, Aim.Yaw + 168.0, 0), Subject + Aim.RotateVector(FVector(270, 75, 0)) * FVector(1, 1, 0)), 0.f, false); }
		if (View.Find == EFind::Flight) { Kept->Stage(static_cast<int32>(hz::Beast::Gryphon), 2, FTransform(FRotator(4, Aim.Yaw + 24.0, -14), Where + Turned.RotateVector(FVector(620, 60, -190))), 0.f, false, true); }
	}
	for (TActorIterator<AHorizonMages> Mages(GetWorld()); Mages; ++Mages)
	{
		Mages->ClearStage();
		if (Caster >= 0) { Mages->Stage(Caster, static_cast<int32>(hz::School::Grow), 1.05f); }
	}
	for (TActorIterator<AHorizonSpell> Magic(GetWorld()); Magic; ++Magic)
	{
		if (!Magic->IsMine()) { continue; }
		FHorizonSpell Spell{ 0, View.Spell, View.Spell, true, {} };
		if (!Subject.IsZero()) { Spell.On = Subject; }
		const FVector Ahead = FRotator(0, Aim.Yaw, 0).Vector();
		// Out of doors it is seen from a little way off.
		const FVector Stand = View.bCountry ? Where + Ahead * 1100.0 : Where - FVector(0, 0, View.Offset.Z);
		if (View.Spell >= 0) { Magic->Show(Spell, View.bCountry ? FVector(Stand.X, Stand.Y, Sim->GetLandHeight(Stand)) : Stand, Aim.Yaw, View.Moment); }
		else { Magic->Stop(); }
	}
	if (bTogether)
	{
		FVector At = Where + FRotator(0, Aim.Yaw, 0).Vector() * 190.0;
		At.Z = View.bCountry ? Sim->GetLandHeight(At) : Where.Z - View.Offset.Z;
		if (View.bCountry) { Sim->PlacePlayer(At); }
		for (TActorIterator<AHorizonCompany> Company(GetWorld()); Company; ++Company) { Company->Stage(At, static_cast<float>(Aim.Yaw) + 180.f); }
		UE_LOG(LogTemp, Display, TEXT("Together: %d"), static_cast<int32>(Sim->GetRegion()->company().size()));
	}
	for (TActorIterator<AHorizonWork> Work(GetWorld()); Work; ++Work) { Work->Stage(Place, static_cast<int32>(hz::BizKind::Smithy), 2, Where, Aim); }
	return true;
}

void AHorizonPhotographer::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (Shot < 0)
	{
		FParse::Value(FCommandLine::Get(), TEXT("HorizonPhotos="), Folder);
		FParse::Value(FCommandLine::Get(), TEXT("HorizonShots="), Only);
		Shot = Pick(0);
		if (Shot < 0 || !SetUpShot()) { FPlatformMisc::RequestExit(false); }
		return;
	}
	++Frames;
	if (Frames == 1 || Frames == 7)
	{
		// Light is normally worked out a little at a time. Here a night can follow a day at once, and must not keep its glow.
		// Working it all out is slow, so only at first.
		static TMap<FString, int32> Usual;
		for (const TPair<const TCHAR*, int32>& Set : { TPair<const TCHAR*, int32>(TEXT("r.SkyLight.RealTimeReflectionCapture.TimeSlice"), 0), TPair<const TCHAR*, int32>(TEXT("r.LumenScene.DirectLighting.UpdateFactor"), 1), TPair<const TCHAR*, int32>(TEXT("r.LumenScene.Radiosity.UpdateFactor"), 1) })
		{
			if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Set.Key))
			{
				if (!Usual.Contains(Set.Key)) { Usual.Add(Set.Key, Var->GetInt()); }
				Var->Set(Frames == 1 ? Set.Value : Usual[Set.Key]);
			}
			else { UE_LOG(LogTemp, Display, TEXT("There is no setting called %s"), Set.Key); }
		}
	}
	// The mist and the light in the air remember what they were. After a leap from day to night they have to forget it.
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Player && Player->PlayerCameraManager && (Frames < 3 || Frames == 13 || Frames == 14)) { Player->PlayerCameraManager->SetGameCameraCutThisFrame(); }
#if WITH_EDITOR
	if (GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
	{
		// Pictures taken before this is done would show grey stand-in materials.
		GShaderCompilingManager->FinishAllCompilation();
		Frames = 0;
	}
#endif
	if (Frames % 10 == 0) { UE_LOG(LogTemp, Display, TEXT("Picture %d, frame %d"), Shot + 1, Frames); }
	if (Frames == SettleFrames && Player)
	{
		// What shines near the camera, for when a picture comes out in a strange colour.
		FVector From;
		FRotator Unused;
		Player->GetPlayerViewPoint(From, Unused);
		for (TObjectIterator<UPointLightComponent> Lamp; Lamp; ++Lamp)
		{
			if (Lamp->GetWorld() != GetWorld() || !Lamp->IsVisible() || FVector::Dist(Lamp->GetComponentLocation(), From) > Lamp->AttenuationRadius + 1000.f) { continue; }
			UE_LOG(LogTemp, Display, TEXT("Shining: %s of %s, %.0f at %.0f cm, reaching %.0f"), *Lamp->GetName(), *GetNameSafe(Lamp->GetOwner()), Lamp->Intensity, FVector::Dist(Lamp->GetComponentLocation(), From), Lamp->AttenuationRadius);
		}
	}
	if (Frames == SettleFrames) { FScreenshotRequest::RequestScreenshot(FPaths::Combine(Folder, FString(Views[Shot].Name) + TEXT(".png")), false, false); }
	if (Frames < SettleFrames + SaveFrames) { return; }
	Frames = 0;
	Shot = Pick(Shot + 1);
	if (Shot < 0 || !SetUpShot()) { FPlatformMisc::RequestExit(false); Shot = 0; SetActorTickEnabled(false); }
}
