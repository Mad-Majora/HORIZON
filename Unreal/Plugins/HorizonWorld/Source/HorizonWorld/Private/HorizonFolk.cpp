#include "HorizonFolk.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HorizonFeast.h"
#include "HorizonReact.h"
#include "HorizonTownSubsystem.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "horizon/folk.h"
#include "horizon/region.h"
#include "horizon/town.h"

static_assert(static_cast<int>(hz::Folk::Count) == 13);  // hz::figure::kin() knows this many

using namespace hz::figure;

namespace
{
constexpr double NearReach = 6500.0, FarReach = 45000.0, FaceReach = 1600.0;  // centimetres

const FLinearColor ClothDyes[] = { FLinearColor(0.09f, 0.14f, 0.27f), FLinearColor(0.27f, 0.07f, 0.05f), FLinearColor(0.1f, 0.18f, 0.08f), FLinearColor(0.31f, 0.21f, 0.07f), FLinearColor(0.24f, 0.2f, 0.16f), FLinearColor(0.16f, 0.09f, 0.05f), FLinearColor(0.2f, 0.09f, 0.18f), FLinearColor(0.38f, 0.34f, 0.27f), FLinearColor(0.07f, 0.17f, 0.17f) };
const FLinearColor Trousers[] = { FLinearColor(0.12f, 0.09f, 0.06f), FLinearColor(0.09f, 0.085f, 0.08f), FLinearColor(0.2f, 0.16f, 0.11f), FLinearColor(0.07f, 0.08f, 0.1f) };
const FLinearColor Hairs[] = { FLinearColor(0.02f, 0.015f, 0.012f), FLinearColor(0.07f, 0.035f, 0.015f), FLinearColor(0.16f, 0.08f, 0.03f), FLinearColor(0.36f, 0.24f, 0.09f), FLinearColor(0.27f, 0.08f, 0.02f), FLinearColor(0.045f, 0.025f, 0.015f) };
const FLinearColor Skins[] = { FLinearColor(0.6f, 0.36f, 0.25f), FLinearColor(0.52f, 0.3f, 0.2f), FLinearColor(0.42f, 0.23f, 0.14f), FLinearColor(0.64f, 0.41f, 0.3f), FLinearColor(0.28f, 0.14f, 0.08f) };

Doing WorkOf(hz::BizKind Kind, int32 Id)
{
	using K = hz::PlaceKind;
	switch (Kind)
	{
	case K::Farm: case K::Pasture: return Doing::Dig;
	case K::Smithy: case K::Carpenter: case K::Builder: case K::Mine: case K::Woodcutter: return Doing::Hammer;
	case K::Mill: case K::Bakery: case K::Butcher: case K::Fishery: case K::Weaver: case K::Tailor: case K::Apothecary: return Doing::Knead;
	case K::Tavern: return Id % 2 ? Doing::Sweep : Doing::Talk;
	case K::Store: case K::Hall: case K::School: return Doing::Talk;
	default: return Doing::Stand;
	}
}

Doing DoingOf(const hz::Town& Town, const hz::Person& P, int32 Age)
{
	using A = hz::Act;
	switch (P.act.kind)
	{
	case A::Sleep: case A::RestSick: return Doing::Lie;
	case A::Eat: return Doing::Eat;
	case A::Drink: return Doing::Drink;
	case A::Jail: return Doing::Sit;
	case A::School: return Doing::Read;
	case A::Work: return P.business >= 0 ? WorkOf(Town.businesses()[static_cast<size_t>(P.business)].kind, P.id) : Doing::Stand;
	case A::Shop: case A::Visit: case A::Chat: case A::Court: case A::SeekWork: return Doing::Talk;
	case A::Worship: return Doing::Pray;
	case A::Mourn: return Doing::Mourn;
	case A::Play: return Age < 14 ? Doing::Play : Doing::Talk;
	case A::Chores: return P.id % 2 ? Doing::Sweep : Doing::Knead;
	case A::FightFire: return Doing::Throw;
	case A::Build: return Doing::Hammer;
	case A::Hobby:
		switch (P.hobby)
		{
		case hz::Hobby::Reading: case hz::Hobby::Sketching: case hz::Hobby::Dice: return Doing::Read;
		case hz::Hobby::Gardening: case hz::Hobby::Foraging: return Doing::Dig;
		case hz::Hobby::Carving: return Doing::Knead;
		default: return Doing::Stand;
		}
	default: return Doing::Stand;
	}
}
bool Seated(Doing D) { return D == Doing::Sit || D == Doing::Eat || D == Doing::Drink || D == Doing::Read; }
uint32 Mixed(int32 Id, uint32 Salt) { return HashCombine(::GetTypeHash(static_cast<uint32>(Id) * 7919u), ::GetTypeHash(Salt * 104729u)); }
}

