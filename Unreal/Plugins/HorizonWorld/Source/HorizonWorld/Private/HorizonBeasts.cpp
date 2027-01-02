#include "HorizonBeasts.h"

#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HorizonCountry.h"
#include "HorizonCountryside.h"
#include "HorizonDepths.h"
#include "HorizonFolk.h"
#include "HorizonSound.h"
#include "HorizonTownSubsystem.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "horizon/matter.h"
#include "horizon/region.h"

#include <algorithm>

#include UE_INLINE_GENERATED_CPP_BY_NAME(HorizonBeasts)

using hz::figure::Bit;
using hz::figure::Joint;
using hz::figure::Limb;
using hz::fray::Mood;
using hz::host::Kit;
using NoiseHit = hz::noise::Hit;
using Small = hz::vermin::Part;

namespace
{
constexpr int32 Most = 9;  // that come at once
constexpr double Comes = 36.0;  // metres, when they were not in sight before

float F(double V) { return static_cast<float>(V); }

/** What somebody can do with what is in their hand: how often, and how far. */
struct FGrip { float Every; float Reach; Kit Shown; float Size; };
constexpr int32 Bare = -7;  // nothing but their own two hands
constexpr double StreetBand = 400.0;  // how far up or down a fight in a town may wander

FGrip GripOf(int32 Form)
{
	if (Form == Bare) { return { 0.45f, 1.45f, Kit::Count, 1.f }; }
	switch (static_cast<hz::Form>(Form))
	{
	case hz::Form::Knife: return { 0.42f, 1.5f, Kit::Sword, 0.5f };
	case hz::Form::Sword: return { 0.62f, 1.95f, Kit::Sword, 1.f };
	case hz::Form::Axe: return { 0.8f, 1.8f, Kit::Axe, 1.f };
	case hz::Form::Bow: return { 1.5f, 1.3f, Kit::Bow, 1.f };
	default: return { 0.7f, 2.1f, Kit::Staff, 1.f };
	}
}
bool IsVermin(int32 Kind) { return Kind >= hz::fray::kRats && Kind <= hz::fray::kSpiders; }
bool IsDead(int32 Kind) { return Kind == hz::fray::kDead || Kind == hz::fray::kKeeper; }
bool IsBig(int32 Kind) { return Kind >= 6 && Kind <= 11 && Kind != 9; }
bool IsQuiet(int32 Kind) { return Kind == 9 || IsDead(Kind); }
bool IsBow(int32 Form) { return Form == static_cast<int32>(hz::Form::Bow); }
}

AHorizonBeasts::AHorizonBeasts()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	for (TArray<FHorizonCrowd>& Each : Kinds) { Each.SetNum(hz::kBeasts); }
}

void AHorizonBeasts::Ring(NoiseHit Which, const FVector& At, float Volume, float Reach, float Pitch) { if (Sound.IsValid()) { Sound->Play(Which, At, Volume, Reach, Pitch); } }

bool AHorizonBeasts::CanFight() const
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	if (!Sim || !Sim->GetRegion() || !Sim->GetCountry()) { return false; }
	if (bStreet && bOn && !bSettled && !Sim->IsInside()) { return true; }
	return Sim->IsInside() ? bDeep && bOn && !bSettled : !bDeep && Sim->GetDistanceToTown(Feet) > 0.f;
}

FVector AHorizonBeasts::Place(const hz::fray::Animal& Who) const
{
	if (bDeep) { return FVector(Who.x, Who.y, Who.up) * 100.0 + FVector(0, 0, Floor); }
	if (double Z = 0.0; bStreet && FindFloor(Who.x * 100.0, Who.y * 100.0, Z)) { return FVector(Who.x * 100.0, Who.y * 100.0, Z); }
	const hz::Country& Country = *GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->GetCountry();
	const float Bed = Country.height(Who.x, Who.y), Top = hz::fray::temper(Fray.kind()).swims ? FMath::Max(Bed, Country.waterAt(Who.x, Who.y) - 0.45f) : Bed;
	return FVector(Who.x, Who.y, Top + Who.up) * 100.0;
}

bool AHorizonBeasts::FindFloor(double X, double Y, double& OutZ) const
{
	FCollisionQueryParams Ask(SCENE_QUERY_STAT(HorizonFray), false);
	if (const APlayerController* Mind = GetWorld()->GetFirstPlayerController()) { Ask.AddIgnoredActor(Mind->GetPawn()); }
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, FVector(X, Y, Feet.Z + 110.0), FVector(X, Y, Feet.Z - StreetBand), ECC_Pawn, Ask) || Hit.bStartPenetrating) { return false; }
	OutZ = Hit.ImpactPoint.Z;
	return true;
}

bool AHorizonBeasts::IsRoom(float X, float Y) const
{
	double Z = 0.0;
	if (!FindFloor(X * 100.0, Y * 100.0, Z)) { return false; }
	FCollisionQueryParams Ask(SCENE_QUERY_STAT(HorizonFray), false);
	if (const APlayerController* Mind = GetWorld()->GetFirstPlayerController()) { Ask.AddIgnoredActor(Mind->GetPawn()); }
	return !GetWorld()->OverlapBlockingTestByChannel(FVector(X * 100.0, Y * 100.0, Z + 105.0), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(20.f, 60.f), Ask);
}

