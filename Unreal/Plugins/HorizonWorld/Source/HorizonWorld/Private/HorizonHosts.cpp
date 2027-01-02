#include "HorizonHosts.h"

#include "CollisionShape.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HorizonFire.h"
#include "HorizonShapes.h"
#include "HorizonSound.h"
#include "HorizonTownSubsystem.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "horizon/region.h"
#include "horizon/strife.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(HorizonHosts)

using hz::figure::Bit;
using hz::figure::Joint;
using hz::figure::Limb;
using hz::figure::Pose;
using hz::host::Arm;
using hz::host::Gear;
using hz::host::Kit;
using hz::noise::Hit;

namespace
{
constexpr double CloseReach = 6000.0, LongReach = 60000.0;  // centimetres
constexpr int32 MostDrawn = 260;  // of each army

// The two houses that want the crown.
const FLinearColor Coats[] = { FLinearColor(0.36f, 0.045f, 0.03f), FLinearColor(0.045f, 0.1f, 0.3f) };
const FLinearColor Tails[] = { FLinearColor(0.55f, 0.34f, 0.05f), FLinearColor(0.55f, 0.55f, 0.52f) };
const FLinearColor Townish[] = { FLinearColor(0.24f, 0.2f, 0.16f), FLinearColor(0.1f, 0.18f, 0.08f), FLinearColor(0.31f, 0.21f, 0.07f), FLinearColor(0.16f, 0.09f, 0.05f) };
const FLinearColor Faces[] = { FLinearColor(0.6f, 0.36f, 0.25f), FLinearColor(0.52f, 0.3f, 0.2f), FLinearColor(0.42f, 0.23f, 0.14f), FLinearColor(0.64f, 0.41f, 0.3f), FLinearColor(0.28f, 0.14f, 0.08f) };
const FLinearColor Locks[] = { FLinearColor(0.02f, 0.015f, 0.012f), FLinearColor(0.07f, 0.035f, 0.015f), FLinearColor(0.16f, 0.08f, 0.03f), FLinearColor(0.36f, 0.24f, 0.09f) };
const FLinearColor Hides[] = { FLinearColor(0.15f, 0.07f, 0.03f), FLinearColor(0.24f, 0.09f, 0.03f), FLinearColor(0.03f, 0.027f, 0.026f), FLinearColor(0.32f, 0.32f, 0.33f) };
constexpr float FoeTakes = 0.95f;  // seconds from drawing back to the thrust
constexpr int32 TownSide = 2;  // those on the wall

float Chance(int32 A, int32 B) { return (HashCombine(::GetTypeHash(static_cast<uint32>(A) * 7919u), ::GetTypeHash(static_cast<uint32>(B) * 104729u)) % 1000) * 0.001f; }
int32 Seen(float Men) { return FMath::Clamp(FMath::RoundToInt32(Men), 1, MostDrawn); }
bool HasWall(const hz::Region& Region, int32 Town) { return Region.sites()[static_cast<size_t>(Town)].kind != hz::SiteKind::Village; }
bool HasStone(const hz::Region& Region, int32 Town) { return Region.sites()[static_cast<size_t>(Town)].kind == hz::SiteKind::City; }
}

AHorizonHosts::AHorizonHosts()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;  // after the small fires have been cleared for this frame
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

const hz::host::Field& AHorizonHosts::FieldOf(int32 Town)
{
	if (const hz::host::Field* Known = Fields.Find(Town)) { return *Known; }
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	return Fields.Add(Town, hz::host::field(*Sim->GetCountry(), Town));
}

FVector AHorizonHosts::OnLand(double X, double Y, double Up) const
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const FVector At(X * 100.0, Y * 100.0, 0);
	return FVector(At.X, At.Y, FMath::Max(Sim->GetLandHeight(At), Sim->GetWaterHeight(At) - 40.f) + Up * 100.0);
}

FVector AHorizonHosts::GetField(int32 Town, float& OutTurn)
{
	const hz::host::Field& F = FieldOf(Town);
	OutTurn = FMath::RadiansToDegrees(F.turn);
	return OnLand(F.x, F.y);
}

FVector AHorizonHosts::GetCamp(int32 Town, int32 Side)
{
	const hz::host::Field& F = FieldOf(Town);
	return OnLand(F.campX[Side], F.campY[Side]);
}

FVector AHorizonHosts::GetHead(const hz::Host& Host, double Minutes) const
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::Vec2 At = Sim->GetCountry()->place(Sim->GetRegion()->where(Host, Minutes));
	return OnLand(At.x, At.y);
}

void AHorizonHosts::GetGate(int32 Index, FVector& OutAt, FVector& OutWay) const
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::host::Gate& G = Gates[Index];
	OutAt = Sim->GetTownOrigin(GateTown) + FVector(G.x, G.y, 0) * 100.0 - FVector(0, 0, UHorizonTownSubsystem::StreetDrop);
	OutWay = FVector(G.outX, G.outY, 0);
}

bool AHorizonHosts::GetLadder(FVector& OutAt, FVector& OutWay) const
{
	for (const TPair<int32, FBattle>& Each : Battles)
	{
		if (Each.Value.Feet.empty()) { continue; }
		const hz::host::Foot& Foot = Each.Value.Feet[0];
		OutAt = GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->GetTownOrigin(Each.Key) + FVector(Foot.x, Foot.y, 0) * 100.0;
		OutWay = FVector(Foot.outX, Foot.outY, 0);
		return true;
	}
	return false;
}

FVector AHorizonHosts::HeadOf(const FBattle& Battle, int32 Town, int32 Ladder, double In) const
{
	const hz::host::Foot& Foot = Battle.Feet[static_cast<size_t>(Ladder)];
	const float Top = Battle.bFence ? hz::host::FenceTop : hz::host::WallTop + 0.25f;
	return GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->GetTownOrigin(Town) + FVector(Foot.x - Foot.outX * In, Foot.y - Foot.outY * In, Top) * 100.0 - FVector(0, 0, UHorizonTownSubsystem::StreetDrop);
}

int32 AHorizonHosts::NearLadder(const FBattle& Battle, int32 Town, double& OutFar) const
{
	int32 Best = -1;
	OutFar = 1e12;
	for (int32 I = 0; I < static_cast<int32>(Battle.Feet.size()); ++I)
	{
		if (const double Far = FVector::Dist2D(HeadOf(Battle, Town, I, 0.9), Eye); Far < OutFar) { OutFar = Far; Best = I; }
	}
	return Best;
}

bool AHorizonHosts::GetPost(FVector& OutAt) const
{
	for (const TPair<int32, FBattle>& Each : Battles)
	{
		if (Each.Value.Feet.empty()) { continue; }
		OutAt = HeadOf(Each.Value, Each.Key, 0, 0.9);
		return true;
	}
	return false;
}

void AHorizonHosts::Ring(Hit Which, const FVector& At, float Volume, float Reach, float Pitch) { if (Sound.IsValid() && FVector::DistSquared(At, Eye) < FMath::Square(static_cast<double>(Reach))) { Sound->Play(Which, At, Volume, Reach, Pitch); } }

void AHorizonHosts::Put(Gear What, double X, double Y, float Turn, const FLinearColor& Dye, double Up)
{
	Gears[static_cast<int32>(What)].Add(FTransform(FRotator(0, FMath::RadiansToDegrees(Turn), 0), OnLand(X, Y, Up)), Dye);
	++Stood;
}

void AHorizonHosts::DrawFlag(const FTransform& Pole, int32 Side, float Seed, bool bPole)
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	if (bPole) { Kits[static_cast<int32>(Kit::Pole)].Add(Pole, FLinearColor::White); }
	// Three strips, each hinged to the one before. The wind turns the first and runs along the rest, and without wind they hang close to the pole.
	const FVector Wind = Sim->GetWind();
	const float Blowing = FMath::Clamp(static_cast<float>(Wind.Size2D()) / 500.f, 0.15f, 1.f);
	FTransform Strip(FRotator(0, Wind.Rotation().Yaw, 0), Pole.TransformPosition(FVector(0, 0, 328)), Pole.GetScale3D());
	for (int32 I = 0; I < 3; ++I)
	{
		const float Swing = FMath::Sin(Seconds * (2.5f + 4.f * Blowing) - I * 1.3f + Seed) * (10.f + 12.f * Blowing) + (I == 0 ? 0.f : 55.f * (1.f - Blowing) * (I % 2 ? 1.f : -1.f));
		Strip = FTransform(FRotator(-28.f * (1.f - Blowing) * (I == 0), Swing, 0), FVector(I ? hz::host::FlagWide : 2.0, 0, 0)) * Strip;
		Kits[static_cast<int32>(Kit::Flag)].Add(Strip, I == 2 ? Tails[Side] : Coats[Side]);
	}
}

void AHorizonHosts::DrawHorse(const FTransform& Whole, float Stride, float Pace, float Seed, int32 Coat, bool bSaddle, int32 Side)
{
	const hz::figure::BeastBody Body = hz::figure::assemble(hz::figure::kHorse, Stride, Pace, 0.f, 0.f, Seconds, Seed);
	auto Add = [&](Limb Which, const Joint& J) { Horse[static_cast<int32>(Which)].Add(FHorizonCrowd::Place(J, Whole), Hides[Coat % 4]); };
	Add(Limb::Trunk, Body.trunk);
	Add(Limb::Head, Body.head);
	Add(Limb::Tail, Body.tail);
	for (int32 L = 0; L < 4; ++L)
	{
		Add(L < 2 ? Limb::Fore : Limb::Hind, Body.leg[L]);
		Add(L < 2 ? Limb::ForeShin : Limb::HindShin, Body.shin[L]);
	}
	if (!bSaddle) { return; }
	Saddle[FMath::Clamp(Side, 0, 1)].Add(FHorizonCrowd::Place(Body.trunk, Whole), FLinearColor::White);
	Bridle.Add(FHorizonCrowd::Place(Body.head, Whole), FLinearColor::White);
	Reins.Add(FHorizonCrowd::Place(Body.head, Whole), FLinearColor::White);
}

