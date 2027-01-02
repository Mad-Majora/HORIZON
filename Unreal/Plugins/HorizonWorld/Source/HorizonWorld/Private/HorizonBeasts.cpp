#include "HorizonBeasts.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HorizonCountry.h"
#include "HorizonCountryside.h"
#include "HorizonSound.h"
#include "HorizonTownSubsystem.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "horizon/matter.h"
#include "horizon/region.h"

#include <algorithm>

#include UE_INLINE_GENERATED_CPP_BY_NAME(HorizonBeasts)

using hz::figure::Joint;
using hz::figure::Limb;
using hz::fray::Mood;
using hz::host::Kit;
using NoiseHit = hz::noise::Hit;

namespace
{
constexpr int32 Most = 9;  // that come at once
constexpr double Comes = 36.0;  // metres, when they were not in sight before

float F(double V) { return static_cast<float>(V); }

/** What somebody can do with what is in their hand: how often, and how far. */
struct FGrip { float Every; float Reach; Kit Shown; float Size; };
FGrip GripOf(int32 Form)
{
	switch (static_cast<hz::Form>(Form))
	{
	case hz::Form::Knife: return { 0.42f, 1.5f, Kit::Sword, 0.5f };
	case hz::Form::Sword: return { 0.62f, 1.95f, Kit::Sword, 1.f };
	case hz::Form::Axe: return { 0.8f, 1.8f, Kit::Axe, 1.f };
	case hz::Form::Bow: return { 1.5f, 1.3f, Kit::Bow, 1.f };
	default: return { 0.7f, 2.1f, Kit::Staff, 1.f };
	}
}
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
	return Sim && Sim->GetRegion() && Sim->GetCountry() && !Sim->IsInside() && Sim->GetDistanceToTown(Feet) > 0.f;
}

FVector AHorizonBeasts::Place(const hz::fray::Animal& Who) const
{
	const hz::Country& Country = *GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->GetCountry();
	const float Bed = Country.height(Who.x, Who.y), Top = hz::fray::temper(Fray.kind()).swims ? FMath::Max(Bed, Country.waterAt(Who.x, Who.y) - 0.45f) : Bed;
	return FVector(Who.x, Who.y, Top + Who.up) * 100.0;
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
	Howls = 1;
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

void AHorizonBeasts::Forget()
{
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
	if (Band < 0) { return; }
	UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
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
	const float Low = Fray.kind() >= 6 && Fray.kind() != 9 ? 0.75f : 1.1f;
	Ring(NoiseHit::Thud, At, 0.8f, 3500.f, FMath::FRandRange(0.85f, 1.15f));
	if (Fray.kind() != 9) { Ring(bDown ? NoiseHit::Yelp : NoiseHit::Growl, At, 0.7f, 5000.f, Low * FMath::FRandRange(0.9f, 1.1f)); }
	// One that is shot while it runs is still dead.
	if (bDown && bSettled && Band >= 0)
	{
		if (const FString Told = GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->Faced(Band, 1, false); !Told.IsEmpty()) { Word = Told; }
	}
}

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
	const int32 Form = Sim->GetRegion()->inHand();
	const FGrip Grip = GripOf(Form);
	// The first click only takes it in hand.
	if (Ready <= 0.f && !IsFighting()) { Ready = 14.f; SinceStrike = 0.3f; return false; }
	if (SinceStrike < Grip.Every) { return false; }
	Ready = 14.f;
	SinceStrike = 0.f;
	const float Force = Sim->GetForce();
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
	if (Best < 0 && Land.IsValid())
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
	if (Best < 0 && Other >= 0 && Sim->Rouse(Other) && Begin(Other)) { Best = Whiches.Find(Which); Ready = 14.f; }
	if (Best < 0) { return false; }
	Hit(Best, Force, false);
	return true;
}