void AHorizonBeasts::BeginPeople()
{
	UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::Region::Foes& Them = Sim->GetRegion()->foes();
	using EWhy = hz::Region::Quarrel;
	const EWhy Why = Them.why;
	const bool bTown = Sim->GetDistanceToTown(Feet) <= 0.f;
	if (Why == EWhy::None || Sim->IsInside() || (Why == EWhy::Robbers && bTown) || (Why == EWhy::Sent && !bTown)) { return; }
	// Find where they stand before anything else is given up for it.
	const FVector2D Me = FVector2D(Feet) / 100.0;
	TArray<FVector2D> At;
	const int32 Count = FMath::Clamp<int32>(Them.count, 1, 4);
	const bool bWas = bStreet;
	bStreet = bTown;
	if (Why == EWhy::Brawl)
	{
		for (const FHorizonStanding& Each : Sim->GetStanding()) { if (Each.Id == Them.who && FVector::Dist(Each.Location, Feet) < 900.0) { At.Add(FVector2D(Each.Location) / 100.0); } }
		// They had got up and come over while nobody was looking.
		for (int32 K = 0; K < 16 && At.IsEmpty(); ++K) { const FVector2D Spot = Me + FVector2D(FRotator(0, Look.Yaw + K * 22.5, 0).Vector()) * 1.7; if (IsRoom(F(Spot.X), F(Spot.Y))) { At.Add(Spot); } }
	}
	else
	{
		const hz::Country& Country = *Sim->GetCountry();
		const double Turn0 = FMath::FRandRange(0.f, 360.f);
		for (int32 K = 0; K < 36 && At.IsEmpty(); ++K)
		{
			const FVector2D Spot = Me + FVector2D(FRotator(0, Turn0 + K * 10.0, 0).Vector()) * (13.0 - K / 12 * 2.0);
			if (bTown)
			{
				// In the same street, and with a clear way.
				double Z = 0.0;
				FHitResult Hit;
				FCollisionQueryParams Ask(SCENE_QUERY_STAT(HorizonFray), false);
				if (const APlayerController* Mind = GetWorld()->GetFirstPlayerController()) { Ask.AddIgnoredActor(Mind->GetPawn()); }
				if (!IsRoom(F(Spot.X), F(Spot.Y)) || !FindFloor(Spot.X * 100.0, Spot.Y * 100.0, Z) || FMath::Abs(Z - Feet.Z) > 150.0) { continue; }
				if (GetWorld()->LineTraceSingleByChannel(Hit, Feet + FVector(0, 0, 90), FVector(Spot * 100.0, Z + 90.0), ECC_Pawn, Ask)) { continue; }
			}
			else if (Country.toWater(F(Spot.X), F(Spot.Y)) < 0.5f || Country.toSettlement(F(Spot.X), F(Spot.Y)) < 4.f) { continue; }
			At.Add(Spot);
		}
	}
	bStreet = bWas;
	if (At.IsEmpty()) { return; }
	const FString Said = UTF8_TO_TCHAR(Sim->GetRegion()->foesText().c_str());
	const int32 Who = Them.who;
	Forget();
	bStreet = bTown;
	Against = static_cast<int32>(Why);
	Whom = Why == EWhy::Brawl ? Who : -1;
	Dare = Said;
	Fray = hz::fray::Fray(Why == EWhy::Brawl ? hz::fray::kFists : hz::fray::kToughs, HashCombine(::GetTypeHash(Who), ::GetTypeHash(static_cast<int64>(Sim->GetMinutes()))));
	const FVector2D Toward = (Me - At[0]).GetSafeNormal(), Beside(-Toward.Y, Toward.X);
	const float Yaw = F(FMath::RadiansToDegrees(FMath::Atan2(Toward.Y, Toward.X)));
	for (int32 I = 0; I < Count; ++I)
	{
		FVector2D Spot = At[0] + Beside * ((I + 1) / 2 * (I % 2 ? 1.1 : -1.1)) - Toward * (I * 0.4);
		if (bStreet && I > 0 && !IsRoom(F(Spot.X), F(Spot.Y))) { Spot = At[0] - Toward * (I * 0.2); }
		Fray.add(F(Spot.X), F(Spot.Y), Yaw);
		Whiches.Add(I);
		Looks.AddDefaulted_GetRef().Yaw = Yaw;
	}
	// Words first. Whoever hits them gets a shorter answer.
	if (Why == EWhy::Brawl) { Fray.hold(0.5f); } else { Fray.parley(11.f); }
	bOn = true;
	Ring(NoiseHit::Shout, FVector(At[0] * 100.0, Feet.Z + 150.0), 0.7f, 4000.f, FMath::FRandRange(0.8f, 1.1f));
}

void AHorizonBeasts::Stage(int32 Kind, int32 Count, const FVector& At, float Apart)
{
	Forget();
	Fray = hz::fray::Fray(Kind, 7u);
	for (int32 I = 0; I < Count; ++I)
	{
		const FVector Spot = At + FRotator(0, I * 137.5, 0).Vector() * Apart * FMath::Sqrt(static_cast<double>(I));
		Fray.add(F(Spot.X / 100.0), F(Spot.Y / 100.0), I * 70.f);
		Whiches.Add(I);
	}
	Looks.SetNum(Count);
	bOn = true;
}

bool AHorizonBeasts::Begin(int32 Which)
{
	UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::Band* Found = Sim->GetRegion()->wilds().find(Which);
	if (!Found || Found->count < 1 || !Land.IsValid()) { return false; }
	const int32 Kind = static_cast<int32>(Found->kind), Count = FMath::Min(Found->count, Most);
	const hz::fray::Temper& How = hz::fray::temper(Kind);
	const hz::Country& Country = *Sim->GetCountry();
	const FVector2D Me = FVector2D(Feet) / 100.0;

	// Those that are in sight come from where they are. The others come out of the nearest cover, from their own side.
	TArray<FHorizonSeen> Near = Land->Lend(Which);
	Near.RemoveAll([&](const FHorizonSeen& S) { return FVector2D::Distance(FVector2D(S.At) / 100.0, Me) > 95.0; });
	Forget();
	Land->Lend(Which);
	Fray = hz::fray::Fray(Kind, HashCombine(::GetTypeHash(Which), ::GetTypeHash(static_cast<int64>(Sim->GetMinutes()))));
	for (const FHorizonSeen& S : Near)
	{
		if (Looks.Num() >= Count) { break; }
		Fray.add(F(S.At.X / 100.0), F(S.At.Y / 100.0), S.Yaw);
		Whiches.Add(S.Which);
		FLook& Self = Looks.AddDefaulted_GetRef();
		Self.Yaw = S.Yaw;
	}
	if (Looks.IsEmpty())
	{
		const hz::Vec2 Home = Country.place(Sim->GetRegion()->where(*Found, Sim->GetMinutes()));
		const double Toward = FMath::RadiansToDegrees(FMath::Atan2(Home.y - Me.Y, Home.x - Me.X));
		bool bFound = false;
		for (int32 K = 0; K < 60 && !bFound; ++K)
		{
			const double Far = How.swims ? 6.0 + 2.0 * (K / 12) : Comes - 4.0 * (K / 12), Turn = Toward + (K % 12 + 1) / 2 * (K % 2 ? 30.0 : -30.0);
			const FVector2D At = Me + FVector2D(FRotator(0, Turn, 0).Vector()) * Far;
			const float X = F(At.X), Y = F(At.Y);
			if ((Country.toWater(X, Y) < 0.3f) != How.swims || Country.toSettlement(X, Y) < 6.f) { continue; }
			bFound = true;
			for (int32 I = 0; I < Count; ++I)
			{
				const FVector2D Spot = At + FVector2D(FRotator(0, I * 137.5, 0).Vector()) * (How.bulk * 2.0 + 1.0) * FMath::Sqrt(static_cast<double>(I));
				Fray.add(F(Spot.X), F(Spot.Y), F(Turn + 180.0));
				Whiches.Add(I);
				Looks.AddDefaulted_GetRef().Yaw = F(Turn + 180.0);
			}
		}
		if (!bFound) { Land->GiveBack(Which, 0.f); return false; }
	}
	Band = Which;
	bOn = true;
	return true;
}