void AHorizonHosts::Draw(int32 Key, const hz::host::Soldier& Who, const FVector& At, float Yaw, int32 Side, float DeltaTime)
{
	using hz::host::Way;
	if (Who.way == Way::Gone) { return; }
	const double Away = FVector::Dist(At, Eye);
	if (Away > LongReach) { return; }
	++Drawn;
	if (Away < 12000.0) { Spots.Add({ Key, At, Side, Who.arm, Who.way, bDrawingBattle, Who.rides }); }
	Fallen += Who.way == Way::Fallen;
	Fighting += Who.way == Way::Strike || Who.way == Way::Shoot || Who.way == Way::Climb;
	const float Luck = Chance(Key, 1), Tall = 0.95f + 0.1f * Chance(Key, 2);
	const FLinearColor Coat = Side == TownSide ? Townish[Key % 4] : Coats[Side] * (0.85f + 0.3f * Chance(Key, 3));
	const bool bHers = Chance(Key, 4) < 0.35f;

	FStance& S = Stances.FindOrAdd(Key);
	S.Seen = GFrameCounter;
	const FVector Went = S.bNew ? FVector::ZeroVector : At - S.At;
	const float Quick = S.bNew ? 1.f : 1.f - FMath::Exp(-DeltaTime * 8.f);
	S.Yaw = FRotator::NormalizeAxis(S.Yaw + FRotator::NormalizeAxis(Yaw - S.Yaw) * Quick);
	const double Gone = Who.way == Way::Climb ? Went.Size() * 2.2 : Went.Size2D();
	const float Long = Who.rides ? hz::figure::strideOf(hz::figure::kHorse, FMath::Max(1.f, S.Pace)) : hz::figure::StrideLength * Tall * (Who.way == Way::Run ? 1.7f : 1.f);
	const double Leap = Who.rides ? 1200.0 : 400.0;
	if (Gone < Leap) { S.Stride = FMath::Frac(S.Stride + static_cast<float>(Gone) / Long); }
	S.At = At;
	S.bNew = false;

	FTransform Whole(FRotator(0, S.Yaw, 0), At, FVector(Tall));
	if (Who.rides)
	{
		const double Speed = DeltaTime > 0.f && Gone < Leap ? Went.Size2D() / DeltaTime : 0.0;
		S.Pace = FMath::FInterpTo(S.Pace, Speed < 30.0 ? 0.f : 1.f + static_cast<float>(FMath::Clamp((Speed - 250.0) / 500.0, 0.0, 1.0)), DeltaTime, 6.f);
		Galloping += S.Pace > 1.5f;
		DrawHorse(FTransform(FRotator(0, S.Yaw, 0), At), S.Stride, S.Pace, Luck * 9.f, Key, true, Side);
	}
	if (Away > CloseReach)
	{
		S.bPosed = false;
		if (Who.way == Way::Fallen) { Whole = FTransform(FRotator(88, S.Yaw, 0), At + FVector(0, 0, 14), FVector(Tall)); }
		if (Who.rides) { Whole.AddToTranslation(FVector(0, 0, 75)); }
		Parts[static_cast<int32>(Bit::Far)].Add(Whole, Coat);
		if (Who.arm == Arm::Captain) { DrawFlag(FTransform(FRotator(0, S.Yaw, 0), At + FVector(0, 0, Who.rides ? 200 : 125)), FMath::Min(Side, 1), Luck * 6.f, true); }
		else if (Who.arm == Arm::Spear && Away < CloseReach * 3.0 && Who.way != Way::Fallen && Who.way != Way::Sit && Who.way != Way::Eat && Who.way != Way::Talk) { Kits[static_cast<int32>(Kit::Spear)].Add(FTransform(FRotator(Who.way == Way::Strike || Who.way == Way::Guard ? -75 : 0, S.Yaw, 0), At + Whole.GetRotation().RotateVector(FVector(25, 22, 0)) + FVector(0, 0, 98)), FLinearColor::White); }
		return;
	}
	Pose Target = hz::host::pose(Who.way, Who.arm, S.Stride, Seconds, Luck * 13.7f);
	float Seat = 45.f;
	if (Who.rides)
	{
		Target = hz::host::pose(Way::Sit, Who.arm, S.Stride, Seconds, Luck * 13.7f);
		Target.v[Pose::SplayL] = Target.v[Pose::SplayR] = 24.f;
		Target.v[Pose::HipL] = Target.v[Pose::HipR] = 52.f;
		Target.v[Pose::KneeL] = Target.v[Pose::KneeR] = 58.f;
		Target.v[Pose::ShoulderR] = 22.f;
		Target.v[Pose::ElbowR] = 72.f;
		const float Run = FMath::Clamp(S.Pace - 1.f, 0.f, 1.f);
		Target.v[Pose::Bend] += 16.f * Run;
		if (Who.way == Way::Guard || Who.way == Way::Run) { Target.v[Pose::ShoulderR] = 34.f; Target.v[Pose::ElbowR] = 64.f; }
		Seat = (hz::figure::backOf(hz::figure::kHorse) + Run * 10.f * FMath::Abs(FMath::Sin(S.Stride * UE_TWO_PI))) / Tall;
	}
	else if (Who.way == Way::Fallen) { Seat = 3.f; }
	else if (Who.way == Way::Sit || Who.way == Way::Eat) { Seat = 32.f; }
	if (Key == Foe)
	{
		// Drawn back while they pick their moment, and thrust as the blow lands.
		const float K = 0.66f * FMath::Clamp(FoeFor / FoeTakes, 0.f, 1.f);
		Target = hz::host::pose(Way::Strike, Who.arm, S.Stride, K / 0.55f, 0.f);
	}
	if (S.bPosed) { S.Pose.towards(Target, 1.f - FMath::Exp(-DeltaTime * (Who.way == Way::Strike || Who.way == Way::Run || Who.way == Way::March ? 16.f : 7.f))); }
	else { S.Pose = Target; S.bPosed = true; }
	const hz::figure::Body B = hz::figure::assemble(S.Pose, Seat);
	auto Add = [&](Bit Which, const Joint& J, const FLinearColor& Dye) { Parts[static_cast<int32>(Which)].Add(FHorizonCrowd::Place(J, Whole), Dye); };
	auto Carry = [&](Kit Which, const Joint& J, const FLinearColor& Dye) { Kits[static_cast<int32>(Which)].Add(FHorizonCrowd::Place(J, Whole), Dye); };
	const FLinearColor Face = Faces[Chance(Key, 5) < 0.9f ? Key % 4 : 4], Legs(0.075f, 0.07f, 0.065f), Sleeve = Side == TownSide ? Coat : FLinearColor(0.15f, 0.145f, 0.14f), Leather(0.07f, 0.04f, 0.022f);
	Add(Bit::Torso, B.torso, Coat);
	Add(Bit::Head, B.head, Face);
	if (Away < 1600.0) { Add(Bit::Eyes, B.head, Face); }
	if (bHers) { Add(Bit::LongHair, B.head, Locks[Key % 4]); }
	else if (Chance(Key, 6) < 0.4f) { Add(Bit::Beard, B.head, Locks[Key % 4]); }
	if (Side != TownSide || Key % 3 == 0) { Carry(Kit::Helm, B.head, FLinearColor::White); }
	else if (!bHers) { Add(Bit::Hair, B.head, Locks[Key % 4]); }
	if (const float Knees = (S.Pose.v[Pose::HipL] + S.Pose.v[Pose::HipR]) / 2; S.Pose.v[Pose::Drop] < 0.5f || Who.way == Way::Fallen) { Add(Bit::Hem, B.hips * Joint::make({}, Who.way == Way::Fallen ? 0.f : Knees * 0.5f), Coat); }
	for (int32 I = 0; I < 2; ++I)
	{
		Add(Bit::UpperArm, B.upperArm[I], Sleeve);
		Add(Bit::Forearm, B.forearm[I], Sleeve);
		Add(Bit::Hand, B.hand[I], Face);
		Add(Bit::Thigh, B.thigh[I], Legs);
		Add(Bit::Shin, B.shin[I], Legs);
		Add(Bit::Shoe, B.shoe[I], Leather);
	}
	const bool bRests = Who.way == Way::Sit || Who.way == Way::Eat || Who.way == Way::Talk || Who.way == Way::Climb;
	if (Who.arm == Arm::Captain) { DrawFlag(FTransform(FRotator(0, S.Yaw, 0), FHorizonCrowd::Place(B.hand[1], Whole).GetLocation()), FMath::Min(Side, 1), Luck * 6.f, true); }
	else if (!bRests) { Carry(Who.arm == Arm::Bow ? Kit::Bow : Kit::Spear, hz::host::weapon(B, Who.rides && Who.way == Way::Run ? Way::Guard : Who.way, Who.arm), FLinearColor::White); }
	if (Who.arm == Arm::Spear && (!bRests || Who.way == Way::Climb) && Side != TownSide) { Carry(Kit::Shield, hz::host::shield(B, Who.way), Coat); }
}