FString AHorizonBeasts::ThrowFood()
{
	if (!IsFighting()) { return FString(); }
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
	const hz::fray::Fray::Ground Open = [&](float X, float Y) { return (Country.toWater(X, Y) < 0.3f) == How.swims && Country.toSettlement(X, Y) > 3.f; };
	// A town is as good as a tree.
	const bool bSafe = !CanFight();
	const float Up = bSafe ? 99.f : FMath::Max(0.f, F((Feet.Z - FMath::Max(Sim->GetLandHeight(Feet), Sim->GetWaterHeight(Feet) - 130.f)) / 100.0));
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
		const float Hurt = Band < 0 ? FakeInjury : Sim->Mauled(Power, Told);
		if (!Told.IsEmpty()) { Word = Told; }
		if (Hurt >= 0.75f && (Band >= 0 || !bPeace))
		{
			bFallen = true;
			Settle(true);
			Forget();
			return;
		}
	}
	if (Nearly < 0.f && Fray.warning() >= 0.f) { Ring(Fray.kind() >= 6 && Fray.kind() != 9 ? NoiseHit::Roar : NoiseHit::Growl, Eye + Look.Vector() * 300.0, 0.75f, 6000.f, Fray.kind() == 9 ? 0.5f : FMath::FRandRange(0.9f, 1.1f)); }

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
	if (!bSettled && UntilGrowl <= 0.f && !How.shy)
	{
		FVector At;
		if (FindNear(Feet, At) >= 0)
		{
			const bool bWolf = Fray.kind() == 5;
			if (Howls++ == 0 && bWolf) { Ring(NoiseHit::Howl, At, 0.9f, 20000.f, FMath::FRandRange(0.9f, 1.1f)); }
			else if (Fray.kind() != 9) { Ring(NoiseHit::Growl, At, 0.45f, 4000.f, (bWolf || Fray.kind() == 2 ? 1.1f : 0.65f) * FMath::FRandRange(0.9f, 1.1f)); }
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
		if (!Sim->IsInside()) { Fight(DeltaTime); } else { Settle(false); Forget(); }
		if (bOn && !bSettled && !bHarmless)
		{
			Ready = FMath::Max(Ready, 3.f);
			Orders = IsBow(Sim->GetRegion()->inHand()) ? TEXT("Click to shoot. Hold the right button to fend them off. 4 throws them meat. Or run.") : TEXT("Click to strike. Hold the right button to fend them off. 4 throws them meat. Or run.");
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
	if (!Kinds[0][K].Part.IsValid()) { for (int32 L = 0; L < hz::figure::Limbs; ++L) { Kinds[L][K].Make(this, hz::figure::shape(K, static_cast<Limb>(L)), Skin); } }
	const hz::figure::Frame& Build = hz::figure::frame(K);
	const hz::fray::Temper& How = hz::fray::temper(K);
	Looks.SetNum(static_cast<int32>(Fray.all.size()));
	for (size_t I = 0; I < Fray.all.size(); ++I)
	{
		const hz::fray::Animal& Who = Fray.all[I];
		if (Who.mood == Mood::Gone) { continue; }
		FLook& Self = Looks[static_cast<int32>(I)];
		const float Seed = (Band < 0 ? 3 : Band) * 13.37f + Whiches[static_cast<int32>(I)] * 5.11f, Size = 0.88f + 0.24f * FMath::Frac(Seed * 3.3f);
		const FVector At = Place(Who);
		const FVector Went = Self.bNew ? FVector::ZeroVector : At - Self.At;
		const float Far = F(Went.Size2D()) / Size, Stroll = hz::figure::strideOf(K, 1.f) * 0.9f, Speed = DeltaTime > 0.f ? Far / DeltaTime : 0.f;
		const float Quick = Self.bNew ? 1.f : 1.f - FMath::Exp(-DeltaTime * 10.f);
		const float Pace = Speed < Stroll * 1.5f ? FMath::Min(1.f, Speed / (Stroll * 0.6f)) : 1.f + FMath::Clamp((Speed / Stroll - 1.5f) / 1.5f, 0.f, 1.f);
		Self.Pace += ((Who.mood == Mood::Down ? 0.f : Pace) - Self.Pace) * Quick;
		Self.Yaw = Who.yaw;
		const float Draws = Who.mood == Mood::Draw ? FMath::SmoothStep(0.f, 1.f, FMath::Min(1.f, Who.t / (How.draw * 0.7f))) : 0.f;
		const float Swipes = Who.mood == Mood::Spring ? (How.charges ? 0.5f : 1.f) : 0.f;
		Self.Draw += (Draws - Self.Draw) * (1.f - FMath::Exp(-DeltaTime * (Draws > 0.f ? 16.f : 9.f)));
		Self.Swipe += (Swipes - Self.Swipe) * (1.f - FMath::Exp(-DeltaTime * (Swipes > 0.f ? 18.f : 6.f)));
		Self.Roll += ((Who.mood == Mood::Down ? 1.f : 0.f) - Self.Roll) * (1.f - FMath::Exp(-DeltaTime * 7.f));
		if (Far < 500.f) { Self.Stride = FMath::Frac(Self.Stride + Far / FMath::Max(1.f, hz::figure::strideOf(K, Self.Pace))); }
		Self.At = At;
		Self.bNew = false;
		++Drawn;

		const bool bWings = Build.wings && Who.up > 0.4f && Who.up_();
		const float Eats = Who.mood == Mood::Eat ? 1.f : 0.f;
		hz::figure::BeastBody Body = hz::figure::assemble(K, Self.Stride, bWings ? 0.f : Self.Pace, Eats, 0.f, Who.up_() ? Seconds : 0.f, Seed, Self.Draw, Self.Swipe);
		if (bWings) { hz::figure::spread(Body, K, Seconds * 1.6f + Seed, Who.mood == Mood::Spring ? 1.f : 0.2f); }
		// A flinch, and then, if that was all it could take, over onto its side.
		const float Sore = FMath::Max(0.f, 1.f - Who.sore / 0.25f), Side = I % 2 ? 1.f : -1.f;
		const double Thick = Build.upright ? 24.0 : hz::figure::backOf(K) - Build.shoulder;
		const FRotator Turned = Build.upright ? FRotator(-86.0 * Self.Roll * Side - 7.0 * Sore, Self.Yaw, 0) : FRotator(4.0 * Sore, Self.Yaw, 84.0 * Self.Roll * Side + 6.0 * Sore);
		const FTransform Whole(Turned, At + FVector(0, 0, Thick * 0.8 * Self.Roll * Size), FVector(Size));
		const FLinearColor Coat = FMath::Lerp(FLinearColor(Build.colour.x, Build.colour.y, Build.colour.z), FLinearColor(0.5f, 0.06f, 0.03f), Sore * 0.5f);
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

// What the player holds, seen over their own hands.
void AHorizonBeasts::DrawHands()
{
	if (Ready <= 0.f || !Kits[0].Part.IsValid() || !CanFight()) { return; }
	const int32 Form = GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->GetRegion()->inHand();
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
	const FRotator Turn = FRotator(-28.0 - 62.0 * Swing, -24.0 * Swing, 16.0 - 62.0 * Swing) * (1.0 - Cross) + FRotator(-12.0, 0.0, -68.0) * Cross;
	const FVector At = FVector(42.0 + 18.0 * Swing, 25.0 - 26.0 * Swing, -30.0 + 6.0 * Swing) * (1.0 - Cross) + FVector(46.0, 20.0, -14.0) * Cross + FVector(0, 0, Sway);
	Hold(Grip.Shown, Turn, At, Grip.Size);
}
