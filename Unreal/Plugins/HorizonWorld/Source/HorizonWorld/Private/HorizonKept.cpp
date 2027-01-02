#include "HorizonKept.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HorizonCountry.h"
#include "HorizonTownSubsystem.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "horizon/region.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(HorizonKept)

namespace
{
constexpr double KeptReach = 9000.0;
constexpr double Paces = 300.0, TooNear = 190.0;      // how far behind somebody the black dog keeps, and how near anybody gets to it
const FLinearColor Blackest(0.004f, 0.004f, 0.005f);

/** As high as a hip. */
double OmenSize() { return 92.0 / hz::figure::backOf(hz::figure::kDog); }

int32 ShapeOf(hz::Kin Kind)
{
	using K = hz::Kin;
	switch (Kind)
	{
	case K::Cat: return hz::figure::kCat;
	case K::Horse: return hz::figure::kHorse;
	case K::Falcon: return hz::figure::kFalcon;
	case K::Pig: case K::Boar: return static_cast<int32>(hz::Beast::Boar);
	case K::Wolf: return static_cast<int32>(hz::Beast::Wolf);
	case K::Bear: return static_cast<int32>(hz::Beast::Bear);
	case K::Deer: return static_cast<int32>(hz::Beast::Deer);
	case K::Goat: return static_cast<int32>(hz::Beast::Goat);
	case K::Aurochs: return static_cast<int32>(hz::Beast::Aurochs);
	case K::Gryphon: return static_cast<int32>(hz::Beast::Gryphon);
	case K::Serpent: return hz::figure::kSerpent;
	default: return hz::figure::kDog;
	}
}

// The coats that the simulation has words for, in its order.
FLinearColor CoatOf(int32 Shape, int32 Coat, bool bPig = false)
{
	static const FLinearColor Dogs[] = { FLinearColor(0.2f, 0.19f, 0.18f), FLinearColor(0.24f, 0.13f, 0.06f), FLinearColor(0.03f, 0.028f, 0.027f), FLinearColor(0.42f, 0.3f, 0.13f) };
	static const FLinearColor Cats[] = { FLinearColor(0.45f, 0.19f, 0.05f), FLinearColor(0.025f, 0.023f, 0.023f), FLinearColor(0.19f, 0.15f, 0.1f), FLinearColor(0.14f, 0.13f, 0.13f) };
	static const FLinearColor Horses[] = { FLinearColor(0.15f, 0.07f, 0.03f), FLinearColor(0.32f, 0.32f, 0.33f), FLinearColor(0.24f, 0.09f, 0.03f), FLinearColor(0.03f, 0.027f, 0.026f) };
	if (bPig) { return FLinearColor(0.48f, 0.27f, 0.21f) * (0.85f + 0.1f * Coat); }
	if (Shape == hz::figure::kDog) { return Dogs[Coat % 4]; }
	if (Shape == hz::figure::kCat) { return Cats[Coat % 4]; }
	if (Shape == hz::figure::kHorse) { return Horses[Coat % 4]; }
	constexpr float Light[] = { 0.6f, 1.45f, 0.95f, 1.1f };
	const hz::figure::V3& C = hz::figure::frame(Shape).colour;
	return FLinearColor(C.x, C.y, C.z) * Light[Coat % 4];
}
}

AHorizonKept::AHorizonKept()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;  // after the player has moved, so that a mount stays under them
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

float AHorizonKept::GetBack(int32 Kin) { return hz::figure::backOf(ShapeOf(static_cast<hz::Kin>(Kin))); }

bool AHorizonKept::FindPet(int32 Id, FVector& Out) const
{
	const FPet* Pet = Pets.Find(Id);
	if (!Pet || Pet->bNew) { return false; }
	Out = Pet->At;
	return true;
}

bool AHorizonKept::PickPet(const FVector& Near, double Reach, int32& OutKin, FVector& Out) const
{
	int32 Seen = 0;
	for (const TPair<int32, FPet>& Each : Pets)
	{
		if (Each.Value.bNew || Each.Value.Rest > 0.5f || FVector::DistSquared(Each.Value.At, Near) > Reach * Reach || FMath::RandHelper(++Seen) > 0) { continue; }
		OutKin = Each.Value.Kin;
		Out = Each.Value.At;
	}
	return Seen > 0;
}