void AHorizonHosts::DrawCamp(const hz::Host& Host, float DeltaTime)
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::host::Field& F = FieldOf(Host.at);
	const int32 Side = Host.side, Men = Seen(Host.men);
	const double Cx = F.campX[Side], Cy = F.campY[Side];
	if (FVector::Dist2D(FVector(Cx, Cy, 0) * 100.0, Eye) > LongReach) { return; }
	const float Gaze = F.gaze[Side], Cos = FMath::Cos(Gaze), Sin = FMath::Sin(Gaze);
	auto At = [&](float X, float Y) { return FVector2D(Cx + X * Cos - Y * Sin, Cy + X * Sin + Y * Cos); };
	const bool bSiege = Host.doing == hz::March::Siege;
	FCamp& Camp = Camps.FindOrAdd(Side);
	// The tents are not moved for every soldier who leaves.
	if (Camp.Men < 0 || FMath::Abs(Camp.Men - Men) > 30 || Camp.Guns != Host.guns || Camp.bSiege != bSiege)
	{
		Camp.Men = Men;
		Camp.Guns = Host.guns;
		Camp.bSiege = bSiege;
		Camp.Things.Reset();
		for (const hz::host::Thing& T : hz::host::camp(Men, Host.guns, bSiege, static_cast<uint32>(Host.at * 7 + Side))) { Camp.Things.Add(T); }
	}
	const float Hour = Sim->GetHour();
	const bool bDark = Hour < 7.f || Hour > 17.f, bDay = Hour > 7.5f && Hour < 18.f;
	TArray<FVector> Guns;
	int32 Lit = 0;
	for (const hz::host::Thing& T : Camp.Things)
	{
		const FVector2D Spot = At(T.x, T.y);
		Put(T.what, Spot.X, Spot.Y, T.turn + Gaze, T.what == Gear::Pavilion ? Coats[Side] : FLinearColor::White);
		if (T.what == Gear::Fire && Fire.IsValid() && (bDark || Lit % 2 == 0)) { Fire->Small.Add({ OnLand(Spot.X, Spot.Y, 0.14), 0.7f, bDark ? 1.f : 0.6f, 700 + Side * 40 + Lit }); }
		Lit += T.what == Gear::Fire;
		if (T.what == Gear::Cannon) { Guns.Add(OnLand(Spot.X, Spot.Y, 0.99) + FVector(Cos, Sin, 0) * 130.0); }
	}
	{
		const FVector2D Spot = At(-24.5f, 3.5f);
		DrawFlag(FTransform(OnLand(Spot.X, Spot.Y, 1.2)), Side, 1.f, true);
	}
	for (int32 I = 0; I < 4; ++I)  // the horses, tied up behind
	{
		const FVector2D Spot = At(-35.f, -5.f + 3.f * I);
		DrawHorse(FTransform(FRotator(0, FMath::RadiansToDegrees(Gaze) + 175.0 + 11.0 * I, 0), OnLand(Spot.X, Spot.Y)), 0.f, 0.f, I * 2.3f, I + Side, false);
	}
	for (int32 I = 0; I < Men; ++I)
	{
		const hz::host::Soldier Who = hz::host::camper(I, Men, Hour, Host.cheer / 100.f, static_cast<uint32>(Side * 97 + 5));
		if (Who.way == hz::host::Way::Gone) { continue; }
		const FVector2D Spot = At(Who.x, Who.y);
		Draw(Side * 1000 + I, Who, OnLand(Spot.X, Spot.Y), FMath::RadiansToDegrees(Who.yaw + Gaze), Side, DeltaTime);
	}
	if (bSiege && bDay && Guns.Num() > 0)
	{
		UntilShot -= DeltaTime;
		if (UntilShot <= 0.f)
		{
			UntilShot = FMath::FRandRange(14.f, 38.f);
			const FVector& Muzzle = Guns[FMath::RandHelper(Guns.Num())];
			if (Fire.IsValid()) { const double Now = GetWorld()->GetTimeSeconds(); for (int32 I = 0; I < 3; ++I) { Fire->Puffs.Add({ Muzzle + FVector(Cos, Sin, 0) * (70.0 * I), Now, 1.4f + 0.5f * I }); } }
			Ring(Hit::Boom, Muzzle, 1.f, 60000.f, FMath::FRandRange(0.9f, 1.1f));
		}
	}
}

void AHorizonHosts::DrawMarch(const hz::Host& Host, double Minutes, float DeltaTime)
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::Region& Region = *Sim->GetRegion();
	const hz::Country& Country = *Sim->GetCountry();
	const hz::Vec2 Head = Country.place(Region.where(Host, Minutes)), Next = Country.place(Region.where(Host, Minutes + 8.0));
	if (FVector2D::Distance(FVector2D(Head.x, Head.y) * 100.0, FVector2D(Eye)) > LongReach + 30000.0) { return; }
	// The road they are on, and how far along it.
	struct FSpot { const hz::Country::Line* Line = nullptr; double Along = 0.0, Off = 1e18; };
	auto Nearest = [&](const hz::Vec2& P, const hz::Country::Line* Only)
	{
		FSpot Best;
		for (const hz::Country::Line& Line : Country.roads)
		{
			if (Only && Only != &Line) { continue; }
			double Sum = 0.0;
			for (size_t I = 1; I < Line.size(); ++I)
			{
				const FVector2D A(Line[I - 1].x, Line[I - 1].y), B(Line[I].x, Line[I].y), To = B - A;
				const double Long = To.Size(), T = FMath::Clamp(((FVector2D(P.x, P.y) - A) | To) / FMath::Max(1e-6, Long * Long), 0.0, 1.0), Off = FVector2D::Distance(A + To * T, FVector2D(P.x, P.y));
				if (Off < Best.Off) { Best = { &Line, Sum + Long * T, Off }; }
				Sum += Long;
			}
		}
		return Best;
	};
	const FSpot Now = Nearest(Head, nullptr);
	if (!Now.Line) { return; }
	const double Ahead = Nearest(Next, Now.Line).Along >= Now.Along ? 1.0 : -1.0;
	auto Walk = [&](double Behind, float Aside, FVector& Out, float& OutYaw)
	{
		double Left = Now.Along - Ahead * Behind;
		if (Left < 0.0) { return false; }
		const hz::Country::Line& Line = *Now.Line;
		for (size_t I = 1; I < Line.size(); ++I)
		{
			const FVector A(Line[I - 1].x, Line[I - 1].y, Line[I - 1].z), B(Line[I].x, Line[I].y, Line[I].z);
			const double Long = FVector::Dist2D(A, B);
			if (Left > Long) { Left -= Long; continue; }
			const FVector Spot = FMath::Lerp(A, B, Left / FMath::Max(1e-6, Long)), Way = (B - A).GetSafeNormal2D() * Ahead, Right(-Way.Y, Way.X, 0);
			Out = (Spot + Right * Aside) * 100.0;
			const double Land = Sim->GetLandHeight(Out);
			Out.Z = Out.Z > Land + 60.0 ? Out.Z : Land;  // on a bridge, or on the ground
			OutYaw = static_cast<float>(Way.Rotation().Yaw);
			return true;
		}
		return false;
	};
	const int32 Side = Host.side, Men = Seen(Host.men);
	FVector At;
	float Yaw = 0.f;
	hz::host::Soldier Who;
	Who.way = hz::host::Way::March;
	for (int32 I = 0; I < Men; ++I)
	{
		const int32 Row = I ? (I - 1) / hz::host::Abreast : 0, File = I ? (I - 1) % hz::host::Abreast : 1;
		Who.arm = I == 0 ? Arm::Captain : I % 5 == 4 ? Arm::Bow : Arm::Spear;
		Who.rides = I == 0;
		if (Walk(I ? 5.0 + Row * hz::host::RowGap + 0.5 * Chance(I, 21) : 0.0, (File - 1) * 1.15f + 0.3f * (Chance(I, 22) - 0.5f), At, Yaw)) { Draw(Side * 1000 + I, Who, At, Yaw, Side, DeltaTime); }
	}
	// Then whatever has wheels, each behind a horse.
	const double Tail = 9.0 + Men / hz::host::Abreast * hz::host::RowGap;
	for (int32 I = 0; I < 3 + Host.guns; ++I)
	{
		if (!Walk(Tail + I * 8.0, 0.f, At, Yaw)) { continue; }
		const bool bGun = I >= 3;
		Gears[static_cast<int32>(bGun ? Gear::Cannon : Gear::Cart)].Add(FTransform(FRotator(0, bGun ? Yaw + 180.f : Yaw, 0), At), FLinearColor::White);
		++Stood;
		if (Walk(Tail + I * 8.0 - 3.6, 0.f, At, Yaw)) { DrawHorse(FTransform(FRotator(0, Yaw, 0), At), FMath::Frac(Seconds * 0.55f + I * 0.3f), 1.f, I * 3.f, I, false); }
	}
}

void AHorizonHosts::Shoot(const FVector& From, const FVector& To)
{
	if (Shots.Num() > 160 || FVector::DistSquared(From, Eye) > FMath::Square(25000.0)) { return; }
	const double Time = FMath::Clamp(FVector::Dist(From, To) / 2600.0, 0.5, 3.0);
	Shots.Add({ From, (To - From) / Time + FVector(0, 0, 490.0 * Time), GetWorld()->GetTimeSeconds() + Time });
}