void AHorizonBeasts::BeginDeep()
{
	UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::Depths& Deep = Sim->GetRegion()->depths();
	const hz::depths::Plan* Halls = Sim->GetHalls();
	if (!Halls || (Deep.haunt < 0 && Deep.band < 0)) { return; }
	Forget();
	const FVector Origin = Sim->GetHallOrigin();
	const hz::depths::Chamber& Room = Halls->halls[static_cast<size_t>(Deep.at)];
	TArray<hz::figure::V3> At;
	int32 Kind = 0;
	if (Deep.haunt >= 0)
	{
		const hz::Haunt& Who = Deep.delves[static_cast<size_t>(Deep.inside)].haunts[static_cast<size_t>(Deep.haunt)];
		Kind = hz::fray::kRats + static_cast<int32>(Who.kind);
		for (const hz::figure::V3& Spot : hz::depths::hauntSpots(*Halls, Who)) { if (At.Num() < 14) { At.Add(Spot); } }
	}
	else
	{
		const hz::Band* Found = Sim->GetRegion()->wilds().find(Deep.band);
		if (!Found) { return; }
		Kind = static_cast<int32>(Found->kind);
		const int32 Many = FMath::Clamp(Found->count, 1, 4);
		for (int32 I = 0; I < Many; ++I) { At.Add(Room.middle() + hz::figure::V3{ (I - (Many - 1) / 2.f) * 1.5f, Room.h * 0.24f, 0.f }); }
	}
	const hz::fray::Temper& How = hz::fray::temper(Kind);
	Fray = hz::fray::Fray(Kind, HashCombine(::GetTypeHash(Deep.inside * 64 + Deep.at), ::GetTypeHash(static_cast<int64>(Sim->GetMinutes()))));
	for (int32 I = 0; I < At.Num(); ++I)
	{
		// Not on top of whoever has just come in.
		FVector Spot = Origin + FVector(At[I].x, At[I].y, 0) * 100.0;
		const FVector Off = (Spot - Feet).GetSafeNormal2D(), Away = Feet + Off * 250.0;
		if (FVector::Dist2D(Spot, Feet) < 250.0 && Sim->IsInHall(Away, How.bulk + 0.2f)) { Spot = Away; }
		const float Yaw = F((Feet - Spot).Rotation().Yaw);
		Fray.add(F(Spot.X / 100.0), F(Spot.Y / 100.0), Yaw);
		if (How.flies) { Fray.all.back().up = FMath::Min(Room.tall, 4.f) - 0.35f; }
		Whiches.Add(I);
		Looks.AddDefaulted_GetRef().Yaw = Yaw;
	}
	// The keeper waits for a name.
	if (Kind == hz::fray::kKeeper) { Fray.hold(7.f); }
	Floor = F(Origin.Z + Room.floor * 100.0);
	bDeep = bOn = true;
	Sim->SetByHand(true);
}

void AHorizonBeasts::Forget()
{
	if (bDeep) { if (UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>()) { Sim->SetByHand(false); } }
	bDeep = bStreet = false;
	Against = 0;
	Whom = -1;
	Settled = 0.f;
	Dare.Reset();
	if (Band >= 0 && Land.IsValid()) { Land->GiveBack(Band, 60.f); }
	Fray = hz::fray::Fray();
	Looks.Reset();
	Whiches.Reset();
	Loosed.Reset();
	Orders.Reset();
	Band = -1;
	Blows = Blocked = Howls = 0;
	Age = FakeInjury = UntilGrowl = 0.f;
	UntilHelp = 2.f;
	bOn = bSettled = bWarned = false;
}

void AHorizonBeasts::Settle(bool bDown)
{
	if (bSettled) { return; }
	bSettled = true;
	Orders.Reset();
	UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	if (bDeep)
	{
		const bool bFed = std::any_of(Fray.all.begin(), Fray.all.end(), [](const hz::fray::Animal& Who) { return Who.mood == Mood::Eat; });
		if (const FString Told = Sim->DeepFaced(bDown ? 2 : bFed ? 1 : 0); !Told.IsEmpty()) { Word = Word.IsEmpty() ? Told : Word + TEXT(" ") + Told; }
		Sim->SetByHand(false);
		if (bFed) { Forget(); }  // they go back to what they were doing
		return;
	}
	if (Against != 0)
	{
		const FString Told = Sim->FoesOver(Fray.felled(), bDown ? 2 : Fray.end() == hz::fray::End::Won ? 0 : 1);
		if (!Told.IsEmpty()) { Word = Word.IsEmpty() ? Told : Word + TEXT(" ") + Told; }
		return;
	}
	if (Band < 0) { return; }
	const FString Told = Sim->Faced(Band, Fray.felled(), bDown);
	if (!Told.IsEmpty()) { Word = Word.IsEmpty() ? Told : Word + TEXT(" ") + Told; }
	else if (Fray.end() == hz::fray::End::Won && Fray.felled() == 0 && !hz::fray::temper(Fray.kind()).shy) { Word = TEXT("It has had enough. It goes, limping, and looks back once."); }
	else if (Word.IsEmpty() && !bDown && Fray.end() == hz::fray::End::Left && !hz::fray::temper(Fray.kind()).shy && std::none_of(Fray.all.begin(), Fray.all.end(), [](const hz::fray::Animal& Who) { return Who.mood == Mood::Eat; })) { Word = TEXT("Nothing is following you any more."); }
}

void AHorizonBeasts::Hit(int32 Who, float Force, bool bArrow)
{
	if (Who < 0 || Who >= static_cast<int32>(Fray.all.size())) { return; }
	const FVector At = Place(Fray.all[static_cast<size_t>(Who)]);
	const bool bDown = Fray.hit(Who, Force, bArrow);
	const float Low = IsBig(Fray.kind()) ? 0.75f : Fray.kind() == hz::fray::kRats || Fray.kind() == hz::fray::kBats ? 2.2f : 1.1f;
	const bool bPerson = Fray.kind() >= hz::fray::kFists;
	if (bPerson && Fray.all[static_cast<size_t>(Who)].parried) { Ring(Fray.kind() == hz::fray::kFists ? NoiseHit::Thud : NoiseHit::StepWood, At, 0.6f, 3000.f, 1.5f); return; }
	Ring(NoiseHit::Thud, At, 0.8f, 3500.f, FMath::FRandRange(0.85f, 1.15f));
	if (bPerson) { Ring(NoiseHit::Shout, At, bDown ? 0.6f : 0.3f, 3000.f, FMath::FRandRange(0.65f, 0.8f)); return; }
	if (Fray.kind() == hz::fray::kSpiders) { Ring(NoiseHit::Hiss, At, 0.6f, 3000.f, 1.5f); }
	else if (!IsQuiet(Fray.kind())) { Ring(bDown ? NoiseHit::Yelp : NoiseHit::Growl, At, 0.7f, 5000.f, Low * FMath::FRandRange(0.9f, 1.1f)); }
	// One that is shot while it runs is still dead.
	if (bDown && bSettled && Band >= 0)
	{
		if (const FString Told = GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->Faced(Band, 1, false); !Told.IsEmpty()) { Word = Told; }
	}
}

float AHorizonBeasts::GetWarning() const { return Fray.warning(); }
bool AHorizonBeasts::IsAnyStriking() const { return std::any_of(Fray.all.begin(), Fray.all.end(), [](const hz::fray::Animal& Who) { return Who.mood == Mood::Spring; }); }

int32 AHorizonBeasts::FindNear(const FVector& Near, FVector& OutAt) const
{
	int32 Best = -1;
	double Least = TNumericLimits<double>::Max();
	for (size_t I = 0; I < Fray.all.size(); ++I)
	{
		if (!Fray.all[I].up_()) { continue; }
		const FVector At = Place(Fray.all[I]);
		if (const double Far = FVector::DistSquared(At, Near); Far < Least) { Least = Far; Best = static_cast<int32>(I); OutAt = At; }
	}
	return Best;
}