bool AHorizonKept::FindOmen(FVector& Out) const
{
	if (Omen.bNew) { return false; }
	Out = Omen.At;
	return true;
}

// Four paces behind somebody, from eight in the evening until five. When they stop, it stops. When they are indoors it waits
// outside, facing the door. Whoever walks up to it finds that it isn't there.
void AHorizonKept::DrawOmen(float DeltaTime, const FVector& Eye, const FRotator& View, const FVector& Feet, bool bPlayer)
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::Omen& Sign = Sim->GetRegion()->omen();
	const hz::Town& Here = *Sim->GetTown();
	const float Hour = Sim->GetHour();
	const bool bMe = Sign.soul == hz::kPlayerSoul;
	const double Now = GetWorld()->GetTimeSeconds();
	if (Sign.state != hz::DogState::Near || (Hour < 20.f && Hour >= 5.f) || Sim->IsInside() || (bMe && !bPlayer)) { Omen = FPet(); return; }
	if (Now < Omen.Until) { return; }

	const FVector Origin = Sim->GetTownOrigin(Town);
	FVector Leader = Feet;
	float LeaderYaw = static_cast<float>(View.Yaw);
	if (!bMe)
	{
		const FHorizonStanding* Who = nullptr;
		for (const FHorizonStanding& P : Sim->GetStanding()) { if (Here.people()[static_cast<size_t>(P.Id)].soul == Sign.soul) { Who = &P; break; } }
		if (!Who) { Omen = FPet(); return; }
		Leader = Who->Location;
		LeaderYaw = Who->Yaw;
	}
	// Whichever house they are in.
	const hz::Place* Home = nullptr;
	const double X = (Leader.X - Origin.X) / (hz::kTile * 100.0), Y = (Leader.Y - Origin.Y) / (hz::kTile * 100.0);
	for (const hz::Place& Pl : Here.places()) { if (!Pl.outdoor && Pl.built && X >= Pl.tx && Y >= Pl.ty && X < Pl.tx + Pl.tw && Y < Pl.ty + Pl.th) { Home = &Pl; break; } }
	FVector To = Leader;
	double Stop = Paces;
	if (Home)
	{
		const FVector Out = Home->facing == 0 ? FVector(0, 1, 0) : Home->facing == 1 ? FVector(-1, 0, 0) : Home->facing == 2 ? FVector(0, -1, 0) : FVector(1, 0, 0);
		To = Origin + FVector(Home->doorX + 0.5, Home->doorY + 0.5, 0) * (hz::kTile * 100.0) + Out * 110.0;
		Stop = 12.0;
		Omen.Face = static_cast<float>((-Out).Rotation().Yaw);
	}
	auto Ground = [&](const FVector& At)
	{
		return Sim->GetDistanceToTown(At) < 0.f ? Origin.Z - UHorizonTownSubsystem::StreetDrop : static_cast<double>(FMath::Max(Sim->GetLandHeight(At), Sim->GetWaterHeight(At) - 40.f));
	};
	const FVector Gap(To.X - Omen.At.X, To.Y - Omen.At.Y, 0);
	const double Far = Gap.Size();
	if (Omen.bNew || Far > 2500.0)
	{
		// It was there already when somebody looked round. Nobody sees it come.
		FVector At = Home ? To : To - FRotator(0, LeaderYaw, 0).Vector() * Stop;
		At.Z = Ground(At);
		const FVector Seen = At + FVector(0, 0, 60) - Eye;
		Omen.bNew = true;
		if (Seen.Size() > KeptReach || Seen.Size() < TooNear * 1.3 || (Seen.Size() < 3500.0 && (Seen.GetSafeNormal() | View.Vector()) > 0.35)) { return; }
		Omen.At = At;
		Omen.Yaw = Home ? Omen.Face : LeaderYaw;
		Omen.Speed = Omen.Pace = Omen.Rest = Omen.Still = 0.f;
		Omen.bNew = false;
	}
	else
	{
		const bool bGoes = Omen.Speed > 5.f ? Far > Stop : Far > Stop + 45.0;
		Omen.Speed = FMath::FInterpTo(Omen.Speed, bGoes ? FMath::Clamp(static_cast<float>(Far - Stop) * 2.5f, 50.f, 900.f) : 0.f, DeltaTime, 6.f);
		if (Omen.Speed < 4.f) { Omen.Speed = 0.f; }
		Omen.At += Gap.GetSafeNormal() * FMath::Min<double>(Omen.Speed * DeltaTime, FMath::Max(0.0, Far - Stop * 0.95));
		const float Face = Home && Far < 60.0 ? Omen.Face : static_cast<float>(Gap.Rotation().Yaw);
		Omen.Yaw = FRotator::NormalizeAxis(Omen.Yaw + FRotator::NormalizeAxis(Face - Omen.Yaw) * (1.f - FMath::Exp(-DeltaTime * 5.f)));
		Omen.At.Z = FMath::FInterpTo(Omen.At.Z, Ground(Omen.At), DeltaTime, 9.f);
	}
	if (bPlayer && FVector::Dist2D(Omen.At, Feet) < TooNear) { Omen = FPet(); Omen.Until = Now + 25.0; return; }

	const float Time = static_cast<float>(FMath::Fmod(Now, 36000.0));
	Omen.Still = Omen.Speed > 8.f ? 0.f : Omen.Still + DeltaTime;
	const double Size = OmenSize();
	const float Speed = Omen.Speed / static_cast<float>(Size), Stroll = hz::figure::strideOf(hz::figure::kDog, 1.f) * 0.9f, Quick = 1.f - FMath::Exp(-DeltaTime * 3.f);
	const float Pace = Speed < Stroll * 1.5f ? FMath::Min(1.f, Speed / (Stroll * 0.6f)) : 1.f + FMath::Clamp((Speed / Stroll - 1.5f) / 1.5f, 0.f, 1.f);
	Omen.Pace += (Pace - Omen.Pace) * Quick;
	Omen.Rest += ((Home && Omen.Still > 40.f ? 1.f : 0.f) - Omen.Rest) * Quick * 0.5f;
	Omen.Stride = FMath::Frac(Omen.Stride + Speed * DeltaTime / FMath::Max(1.f, hz::figure::strideOf(hz::figure::kDog, Omen.Pace)));
	Draw(hz::figure::kDog, Blackest, FTransform(FRotator(0, Omen.Yaw, 0), Omen.At, FVector(Size)), hz::figure::assemble(hz::figure::kDog, Omen.Stride, Omen.Pace, 0.f, Omen.Rest, Time, 4.f), false);
}