void AHorizonHosts::DrawBattle(int32 Town, FBattle& Battle, float Minute, float DeltaTime)
{
	using hz::host::Way;
	Battle.Minute = Minute;
	const TGuardValue<bool> Marked(bDrawingBattle, true);
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::host::Field& F = FieldOf(Town);
	const hz::host::Battle& Plan = Battle.Plan;
	const FVector Middle = OnLand(F.x, F.y);
	const float Cos = FMath::Cos(F.turn), Sin = FMath::Sin(F.turn);
	TArray<FVector> Archers[2];
	FVector Thick = Middle;
	if (Plan.storm)
	{
		const FVector Corner = Sim->GetTownOrigin(Town) / 100.0;
		const float Top = Battle.bFence ? hz::host::FenceTop : hz::host::WallTop;
		const float Ground = -UHorizonTownSubsystem::StreetDrop / 100.f;
		const int32 Ladders = static_cast<int32>(Battle.Feet.size());
		for (int32 L = 0; L < Ladders; ++L)
		{
			const hz::host::Foot& Foot = Battle.Feet[static_cast<size_t>(L)];
			const double Yaw = FMath::RadiansToDegrees(FMath::Atan2(-Foot.outY, -Foot.outX)), Tall = Battle.bFence ? 0.66 : 1.0;
			// One on the inside, for those who live there.
			const double Behind = Battle.bFence ? 1.45 : 2.1;
			Gears[static_cast<int32>(Gear::Ladder)].Add(FTransform(FRotator(0, Yaw + 180.0, 0), (Corner + FVector(Foot.x - Foot.outX * Behind, Foot.y - Foot.outY * Behind, Ground)) * 100.0, FVector(1, 1, Battle.bFence ? 0.45 : 1.0)), FLinearColor::White);
			if (Minute <= -3.f) { continue; }
			FTransform Leans(FRotator(0, Yaw, 0), (Corner + FVector(Foot.x + Foot.outX * 0.1, Foot.y + Foot.outY * 0.1, Ground)) * 100.0);
			if (const double* Went = PushedAt.Find(L))
			{
				// Over backwards, turning on its feet, slowly and then not.
				const double T = FMath::Min(1.0, (GetWorld()->GetTimeSeconds() - *Went) / 1.5);
				const FRotator Falls(104.0 * T * T, 0, 0);
				const FVector Stands(-160, 0, 0);
				Leans = FTransform(Falls, Stands - Falls.RotateVector(Stands)) * Leans;
			}
			Leans = FTransform(FQuat::Identity, FVector::ZeroVector, FVector(1, 1, Tall)) * Leans;
			Gears[static_cast<int32>(Gear::Ladder)].Add(Leans, FLinearColor::White);
			++Stood;
			if (bWall && Part >= 0 && !Pushed.Contains(L) && Minute < hz::host::Breaks) { Spots.Add({ LadderKey + L, HeadOf(Battle, Town, L, 0.0) - FVector(0, 0, 70), Plan.comes, Arm::Captain, Way::Stand, false }); }
		}
		double FarOff = 0.0;
		const int32 Mine = (bWall || bStorm) && Part >= 0 ? NearLadder(Battle, Town, FarOff) : -1;
		const bool bUp = Mine >= 0 && FarOff < 650.0 && Eye.Z - 165.0 > HeadOf(Battle, Town, Mine, 0.9).Z - 90.0;
		auto Place = [&](const hz::host::Soldier& Who, int32 Key, int32 Side)
		{
			FVector At = OnLand(Corner.X + Who.x, Corner.Y + Who.y);
			if (Who.up > 0.f) { At.Z = (Corner.Z + Ground + Who.up) * 100.0; }
			if (Who.way == Way::Shoot) { Archers[Side == TownSide].Add(At + FVector(0, 0, 150)); }
			Draw(Key, Who, At, FMath::RadiansToDegrees(Who.yaw), Side, DeltaTime);
		};
		for (int32 I = 0; I < Plan.men[Plan.comes]; ++I)
		{
			const int32 Key = Plan.comes * 1000 + I, L = Ladders > 0 ? I % Ladders : -1;
			auto At = [&](float When) { return hz::host::climber(Plan, Battle.Feet, I, static_cast<float>(Battle.From.X), static_cast<float>(Battle.From.Y), Top, When); };
			hz::host::Soldier Who = At(Minute);
			if (const FDown* Lies = Downed.Find(Key); Lies && L >= 0)
			{
				// Off the wall, and a little way out from it.
				const hz::host::Foot& Foot = Battle.Feet[static_cast<size_t>(L)];
				const double T = GetWorld()->GetTimeSeconds() - Lies->Since;
				const bool bOver = Overs.Contains(Key);
				FVector Spot = Lies->At + (bOver ? FVector::ZeroVector : FVector(Foot.outX, Foot.outY, 0) * 150.0 * FMath::Min(1.0, T * 1.6));
				if (!bOver) { Spot.Z = FMath::Max(OnLand(Spot.X / 100.0, Spot.Y / 100.0).Z, Lies->At.Z - 490.0 * T * T); }
				Who.way = Helped.Contains(Key) ? Way::Sit : Way::Fallen;
				Draw(Key, Who, Spot, Lies->Yaw, Plan.comes, DeltaTime);
				continue;
			}
			if (const float* Went = Pushed.Find(L); Went && (Who.way == Way::Climb || Who.way == Way::Gone || Who.way == Way::Fallen)) { Who = At(*Went); if (Who.way == Way::Climb) { Who.way = Way::Gone; } }
			if (Who.way == Way::Climb) { OnLadders.Add(Key); }
			else if (Who.way == Way::Gone && OnLadders.Remove(Key) > 0 && bUp && L == Mine && Minute < hz::host::Breaks && (bWall || Overs.Num() < 3)) { Overs.Add(Key, L); }
			if (const int32* From = Overs.Find(Key); From && Minute < hz::host::Breaks + 1.f)
			{
				// A leg over, and then there they are.
				int32 Turn = 0;
				for (const TPair<int32, int32>& Each : Overs) { Turn += Each.Key < Key && Each.Value == *From && !Downed.Contains(Each.Key); }
				const hz::host::Foot& Foot = Battle.Feet[static_cast<size_t>(*From)];
				const double Aside = (Turn % 2 ? 0.75 : -0.75) * ((Turn + 1) / 2);
				const FVector Spot = HeadOf(Battle, Town, *From, 0.55) + FVector(Foot.outY, Foot.outX, 0) * Aside * 100.0;
				// Against the player, or beside them, holding one end of the wall each.
				Who.way = bWall ? Way::Guard : Way::Strike;
				Who.up = 1.f;
				const FVector Along(Foot.outY, Foot.outX, 0);
				Draw(Key, Who, bWall ? Spot : Spot + Along * (Turn % 2 ? 110.0 : -110.0), static_cast<float>(bWall ? (Eye - Spot).Rotation().Yaw : (Along * (Turn % 2 ? 1.0 : -1.0)).Rotation().Yaw), Plan.comes, DeltaTime);
				continue;
			}
			Place(Who, Key, Plan.comes);
		}
		for (int32 I = 0; I < static_cast<int32>(Battle.Feet.size()) * 6; ++I)
		{
			const int32 Key = TownSide * 1000 + I;
			hz::host::Soldier Who = hz::host::keeper(Plan, Battle.Feet, I, Top, Minute);
			if (const FDown* Lies = Downed.Find(Key))
			{
				Who.way = Helped.Contains(Key) ? Way::Sit : Way::Fallen;
				Who.up = 1.f;
				Draw(Key, Who, Lies->At, Lies->Yaw, TownSide, DeltaTime);
				continue;
			}
			// Whoever has somebody over the edge beside them leaves the ladder alone, and turns round.
			if (bStorm && bUp && Who.way != Way::Gone && Who.way != Way::Cheer && Who.arm == Arm::Spear && I % Ladders == Mine)
			{
				const FVector Spot = (Corner + FVector(Who.x, Who.y, Ground + Top)) * 100.0;
				Who.way = Way::Strike;
				Who.yaw = static_cast<float>(FMath::DegreesToRadians((Eye - Spot).Rotation().Yaw));
			}
			Place(Who, Key, TownSide);
		}
		if (!Battle.Feet.empty()) { Thick = (Corner + FVector(Battle.Feet[0].x, Battle.Feet[0].y, 2)) * 100.0; }
	}
	else
	{
		// Between charges, the other side's horses pick out whoever fights against them by hand.
		if (hz::host::charging(Minute) < 0)
		{
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const double Dx = Eye.X / 100.0 - F.x, Dy = Eye.Y / 100.0 - F.y, X = Dx * Cos + Dy * Sin, Y = Dy * Cos - Dx * Sin;
				Battle.Plan.marked[Side] = Part >= 0 && Side != PartSide && FMath::Abs(X) < 30.0 && FMath::Abs(Y) < 45.0;
				Battle.Plan.markX[Side] = static_cast<float>(X);
				Battle.Plan.markY[Side] = static_cast<float>(Y);
			}
		}
		// People get out of the way of a horse.
		TArray<FVector2D> Ridings;
		for (int32 Side = 0; Side < 2 && hz::host::charging(Minute) >= 0; ++Side)
		{
			for (int32 I = 1; I < Plan.men[Side]; ++I)
			{
				const hz::host::Soldier Who = hz::host::fighter(Plan, Side, I, Minute);
				if (Who.rides && Who.way == Way::Run) { Ridings.Add(FVector2D(Who.x, Who.y)); }
			}
		}
		for (int32 Side = 0; Side < 2; ++Side)
		{
			for (int32 I = 0; I < Plan.men[Side]; ++I)
			{
				hz::host::Soldier Who = hz::host::fighter(Plan, Side, I, Minute);
				if (!Who.rides && Who.way != Way::Fallen)
				{
					for (const FVector2D& Each : Ridings)
					{
						const FVector2D Off = FVector2D(Who.x, Who.y) - Each;
						if (const double Far = Off.Size(); Far < 2.3 && Far > 0.01) { Who.x += static_cast<float>(Off.X / Far * (2.3 - Far)); Who.y += static_cast<float>(Off.Y / Far * (2.3 - Far)); }
					}
				}
				const int32 Key = Side * 1000 + I;
				const FDown* Lies = Downed.Find(Key);
				if (Who.way == Way::Gone && !Lies) { continue; }
				FVector At = OnLand(F.x + Who.x * Cos - Who.y * Sin, F.y + Who.x * Sin + Who.y * Cos);
				float Yaw = FMath::RadiansToDegrees(Who.yaw + F.turn);
				if (Lies && Who.rides)
				{
					// The horse goes on without them.
					if (Who.way != Way::Gone) { Who.way = Way::Gone; FStance& Loose = Stances.FindOrAdd(-1 - Key); const double Went = Loose.bNew ? 0.0 : FVector::Dist2D(At, Loose.At); Loose.Seen = GFrameCounter; Loose.At = At; Loose.bNew = false; Loose.Pace = FMath::FInterpTo(Loose.Pace, Went < 30.0 * DeltaTime ? 0.f : 2.f, DeltaTime, 6.f); Loose.Yaw = FRotator::NormalizeAxis(Loose.Yaw + FRotator::NormalizeAxis(Yaw - Loose.Yaw) * (1.f - FMath::Exp(-DeltaTime * 8.f))); Loose.Stride = FMath::Frac(Loose.Stride + static_cast<float>(Went) / hz::figure::strideOf(hz::figure::kHorse, FMath::Max(1.f, Loose.Pace))); DrawHorse(FTransform(FRotator(0, Loose.Yaw, 0), At), Loose.Stride, Loose.Pace, static_cast<float>(Key), Key, true, Side); }
					Who.rides = false;
				}
				if (Lies) { Who.way = Way::Fallen; At = Lies->At; Yaw = Lies->Yaw; }
				if (Helped.Contains(Key)) { Who.way = Way::Sit; }
				else if (Key == Foe && !Lies) { Yaw = static_cast<float>((Eye - At).Rotation().Yaw); }
				if (Who.way == Way::Shoot) { Archers[Side].Add(At + FVector(0, 0, 150)); }
				Draw(Key, Who, At, Yaw, Side, DeltaTime);
			}
		}
	}

	const bool bFights = Minute > hz::host::Meets && Minute < hz::host::Breaks;
	for (int32 Side = 0; Side < 2 && Minute < hz::host::Breaks; ++Side)
	{
		if (Archers[Side].IsEmpty() || FMath::FRand() > DeltaTime * 0.14f * Archers[Side].Num()) { continue; }
		const FVector& From = Archers[Side][FMath::RandHelper(Archers[Side].Num())];
		const FVector Aim = !Archers[1 - Side].IsEmpty() && FMath::RandBool() ? Archers[1 - Side][FMath::RandHelper(Archers[1 - Side].Num())] : Thick + FVector(FMath::FRandRange(-900.f, 900.f), FMath::FRandRange(-900.f, 900.f), 0);
		Shoot(From, Aim - FVector(0, 0, 60));
	}
	if (!Battle.bHorn && Minute >= 0.f) { Battle.bHorn = true; if (Minute < 1.f) { Ring(Hit::Horn, Thick, 1.f, 70000.f); } }
	if (!Battle.bEnd && Minute >= hz::host::Breaks) { Battle.bEnd = true; if (Minute < hz::host::Breaks + 1.f) { Ring(Hit::Horn, Thick, 1.f, 70000.f, 0.8f); } }
	UntilClash -= DeltaTime;
	if (bFights && UntilClash <= 0.f)
	{
		UntilClash = FMath::FRandRange(0.06f, 0.3f);
		const double Along = FMath::FRandRange(-2200.f, 2200.f);
		Ring(Hit::Clash, Thick + FVector(-Sin, Cos, 0) * Along, FMath::FRandRange(0.3f, 0.8f), 14000.f, FMath::FRandRange(0.8f, 1.25f));
	}
	UntilShout -= DeltaTime;
	if (Minute > 1.f && Minute < hz::host::Breaks + 8.f && UntilShout <= 0.f)
	{
		UntilShout = FMath::FRandRange(0.5f, 1.6f);
		Ring(Hit::Shout, Thick + FVector(FMath::FRandRange(-2000.f, 2000.f), FMath::FRandRange(-2000.f, 2000.f), 100), FMath::FRandRange(0.4f, 0.8f), 18000.f, FMath::FRandRange(0.8f, 1.2f));
	}
}