bool AHorizonBeasts::Strike(const FVector& From, const FVector& Direction)
{
	if (!CanFight() || bGuard) { return false; }
	UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const int32 Form = Whom >= 0 && !bSettled ? Bare : Sim->GetRegion()->inHand();
	const FGrip Grip = GripOf(Form);
	// The first click only takes it in hand.
	if (Ready <= 0.f && !IsFighting()) { Ready = 14.f; SinceStrike = 0.3f; return false; }
	if (SinceStrike < Grip.Every) { return false; }
	Ready = 14.f;
	SinceStrike = 0.f;
	const float Force = Form == Bare ? 0.8f : Sim->GetForce();
	const hz::fray::Temper& How = hz::fray::temper(Fray.kind());
	const bool bBow = IsBow(Form);
	int32 Best = -1, Other = -1, Which = -1;
	double Least = TNumericLimits<double>::Max();
	FVector Mark = From + Direction * 9000.0;
	for (size_t I = 0; bOn && I < Fray.all.size(); ++I)
	{
		const hz::fray::Animal& Who = Fray.all[I];
		if (!Who.up_()) { continue; }
		const FVector Middle = Place(Who) + FVector(0, 0, How.tall * 100.0), To = Middle - From;
		const double Far = To.Size(), Along = To | Direction, Off = FVector::Dist(From + Direction * Along, Middle), Wide = How.bulk * 100.0;
		if (Along <= 0.0) { continue; }
		// A swing is wide. What it must do is reach.
		if (bBow ? Off > Wide + 30.0 + Far * 0.014 || Far > 12000.0 : To.Size2D() - Wide > Grip.Reach * 100.0 || (To.GetSafeNormal2D() | Direction.GetSafeNormal2D()) < 0.6 || To.Z - How.tall * 50.0 > 190.0) { continue; }
		if (const double Worth = bBow ? Off + Far * 0.02 : Far; Worth < Least) { Least = Worth; Best = static_cast<int32>(I); Mark = Middle; }
	}
	if (Best < 0 && Land.IsValid() && !bDeep && !bStreet)
	{
		// Whatever is grazing over there, minding its own business.
		FVector At;
		if (Land->FindBeast(From, Direction, bBow ? 12000.f : Grip.Reach * 100.f + 60.f, Other, Which, At)) { Mark = At; }
	}
	if (bBow)
	{
		const FVector Out = From + Direction * 70.0 - FVector(0, 0, 8);
		const double Far = FVector::Dist(Out, Mark), Time = FMath::Max(0.04, Far / 5200.0), Lands = GetWorld()->GetTimeSeconds() + Time;
		Shots.Add({ Out, (Mark - Out) / Time + FVector(0, 0, 490.0 * Time), Lands });
		Ring(NoiseHit::StepWood, From, 0.35f, 2000.f, 1.7f);
		if (Best < 0 && Other < 0) { return false; }
		FLoosed& Shot = Loosed.AddDefaulted_GetRef();
		Shot.Until = Lands;
		Shot.Band = Other;
		Shot.Which = Best >= 0 ? Best : Which;
		Shot.Force = Force * 1.25f;
		Shot.bHits = FMath::FRand() < FMath::Clamp(1.1 - Far / 11000.0 + Sim->GetRegion()->wilds().craft * 0.003, 0.3, 0.97);
		return true;
	}
	Ring(NoiseHit::StepWood, From, 0.2f, 1500.f, 0.6f);
	if (How.den)
	{
		// One swing goes through a good many of them.
		int32 Swept = 0;
		for (size_t I = 0; I < Fray.all.size() && Swept < 3; ++I)
		{
			const hz::fray::Animal& Who = Fray.all[I];
			const FVector To = Place(Who) - From;
			if (Who.up_() && To.Size2D() < Grip.Reach * 100.0 && (To.GetSafeNormal2D() | Direction.GetSafeNormal2D()) > 0.5) { Hit(static_cast<int32>(I), Force, false); ++Swept; }
		}
		return Swept > 0;
	}
	if (Best < 0 && Other >= 0 && Sim->Rouse(Other) && Begin(Other)) { Best = Whiches.Find(Which); Ready = 14.f; }
	if (Best < 0) { return false; }
	Hit(Best, Force, false);
	return true;
}

FString AHorizonBeasts::ThrowFood()
{
	if (!IsFighting()) { return FString(); }
	if (Against != 0)
	{
		if (Whom >= 0) { return FString(); }
		bool bPaid = false;
		const FString Said = GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->PayFoes(bPaid);
		if (bPaid) { bSettled = true; Orders.Reset(); Fray.scatter(); }
		return Said;
	}
	if (bDeep)
	{
		bool bEats = false;
		const FString Said = GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->DeepThrow(bEats);
		if (bEats) { Fray.feast(); }
		return Said;
	}
	if (Band < 0) { Fray.feast(); return TEXT("They would rather have that."); }
	bool bTaken = false;
	const FString Told = GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->ThrowFood(bTaken);
	if (bTaken) { Fray.feast(); }
	return Told;
}

void AHorizonBeasts::Fight(float DeltaTime)
{
	UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::Country& Country = *Sim->GetCountry();
	const hz::fray::Temper& How = hz::fray::temper(Fray.kind());
	const hz::fray::Fray::Ground Open = [&](float X, float Y) { return bStreet ? IsRoom(X, Y) : bDeep ? Sim->IsInHall(FVector(X, Y, 0) * 100.0, How.bulk * 0.7f + 0.1f) : (Country.toWater(X, Y) < 0.3f) == How.swims && Country.toSettlement(X, Y) > 3.f; };
	// A town is as good as a tree.
	const bool bSafe = !CanFight();
	const float Up = bStreet ? (Looks.IsEmpty() || Looks[0].bNew || bSafe ? 0.f : FMath::Max(0.f, F(Feet.Z - Looks[0].At.Z) / 100.f)) : bDeep ? FMath::Max(0.f, F(Feet.Z - Floor) / 100.f) : bSafe ? 99.f : FMath::Max(0.f, F((Feet.Z - FMath::Max(Sim->GetLandHeight(Feet), Sim->GetWaterHeight(Feet) - 130.f)) / 100.0));
	const float Step = FMath::Min(DeltaTime, 0.1f);
	const float Nearly = Fray.warning();
	for (const hz::fray::Blow& Blow : Fray.step(Step, F(Feet.X / 100.0), F(Feet.Y / 100.0), Up, Open))
	{
		if (bSettled) { continue; }
		const FVector Toward = (FVector(Blow.fromX, Blow.fromY, 0) * 100.0 - Eye).GetSafeNormal2D();
		const bool bMet = bGuard && (Toward | Look.Vector().GetSafeNormal2D()) > 0.3;
		float Power = Blow.power * (bMet ? Blow.heavy ? 0.45f : 0.12f : 1.f);
		if (bMet) { ++Blocked; Raised = 0.6f; Ring(NoiseHit::Clash, Eye, 0.6f, 3000.f, 0.8f); } else { ++Blows; bHurt = true; Ring(NoiseHit::Thud, Eye, 0.9f, 3000.f, 0.8f); }
		if (Blow.heavy) { Thrown = -Toward * (bMet ? 260.0 : 480.0) + FVector(0, 0, bMet ? 80.0 : 210.0); }
		FakeInjury += Power;
		FString Told;
		const float Hurt = Against != 0 ? Sim->FoesStruck(Power, Told) : bDeep ? Sim->DeepMauled(Power, Told) : Band < 0 ? FakeInjury : Sim->Mauled(Power, Told);
		if (!Told.IsEmpty()) { Word = Told; }
		if (Hurt >= 0.75f && (Band >= 0 || bDeep || Against != 0 || !bPeace))
		{
			bFallen = true;
			Settle(true);
			Forget();
			return;
		}
	}
	if (Nearly < 0.f && Fray.warning() >= 0.f) { Ring(Fray.kind() >= hz::fray::kFists ? NoiseHit::Shout : IsBig(Fray.kind()) ? NoiseHit::Roar : Fray.kind() == hz::fray::kSpiders ? NoiseHit::Hiss : How.den ? NoiseHit::Yelp : NoiseHit::Growl, Eye + Look.Vector() * 300.0, How.den ? 0.25f : 0.75f, 6000.f, IsQuiet(Fray.kind()) ? 0.5f : How.den ? 2.6f : FMath::FRandRange(0.9f, 1.1f)); }

	// Animals that came along with the player do their part.
	UntilHelp -= DeltaTime;
	if (!bSettled && Band >= 0 && UntilHelp <= 0.f)
	{
		UntilHelp = 2.5f;
		FVector At;
		if (const float Pack = Sim->GetRegion()->packStrength(); Pack > 0.1f)
		{
			if (const int32 Near = FindNear(Feet, At); Near >= 0 && FVector::Dist2D(At, Feet) < 700.0) { Ring(NoiseHit::Bark, At, 0.7f, 4000.f); Hit(Near, FMath::Min(1.2f, Pack * 0.5f), false); }
		}
	}
	UntilGrowl -= DeltaTime;
	if (!bSettled && UntilGrowl <= 0.f && !How.shy && Fray.kind() < hz::fray::kFists)
	{
		FVector At;
		if (FindNear(Feet, At) >= 0)
		{
			const bool bWolf = Fray.kind() == 5;
			if (Howls++ == 0 && bWolf) { Ring(NoiseHit::Howl, At, 0.9f, 20000.f, FMath::FRandRange(0.9f, 1.1f)); }
			else if (!IsQuiet(Fray.kind()) && Fray.kind() != hz::fray::kSpiders) { Ring(NoiseHit::Growl, At, How.den ? 0.2f : 0.45f, 4000.f, (How.den ? 2.4f : bWolf || Fray.kind() == 2 ? 1.1f : 0.65f) * FMath::FRandRange(0.9f, 1.1f)); }
		}
		UntilGrowl = FMath::FRandRange(2.5f, 6.f);
	}
	if (!bSettled && Fray.end() != hz::fray::End::None) { Settle(false); }
}