AHorizonFolk::AHorizonFolk()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AHorizonFolk::BeginPlay()
{
	Super::BeginPlay();
	UMaterialInterface* Skin = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Horizon/M_Folk.M_Folk"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Skin) { Skin = UMaterial::GetDefaultMaterial(MD_Surface); }
	Hide = Skin;
	for (int32 I = 0; I < Bits; ++I) { Parts[I].Make(this, shape(static_cast<Bit>(I)), Skin, static_cast<Bit>(I) != Bit::Eyes); }
}

void AHorizonFolk::Hold(int32 Id, const FVector& At, float Yaw, const hz::figure::Pose& Pose, float Roll) { Helds.Add(Id, { At, Pose, Yaw, Roll }); }

void AHorizonFolk::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::Town* Here = Sim ? Sim->GetTown() : nullptr;
	Torches.Reset();
	Visitors = 0;
	if (!Here && Guests.IsEmpty()) { return; }
	if (Here && Town != Sim->GetTownIndex()) { Town = Sim->GetTownIndex(); Souls.Reset(); }
	const FVector Origin = Town < 0 ? FVector::ZeroVector : Sim->GetTownOrigin(Town);
	FVector Eye = GetActorLocation();
	const APawn* Player = nullptr;
	if (const APlayerController* Mind = GetWorld()->GetFirstPlayerController())
	{
		FRotator Unused;
		Mind->GetPlayerViewPoint(Eye, Unused);
		Player = Mind->GetPawn();
	}
	const float Time = static_cast<float>(GetWorld()->GetTimeSeconds());
	Near = Far = Others = 0;
	for (int32& N : Doings) { N = 0; }
	static const TArray<FHorizonStanding> Nobody;
	const TArray<FHorizonStanding>& Everyone = Here ? Sim->GetStanding() : Nobody;
	if (!Guests.IsEmpty() && !Torch.Part.IsValid())
	{
		Torch.Make(this, hz::react::wareShape(hz::react::Ware::Torch), Hide, false);
		for (int32 I = 0; I < hz::host::Kits; ++I) { Kits[I].Make(this, hz::host::kit(static_cast<hz::host::Kit>(I)), Hide, false); }
	}

	for (int32 Row = 0; Row < Everyone.Num() + Guests.Num(); ++Row)
	{
		const FGuest* const Guest = Row < Everyone.Num() ? nullptr : &Guests[Row - Everyone.Num()];
		FHorizonStanding Stands;
		if (Guest) { Stands.Id = Guest->Id; Stands.Location = Guest->Held.At; }
		const FHorizonStanding& Now = Guest ? Stands : Everyone[Row];
		const hz::Town* const Home = Guest ? Sim->GetTown(Guest->Town) : Here;
		const double Away = FVector::Dist(Now.Location, Eye);
		if (Away > FarReach || !Home || Now.Id < 0 || Now.Id >= static_cast<int32>(Home->people().size())) { continue; }
		const hz::Person& P = Home->people()[static_cast<size_t>(Now.Id)];
		FSoul& Soul = Souls.FindOrAdd(Guest ? 1000000 + Now.Id : Now.Id);
		Visitors += Guest != nullptr;
		Soul.Seen = GFrameCounter;
		const int32 Age = Home->age(P);
		const float Seed = (Mixed(Now.Id, 1) % 1000) * 0.0137f;
		const float Grown = Age >= 18 ? 1.f : 0.42f + 0.58f * Age / 18.f;
		const hz::figure::Kin& Kin = hz::figure::kin(static_cast<int>(P.folk));
		const float Tall = Grown * static_cast<float>(hz::folkInfo(P.folk).height) * (P.female ? 0.95f : 1.01f) * (0.96f + 0.08f * (Mixed(Now.Id, 2) % 100) / 100.f);
		const bool bSkirt = P.female;
		Doing Does = Now.bWalking ? Doing::Walk : DoingOf(*Home, P, Age);
		if (Now.Feasting >= 0)
		{
			const hz::feast::Part Part = static_cast<hz::feast::Part>(Now.Feasting);
			Does = Part == hz::feast::Part::Dance ? Doing::Dance : Part == hz::feast::Part::Sit ? (Now.Id % 2 ? Doing::Eat : Doing::Drink) : Now.Id % 3 ? Doing::Clap : Doing::Talk;
			Soul.Rest = Now.Yaw;
			Soul.Arrived = P.arriveT;
		}
		if (Now.Trying >= 0)
		{
			constexpr Doing Ways[] = { Doing::Sit, Doing::Talk, Doing::Stand, Doing::Mourn };
			Does = Ways[Now.Trying];
			Soul.Rest = Now.Yaw;
			Soul.Arrived = P.arriveT;
		}
		if (Age < 1) { Does = Doing::Lie; }
		FVector At = Now.Location;
		const FHeld* Held = Guest ? &Guest->Held : Helds.Find(Now.Id);
		if (Held) { At = Held->At; Soul.Off = At - Now.Location; Soul.Roll = Held->Roll; Does = Doing::Stand; }
		else if (Soul.Roll > 0.02f) { Soul.Roll = FMath::Max(0.f, Soul.Roll - DeltaTime * 0.7f); At += Soul.Off; Does = Doing::Stand; }
		else if (!Soul.Off.IsNearlyZero(2.0))
		{
			Soul.Roll = 0.f;
			Soul.Off = Soul.Off.Size() > 3000.0 ? FVector::ZeroVector : Soul.Off.GetClampedToMaxSize(FMath::Max(0.0, Soul.Off.Size() - 140.0 * DeltaTime));
			At += Soul.Off;
			Does = Doing::Walk;
		}
		const bool bStrays = !Held && Does == Doing::Walk && !Soul.Off.IsNearlyZero(2.0);
		// Some of those at play chase around in a ring.
		const bool bChases = !Held && Does == Doing::Play && Age > 2 && Mixed(Now.Id, 10) % 5 < 2;
		if (bChases)
		{
			const float Round = Time * 1.7f + Seed;
			At += FVector(FMath::Cos(Round), FMath::Sin(Round), 0) * 110.0;
			Does = Doing::Walk;
		}

		// Which way they face: where they walk, else whatever or whoever is beside them.
		const FVector Went = Soul.bNew ? FVector::ZeroVector : At - Soul.At;
		if (Held) { Soul.Rest = Held->Yaw; }
		else if (Now.bWalking || bChases || bStrays) { if (Went.SizeSquared2D() > 0.01) { Soul.Rest = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Went.Y, Went.X))); } }
		else if (Soul.Arrived != P.arriveT)
		{
			Soul.Arrived = P.arriveT;
			Soul.Rest = static_cast<float>(Mixed(Now.Id, 3) % 360);
			double Closest = Does == Doing::Talk ? 0.0 : 160.0;
			if (P.act.place >= 0)
			{
				const hz::Place& Pl = Home->places()[static_cast<size_t>(P.act.place)];
				const float Floor = static_cast<float>(FMath::RoundToInt32((At.Z - Origin.Z) / UHorizonTownSubsystem::FloorHeight));
				for (const hz::Furn& F : Pl.furniture)
				{
					if (static_cast<float>(Pl.rooms[static_cast<size_t>(F.room)].floor) != Floor) { continue; }
					const FVector Middle = Origin + FVector(F.x + F.w / 2, F.y + F.h / 2, 0) * 100.0;
					const double Off = FVector::Dist2D(Middle, At);
					if (Off < Closest) { Closest = Off; Soul.Rest = static_cast<float>((Middle - At).Rotation().Yaw); }
				}
			}
			if (Does == Doing::Talk || Does == Doing::Stand || Does == Doing::Play)
			{
				double Beside = 350.0;
				for (const FHorizonStanding& Other : Everyone)
				{
					const double Off = FVector::Dist(Other.Location, At);
					if (Other.Id != Now.Id && Off < Beside && Off > 20.0) { Beside = Off; Soul.Rest = static_cast<float>((Other.Location - At).Rotation().Yaw); }
				}
			}
		}
		float Seat = 45.f, Wanted = Soul.Rest;
		if (Does == Doing::Lie)
		{
			// Along the bed, with the head at its near end.
			Seat = 6.f;
			const FVector In = (At - Origin) / 100.0;
			if (P.act.place >= 0)
			{
				for (const hz::Furn& F : Home->places()[static_cast<size_t>(P.act.place)].furniture)
				{
					if ((F.kind != hz::FurnKind::Bed && F.kind != hz::FurnKind::DoubleBed) || In.X < F.x || In.Y < F.y || In.X > F.x + F.w || In.Y > F.y + F.h) { continue; }
					Seat = 45.f;
					Wanted = F.w < F.h ? 90.f : 0.f;
					if (F.w < F.h) { At.Y = Origin.Y + (F.y + F.h * 0.46) * 100.0; } else { At.X = Origin.X + (F.x + F.w * 0.46) * 100.0; }
				}
			}
			Soul.Yaw = Wanted;
		}
		// People turn to someone who comes up to them.
		const FVector ToPlayer = Player ? Player->GetActorLocation() - At : FVector(UE_BIG_NUMBER);
		const bool bMet = Player && ToPlayer.Size2D() < 230.0 && FMath::Abs(ToPlayer.Z) < 200.0;
		if (bMet && (Does == Doing::Stand || Does == Doing::Talk)) { Wanted = static_cast<float>(ToPlayer.Rotation().Yaw); }
		// Somebody who has lost something looks about for it, and stops with a hand to their head.
		const bool bLost = !Held && !Guest && Sim->IsForgetting(Now.Id) && (Does == Doing::Stand || Does == Doing::Talk || Does == Doing::Walk);
		if (bLost && Does != Doing::Walk && !bMet) { Wanted += 70.f * FMath::PerlinNoise1D(Time * 0.13f + Seed); }
		const float Quick = 1.f - FMath::Exp(-DeltaTime * (bLost && Does != Doing::Walk ? 2.f : 6.f));
		Soul.Yaw = Soul.bNew ? Wanted : FRotator::NormalizeAxis(Soul.Yaw + FRotator::NormalizeAxis(Wanted - Soul.Yaw) * Quick);
		if (Went.Size2D() < 300.0) { Soul.Stride = FMath::Frac(Soul.Stride + static_cast<float>(Went.Size2D()) / (StrideLength * Tall * (bSkirt ? SkirtStride : 1.f))); }
		Soul.At = At;
		Soul.bNew = false;

		const FLinearColor Cloth = ClothDyes[Mixed(Now.Id, 4) % UE_ARRAY_COUNT(ClothDyes)];
		const FRotator Turned(-87.0 * Soul.Roll, Soul.Yaw, 0);
		const FVector Rests = At + FVector(0, 0, 13.0 * Soul.Roll);
		const FTransform Whole(Turned, Rests, FVector(Tall)), Broad(Turned, Rests, FVector(Tall * Kin.wide, Tall * Kin.wide, Tall));
		if (Away > NearReach)
		{
			Soul.bPosed = false;
			if (Does == Doing::Lie) { continue; }  // indoors and out of sight
			Parts[static_cast<int32>(Bit::Far)].Add(Broad, Cloth);
			++Far;
			continue;
		}
		++Near;
		Others += P.folk != hz::Folk::Human;
		++Doings[static_cast<int32>(Does)];

		Pose Target = pose(Does, Soul.Stride, Time, Seed);
		if (bSkirt && Target.v[Pose::KneeL] > 100.f && Does == Doing::Play) { Target = pose(Does, Soul.Stride, Time, Seed + 0.0137f); }  // no squatting in a long skirt
		if (bSkirt && Does == Doing::Walk) { shorten(Target); }
		if (bSkirt && Does == Doing::Dance) { for (const int32 Bend : { Pose::HipL, Pose::HipR, Pose::KneeL, Pose::KneeR }) { Target.v[static_cast<size_t>(Bend)] *= 0.45f; } }  // small steps
		if (Held) { Target = Held->Pose; if (bSkirt) { shorten(Target); } }
		else if (Player && ToPlayer.Size() < 420.0 && Does != Doing::Lie && Does != Doing::Pray && Does != Doing::Walk)
		{
			const float Turn = FRotator::NormalizeAxis(static_cast<float>(ToPlayer.Rotation().Yaw) - Soul.Yaw);
			if (FMath::Abs(Turn) < 85.f) { Target.v[Pose::Turn] = FMath::Clamp(Turn, -60.f, 60.f) - Target.v[Pose::Twist]; Target.v[Pose::Nod] *= 0.3f; }
		}
		if (bLost)
		{
			if (!bMet) { Target.v[Pose::Turn] = 48.f * FMath::Sin(Time * 0.7f + Seed); }
			if (Does != Doing::Walk && FMath::PerlinNoise1D(Time * 0.11f + Seed * 2.f) > -0.05f) { Target.v[Pose::ShoulderR] = 82.f; Target.v[Pose::ElbowR] = 130.f; Target.v[Pose::OutR] = 12.f; Target.v[Pose::Nod] = 15.f; }
		}
		// Bodies ease from one thing into the next.
		if (Soul.bPosed) { Soul.Pose.towards(Target, 1.f - FMath::Exp(-DeltaTime * (Held ? 40.f : Does == Doing::Walk ? 14.f : 7.f))); }
		else { Soul.Pose = Target; Soul.bPosed = true; }
		const bool bDown = Soul.Pose.v[Pose::Drop] > 0.5f, bLies = Soul.Pose.v[Pose::Recline] > 45.f;
		const Body B = assemble(Soul.Pose, Seat / Tall);

		auto Put = [&](Bit Which, const Joint& J, const FLinearColor& Color) { Parts[static_cast<int32>(Which)].Add(FHorizonCrowd::Place(J, Whole), Color); };
		// Broad people are broad in every limb, but their joints are where everybody's are.
		auto PutBroad = [&](Bit Which, Joint J, const FLinearColor& Color)
		{
			J.x = J.x * Kin.wide;
			J.y = J.y * Kin.wide;
			Put(Which, J, Color);
		};
		const hz::figure::V3& Own = Kin.hides[Mixed(P.house >= 0 ? P.house : Now.Id, 11) % 3];
		const FLinearColor Skin = Kin.hide ? FLinearColor(Own.x, Own.y, Own.z) * 0.85f : Skins[Mixed(P.house >= 0 ? P.house : Now.Id, 5) % 16 < 15 ? Mixed(P.house >= 0 ? P.house : Now.Id, 5) % 4 : 4];
		const float Grey = FMath::Clamp((Age - 42 - static_cast<int32>(Mixed(Now.Id, 6) % 12)) / 18.f, 0.f, 1.f);
		const FLinearColor Hair = FMath::Lerp(Hairs[P.hair % UE_ARRAY_COUNT(Hairs)], FLinearColor(0.42f, 0.41f, 0.4f), Grey);
		const FLinearColor Legs = Trousers[Mixed(Now.Id, 7) % UE_ARRAY_COUNT(Trousers)], Leather(0.07f, 0.04f, 0.022f), Wood(0.23f, 0.12f, 0.05f);
		PutBroad(Bit::Torso, B.torso, Cloth);
		// Children have large heads for their size.
		Joint Head = B.head;
		const float Large = Kin.head * (1.f + 0.42f * (1.f - Grown));
		Head.x = Head.x * Large;
		Head.y = Head.y * Large;
		Head.z = Head.z * Large;
		Put(Bit::Head, Head, Skin);
		if (Kin.lizard)
		{
			Put(Bit::Snout, Head, Skin);
			Put(Bit::Crest, Head, Skin * 0.55f);
		}
		else if (Away < FaceReach) { Put(Bit::Eyes, Head, Skin); }
		auto Ears = [&](Bit Which, float Size)
		{
			if (Size <= 0.f) { return; }
			// They grow out of the same spot, however long they are.
			const hz::figure::V3 Spot{ 0, 0, Which == Bit::TuftEars ? 27.f : 17.f };
			Joint J = Head * Joint::make(Spot * (1.f - Size));
			J.x = J.x * Size;
			J.z = J.z * Size;
			Put(Which, J, Skin);
		};
		Ears(Bit::LongEars, Kin.longEars);
		Ears(Bit::WideEars, Kin.wideEars);
		Ears(Bit::TuftEars, Kin.tuftEars);
		if (Kin.muzzle) { Put(Bit::Muzzle, Head, Skin); }
		if (Kin.tusks && Age > 12) { Put(Bit::Tusks, Head, FLinearColor(0.6f, 0.55f, 0.4f)); }
		if (Kin.tail && !bLies && !bDown) { Put(Bit::Tail, B.hips, Skin); }
		if (Age >= 1 && !Kin.lizard) { Put(P.female && Age > 3 ? Bit::LongHair : Bit::Hair, Head, Hair); }
		if (Kin.beards && !P.female && Age > 21) { Put(Bit::GreatBeard, Head, Hair); }
		else if (!P.female && Age > 21 && Mixed(Now.Id, 8) % 5 < 2 && !hz::isElf(P.folk) && !Kin.lizard && !Kin.muzzle) { Put(Bit::Beard, Head, Hair); }
		if (bLies) { Put(Bit::Blanket, Joint::make({ 0, 0, B.hips.at.z }), ClothDyes[Mixed(P.household, 9) % UE_ARRAY_COUNT(ClothDyes)]); }
		else if (bSkirt) { PutBroad(bDown ? Bit::Lap : Bit::Skirt, B.hips, Cloth); }
		else if (const float Knees = (Soul.Pose.v[Pose::HipL] + Soul.Pose.v[Pose::HipR]) / 2; !bDown && Knees < 60.f) { PutBroad(Bit::Hem, B.hips * Joint::make({}, Knees * 0.5f), Cloth); }  // the tunic is pushed forward by bent knees
		for (int32 S = 0; S < 2; ++S)
		{
			PutBroad(Bit::UpperArm, B.upperArm[S], Cloth);
			PutBroad(Bit::Forearm, B.forearm[S], Cloth);
			if (Held) { Joint Fist = B.hand[S]; Fist.z = Fist.z * 0.68f; PutBroad(Bit::Hand, Fist, Skin); }
			else { PutBroad(Bit::Hand, B.hand[S], Skin); }
			if (bLies) { continue; }
			if (!bSkirt || bDown) { PutBroad(Bit::Thigh, B.thigh[S], bSkirt ? Cloth : Legs); }
			PutBroad(Bit::Shin, B.shin[S], Legs);
			PutBroad(Bit::Shoe, B.shoe[S], Leather);
		}
		if (P.business >= 0 && P.act.kind == hz::Act::Work && !Now.bWalking && !Held)
		{
			const hz::BizKind Trade = Home->businesses()[static_cast<size_t>(P.business)].kind;
			using K = hz::PlaceKind;
			if (Trade == K::Smithy) { PutBroad(Bit::Apron, B.torso, Leather * 1.6f); }
			else if (Trade == K::Bakery || Trade == K::Butcher || Trade == K::Tavern || Trade == K::Apothecary || Trade == K::Mill) { PutBroad(Bit::Apron, B.torso, FLinearColor(0.5f, 0.46f, 0.38f)); }
			else if (Trade == K::Farm || Trade == K::Pasture || Trade == K::Fishery) { Put(Bit::Hat, Head, FLinearColor(0.5f, 0.38f, 0.17f)); }
		}
		if (Guest && !bLies)
		{
			using hz::host::Kit;
			if (Guest->Weapon >= 0 && Guest->Weapon < hz::host::Kits)
			{
				const bool bStaff = static_cast<Kit>(Guest->Weapon) == Kit::Staff;
				// Forwards and up out of the fist, or upright on the ground beside them.
				Joint Grip = bStaff && !Guest->bReady ? Joint::make(B.hand[1].point({ 2, 0, -9 }), -4.f) : B.hand[1] * Joint::make({ 0, 0, -6 }, -125.f);
				if (bStaff && Guest->bReady) { Grip.at = Grip.point({ 0, 0, 30 }); Grip.z = Grip.z * 0.6f; }
				Kits[Guest->Weapon].Add(FHorizonCrowd::Place(Grip, Whole), FLinearColor::White);
			}
			if (Guest->bTorch)
			{
				const Joint Grip = Joint::make(B.hand[0].point({ 2, 0, -9 }), -16.f) * Joint::make({ 0, 0, -14 });
				Torch.Add(FHorizonCrowd::Place(Grip, Whole), FLinearColor::White);
				const hz::figure::V3 Top = Grip.point({ 0, 0, 52 });
				Torches.Add(Whole.TransformPosition(FVector(Top.x, Top.y, Top.z)));
			}
		}
		switch (Does)
		{
		case Doing::Hammer: Put(Bit::Hammer, B.hand[1], Wood); break;
		case Doing::Drink: Put(Bit::Mug, B.hand[1], Wood); break;
		case Doing::Sweep: case Doing::Dig: Put(Bit::Broom, B.hand[1], Wood); break;
		case Doing::Throw: Put(Bit::Bucket, B.hand[1], Wood); break;
		default: break;
		}
		if (Seated(Does) && Now.Feasting < 0) { Put(Bit::Stool, Joint::make({ 0, 0, 45.f / Tall }), Wood); }
	}
	Helds.Reset();
	Guests.Reset();
	if (Torch.Part.IsValid()) { Torch.Flush(); for (FHorizonCrowd& Each : Kits) { Each.Flush(); } }
	for (FHorizonCrowd& Part : Parts) { Part.Flush(); }
	for (auto It = Souls.CreateIterator(); It; ++It) { if (It.Value().Seen != GFrameCounter) { It.RemoveCurrent(); } }
}