// Those who have not been buried yet lie together under blankets, and those who have, beside them.
void AHorizonHosts::DrawFallen(int32 Town, const hz::Campaign& War, bool bFighting)
{
	const hz::host::Field& F = FieldOf(Town);
	if (bFighting || FVector::Dist2D(FVector(F.x, F.y, 0) * 100.0, Eye) > 25000.0) { return; }
	const float Dead = War.hold(Town).dead;
	const int32 Lie = FMath::Min(48, FMath::FloorToInt32(Dead)), Graves = War.last.town == Town ? FMath::Clamp(FMath::CeilToInt32((War.last.dead + War.last.folk - Dead) / 5.f), 0, 18) : 0;
	const float Cos = FMath::Cos(F.turn), Sin = FMath::Sin(F.turn);
	auto Row = [&](Gear What, int32 I, int32 Across, float Gap, float Deep, float Start)
	{
		const float X = (I % Across - (Across - 1) / 2.f) * Gap, Y = Start + (I / Across) * Deep;
		Put(What, F.x + X * Cos - Y * Sin, F.y + X * Sin + Y * Cos, F.turn + UE_HALF_PI + 0.12f * (Chance(I, 31) - 0.5f));
	};
	for (int32 I = 0; I < Lie; ++I) { Row(Gear::Shroud, I, 12, 1.15f, 2.6f, 3.f); }
	for (int32 I = 0; I < Graves; ++I) { Row(Gear::Mound, I, 9, 2.3f, 3.4f, -14.f); }
	Fallen += Lie;
}

void AHorizonHosts::MindGates(const hz::Campaign& War, float DeltaTime)
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::Region& Region = *Sim->GetRegion();
	const int32 Town = Sim->GetTownIndex();
	const hz::Hold Hold = War.hold(Town);
	if (Town != GateTown || Sim->GetLay() != GateLay || Hold.shut != bShut || !Doors)
	{
		GateTown = Town;
		GateLay = Sim->GetLay();
		bShut = Hold.shut;
		Gates.Reset();
		for (UBoxComponent* Bar : Bars) { if (Bar) { Bar->DestroyComponent(); } }
		Bars.Reset();
		if (Doors) { Doors->DestroyComponent(); }
		Doors = NewObject<UProceduralMeshComponent>(this);
		Doors->SetupAttachment(RootComponent);
		Doors->SetUsingAbsoluteLocation(true);
		Doors->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Doors->RegisterComponent();
		const FVector Corner = Sim->GetTownOrigin(Town);
		Doors->SetWorldLocation(Corner);
		if (HasWall(Region, Town))
		{
			UMaterialInterface* Leaf = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Horizon/M_Leaf.M_Leaf"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			for (const hz::host::Gate& G : hz::host::gates(Region.town(Town).map(), HasStone(Region, Town)))
			{
				Gates.Add(G);
				HorizonShapes::Lay(Doors, hz::host::doors(G, bShut), Leaf ? Leaf : Skin.Get(), false);
				for (const hz::host::Block& Each : hz::host::blocks(G, bShut))
				{
					UBoxComponent* Box = NewObject<UBoxComponent>(this);
					Box->SetupAttachment(RootComponent);
					Box->SetUsingAbsoluteLocation(true);
					Box->SetBoxExtent(FVector(Each.half.x, Each.half.y, Each.half.z) * 100.0);
					Box->SetCollisionProfileName(TEXT("BlockAll"));
					Box->RegisterComponent();
					Box->SetWorldLocation(Corner + FVector(Each.middle.x, Each.middle.y, Each.middle.z) * 100.0);
					Bars.Add(Box);
				}
			}
		}
	}
	// Whoever holds the town flies their flag over its gates, and has two people standing under it.
	if (Hold.banner < 0) { return; }
	for (int32 I = 0; I < Gates.Num(); ++I)
	{
		FVector At, Out;
		GetGate(I, At, Out);
		const FVector Side(-Out.Y, Out.X, 0);
		for (const double S : { -1.0, 1.0 })
		{
			DrawFlag(FTransform(At + Side * (S * (Gates[I].wide / 2 + 0.22) * 100.0) + FVector(0, 0, 690)), Hold.banner, static_cast<float>(I * 2 + S), true);
			hz::host::Soldier Guard;
			const FVector Feet = At + Side * (S * (Gates[I].wide / 2 - 0.35) * 100.0) + Out * 170.0;
			Draw(5000 + I * 2 + (S > 0), Guard, FVector(Feet.X, Feet.Y, At.Z), static_cast<float>(Out.Rotation().Yaw), Hold.banner, DeltaTime);
		}
	}
}

// Remembers who came to a battle before it is fought, because the simulation settles it in one moment.
void AHorizonHosts::MindBattles(const hz::Campaign& War, double Minutes)
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::Region& Region = *Sim->GetRegion();
	for (const hz::Clash& Clash : War.clashes)
	{
		if (Battles.Contains(Clash.town) || Clash.at - Minutes > -hz::host::FormsUp || Clash.at < Minutes) { continue; }
		FBattle& New = Battles.Add(Clash.town);
		New.Starts = static_cast<double>(Clash.at);
		New.Plan.storm = Clash.storm;
		New.Plan.comes = Clash.side;
		New.Plan.seed = static_cast<uint32>(Clash.at % 100000);
		New.Plan.pace = 1.f / FMath::Max(0.01f, Sim->MinutesPerSecond);
		for (int32 Side = 0; Side < 2; ++Side) { const hz::Host* Host = War.host(Side); New.Plan.men[Side] = Host ? Seen(Host->men) : 1; }
		if (Clash.storm)
		{
			const hz::host::Field& F = FieldOf(Clash.town);
			const FVector Corner = Sim->GetTownOrigin(Clash.town) / 100.0;
			const FVector2D Middle(F.x - Corner.X, F.y - Corner.Y);
			New.bFence = !HasStone(Region, Clash.town);
			New.Feet = hz::host::ladders(Region.town(Clash.town).map(), !New.bFence, static_cast<float>(Middle.X), static_cast<float>(Middle.Y), 6);
			if (New.Feet.empty()) { continue; }
			const FVector2D Foot(New.Feet[0].x, New.Feet[0].y);
			New.From = Foot + (Middle - Foot).GetSafeNormal() * FMath::Min(70.0, FVector2D::Distance(Middle, Foot));
		}
	}
	for (auto It = Battles.CreateIterator(); It; ++It)
	{
		FBattle& B = It.Value();
		if (Minutes < B.Starts || B.bSettled) { if (Minutes > B.Starts + hz::host::Over || Minutes < B.Starts + hz::host::FormsUp - 5.0) { It.RemoveCurrent(); } continue; }
		const hz::Fought& Last = War.last;
		if (Last.town == It.Key() && Last.day == static_cast<int32>(B.Starts / hz::kDay)) { B.bSettled = true; B.Plan.won = Last.won; }
		else if (Minutes > B.Starts + 1.0) { It.RemoveCurrent(); }  // it came to nothing
	}
}