void AHorizonBeasts::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const APlayerController* Mind = GetWorld()->GetFirstPlayerController();
	if (!Sim || !Sim->GetRegion() || !Sim->GetCountry() || !Mind) { return; }
	Seconds = F(FMath::Fmod(GetWorld()->GetTimeSeconds(), 36000.0));
	Mind->GetPlayerViewPoint(Eye, Look);
	Feet = Eye - FVector(0, 0, 165);
	if (const APawn* Body = Mind->GetPawn()) { Feet = Body->GetActorLocation() - FVector(0, 0, Body->GetSimpleCollisionHalfHeight()); }
	if (FVector::DistSquared2D(Feet, Eye) > FMath::Square(5000.0)) { Feet = Eye - FVector(0, 0, 165); }  // looking through something else, as for a picture
	if (!Land.IsValid()) { if (const TActorIterator<AHorizonCountryside> Found(GetWorld()); Found) { Land = *Found; } }
	if (!Sound.IsValid()) { if (const TActorIterator<AHorizonSound> Found(GetWorld()); Found) { Sound = *Found; } }
	if (!Folk.IsValid()) { if (const TActorIterator<AHorizonFolk> Found(GetWorld()); Found) { Folk = *Found; } }
	Sim->FightByHand();
	SinceStrike += DeltaTime;
	Ready = CanFight() ? FMath::Max(0.f, Ready - DeltaTime) : 0.f;
	Raised = FMath::FInterpTo(Raised, bGuard ? 1.f : 0.f, DeltaTime, 14.f);
	Drawn = 0;

	// Arrows that have arrived.
	const double Now = GetWorld()->GetTimeSeconds();
	TArray<FLoosed> Landed;
	for (const FLoosed& Each : Loosed) { if (Each.Until <= Now) { Landed.Add(Each); } }
	Loosed.RemoveAll([Now](const FLoosed& Each) { return Each.Until <= Now; });
	for (const FLoosed& Each : Landed)
	{
		int32 Who = Each.Which;
		if (Each.Band >= 0)
		{
			if (Each.Band != Band && (IsFighting() || !Sim->Rouse(Each.Band) || !Begin(Each.Band))) { continue; }
			Who = Whiches.Find(Each.Which);
			// Near enough to frighten them.
			if (!Each.bHits || Who < 0) { if (hz::fray::temper(Fray.kind()).shy) { Fray.scatter(); } continue; }
		}
		if (bOn && Each.bHits) { Hit(Who, Each.Force, true); }
	}

	// In an old place: whatever has noticed the player. It stays in its hall, and the player need not.
	const hz::Depths& Deep = Sim->GetRegion()->depths();
	const bool bNoticed = Sim->IsInside() && (Deep.haunt >= 0 || Deep.band >= 0);
	if (bDeep && !bSettled && !bNoticed) { Forget(); }
	else if (bDeep && !Sim->IsInside()) { Forget(); }
	if (bNoticed && !bPeace && (!bDeep || bSettled) && Sim->IsInHall(Feet, 0.1f)) { BeginDeep(); }

	// People come first: somebody has squared up to the player, or has been looking for them.
	if (!bPeace && !IsFighting() && !Sim->IsInside() && Sim->GetRegion()->foes().why != hz::Region::Quarrel::None)
	{
		UntilLook -= DeltaTime;
		if (UntilLook <= 0.f || Sim->GetRegion()->foes().why == hz::Region::Quarrel::Brawl) { UntilLook = 0.5f; BeginPeople(); }
	}
	if (bOn && bSettled) { Settled += DeltaTime; }
	// A town does not leave people lying about.
	if (bOn && bStreet && bSettled && Settled > (Whom < 0 ? 14.f : Fray.end() == hz::fray::End::Left ? 0.1f : 3.5f)) { Forget(); }

	const int32 Facing = Sim->GetRegion()->wilds().facing;
	if (!bPeace && CanFight() && (!bOn || bSettled))
	{
		UntilLook -= DeltaTime;
		if (UntilLook <= 0.f && Land.IsValid())
		{
			UntilLook = 0.4f;
			if (Facing >= 0) { Begin(Facing); }
			// Nobody walks up to a bear.
			else if (const int32 Bold = Land->FindRoused(Feet); Bold >= 0 && Bold != Band && Sim->Rouse(Bold)) { Begin(Bold); }
		}
	}
	if (bOn)
	{
		Age += DeltaTime;
		const bool bHarmless = hz::fray::temper(Fray.kind()).shy;
		if (bDeep || !Sim->IsInside()) { Fight(DeltaTime); } else { Settle(false); Forget(); }
		if (bOn && !bSettled && !bHarmless)
		{
			Ready = FMath::Max(Ready, 3.f);
			if (Against != 0)
			{
				const float Asks = Sim->GetRegion()->foes().asks;
				Orders = Whom >= 0 ? TEXT("Click to hit. Hold the right button to keep your arms up. Or walk away.") : FString::Printf(TEXT("4 hands over %.0f coins. Click to strike. Hold the right button to fend them off. Or run."), Asks);
			}
			else Orders = IsBow(Sim->GetRegion()->inHand()) ? TEXT("Click to shoot. Hold the right button to fend them off. 4 throws them food. Or run.") : TEXT("Click to strike. Hold the right button to fend them off. 4 throws them food. Or run.");
		}
		// The dead lie there until the player has gone somewhere else.
		bool bAny = false;
		for (const hz::fray::Animal& Who : Fray.all) { bAny |= Who.mood != Mood::Gone && (Who.mood != Mood::Down || FVector::DistSquared2D(Place(Who), Feet) < FMath::Square(15000.0)); }
		if (bOn && !bAny) { Settle(false); Forget(); }
	}
	Draw(DeltaTime);
	DrawHands();
	for (FShot& S : Shots)
	{
		S.Speed.Z -= 980.0 * DeltaTime;
		S.At += S.Speed * DeltaTime;
		Kits[static_cast<int32>(Kit::Arrow)].Add(FTransform(S.Speed.Rotation(), S.At, FVector(1.3)), FLinearColor::White);
	}
	Shots.RemoveAll([Now](const FShot& S) { return S.Until < Now; });
	for (TArray<FHorizonCrowd>& Each : Kinds) { for (FHorizonCrowd& Part : Each) { if (Part.Part.IsValid()) { Part.Flush(); } } }
	for (FHorizonCrowd& Each : Kits) { if (Each.Part.IsValid()) { Each.Flush(); } }
	for (FHorizonCrowd& Each : Bits) { if (Each.Part.IsValid()) { Each.Flush(); } }
	for (FHorizonCrowd& Each : Vermin) { if (Each.Part.IsValid()) { Each.Flush(); } }
}