int32 AHorizonKept::FindFacing(const FVector& Eye, const FVector& Direction) const
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	int32 Mount = -1;
	if (Sim) { Sim->GetMount(Mount); }
	int32 Best = -1;
	double BestDot = 0.88;
	for (const TPair<int32, FPet>& Each : Pets)
	{
		if (Each.Value.bNew || Each.Key == Mount) { continue; }
		const FVector To = Each.Value.At + FVector(0, 0, 50) - Eye;
		const double Dot = To.GetSafeNormal() | Direction;
		if (To.Size() < 300.0 && Dot > BestDot) { BestDot = Dot; Best = Each.Key; }
	}
	return Best;
}

void AHorizonKept::Stage(int32 Shape, int32 Coat, const FTransform& Where, float Graze, bool bSaddle, bool bFlies) { Shown.Add({ Shape, Coat, Where, Graze, bSaddle, bFlies }); }

void AHorizonKept::Draw(int32 Shape, const FLinearColor& Coat, const FTransform& Whole, const hz::figure::BeastBody& Body, bool bSaddle, bool bReins)
{
	using hz::figure::Limb;
	if (!Skin)
	{
		Skin = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Horizon/M_Folk.M_Folk"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Skin) { Skin = UMaterial::GetDefaultMaterial(MD_Surface); }
		for (TArray<FHorizonCrowd>& Each : Kinds) { Each.SetNum(hz::figure::kBeastShapes); }
		Made.Init(false, hz::figure::kBeastShapes);
		Saddles.Make(this, hz::figure::saddle(), Skin);
		Bridles.Make(this, hz::figure::bridle(), Skin, false);
		Reins.Make(this, hz::figure::reins(), Skin, false);
	}
	if (!Made[Shape])
	{
		Made[Shape] = true;
		for (int32 L = 0; L < hz::figure::Limbs; ++L) { Kinds[L][Shape].Make(this, hz::figure::shape(Shape, static_cast<Limb>(L)), Skin); }
	}
	const hz::figure::Frame& Build = hz::figure::frame(Shape);
	auto Put = [&](Limb Which, const hz::figure::Joint& J) { Kinds[static_cast<int32>(Which)][Shape].Add(FHorizonCrowd::Place(J, Whole), Coat); };
	Put(Limb::Trunk, Body.trunk);
	Put(Limb::Head, Body.head);
	Put(Limb::Tail, Body.tail);
	for (int32 L = 0; L < 4; ++L)
	{
		Put(L < 2 ? Limb::Fore : Limb::Hind, Body.leg[L]);
		Put(L < 2 ? Limb::ForeShin : Limb::HindShin, Body.shin[L]);
	}
	if (Build.wings) { Put(Limb::Wing, Body.wing[0]); Put(Limb::Wing, Body.wing[1]); }
	if (!bSaddle) { return; }
	Saddles.Add(FHorizonCrowd::Place(Body.trunk, Whole), FLinearColor::White);
	Bridles.Add(FHorizonCrowd::Place(Body.head, Whole), FLinearColor::White);
	// With its head in the grass, they would stand up in the air.
	if (bReins) { Reins.Add(FHorizonCrowd::Place(Body.head, Whole), FLinearColor::White); }
}