void AHorizonHosts::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	if (!Sim || !Sim->GetRegion() || !Sim->GetCountry()) { return; }
	Drawn = Fighting = Fallen = Stood = Galloping = 0;
	Spots.Reset();
	Seconds = static_cast<float>(FMath::Fmod(GetWorld()->GetTimeSeconds(), 36000.0));
	if (!Skin)
	{
		Skin = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Horizon/M_Folk.M_Folk"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Skin) { Skin = UMaterial::GetDefaultMaterial(MD_Surface); }
	}
	const hz::Campaign& War = GetWar();
	const bool bAny = !War.hosts.empty() || Battles.Num() > 0;
	if ((bAny || Sim->GetTownIndex() >= 0) && !Parts[0].Part.IsValid() && (bAny || War.hold(Sim->GetTownIndex()).banner >= 0 || War.hold(Sim->GetTownIndex()).dead >= 1.f))
	{
		// Nothing of this is made before there is a war to be seen.
		for (int32 I = 0; I < hz::figure::Bits; ++I) { Parts[I].Make(this, hz::figure::shape(static_cast<Bit>(I)), Skin, static_cast<Bit>(I) != Bit::Eyes); }
		for (int32 I = 0; I < hz::host::Kits; ++I) { Kits[I].Make(this, hz::host::kit(static_cast<Kit>(I)), Skin, static_cast<Kit>(I) != Kit::Arrow); }
		for (int32 I = 0; I < hz::host::Gears; ++I) { Gears[I].Make(this, hz::host::gear(static_cast<Gear>(I)), Skin); }
		for (int32 I = 0; I < hz::figure::Limbs; ++I) { Horse[I].Make(this, hz::figure::shape(hz::figure::kHorse, static_cast<Limb>(I)), Skin); }
		for (int32 Side = 0; Side < 2; ++Side) { Saddle[Side].Make(this, hz::figure::saddle({ Coats[Side].R, Coats[Side].G, Coats[Side].B }), Skin); }
		Bridle.Make(this, hz::figure::bridle(), Skin, false);
		Reins.Make(this, hz::figure::reins(), Skin, false);
	}
	if (!Fire.IsValid()) { if (const TActorIterator<AHorizonFire> Found(GetWorld()); Found) { Fire = *Found; } }
	if (!Sound.IsValid()) { if (const TActorIterator<AHorizonSound> Found(GetWorld()); Found) { Sound = *Found; } }
	if (const APlayerController* Mind = GetWorld()->GetFirstPlayerController()) { Mind->GetPlayerViewPoint(Eye, Look); }

	MindGates(War, DeltaTime);
	if (!Parts[0].Part.IsValid()) { return; }
	double Minutes = Sim->GetMinutes();
	if (Sim->IsInside())
	{
		Stances.Reset();
	}
	else
	{
		if (!Pretended) { MindBattles(War, Minutes); }
		else
		{
			// A made-up war is at whatever moment it was asked for.
			if (!War.clashes.empty() && Battles.IsEmpty())
			{
				const double Starts = static_cast<double>(War.clashes[0].at);
				MindBattles(War, Starts - 1.0);
				for (TPair<int32, FBattle>& Each : Battles) { Each.Value.bSettled = true; Each.Value.Plan.won = FMath::Max<int32>(0, War.last.won); }
			}
			PretendedMinute += DeltaTime * Sim->MinutesPerSecond;
		}
		for (const hz::Host& Host : War.hosts)
		{
			const FBattle* Busy = nullptr;
			for (const TPair<int32, FBattle>& Each : Battles) { if (!Each.Value.Plan.storm || Each.Value.Plan.comes == Host.side) { Busy = &Each.Value; } }
			if (Busy) { continue; }
			if (Host.doing == hz::March::Road) { DrawMarch(Host, Minutes, DeltaTime); } else { DrawCamp(Host, DeltaTime); }
		}
		for (TPair<int32, FBattle>& Each : Battles) { DrawBattle(Each.Key, Each.Value, Pretended ? PretendedMinute : static_cast<float>(Minutes - Each.Value.Starts), DeltaTime); }
		for (int32 Town = 0; Town < static_cast<int32>(War.holds.size()); ++Town) { if (War.holds[static_cast<size_t>(Town)].dead >= 1.f || War.last.town == Town) { DrawFallen(Town, War, Battles.Contains(Town)); } }
	}
	MindPlayer(War, DeltaTime);
	DrawHands();

	const double Now = GetWorld()->GetTimeSeconds();
	for (FShot& S : Shots)
	{
		S.Speed.Z -= 980.0 * DeltaTime;
		S.At += S.Speed * DeltaTime;
		Kits[static_cast<int32>(Kit::Arrow)].Add(FTransform(S.Speed.Rotation(), S.At, FVector(1.3)), FLinearColor::White);
	}
	Shots.RemoveAll([Now](const FShot& S) { return S.Until < Now; });
	for (FHorizonCrowd& Each : Parts) { Each.Flush(); }
	for (FHorizonCrowd& Each : Kits) { Each.Flush(); }
	for (FHorizonCrowd& Each : Gears) { Each.Flush(); }
	for (FHorizonCrowd& Each : Horse) { Each.Flush(); }
	for (FHorizonCrowd& Each : Saddle) { Each.Flush(); }
	Bridle.Flush();
	Reins.Flush();
	for (auto It = Stances.CreateIterator(); It; ++It) { if (It.Value().Seen != GFrameCounter) { It.RemoveCurrent(); } }
}

// ---------------------------------------------------------------- the player among them

const hz::Campaign& AHorizonHosts::GetWar() const { return Pretended ? *Pretended : GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->GetRegion()->campaign(); }

void AHorizonHosts::Forget()
{
	Downed.Reset();
	Helped.Reset();
	OnLadders.Reset();
	Pushed.Reset();
	PushedAt.Reset();
	Overs.Reset();
	bWall = bStorm = bAtop = bToldOver = false;
	Cuts.Reset();
	Loosed.Reset();
	Foe = Tending = -1;
	Felled = Saved = Blows = Blocked = Blown = Ridden = 0;
	Warned = -1;
	Lasted = FakeInjury = 0.f;
	Rest = 1.5f;
	bDone = false;
}

int32 AHorizonHosts::FindSoldier(const FVector& From, const FVector& Direction, float Range) const
{
	int32 Best = -1;
	double Most = 0.88;
	for (const FSpot& S : Spots)
	{
		const bool bLow = S.Way == hz::host::Way::Fallen || S.Way == hz::host::Way::Sit || S.Way == hz::host::Way::Eat;
		const FVector To = S.At + FVector(0, 0, bLow ? 45 : 140) - From;
		const double Dot = To.GetSafeNormal() | Direction;
		if (To.Size() < Range && Dot > Most) { Most = Dot; Best = S.Key; }
	}
	return Best;
}

int32 AHorizonHosts::FindNear(const FVector& Near, bool bFallen, FVector& OutAt) const
{
	int32 Best = -1;
	double Least = TNumericLimits<double>::Max();
	for (const FSpot& S : Spots)
	{
		const bool bDown = S.Way == hz::host::Way::Fallen;
		if (!S.bBattle || bDown != bFallen || (!bFallen && (S.Side == PartSide || S.Arm != Arm::Spear || S.bRides || S.Way == hz::host::Way::Sit))) { continue; }
		if (const double Far = FVector::DistSquared(S.At, Near); Far < Least) { Least = Far; Best = S.Key; OutAt = S.At; }
	}
	return Best;
}

bool AHorizonHosts::IsCaptain(int32 Key) const
{
	const FSpot* S = SpotOf(Key);
	return S && Key < LadderKey && S->Arm == Arm::Captain && !S->bBattle;
}

bool AHorizonHosts::GetSoldier(int32 Key, FString& OutName, FString& OutDeed) const
{
	const FSpot* S = SpotOf(Key);
	if (!S) { return false; }
	if (Key >= LadderKey) { OutName = TEXT("One of their ladders"); OutDeed = TEXT("hold to push it away"); return true; }
	const FString House = S->Side == TownSide ? FString(TEXT("the town")) : FString(UTF8_TO_TCHAR(hz::causeName(S->Side)));
	const hz::Host* Host = S->Side == TownSide ? nullptr : GetWar().host(S->Side);
	if (S->Way == hz::host::Way::Fallen) { OutName = FString::Printf(TEXT("Somebody in the coat of %s"), *House); OutDeed = TEXT("hold to help them"); return true; }
	OutName = S->Arm == Arm::Captain && Host && !Host->captain.empty() ? FString::Printf(TEXT("Captain %s, %s"), UTF8_TO_TCHAR(Host->captain.c_str()), *House)
		: FString::Printf(TEXT("%s of %s"), S->Arm == Arm::Bow ? TEXT("An archer") : S->Arm == Arm::Captain ? TEXT("A captain") : TEXT("A soldier"), *House);
	OutDeed = TEXT("talk");
	return true;
}

FString AHorizonHosts::Use(int32 Key)
{
	using hz::host::Way;
	const FSpot* S = SpotOf(Key);
	if (!S) { return FString(); }
	if (S->Way == Way::Fallen || Key >= LadderKey)
	{
		Tending = Key;
		TendedFor = 0.f;
		return FString();
	}
	const int32 Turn = Turns.FindOrAdd(Key)++;
	const uint32 Who = ::GetTypeHash(static_cast<uint32>(Key) * 2654435761u) % 9973;
	if (Helped.Contains(Key)) { return UTF8_TO_TCHAR(hz::host::thanks(Who, PartSide >= 0 && S->Side != PartSide).c_str()); }
	if (S->bBattle && S->Way != Way::Stand && S->Way != Way::Cheer) { return UTF8_TO_TCHAR(hz::host::shout(Who, Turn).c_str()); }
	const hz::Campaign& War = GetWar();
	const hz::Host* Host = S->Side == TownSide ? nullptr : War.host(S->Side);
	hz::host::Mood Mood;
	Mood.captain = S->Arm == Arm::Captain;
	Mood.bow = S->Arm == Arm::Bow;
	Mood.gate = Key >= 5000;
	Mood.road = S->Way == Way::March;
	Mood.oath = War.sworn < 0 || S->Side == TownSide ? 0 : War.sworn == S->Side ? 1 : 2;
	const float Hour = GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->GetHour();
	Mood.night = Hour < 5.5f || Hour > 21.f;
	if (Host && !Mood.gate)
	{
		Mood.siege = Host->doing == hz::March::Siege;
		Mood.hungry = Host->bread < 3.f;
		Mood.cheer = Host->cheer / 100.f;
		if (const hz::Clash* Clash = War.clash(Host->at); Clash && Host->doing != hz::March::Road) { Mood.fight = Clash->storm ? 2 : 1; }
	}
	return UTF8_TO_TCHAR(hz::host::word(Mood, Who, Turn).c_str());
}

FVector AHorizonHosts::Shove(const FVector& Feet) const
{
	if (bWall || bAtop) { return FVector::ZeroVector; }  // there is nowhere to be shoved to
	FVector Push = FVector::ZeroVector;
	if (Tending >= 0) { return Push; }  // soldiers step around somebody who is kneeling by the fallen
	for (const FSpot& S : Spots)
	{
		if (S.Way == hz::host::Way::Fallen || S.Way == hz::host::Way::Sit || S.Way == hz::host::Way::Eat || S.Way == hz::host::Way::Climb || FMath::Abs(S.At.Z - Feet.Z) > 120.0) { continue; }
		const double Room = S.Arm == Arm::Captain || S.bRides ? 95.0 : 55.0;
		const FVector Off = (Feet - S.At) * FVector(1, 1, 0);
		const double Far = Off.Size();
		if (Far < Room && Far > 0.1) { Push += Off / Far * (Room - Far); }
	}
	return Push.GetClampedToMaxSize(7.0);
}

void AHorizonHosts::Fell(const FSpot& Who)
{
	if (Downed.Contains(Who.Key) || Helped.Contains(Who.Key)) { return; }
	const FStance* S = Stances.Find(Who.Key);
	Downed.Add(Who.Key, { Who.At, (S ? S->Yaw : 0.f) + FMath::FRandRange(-60.f, 60.f), GetWorld()->GetTimeSeconds() });
	++Felled;
	if (Foe == Who.Key) { Foe = -1; Rest = 0.9f; }
	Ring(Hit::Shout, Who.At + FVector(0, 0, 120), 0.7f, 6000.f, FMath::FRandRange(0.85f, 1.1f));
}