void AHorizonBeasts::Draw(float DeltaTime)
{
	if (!bOn && Ready <= 0.f && Shots.IsEmpty()) { return; }
	if (!Skin)
	{
		Skin = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Horizon/M_Folk.M_Folk"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Skin) { Skin = UMaterial::GetDefaultMaterial(MD_Surface); }
	}
	if (!Kits[0].Part.IsValid()) { for (int32 I = 0; I < hz::host::Kits; ++I) { Kits[I].Make(this, hz::host::kit(static_cast<Kit>(I)), Skin, false); } }
	if (!bOn) { return; }
	const int32 K = Fray.kind();
	const bool bBeast = K < hz::kBeasts;
	if (IsVermin(K) && !Vermin[0].Part.IsValid()) { for (int32 I = 0; I < hz::vermin::Parts; ++I) { Vermin[I].Make(this, hz::vermin::shape(static_cast<Small>(I)), Skin); } }
	if ((IsDead(K) || K >= hz::fray::kFists) && !Bits[0].Part.IsValid()) { for (int32 I = 0; I < hz::figure::Bits; ++I) { Bits[I].Make(this, hz::figure::shape(static_cast<Bit>(I)), Skin); } }
	if (bBeast && !Kinds[0][K].Part.IsValid()) { for (int32 L = 0; L < hz::figure::Limbs; ++L) { Kinds[L][K].Make(this, hz::figure::shape(K, static_cast<Limb>(L)), Skin); } }
	const hz::figure::Frame& Build = hz::figure::frame(bBeast ? K : 5);
	const hz::fray::Temper& How = hz::fray::temper(K);
	const auto Stretch = [&](float Pace) { return bBeast ? hz::figure::strideOf(K, Pace) : K >= hz::fray::kFists ? hz::figure::StrideLength : IsDead(K) ? hz::figure::StrideLength * hz::figure::SkirtStride : K == hz::fray::kSpiders ? 110.f : 22.f; };
	Looks.SetNum(static_cast<int32>(Fray.all.size()));
	for (size_t I = 0; I < Fray.all.size(); ++I)
	{
		const hz::fray::Animal& Who = Fray.all[I];
		if (Who.mood == Mood::Gone) { continue; }
		FLook& Self = Looks[static_cast<int32>(I)];
		const float Seed = (Band < 0 ? 3 : Band) * 13.37f + Whiches[static_cast<int32>(I)] * 5.11f, Size = 0.88f + 0.24f * FMath::Frac(Seed * 3.3f);
		const FVector At = Place(Who);
		const FVector Went = Self.bNew ? FVector::ZeroVector : At - Self.At;
		const float Far = F(Went.Size2D()) / Size, Stroll = Stretch(1.f) * 0.9f, Speed = DeltaTime > 0.f ? Far / DeltaTime : 0.f;
		const float Quick = Self.bNew ? 1.f : 1.f - FMath::Exp(-DeltaTime * 10.f);
		const float Pace = Speed < Stroll * 1.5f ? FMath::Min(1.f, Speed / (Stroll * 0.6f)) : 1.f + FMath::Clamp((Speed / Stroll - 1.5f) / 1.5f, 0.f, 1.f);
		Self.Pace += ((Who.mood == Mood::Down ? 0.f : Pace) - Self.Pace) * Quick;
		Self.Yaw = Who.yaw;
		const float Draws = Who.mood == Mood::Draw ? FMath::SmoothStep(0.f, 1.f, FMath::Min(1.f, Who.t / (How.draw * 0.7f))) : 0.f;
		const float Swipes = Who.mood == Mood::Spring ? (How.charges ? 0.5f : 1.f) : 0.f;
		Self.Draw += (Draws - Self.Draw) * (1.f - FMath::Exp(-DeltaTime * (Draws > 0.f ? 16.f : 9.f)));
		Self.Swipe += (Swipes - Self.Swipe) * (1.f - FMath::Exp(-DeltaTime * (Swipes > 0.f ? 18.f : 6.f)));
		Self.Roll += ((Who.mood == Mood::Down ? 1.f : 0.f) - Self.Roll) * (1.f - FMath::Exp(-DeltaTime * 7.f));
		if (Far < 500.f) { Self.Stride = FMath::Frac(Self.Stride + Far / FMath::Max(1.f, Stretch(Self.Pace))); }
		Self.At = At;
		Self.bNew = false;
		++Drawn;

		const float Sore = FMath::Max(0.f, 1.f - Who.sore / 0.25f), Side = I % 2 ? 1.f : -1.f;
		const FLinearColor Red(0.5f, 0.06f, 0.03f);
		if (IsVermin(K))
		{
			// Over onto its back.
			const double Lies = K == hz::fray::kSpiders ? 46.0 : 7.0;
			const FTransform Turned3(FRotator(0, Self.Yaw, 178.0 * Self.Roll * Side), At + FVector(0, 0, Lies * Self.Roll * Size), FVector(Size));
			DrawSmall(Who, Self, Turned3, Seed, FMath::Lerp(FLinearColor::White, FLinearColor(5.f, 0.6f, 0.4f), Sore * 0.5f));
			continue;
		}
		if (K >= hz::fray::kFists) { DrawTough(Who, Self, At, Seed, Sore); continue; }
		if (IsDead(K))
		{
			const double Tall = K == hz::fray::kKeeper ? 1.07 : 0.97 + 0.06 * FMath::Frac(Seed * 1.7);
			DrawDead(Who, Self, FTransform(FRotator(-87.0 * Self.Roll * Side - 6.0 * Sore, Self.Yaw, 0), At + FVector(0, 0, 13.0 * Self.Roll), FVector(Tall)), Seed, Sore);
			continue;
		}
		const bool bWings = Build.wings && Who.up > 0.4f && Who.up_();
		const float Eats = Who.mood == Mood::Eat ? 1.f : 0.f;
		hz::figure::BeastBody Body = hz::figure::assemble(K, Self.Stride, bWings ? 0.f : Self.Pace, Eats, 0.f, Who.up_() ? Seconds : 0.f, Seed, Self.Draw, Self.Swipe);
		if (bWings) { hz::figure::spread(Body, K, Seconds * 1.6f + Seed, Who.mood == Mood::Spring ? 1.f : 0.2f); }
		// A flinch, and then, if that was all it could take, over onto its side.
		const double Thick = Build.upright ? 24.0 : hz::figure::backOf(K) - Build.shoulder;
		const FRotator Turned = Build.upright ? FRotator(-86.0 * Self.Roll * Side - 7.0 * Sore, Self.Yaw, 0) : FRotator(4.0 * Sore, Self.Yaw, 84.0 * Self.Roll * Side + 6.0 * Sore);
		const FTransform Whole(Turned, At + FVector(0, 0, Thick * 0.8 * Self.Roll * Size), FVector(Size));
		const FLinearColor Coat = FMath::Lerp(FLinearColor(Build.colour.x, Build.colour.y, Build.colour.z), Red, Sore * 0.5f);
		auto Put = [&](Limb Which, const Joint& J) { Kinds[static_cast<int32>(Which)][K].Add(FHorizonCrowd::Place(J, Whole), Coat); };
		Put(Limb::Trunk, Body.trunk);
		Put(Limb::Head, Body.head);
		if (!Build.upright) { Put(Limb::Tail, Body.tail); }
		for (int32 L = 0; L < 4; ++L)
		{
			Put(L < 2 ? Limb::Fore : Limb::Hind, Body.leg[L]);
			Put(L < 2 ? Limb::ForeShin : Limb::HindShin, Body.shin[L]);
		}
		if (Build.wings) { Put(Limb::Wing, Body.wing[0]); Put(Limb::Wing, Body.wing[1]); }
	}
}