void AHorizonKept::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::Region* Region = Sim ? Sim->GetRegion() : nullptr;
	const hz::Town* Here = Sim ? Sim->GetTown() : nullptr;
	if (!Region || !Here) { return; }
	const double Now = GetWorld()->GetTimeSeconds();
	const float Time = static_cast<float>(FMath::Fmod(Now, 36000.0));
	if (Town != Sim->GetTownIndex())
	{
		Town = Sim->GetTownIndex();
		for (TPair<int32, FPet>& Each : Pets) { Each.Value.Until = 0.0; }
	}
	FVector Eye = GetActorLocation(), Feet = Eye, Going = FVector::ZeroVector;
	FRotator View = FRotator::ZeroRotator;
	bool bPlayer = false, bFlying = false;
	if (const APlayerController* Mind = GetWorld()->GetFirstPlayerController())
	{
		Mind->GetPlayerViewPoint(Eye, View);
		Feet = Eye - FVector(0, 0, 165);
		if (const APawn* Pawn = Mind->GetPawn())
		{
			bPlayer = true;
			Feet = Pawn->GetActorLocation() - FVector(0, 0, 90);
			Going = Pawn->GetVelocity();
		}
	}
	const FVector Origin = Sim->GetTownOrigin(Town);
	const bool bInside = Sim->IsInside(), bInTown = Sim->GetDistanceToTown(Feet) < 0.f;
	int32 Mount = -1;
	Sim->GetMount(Mount);

	// Whoever has a dog at their heels.
	TMap<int32, const FHorizonStanding*> People;
	for (const TPair<int32, FPet>& Each : Pets) { if (Each.Value.Owner >= 0) { People.Add(Each.Value.Owner, nullptr); } }
	if (!People.IsEmpty()) { for (const FHorizonStanding& P : Sim->GetStanding()) { if (const FHorizonStanding** Found = People.Find(P.Id)) { *Found = &P; } } }

	Drawn = Along = 0;
	int32 Behind = 0;
	for (const hz::Animal& A : Region->kept().list)
	{
		const bool bMine = A.owner == hz::kPlayerSoul, bWith = bMine && A.with;
		if (!bWith && A.town != Town) { continue; }
		const int32 Shape = ShapeOf(A.kind);
		const bool bBig = hz::ridden(A.kind), bMount = bWith && A.id == Mount && bPlayer;
		if (bWith && (!bPlayer || (bInside && bBig))) { continue; }
		FPet& Pet = Pets.FindOrAdd(A.id);
		Pet.Seen = GFrameCounter;
		Pet.Kin = static_cast<int32>(A.kind);
		const float Seed = A.id * 7.31f, Near = bBig ? 230.f : Shape == hz::figure::kCat ? 90.f : 140.f;

		// Where it means to be. Asked only now and then, as things do not change that fast.
		FVector Leader = Feet;
		bool bFollows = bWith, bAsleep = false;
		float LeaderYaw = static_cast<float>(View.Yaw);
		if (!bWith)
		{
			if (Now >= Pet.Until || Pet.Until - Now > 3.0)
			{
				Pet.Until = Now + 0.8 + 0.4 * FMath::Frac(Seed);
				Pet.Owner = -1;
				Pet.bWaits = A.owner < 0;
				const hz::Id Where = Region->animalPlace(A.id);
				Pet.bHere = Where >= 0 && Where < static_cast<hz::Id>(Here->places().size());
				if (Pet.bHere)
				{
					if (A.kind == hz::Kin::Dog && A.owner >= 0 && !bMine)
					{
						for (const hz::Person& P : Here->people()) { if (P.soul == A.owner && P.alive && P.inTown) { Pet.Owner = P.id; break; } }
					}
					const hz::Place& Pl = Here->places()[static_cast<size_t>(Where)];
					const FVector Out = Pl.facing == 0 ? FVector(0, 1, 0) : Pl.facing == 1 ? FVector(-1, 0, 0) : Pl.facing == 2 ? FVector(0, -1, 0) : FVector(1, 0, 0), Side(-Out.Y, Out.X, 0);
					FVector Spot = Pl.outdoor ? FVector(Pl.tx + Pl.tw / 2.0, Pl.ty + Pl.th / 2.0, 0) * (hz::kTile * 100.0) : FVector(Pl.doorX + 0.5, Pl.doorY + 0.5, 0) * (hz::kTile * 100.0);
					// Horses stand where they are tied. Cats and the rest wander about the doorstep. One that waits keeps close to the door, and looks at it.
					const double Wide = Pet.bWaits ? 0.0 : bBig ? 30.0 : 260.0, Aside = (A.id % 2 ? 1.0 : -1.0) * (Pet.bWaits ? 70.0 : 230.0 + 110.0 * (A.id / 2 % 3));
					const float Slow = Time * 0.03f;
					Spot += Side * (Aside + Wide * FMath::PerlinNoise1D(Slow + Seed)) + Out * (20.0 + FMath::Abs(Wide * FMath::PerlinNoise1D(Slow + Seed + 51.f)));
					Pet.Goal = Origin + FVector(Spot.X, Spot.Y, -UHorizonTownSubsystem::StreetDrop);
					Pet.Face = static_cast<float>((Pet.bWaits ? -Out : bBig ? Side : Out).Rotation().Yaw);
				}
			}
			if (!Pet.bHere) { Pet.bNew = true; continue; }
			const FHorizonStanding* const* Found = Pet.Owner >= 0 ? People.Find(Pet.Owner) : nullptr;
			if (Pet.Owner >= 0 && !Found) { Pet.bNew = true; continue; }  // looked up from the next frame on
			if (Found && *Found)
			{
				bFollows = true;
				Leader = (*Found)->Location;
				LeaderYaw = (*Found)->Yaw;
				bAsleep = Here->people()[static_cast<size_t>(Pet.Owner)].act.kind == hz::Act::Sleep;
			}
		}
		else { Pet.bHere = true; }
		if (FVector::DistSquared(bFollows ? Leader : Pet.Goal, Eye) > FMath::Square(KeptReach)) { Pet.bNew = true; continue; }

		const FVector Was = Pet.At;
		const bool bFalcon = bWith && Shape == hz::figure::kFalcon && !bInside;
		const bool bSerpent = Shape == hz::figure::kSerpent;
		if (bMount)
		{
			Pet.At = Feet;
			Pet.Speed = static_cast<float>(Going.Size2D());
			Pet.Yaw = static_cast<float>(View.Yaw);
			const float Ground = bInTown ? static_cast<float>(Origin.Z) : FMath::Max(Sim->GetLandHeight(Feet), Sim->GetWaterHeight(Feet));
			bFlying = Shape == static_cast<int32>(hz::Beast::Gryphon) && Feet.Z > Ground + 120.f;
		}
		else if (bFalcon)
		{
			// It hangs in the air over the player, in wide circles.
			const double Turn = Time * 0.55 + Seed;
			Pet.At = Feet + FVector(FMath::Cos(Turn) * 900.0, FMath::Sin(Turn) * 900.0, 900.0 + 120.0 * FMath::Sin(Time * 0.23 + Seed));
			Pet.Yaw = static_cast<float>(FMath::RadiansToDegrees(Turn) + 90.0);
			Pet.Speed = 495.f;
		}
		else
		{
			FVector To = Pet.Goal;
			float Stop = 15.f;
			if (bFollows)
			{
				To = Leader;
				Stop = Near + (bWith ? 70.f * Behind : 0.f);
				if (bWith) { ++Behind; }
			}
			const FVector Gap(To.X - Pet.At.X, To.Y - Pet.At.Y, 0);
			const double Far = Gap.Size();
			if (Pet.bNew || Far > 4000.0 || FMath::Abs(To.Z - Pet.At.Z) > 2000.0)
			{
				const FRotator Aim(0, LeaderYaw + 150.f + 60.f * FMath::Frac(Seed * 3.7f), 0);
				Pet.At = bFollows ? To + Aim.Vector() * Stop : To;
				Pet.Speed = 0.f;
				if (Pet.bNew) { Pet.Yaw = bFollows ? LeaderYaw : Pet.Face; }
			}
			else
			{
				// It sets off when left behind, and then comes all the way.
				const bool bGoes = Pet.Speed > 5.f ? Far > Stop : Far > Stop * 1.35 + 20.0;
				const float Most = bFollows ? (bBig ? 2400.f : 900.f) : 90.f, Wanted = bGoes ? FMath::Clamp(static_cast<float>(Far - Stop) * 2.2f, 60.f, Most) : 0.f;
				Pet.Speed = FMath::FInterpTo(Pet.Speed, Wanted, DeltaTime, 5.f);
				if (Pet.Speed < 4.f) { Pet.Speed = 0.f; }
				const double Step = FMath::Min<double>(Pet.Speed * DeltaTime, FMath::Max(0.0, Far - Stop * 0.9));
				Pet.At += Gap.GetSafeNormal() * Step;
				float Face = Pet.Yaw;
				if (Pet.Speed > 20.f) { Face = static_cast<float>(Gap.Rotation().Yaw); }
				else if (!bFollows) { Face = Pet.Face; }
				Pet.Yaw = FRotator::NormalizeAxis(Pet.Yaw + FRotator::NormalizeAxis(Face - Pet.Yaw) * (1.f - FMath::Exp(-DeltaTime * (Pet.Speed > 20.f ? 7.f : 1.5f))));
			}
			// On the floor its leader stands on, or on the land.
			float Ground = static_cast<float>(To.Z);
			if (bWith && !bInside && !bInTown) { Ground = Sim->GetDistanceToTown(Pet.At) < 0.f ? static_cast<float>(Origin.Z) - UHorizonTownSubsystem::StreetDrop : FMath::Max(Sim->GetLandHeight(Pet.At), Sim->GetWaterHeight(Pet.At) - hz::figure::frame(Shape).shoulder * 0.9f); }
			if (bSerpent)
			{
				if (!Sim->GetCountry() || Sim->GetWaterHeight(Pet.At) < Sim->GetLandHeight(Pet.At) + 60.f) { Pet.bNew = true; continue; }
				Ground = Sim->GetWaterHeight(Pet.At) - 30.f;
			}
			Pet.At.Z = Pet.bNew ? Ground : FMath::FInterpTo(Pet.At.Z, static_cast<double>(Ground), DeltaTime, 9.f);
		}
		const bool bMoves = Pet.Speed > 8.f;
		Pet.Still = bMoves ? 0.f : Pet.Still + DeltaTime;
		const float Days = static_cast<float>(Region->now() / hz::kDay - A.born), Size = FMath::Lerp(0.45f, 1.f, FMath::Clamp(Days / (bBig ? 300.f : 120.f), 0.f, 1.f)) * (A.kind == hz::Kin::Pig ? 0.78f : 0.94f + 0.12f * FMath::Frac(Seed * 1.9f));
		const float Speed = Pet.bNew ? 0.f : Pet.Speed / Size, Stroll = hz::figure::strideOf(Shape, 1.f) * 0.9f;
		const float Pace = Speed < Stroll * 1.5f ? FMath::Min(1.f, Speed / (Stroll * 0.6f)) : 1.f + FMath::Clamp((Speed / Stroll - 1.5f) / 1.5f, 0.f, 1.f);
		const float Quick = Pet.bNew ? 1.f : 1.f - FMath::Exp(-DeltaTime * 3.f);
		const bool bLies = !bMount && !bFalcon && (bAsleep || (Pet.Still > 9.f && (Pet.bWaits || Shape == hz::figure::kDog || Shape == hz::figure::kCat) && FMath::PerlinNoise1D(Time * 0.02f + Seed) > -0.2f));
		const bool bEats = bBig && !bMount && Pet.Still > 3.f && FMath::PerlinNoise1D(Time * 0.05f + Seed * 3.f) > 0.f;
		Pet.Pace += (Pace - Pet.Pace) * Quick;
		Pet.Rest += ((bLies ? 1.f : 0.f) - Pet.Rest) * Quick;
		Pet.Graze += ((bEats ? 1.f : 0.f) - Pet.Graze) * Quick;
		Pet.Stride = FMath::Frac(Pet.Stride + Speed * DeltaTime / FMath::Max(1.f, hz::figure::strideOf(Shape, Pet.Pace)));
		Pet.bNew = false;
		if (bMount && Was.Equals(Pet.At, 0.01)) { Pet.Speed = 0.f; }

		const bool bWings = bFalcon || (bMount && bFlying);
		hz::figure::BeastBody Body = hz::figure::assemble(Shape, Pet.Stride, bWings ? 0.f : Pet.Pace, Pet.Graze, bWings ? 0.6f : Pet.Rest, Time, Seed);
		FRotator Aim(0, Pet.Yaw, 0);
		if (bWings)
		{
			const float Climb = bMount ? static_cast<float>(FMath::Clamp(Going.Z / 900.0, -1.0, 1.0)) : 0.f, Glide = bFalcon ? (FMath::PerlinNoise1D(Time * 0.3f + Seed) > -0.1f ? 1.f : 0.f) : FMath::Clamp(0.55f - Climb * 1.5f, 0.f, 1.f);
			Pet.Beat = FMath::Frac(Pet.Beat + DeltaTime * (bFalcon ? 2.6f : 1.1f));
			hz::figure::spread(Body, Shape, Pet.Beat, Glide);
			Aim = FRotator(Climb * 22.f, Pet.Yaw, bFalcon ? 24.f : 0.f);
		}
		Draw(Shape, CoatOf(Shape, A.coat, A.kind == hz::Kin::Pig), FTransform(Aim, Pet.At, FVector(Size)), Body, bWith && Shape == hz::figure::kHorse, Pet.Graze < 0.2f);
		++Drawn;
		Along += bWith;
	}
	DrawOmen(DeltaTime, Eye, View, Feet, bPlayer);
	for (const FStaged& S : Shown)
	{
		hz::figure::BeastBody Body = hz::figure::assemble(S.Shape, 0.1f, 0.f, S.Graze, S.bFlies ? 0.6f : 0.f, Time, static_cast<float>(S.Where.GetLocation().X));
		if (S.bFlies) { hz::figure::spread(Body, S.Shape, 0.2f, 0.6f); }
		Draw(S.Shape, S.Coat < 0 ? Blackest : CoatOf(S.Shape, S.Coat), S.Coat < 0 ? FTransform(S.Where.GetRotation(), S.Where.GetLocation(), FVector(OmenSize())) : S.Where, Body, S.bSaddle, S.Graze < 0.2f);
	}
	for (TArray<FHorizonCrowd>& Limb : Kinds) { for (FHorizonCrowd& Part : Limb) { Part.Flush(); } }
	Saddles.Flush();
	Bridles.Flush();
	Reins.Flush();
	for (auto It = Pets.CreateIterator(); It; ++It) { if (It.Value().Seen != GFrameCounter) { It.RemoveCurrent(); } }
}