bool AHorizonHosts::Strike(const FVector& From, const FVector& Direction)
{
	using hz::host::Way;
	const bool bBow = Part == static_cast<int32>(hz::WarDeed::Bow);
	if (!bArmed || bGuard || SinceStrike < (bBow ? 1.6f : 0.65f)) { return false; }
	SinceStrike = 0.f;
	const FSpot* Best = nullptr;
	double Least = TNumericLimits<double>::Max();
	for (const FSpot& S : Spots)
	{
		if (!S.bBattle || S.Side == PartSide || S.Arm == Arm::Captain || S.Key >= LadderKey || S.Way == Way::Fallen || S.Way == Way::Sit) { continue; }
		const FVector Chest = S.At + FVector(0, 0, S.bRides ? 185 : 110), To = Chest - From;
		const double Far = To.Size(), Along = To | Direction;
		const double Off = FVector::Dist(From + Direction * Along, Chest);
		if (Along <= 0.0 || (bBow ? Off > 60.0 + Far * 0.012 : Far > (S.bRides ? 360.0 : 290.0) || Along < Far * 0.7)) { continue; }
		const double Worth = bBow ? Off + Far * 0.01 : Far;
		if (Worth < Least) { Least = Worth; Best = &S; }
	}
	if (bBow)
	{
		const FVector Out = From + Direction * 70.0 - FVector(0, 0, 8);
		if (!Best) { Shots.Add({ Out, Direction * 4200.0, GetWorld()->GetTimeSeconds() + 2.5 }); return false; }
		const FVector Mark = Best->At + FVector(0, 0, 115);
		const double Time = FMath::Max(0.05, FVector::Dist(Out, Mark) / 4200.0), Lands = GetWorld()->GetTimeSeconds() + Time;
		Shots.Add({ Out, (Mark - Out) / Time + FVector(0, 0, 490.0 * Time), Lands });
		Loosed.Add({ Best->Key, Lands, FMath::FRand() < 0.6f });
		return true;
	}
	if (!Best) { return false; }
	// Somebody who is drawing back for a blow has no shield in the way.
	int32& Cut = Cuts.FindOrAdd(Best->Key);
	Cut += Best->Key == Foe || Best->Way == Way::Climb || (Best->bRides && Best->Way == Way::Run) ? 2 : 1;  // nobody can hold a shield up on a ladder, and a galloping horse does the rest
	Ring(Hit::Clash, Best->At + FVector(0, 0, 110), 0.8f, 5000.f, FMath::FRandRange(0.85f, 1.15f));
	if (Cut >= 2) { Fell(*Best); }
	return true;
}

void AHorizonHosts::TakeHit(float Power)
{
	++Blows;
	Blown = 1;
	UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	FakeInjury += Power;
	if ((Pretended ? FakeInjury : Sim->Struck(Power)) < 0.75f) { return; }
	// That is all anybody can take. Their own side carries them back to the camp.
	const int32 Town = Sim->GetTownIndex();
	if (const FBattle* Battle = Battles.Find(Town); bWall && Battle && !Battle->Feet.empty())
	{
		// Down the inside, and laid somewhere out of the way.
		double Off = 0.0;
		const int32 L = NearLadder(*Battle, Town, Off);
		FVector Lain = HeadOf(*Battle, Town, L, 4.0);
		for (const double In : { 4.0, 5.5, 7.0, 9.0, 11.0 })
		{
			const FVector Spot = HeadOf(*Battle, Town, L, In);
			Lain = FVector(Spot.X, Spot.Y, Sim->GetLandHeight(Spot));
			if (!GetWorld()->OverlapBlockingTestByChannel(Lain + FVector(0, 0, 110), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(35.f, 90.f))) { break; }
		}
		Sim->Carry(Lain);
		Word = TEXT("You go down. Then there are hands under your arms, and steps, and somebody saying mind the step, mind the step.");
		Foe = Tending = -1;
		Settle(true);
		return;
	}
	const hz::host::Field& F = FieldOf(Town);
	const int32 Side = FMath::Clamp(PartSide, 0, 1);
	const FVector2D Back = FMath::Lerp(FVector2D(F.x, F.y), FVector2D(F.campX[Side], F.campY[Side]), 0.72);
	Sim->Carry(OnLand(Back.X, Back.Y));
	Word = TEXT("You go down. Then there is sky, and somebody's hands under your arms, and the noise gets smaller.");
	Foe = Tending = -1;
	Settle(true);
}

void AHorizonHosts::Settle(bool bStood)
{
	bDone = true;
	bArmed = false;
	if (Pretended || Part < 0) { return; }
	const FString Told = GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->AfterBattle(bStood, Felled, Saved);
	if (!Told.IsEmpty()) { Word = Word.IsEmpty() ? Told : Word + TEXT(" ") + Told; }
	Part = PartSide = -1;
	Felled = Saved = 0;
	Lasted = 0.f;
}