void AHorizonBeasts::DrawSmall(const hz::fray::Animal& Who, const FLook& Self, const FTransform& Whole, float Seed, const FLinearColor& Tint)
{
	auto Put = [&](Small Which, const Joint& J) { Vermin[static_cast<int32>(Which)].Add(FHorizonCrowd::Place(J, Whole), Tint); };
	const int32 K = Fray.kind();
	const bool bLives = Who.up_();
	if (K == hz::fray::kRats)
	{
		const float Run = FMath::Min(1.f, Self.Pace);
		Put(Small::Rat, Joint::make({ 0, 0, 1.6f * Run * FMath::Abs(FMath::Sin(Self.Stride * 2.f * PI)) }, 7.f * Run * FMath::Sin(Self.Stride * 2.f * PI) + 24.f * Self.Draw - 10.f * Self.Swipe, 0, 0));
		return;
	}
	if (K == hz::fray::kBats)
	{
		const Joint Body = Joint::make({}, bLives ? 14.f : 0.f);
		Put(Small::Bat, Body);
		for (int32 I = 0; I < 2; ++I) { Put(Small::Wing, Body * hz::vermin::wing(I, bLives ? Seconds * 7.f + Seed : 0.3f)); }
		return;
	}
	const Joint Body = Joint::make({ 0, 0, 6.f * Self.Draw }, 20.f * Self.Draw - 8.f * Self.Swipe);
	Put(Small::Spider, Body);
	for (int32 I = 0; I < hz::vermin::Legs; ++I)
	{
		// The dead ones fold up like a hand.
		Joint Leg = hz::vermin::leg(I, Self.Stride, bLives ? FMath::Min(1.f, Self.Pace) : 0.f, bLives ? Self.Draw : 0.f, Self.Swipe);
		if (Self.Roll > 0.01f) { Leg = Leg * Joint::make({}, 0, 38.f * Self.Roll); }
		Put(Small::Leg, Body * Leg);
	}
}

void AHorizonBeasts::DrawDead(const hz::fray::Animal& Who, const FLook& Self, const FTransform& Whole, float Seed, float Sore)
{
	using hz::figure::Doing;
	using hz::figure::Pose;
	const bool bKeeper = Fray.kind() == hz::fray::kKeeper, bLives = Who.up_();
	Pose Now = hz::figure::pose(Doing::Stand, 0.f, bLives ? Seconds * 0.5f : 0.f, Seed);
	Pose Going = hz::figure::pose(Doing::Walk, Self.Stride, Seconds, Seed);
	hz::figure::shorten(Going);
	Now.towards(Going, FMath::Min(1.f, Self.Pace));
	// One arm hangs. The other knows what it is for.
	Now.v[Pose::Nod] += 12.f;
	Now.v[Pose::Tilt] += 9.f * FMath::Sin(Seed * 5.f);
	const float Lift = 148.f * Self.Draw + 58.f * Self.Swipe, Free = 1.f - FMath::Max(Self.Draw, Self.Swipe);
	Now.v[Pose::ShoulderR] = Now.v[Pose::ShoulderR] * Free + Lift;
	Now.v[Pose::ElbowR] = Now.v[Pose::ElbowR] * Free + 34.f * Self.Draw + 8.f * Self.Swipe;
	if (!bKeeper)
	{
		Now.v[Pose::ShoulderL] = Now.v[Pose::ShoulderL] * Free + Lift * 0.9f;
		Now.v[Pose::ElbowL] = Now.v[Pose::ElbowL] * Free + 30.f * Self.Draw + 8.f * Self.Swipe;
	}
	Now.v[Pose::Bend] += -12.f * Self.Draw + 26.f * Self.Swipe;
	const hz::figure::Body B = hz::figure::assemble(Now, 0);
	const FLinearColor Flesh = bKeeper ? FLinearColor(0.3f, 0.34f, 0.36f) : FLinearColor(0.33f, 0.31f, 0.22f), Cloth = FMath::Lerp(bKeeper ? FLinearColor(0.07f, 0.085f, 0.12f) : FLinearColor(0.1f, 0.085f, 0.06f), FLinearColor(0.5f, 0.06f, 0.03f), Sore * 0.4f);
	auto Add = [&](Bit Which, const Joint& J, const FLinearColor& Dye) { Bits[static_cast<int32>(Which)].Add(FHorizonCrowd::Place(J, Whole), Dye); };
	Add(Bit::Torso, B.torso, Cloth);
	Add(Bit::Skirt, B.hips, Cloth * 0.8f);
	Add(Bit::Head, B.head, Flesh);
	Add(Bit::LongHair, B.head, FLinearColor(0.2f, 0.2f, 0.18f));
	if (bLives) { Add(Bit::Eyes, B.head, bKeeper ? FLinearColor(6.f, 10.f, 14.f) : FLinearColor(4.f, 11.f, 5.f)); }
	for (int32 I = 0; I < 2; ++I)
	{
		Add(Bit::UpperArm, B.upperArm[I], Cloth);
		Add(Bit::Forearm, B.forearm[I], Cloth * 0.9f);
		Add(Bit::Hand, B.hand[I], Flesh);
		Add(Bit::Shoe, B.shoe[I], Flesh * 0.5f);
	}
	// Point forward from the fist.
	if (bKeeper) { Kits[static_cast<int32>(Kit::Sword)].Add(FHorizonCrowd::Place(B.hand[1] * Joint::make({ 0, 0, -6 }, 92.f), Whole), FLinearColor(0.55f, 0.6f, 0.65f)); }
}