void AHorizonHosts::MindPlayer(const hz::Campaign& War, float DeltaTime)
{
	using hz::host::Way;
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const int32 Town = Sim->GetTownIndex(), Line = static_cast<int32>(hz::WarDeed::Line), Bow = static_cast<int32>(hz::WarDeed::Bow), Stretcher = static_cast<int32>(hz::WarDeed::Stretcher);
	const bool bPart = War.part == Line || War.part == Bow || War.part == Stretcher;
	Part = bPart && !bDone ? War.part : -1;
	PartSide = bPart ? War.partSide : -1;
	SinceStrike += DeltaTime;
	Raised = FMath::FInterpTo(Raised, bGuard && Part == Line ? 1.f : 0.f, DeltaTime, 14.f);
	bArmed = false;
	Orders.Reset();
	const FBattle* Battle = Battles.Find(Town);
	const hz::Clash* Coming = War.clash(Town);
	if (Coming || Battle) { bWall = bPart && (Battle ? Battle->Plan.storm && PartSide != Battle->Plan.comes : Coming->storm && PartSide != Coming->side); }
	if (Coming || Battle) { bStorm = bPart && !bWall && (Battle ? Battle->Plan.storm : Coming->storm); }
	if (bWall) { PartSide = TownSide; }
	bAtop = false;
	if (bStorm && Battle && !Battle->Feet.empty())
	{
		double Off = 0.0;
		const int32 L = NearLadder(*Battle, Town, Off);
		bAtop = Off < 900.0 && Eye.Z - 165.0 > HeadOf(*Battle, Town, L, 0.9).Z - 90.0;
	}
	if (!Battle || (Battle->Plan.storm && !bWall && !bStorm) || Sim->IsInside())
	{
		Foe = Tending = -1;
		if (!Battle && !Pretended)
		{
			if (!Downed.IsEmpty() || !Helped.IsEmpty() || bDone) { Forget(); }
			// Fought while the player was asleep or a long way off. Or the game was saved in the middle of it, and then they were there.
			const int32 At = Sim->GetRegion()->playerTown();
			if (Part >= 0 && !War.clash(At) && !Battles.Contains(At)) { Settle(War.last.town == At && War.last.day == static_cast<int32>(Sim->GetMinutes() / hz::kDay) && Sim->GetHour() < 11.f && Sim->GetRegion()->byArmy()); bDone = false; }
		}
	}
	static const TCHAR* const Winds[] = { TEXT("east"), TEXT("south-east"), TEXT("south"), TEXT("south-west"), TEXT("west"), TEXT("north-west"), TEXT("north"), TEXT("north-east") };
	if (Part >= 0 && bWall && (Battle ? Battle->Minute < 0.f : Coming != nullptr))
	{
		const hz::host::Field& F = FieldOf(Town);
		double Off = 0.0;
		const int32 L = Battle ? NearLadder(*Battle, Town, Off) : -1;
		const FVector Head = L >= 0 ? HeadOf(*Battle, Town, L, 0.9) : FVector(F.townX, F.townY, 0) * 100.0;
		const FVector2D To = FVector2D(Head - Eye) / 100.0;
		const int32 Wind = FMath::RoundToInt32(FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X)) / 45.0 + 8.0) % 8;
		Orders = To.Size() > 7.0 ? FString::Printf(TEXT("They come at ten. Your place is up on the wall, %d steps to the %s."), FMath::RoundToInt32(To.Size() / 0.75), Winds[Wind])
			: L >= 0 && Eye.Z - 165.0 < Head.Z - 90.0 ? FString(TEXT("They come at ten. Climb up: walk into the wall and keep walking.")) : FString(TEXT("This is your place. They come at ten. Hold T to hurry time."));
	}
	if (Part >= 0 && bStorm && (Battle ? Battle->Minute < 0.f : Coming != nullptr))
	{
		// With the others, in front of where the ladders will go up.
		const hz::host::Field& F = FieldOf(Town);
		const FVector2D Corner(Sim->GetTownOrigin(Town)), Spot = Battle && !Battle->Feet.empty() ? Corner / 100.0 + Battle->From : FVector2D(F.x, F.y), To = Spot - FVector2D(Eye) / 100.0;
		const int32 Wind = FMath::RoundToInt32(FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X)) / 45.0 + 8.0) % 8;
		Orders = To.Size() < 18.0 ? FString(TEXT("This is your place. They go over the wall at ten. Hold T to hurry time.")) : FString::Printf(TEXT("They go over the wall at ten. Your place is with the others, %d steps to the %s."), FMath::RoundToInt32(To.Size() / 0.75), Winds[Wind]);
	}
	if (Part >= 0 && !bWall && !bStorm && ((Coming && !Coming->storm) || (Battle && !Battle->Plan.storm && Battle->Minute < 0.f)))
	{
		const hz::host::Field& F = FieldOf(Town);
		const double Toward = PartSide == 1 ? 1.0 : -1.0, Back = hz::host::Apart + (Part == Line ? 0.0 : 10.0);
		const FVector2D To = FVector2D(F.x + FMath::Cos(F.turn) * Toward * Back, F.y + FMath::Sin(F.turn) * Toward * Back) - FVector2D(Eye) / 100.0;
		const int32 Wind = FMath::RoundToInt32(FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X)) / 45.0 + 8.0) % 8;
		Orders = To.Size() < 14.0 ? FString(TEXT("This is your place. They fight at ten. Hold T to hurry time.")) : FString::Printf(TEXT("They fight at ten. Your place is %d steps to the %s."), FMath::RoundToInt32(To.Size() / 0.75), Winds[Wind]);
	}
	if (!Battle || (Battle->Plan.storm && !bWall && !bStorm) || Sim->IsInside()) { return; }

	const float M = Battle->Minute;
	const hz::host::Field& F = FieldOf(Town);
	double Away = FVector2D::Distance(FVector2D(F.x, F.y) * 100.0, FVector2D(Eye));
	if (bWall || bStorm) { NearLadder(*Battle, Town, Away); }
	const bool bClose = Away < (bWall ? 2500.0 : 9000.0), bOn = M > 0.f && M < hz::host::Breaks + 1.5f && bClose;
	bArmed = bClose && M > hz::host::FormsUp && M < hz::host::Breaks + 4.f && (Part == Line || Part == Bow);
	if (bOn && M > hz::host::Meets * 0.5f && Part >= 0) { Lasted += DeltaTime; }
	if (Part >= 0 && M >= 0.f && bClose)
	{
		Orders = Part == Line ? TEXT("Click to strike. Hold the right button to keep your shield up. Hold E by somebody who is down to help them.")
			: Part == Bow ? TEXT("Click to shoot. Hold E by somebody who is down to help them.") : TEXT("Hold E by anybody who is down. It doesn't matter whose coat they have on.");
	}

	if (Part >= 0 && M >= 0.f && bClose && bWall && Part != Stretcher) { Orders = Part == Line ? TEXT("Click to strike whoever comes up. Hold the right button to keep your shield up. Hold E by the top of a ladder to push it away.") : TEXT("Click to shoot. Hold E by the top of a ladder to push it away."); }

	if (Part >= 0 && M >= 0.f && bClose && bStorm && Part != Stretcher)
	{
		Orders = bAtop ? TEXT("You are over. Click to strike whoever holds the wall, and hold the right button to keep your shield up.")
			: Part == Bow ? TEXT("Click to shoot whoever is up on the wall. Or run to a ladder, and hold Space against the wall to climb.") : TEXT("Run to a ladder, and hold Space against the wall to climb.");
		if (bAtop && !bToldOver && M < hz::host::Breaks)
		{
			bToldOver = true;
			Word = TEXT("Your hand finds the top, and then your knee does. Somebody below you is shouting, and it sounds like cheering.");
		}
	}

	// Arrows that have arrived.
	const double Now = GetWorld()->GetTimeSeconds();
	for (const FLoosed& Each : Loosed)
	{
		if (Each.Until > Now || !Each.bHits) { continue; }
		if (const FSpot* S = SpotOf(Each.Key); S && S->Way != Way::Fallen) { Fell(*S); }
	}
	Loosed.RemoveAll([Now](const FLoosed& Each) { return Each.Until <= Now; });

	// A ladder being pushed away from the wall, with everybody who is on it.
	if (const FSpot* Rung = Tending < LadderKey ? nullptr : SpotOf(Tending); Rung && FVector::Dist(Rung->At, Eye) < 330.0)
	{
		TendedFor += DeltaTime;
		if (TendedFor >= TendTime)
		{
			const int32 L = Tending - LadderKey, Of = static_cast<int32>(Battle->Feet.size());
			TArray<FSpot> Were;
			for (const FSpot& Each : Spots) { if (Each.Way == Way::Climb && Each.Key % 1000 % Of == L) { Were.Add(Each); } }
			for (const FSpot& Each : Were) { Fell(Each); }
			Pushed.Add(L, M);
			PushedAt.Add(L, Now);
			Ring(Hit::Smash, HeadOf(*Battle, Town, L, -3.0) - FVector(0, 0, 400), 0.9f, 9000.f, 0.8f);
			Word = Were.Num() > 1 ? TEXT("It stands straight up for a moment, with all of them on it. Then it goes.") : TEXT("It stands straight up for a moment, and then it goes over.");
			Tending = -1;
		}
	}
	// Somebody being helped.
	else if (const FSpot* S = Tending < 0 ? nullptr : SpotOf(Tending); S && S->Way == Way::Fallen && FVector::Dist2D(S->At, Eye) < 260.0)
	{
		TendedFor += DeltaTime;
		if (TendedFor >= TendTime)
		{
			Helped.Add(Tending);
			++Saved;
			Word = UTF8_TO_TCHAR(hz::host::thanks(::GetTypeHash(static_cast<uint32>(Tending) * 2654435761u) % 9973, PartSide >= 0 && S->Side != PartSide).c_str());
			Tending = -1;
		}
	}
	else { Tending = -1; }

	// Horses are heard before they are seen, and do not stop.
	SinceRidden += DeltaTime;
	if (M < 0.f) { Warned = -1; }
	UntilHoof -= DeltaTime;
	const FSpot* Nearest = nullptr;
	double Closest = 6000.0;
	for (const FSpot& S : Spots)
	{
		if (!S.bBattle || !S.bRides || S.Way != Way::Run) { continue; }
		if (const double Far = FVector::Dist2D(S.At, Eye); Far < Closest) { Closest = Far; Nearest = &S; }
	}
	if (Nearest && UntilHoof <= 0.f)
	{
		UntilHoof = FMath::FRandRange(0.05f, 0.11f);
		Ring(Hit::Hoof, Nearest->At, 0.9f, 7000.f, FMath::FRandRange(0.7f, 1.f));
	}
	if (const int32 Ride = hz::host::charging(M); Ride >= 0 && Ride != Warned && bOn && Part >= 0 && !Battle->Plan.storm && Nearest)
	{
		Ring(Hit::Horn, Nearest->At, 0.9f, 30000.f, 1.25f);
		Word = Warned < 0 ? TEXT("You feel it in the ground before you hear it. Horses.") : TEXT("The horses are coming round again.");
		Warned = Ride;
	}
	if (bOn && !bDone && SinceRidden > 2.2f && !Battle->Plan.storm && hz::host::charging(M) >= 0)
	{
		for (const FSpot& S : Spots)
		{
			if (!S.bBattle || !S.bRides || S.Way != Way::Run || (PartSide >= 0 && S.Side == PartSide) || FVector::Dist2D(S.At, Eye) > 190.0) { continue; }
			SinceRidden = 0.f;
			++Ridden;
			const FVector From = ((S.At - Eye) * FVector(1, 1, 0)).GetSafeNormal();
			Ring(Hit::Clash, S.At + FVector(0, 0, 150), 1.f, 7000.f, 0.7f);
			if (bGuard && Part == Line && (From | Look.Vector()) > 0.2) { ++Blocked; Raised = 0.55f; }
			else { TakeHit(FMath::FRandRange(0.16f, 0.24f)); }
			break;
		}
	}

	// One of them at a time picks the player out, draws back, and strikes.
	const bool bBystander = Part < 0, bMercy = Part == Stretcher;
	if (!bOn || bDone) { Foe = -1; }
	else if (Foe < 0)
	{
		Rest -= DeltaTime;
		if (Rest <= 0.f)
		{
			double Least = bBystander ? 190.0 : 265.0;
			const double Stands = Eye.Z - 165.0;
			for (const FSpot& S : Spots)
			{
				if (!S.bBattle || S.bRides || S.Arm != Arm::Spear || (S.Way != Way::Strike && S.Way != Way::Guard && S.Way != Way::Run) || (PartSide >= 0 && S.Side == PartSide) || S.At.Z - Stands > (bStorm ? 220.0 : 150.0) || Stands - S.At.Z > 150.0) { continue; }
				if (const double Far = FVector::Dist2D(S.At, Eye); Far < Least) { Least = Far; Foe = S.Key; FoeFor = 0.f; }
			}
		}
	}
	else
	{
		const FSpot* S = SpotOf(Foe);
		const double Far = S ? FVector::Dist2D(S->At, Eye) : 1e9;
		FoeFor += DeltaTime;
		if (!S || S->Way == Way::Fallen || Far > 340.0 || (bStorm && FMath::Abs(S->At.Z - Eye.Z + 165.0) > 260.0)) { Foe = -1; Rest = 0.6f; }
		else if (FoeFor >= FoeTakes)
		{
			const FVector From = ((S->At - Eye) * FVector(1, 1, 0)).GetSafeNormal();
			Foe = -1;
			Rest = bBystander ? FMath::FRandRange(3.f, 6.f) : bMercy ? FMath::FRandRange(5.f, 9.f) : FMath::FRandRange(0.8f, 2.f);
			Ring(Hit::Clash, S->At + FVector(0, 0, 110), 0.9f, 5000.f, FMath::FRandRange(0.7f, 0.95f));
			if (Far < 300.0)
			{
				if (bGuard && Part == Line && (From | Look.Vector()) > 0.35) { ++Blocked; Raised = 0.7f; }
				else { TakeHit(FMath::FRandRange(0.07f, 0.15f)); }
			}
		}
	}
	if (Part >= 0 && !bDone && M > (bMercy ? hz::host::Over - 3.f : hz::host::Breaks + 4.f)) { Settle(Lasted > 15.f || Saved > 0); }
}

// What the player holds, seen over their own hands.
void AHorizonHosts::DrawHands()
{
	if (!bArmed) { return; }
	const FTransform View(Look, Eye);
	const bool bLine = Part == static_cast<int32>(hz::WarDeed::Line);
	const float Out = SinceStrike < 0.1f ? SinceStrike / 0.1f : FMath::Max(0.f, 1.f - (SinceStrike - 0.1f) / 0.45f);
	for (const hz::host::Held& Each : hz::host::hands(bLine ? hz::host::Grip::SpearAndShield : hz::host::Grip::Bow, bLine ? Out : 0.f, bLine ? Raised : 0.f, SinceStrike > 0.5f ? FMath::Clamp((SinceStrike - 0.5f) / 0.9f, 0.f, 1.f) : -1.f, FMath::Sin(Seconds * 1.7f) * 0.8f))
	{
		Kits[static_cast<int32>(Each.kit)].Add(FHorizonCrowd::Place(Each.at, View), Each.kit == Kit::Fist || Each.kit == Kit::OtherFist ? FLinearColor(0.55f, 0.33f, 0.22f) : Each.kit == Kit::Sleeve ? FLinearColor(0.16f, 0.12f, 0.08f) : Each.kit == Kit::Shield ? Coats[FMath::Clamp(PartSide, 0, 1)] : FLinearColor::White);
	}
}