void AHorizonBeasts::DrawTough(const hz::fray::Animal& Who, const FLook& Self, const FVector& At, float Seed, float Sore)
{
	using hz::figure::Pose;
	const bool bArmed = Fray.kind() == hz::fray::kToughs;
	Pose Now = Who.up_() ? hz::figure::brawl(Self.Stride, Self.Pace, Self.Draw, Self.Swipe, Seconds, Seed, bArmed) : hz::figure::pose(hz::figure::Doing::Stand, 0.f, 0.f, Seed);
	if (Who.mood == Mood::Flee) { Now = hz::figure::pose(hz::figure::Doing::Walk, Self.Stride, Seconds, Seed); }
	Now.v[Pose::Bend] -= 14.f * Sore;
	const float Roll = Self.Roll + 0.07f * Sore;
	if (Whom >= 0 && Folk.IsValid())
	{
		// It is somebody, with a face and clothes of their own.
		Folk->Hold(Whom, At, Self.Yaw, Now, Roll);
		return;
	}
	const float Tall = 0.97f + 0.1f * FMath::Frac(Seed * 1.7f);
	const FTransform Whole(FRotator(-87.0 * Roll, Self.Yaw, 0), At + FVector(0, 0, 13.0 * Self.Roll), FVector(Tall));
	const hz::figure::Body B = hz::figure::assemble(Now, 0);
	const FLinearColor Coats[] = { FLinearColor(0.1f, 0.075f, 0.05f), FLinearColor(0.06f, 0.075f, 0.055f), FLinearColor(0.11f, 0.05f, 0.04f), FLinearColor(0.07f, 0.07f, 0.085f) }, Skins[] = { FLinearColor(0.58f, 0.35f, 0.24f), FLinearColor(0.42f, 0.23f, 0.14f), FLinearColor(0.5f, 0.29f, 0.2f) };
	const int32 One = FMath::FloorToInt32(FMath::Abs(Seed));
	const FLinearColor Cloth = FMath::Lerp(Coats[One % 4], FLinearColor(0.5f, 0.06f, 0.03f), Sore * 0.4f), Flesh = Skins[One % 3], Legs(0.06f, 0.05f, 0.04f), Hair(0.05f, 0.03f, 0.018f);
	auto Add = [&](Bit Which, const Joint& J, const FLinearColor& Dye) { Bits[static_cast<int32>(Which)].Add(FHorizonCrowd::Place(J, Whole), Dye); };
	Add(Bit::Torso, B.torso, Cloth);
	Add(Bit::Hem, B.hips, Cloth * 0.85f);
	Add(Bit::Head, B.head, Flesh);
	Add(Bit::Eyes, B.head, Flesh);
	Add(Bit::Hair, B.head, Hair);
	if (One % 3) { Add(Bit::Beard, B.head, Hair); }
	if (One % 2) { Add(Bit::Hat, B.head, Cloth * 0.7f); }
	for (int32 I = 0; I < 2; ++I)
	{
		Joint Fist = B.hand[I];
		Fist.z = Fist.z * 0.68f;
		Add(Bit::UpperArm, B.upperArm[I], Cloth);
		Add(Bit::Forearm, B.forearm[I], Cloth * 0.9f);
		Add(Bit::Hand, Fist, Flesh);
		Add(Bit::Thigh, B.thigh[I], Legs);
		Add(Bit::Shin, B.shin[I], Legs);
		Add(Bit::Shoe, B.shoe[I], FLinearColor(0.05f, 0.03f, 0.02f));
	}
	if (!bArmed || !Who.up_()) { return; }
	// A cudgel, held near its end.
	Joint Stick = B.hand[1] * Joint::make({ 0, 0, -6 }, 92.f);
	Stick.at = Stick.point({ 0, 0, 30 });
	Stick.z = Stick.z * 0.6f;
	Kits[static_cast<int32>(Kit::Staff)].Add(FHorizonCrowd::Place(Stick, Whole), FLinearColor(0.8f, 0.7f, 0.6f));
}

// What the player holds, seen over their own hands.
void AHorizonBeasts::DrawHands()
{
	if (Ready <= 0.f || !Kits[0].Part.IsValid() || !CanFight()) { return; }
	const int32 Form = Whom >= 0 && !bSettled ? Bare : GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->GetRegion()->inHand();
	const FGrip Grip = GripOf(Form);
	const FTransform View(Look, Eye);
	const double Sway = FMath::Sin(Seconds * 1.7f) * 0.8 - 30.0 * (1.0 - FMath::Min(1.f, Ready / 0.5f));
	auto Hold = [&](Kit Which, const FRotator& Turn, const FVector& At, double Scale = 1.0) { Kits[static_cast<int32>(Which)].Add(FTransform(Turn, At, FVector(Scale)) * View, FLinearColor::White); };
	if (IsBow(Form))
	{
		const double Drawn01 = FMath::Clamp((SinceStrike - 0.4) / 0.9, 0.0, 1.0);
		Hold(Kit::Bow, FRotator(0, 0, 14.0 + 60.0 * Raised), FVector(58.0, -9.0, -12.0 + Sway));
		if (SinceStrike > 0.4f && Raised < 0.3f) { Hold(Kit::Arrow, FRotator::ZeroRotator, FVector(58.0 - 14.0 * Drawn01, -7.0, -10.0 + Sway)); }
		return;
	}
	// Up over the right shoulder, down across to the left, and back. Or held across, to keep something off.
	const double T = SinceStrike / Grip.Every, Swing = T < 0.38 ? 1.0 - FMath::Square(1.0 - T / 0.38) : FMath::Max(0.0, 1.0 - (T - 0.38) / 0.62);
	const double Cross = Raised;
	if (Form == Bare)
	{
		// Two fists. The right one does the work, and both come up to keep something off.
		if (!Bits[0].Part.IsValid()) { return; }
		for (int32 I = 0; I < 2; ++I)
		{
			const double Out = I ? Swing : 0.0, Side2 = I ? 1.0 : -1.0;
			const FVector Spot(38.0 + 30.0 * Out - 6.0 * Cross + (I ? 0.0 : 7.0), Side2 * (17.0 - 13.0 * Out - 6.0 * Cross), -24.0 + 14.0 * Out + 15.0 * Cross + Sway);
			// The arm hangs along its own Z, so it is swung up until it points ahead.
			const float Lift = F(128.0 - 36.0 * Out + 26.0 * Cross);
			const Joint Arm = Joint::make({ F(Spot.X), F(Spot.Y), F(Spot.Z) }, Lift, 0.f, F(-Side2 * 14.0 * (1.0 - Out)));
			Joint Fist = Arm;
			Fist.z = Fist.z * 0.68f;
			Joint Sleeve = Arm;
			Sleeve.at = Arm.point({ 0, 0, 24 });
			Bits[static_cast<int32>(Bit::Hand)].Add(FHorizonCrowd::Place(Fist, View), FLinearColor(0.55f, 0.33f, 0.22f));
			Bits[static_cast<int32>(Bit::Forearm)].Add(FHorizonCrowd::Place(Sleeve, View), FLinearColor(0.16f, 0.12f, 0.08f));
		}
		return;
	}
	// A stick is as long as a person, and is held pointing ahead.
	const bool bStick = Grip.Shown == Kit::Staff;
	const FRotator Turn = FRotator(bStick ? -52.0 - 38.0 * Swing : -28.0 - 62.0 * Swing, -24.0 * Swing, 16.0 - 62.0 * Swing) * (1.0 - Cross) + FRotator(-12.0, 0.0, -68.0) * Cross;
	const FVector At = FVector(42.0 + 18.0 * Swing, 25.0 - 26.0 * Swing, -30.0 + 6.0 * Swing) * (1.0 - Cross) + FVector(46.0, 20.0, -14.0) * Cross + FVector(0, 0, Sway);
	Hold(Grip.Shown, Turn, At, Grip.Size);
}
