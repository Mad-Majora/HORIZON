#include "HorizonCompany.h"

#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HorizonBeasts.h"
#include "HorizonFire.h"
#include "HorizonFolk.h"
#include "HorizonHost.h"
#include "HorizonNoise.h"
#include "HorizonReactor.h"
#include "HorizonSound.h"
#include "HorizonTownSubsystem.h"
#include "horizon/region.h"

#include <algorithm>

#include UE_INLINE_GENERATED_CPP_BY_NAME(HorizonCompany)

namespace
{
using hz::follow::Doing;
using NoiseHit = hz::noise::Hit;
float F(double V) { return static_cast<float>(V); }
constexpr float Softer = 0.8f;  // they have on whatever they thought would keep teeth out

const hz::Person* PersonOf(const UHorizonTownSubsystem& Sim, int32 Town, int32 Id)
{
	const hz::Region* Region = Sim.GetRegion();
	if (!Region || Town < 0 || Town >= Region->size() || Id < 0 || Id >= static_cast<int32>(Region->town(Town).people().size())) { return nullptr; }
	return &Region->town(Town).people()[static_cast<size_t>(Id)];
}
}

AHorizonCompany::AHorizonCompany()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Torch"));
	Light->SetupAttachment(RootComponent);
	Light->SetIntensityUnits(ELightUnits::Lumens);
	Light->SetIntensity(700.f);
	Light->SetLightColor(FLinearColor(1.f, 0.55f, 0.25f));
	Light->SetAttenuationRadius(1100.f);
	Light->SetCastShadows(false);
	Light->SetVisibility(false);
}

bool AHorizonCompany::Ground(float X, float Y, float Near, float& OutZ) const
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	FCollisionQueryParams Ask(SCENE_QUERY_STAT(HorizonCompany), false);
	if (const APlayerController* Mind = GetWorld()->GetFirstPlayerController()) { Ask.AddIgnoredActor(Mind->GetPawn()); }
	FHitResult Hit;
	const FVector Spot(X * 100.0, Y * 100.0, Near * 100.0);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Spot + FVector(0, 0, 110), Spot - FVector(0, 0, 220), ECC_Pawn, Ask)) { OutZ = F(Hit.ImpactPoint.Z / 100.0); }
	else
	{
		// Nothing solid is made far from the player.
		if (bDeep) { return false; }
		OutZ = F(Sim->GetLandHeight(Spot) / 100.0);
		if (FMath::Abs(OutZ - Near) > 3.f) { return false; }
	}
	if (Hit.bStartPenetrating || FMath::Abs(OutZ - Near) > 0.9f) { return false; }
	if (!bDeep && Sim->GetWaterHeight(Spot) > OutZ * 100.0 + 110.0) { return false; }
	return !GetWorld()->OverlapBlockingTestByChannel(FVector(X * 100.0, Y * 100.0, OutZ * 100.0 + 112.0), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(20.f, 60.f), Ask);
}

FString AHorizonCompany::NameOf(int32 InTown, int32 Id, bool bFull) const
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::Person* P = Sim ? PersonOf(*Sim, InTown, Id) : nullptr;
	return !P ? FString() : UTF8_TO_TCHAR(bFull ? Sim->GetRegion()->town(InTown).fullName(Id).c_str() : P->given.c_str());
}

int32 AHorizonCompany::GetDownCount() const { int32 N = 0; for (const hz::follow::Member& M : Band.all) { N += !M.up(); } return N; }

bool AHorizonCompany::GetPlace(int32 Index, FVector& OutAt) const
{
	if (Index < 0 || Index >= GetCount()) { return false; }
	const hz::follow::Member& M = Band.all[static_cast<size_t>(Index)];
	OutAt = FVector(M.x, M.y, M.z) * 100.0;
	return true;
}

void AHorizonCompany::Place(const FVector& At, float Yaw)
{
	Feet = At;
	Band.place(F(At.X / 100.0), F(At.Y / 100.0), F(At.Z / 100.0), Yaw, [this](float X, float Y, float Near, float& Z) { return Ground(X, Y, Near, Z); });
	Looks.Reset();
}

int32 AHorizonCompany::Find(const FVector& From, const FVector& Direction, float Range) const
{
	int32 Best = -1;
	double Most = 0.9;
	for (int32 I = 0; I < GetCount(); ++I)
	{
		const hz::follow::Member& M = Band.all[static_cast<size_t>(I)];
		const FVector To = FVector(M.x, M.y, M.z) * 100.0 + FVector(0, 0, M.up() ? 140 : 30) - From;
		if (const double Dot = To.GetSafeNormal() | Direction; To.Size() < Range && Dot > Most) { Most = Dot; Best = I; }
	}
	return Best;
}

bool AHorizonCompany::Get(int32 Index, FString& OutName, FString& OutUse) const
{
	if (Index < 0 || Index >= GetCount()) { return false; }
	const hz::follow::Member& M = Band.all[static_cast<size_t>(Index)];
	OutName = NameOf(Town, M.id, true);
	OutUse = M.up() ? TEXT("say something") : TEXT("help them up");
	return !OutName.IsEmpty();
}

FString AHorizonCompany::Use(int32 Index)
{
	if (Index < 0 || Index >= GetCount()) { return FString(); }
	hz::follow::Member& M = Band.all[static_cast<size_t>(Index)];
	const FString Name = NameOf(Town, M.id);
	if (!M.up())
	{
		M.hurt = FMath::Min(M.hurt, 0.7f);
		M.doing = Doing::Follow;
		M.t = M.sore = 0.f;
		return FString::Printf(TEXT("You get your shoulder under %s's arm. \"I'm up. I'm up.\""), *Name);
	}
	const hz::Person* P = PersonOf(*GetWorld()->GetSubsystem<UHorizonTownSubsystem>(), Town, M.id);
	const bool bBold = P && P->trait[hz::Courage] > 0.2f;
	const TCHAR* const Hurting[] = { TEXT("It looks worse than it is. Don't look at it."), TEXT("I can walk. Ask me again when we're home."), TEXT("Just don't make me laugh.") };
	const TCHAR* const Below[] = { TEXT("After you. It was your idea."), TEXT("Keep the light where I can see it."), TEXT("How far down does this go?"), TEXT("Somebody built all this by hand. Think of that.") };
	const TCHAR* const BelowBold[] = { TEXT("I thought it would be bigger."), TEXT("If something's down here, I'd sooner meet it now than on the way out."), TEXT("Go on. I've got your back.") };
	const TCHAR* const Above[] = { TEXT("I told them I'd be home by dark. I didn't say which dark."), TEXT("My feet will have something to say about this tomorrow."), TEXT("It's good to be out of town for once.") };
	const TCHAR* const AboveBold[] = { TEXT("Lead on."), TEXT("Is it far? I don't mind if it is."), TEXT("I've been waiting for somebody to ask me.") };
	auto One = [&](TConstArrayView<const TCHAR*> From) { return From[Said++ % From.Num()]; };
	return FString::Printf(TEXT("%s: \"%s\""), *Name, M.hurt > 0.35f ? One(Hurting) : bDeep ? (bBold ? One(BelowBold) : One(Below)) : bBold ? One(AboveBold) : One(Above));
}

void AHorizonCompany::Speak(TConstArrayView<const TCHAR*> Bold, TConstArrayView<const TCHAR*> Shy, bool bAnyway)
{
	if ((UntilWord > 0.f && !bAnyway) || !Word.IsEmpty() || Band.all.empty()) { return; }
	const int32 First = FMath::RandHelper(GetCount());
	for (int32 K = 0; K < GetCount(); ++K)
	{
		const hz::follow::Member& M = Band.all[static_cast<size_t>((First + K) % GetCount())];
		if (!M.up()) { continue; }
		const hz::Person* P = PersonOf(*GetWorld()->GetSubsystem<UHorizonTownSubsystem>(), Town, M.id);
		const TConstArrayView<const TCHAR*> From = P && P->trait[hz::Courage] > 0.2f ? Bold : Shy;
		Word = FString::Printf(TEXT("%s: \"%s\""), *NameOf(Town, M.id), From[Said++ % From.Num()]);
		UntilWord = 35.f;
		return;
	}
}

void AHorizonCompany::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const APlayerController* Mind = GetWorld()->GetFirstPlayerController();
	const ACharacter* Body = Mind ? Cast<ACharacter>(Mind->GetPawn()) : nullptr;
	const hz::Region* Region = Sim ? Sim->GetRegion() : nullptr;
	if (!Region) { return; }
	if (!Folk.IsValid()) { if (const TActorIterator<AHorizonFolk> Found(GetWorld()); Found) { Folk = *Found; } }
	if (!Beasts.IsValid()) { if (const TActorIterator<AHorizonBeasts> Found(GetWorld()); Found) { Beasts = *Found; } }
	if (!Sound.IsValid()) { if (const TActorIterator<AHorizonSound> Found(GetWorld()); Found) { Sound = *Found; } }
	if (!Fire.IsValid()) { if (const TActorIterator<AHorizonFire> Found(GetWorld()); Found) { Fire = *Found; } }
	// It clears away the small fires of the last frame, so it has to go first.
	if (!React.IsValid()) { if (const TActorIterator<AHorizonReact> Found(GetWorld()); Found) { React = *Found; AddTickPrerequisiteActor(*Found); } }
	Seconds = F(FMath::Fmod(GetWorld()->GetTimeSeconds(), 36000.0));
	UntilWord -= DeltaTime;
	const hz::follow::Band::Ground Stands = [this](float X, float Y, float Near, float& Z) { return Ground(X, Y, Near, Z); };

	const bool bInside = Sim->IsInside(), bOut = Region->companyOut();
	float Yaw = 0.f;
	if (bStaged) { Feet = Staged; Yaw = StagedYaw; }
	else if (Body)
	{
		Feet = Body->GetActorLocation() - FVector(0, 0, Body->GetSimpleCollisionHalfHeight());
		Yaw = F(Body->GetActorRotation().Yaw);
		const UCharacterMovementComponent* Legs = Body->GetCharacterMovement();
		if (Legs && Legs->IsMovingOnGround()) { Band.lead(F(Feet.X / 100.0), F(Feet.Y / 100.0), F(Feet.Z / 100.0)); }
	}

	// Who is here is for the simulation to say.
	Town = Region->companyTown();
	const std::vector<hz::Id>& Them = Region->company();
	if (!bOut) { Band.clear(); Looks.Reset(); }
	else
	{
		FString Came;
		int32 New = 0;
		for (const hz::Id Id : Them)
		{
			if (std::any_of(Band.all.begin(), Band.all.end(), [Id](const hz::follow::Member& M) { return M.id == Id; })) { continue; }
			const hz::Person* P = PersonOf(*Sim, Town, Id);
			if (!P) { continue; }
			Band.join(Id, Region->mettle(Town, Id), P->injury);
			Came += (Came.IsEmpty() ? TEXT("") : TEXT(" and ")) + NameOf(Town, Id);
			++New;
		}
		if (New > 0) { Word = Came + (New > 1 ? TEXT(" fall in behind you.") : TEXT(" falls in behind you.")); UntilWord = 12.f; }
		for (size_t I = Band.all.size(); I-- > 0;) { if (const int32 Id = Band.all[I].id; std::find(Them.begin(), Them.end(), Id) == Them.end()) { Band.leave(Id); Looks.Remove(Id); } }
	}
	// Somewhere else altogether, all of a sudden.
	const bool bLost = std::any_of(Band.all.begin(), Band.all.end(), [this](const hz::follow::Member& M) { return FVector::DistSquared2D(FVector(M.x, M.y, 0) * 100.0, Feet) > FMath::Square(7000.0); });
	if (bLost && bInside == bDeep) { Place(Feet, Yaw); }
	if (bInside != bDeep)
	{
		// Through the door, all together.
		bDeep = bInside;
		Bodies.Reset();
		Hall = -1;
		Place(Feet, Yaw);
		if (bOut && bInside)
		{
			static const TCHAR* const Bold[] = { TEXT("Well. We're in."), TEXT("Stay close, and don't touch anything that looks as if it wants to be touched.") };
			static const TCHAR* const Shy[] = { TEXT("I can still see the door. I'd like to go on seeing it."), TEXT("It's colder than I thought it would be.") };
			UntilWord = FMath::Min(UntilWord, 2.f);
			Speak(Bold, Shy, true);
		}
		else if (bOut)
		{
			static const TCHAR* const Bold[] = { TEXT("Is that all? I was only getting started."), TEXT("Nobody's going to believe a word of this.") };
			static const TCHAR* const Shy[] = { TEXT("Sky. Look at that. All of it."), TEXT("I am never complaining about the weather again.") };
			Speak(Bold, Shy, true);
		}
	}

	// What they are up against, and what it has done to them.
	std::vector<hz::follow::Foe> Foes;
	if (Beasts.IsValid())
	{
		for (const TPair<int32, float>& Blow : Beasts->TakeFriendBlows())
		{
			if (Blow.Key < 0 || Blow.Key >= GetCount()) { continue; }
			const hz::follow::Member M = Band.all[static_cast<size_t>(Blow.Key)];
			const FVector At = FVector(M.x, M.y, M.z) * 100.0;
			++Hits;
			FString Told;
			const float Hurt = Sim->FellowStruck(M.id, Blow.Value * Softer, Told);
			if (!Told.IsEmpty()) { Word = Told; UntilWord = 8.f; }
			if (Sound.IsValid()) { Sound->Play(NoiseHit::Shout, At + FVector(0, 0, 140), 0.4f, 3000.f, FMath::FRandRange(0.8f, 1.2f)); }
			if (Hurt < 0.f) { Bodies.Add({ Town, M.id, At, M.yaw }); Band.leave(M.id); Looks.Remove(M.id); break; }  // the others will be hit again soon enough
			Band.struck(Blow.Key, Hurt);
		}
		Foes = Beasts->GetFoes();
	}
	const bool bFight = std::any_of(Foes.begin(), Foes.end(), [](const hz::follow::Foe& Each) { return Each.stands; });
	for (const hz::follow::Hit& Each : Band.step(FMath::Min(DeltaTime, 0.1f), Foes, Stands)) { ++Struck; Beasts->Aid(Each.on, Each.force); }
	if (Beasts.IsValid())
	{
		std::vector<hz::fray::Other> Others;
		for (const hz::follow::Member& M : Band.all) { Others.push_back({ M.x, M.y, M.up() }); }
		Beasts->SetFriends(MoveTemp(Others));
	}
	if (bFought && !bFight && bOut)
	{
		static const TCHAR* const Bold[] = { TEXT("Is that the last of them? Pity."), TEXT("You take the left next time."), TEXT("Anybody hurt? Anybody who'll admit it?") };
		static const TCHAR* const Shy[] = { TEXT("Is it over? Tell me it's over."), TEXT("My hands won't stop. Give me a moment."), TEXT("I hit it. Did you see? I hit it.") };
		UntilWord = FMath::Min(UntilWord, 0.f);
		Speak(Bold, Shy);
	}
	bFought = bFight;
	if (const int32 Now = bInside ? Region->depths().at : -1; Now != Hall)
	{
		const bool bFirst = Hall < 0;
		Hall = Now;
		if (Now >= 0 && !bFirst && !bFight)
		{
			using K = hz::HallKind;
			const K Kind = Region->depths().delves[static_cast<size_t>(Region->depths().inside)].halls[static_cast<size_t>(Now)].kind;
			if (Kind == K::Crypt || Kind == K::Graves || Kind == K::Tomb || Kind == K::Ossuary || Kind == K::Bones)
			{
				static const TCHAR* const Bold[] = { TEXT("They can't mind. Can they?"), TEXT("Tread softly. I would want somebody to.") };
				static const TCHAR* const Shy[] = { TEXT("I'm not counting them. I'm not."), TEXT("My grandmother said never to walk between two of them.") };
				Speak(Bold, Shy);
			}
			else if (Kind == K::Hoard || Kind == K::GreatHall || Kind == K::Temple || Kind == K::Nave)
			{
				static const TCHAR* const Bold[] = { TEXT("Now this was worth the walk."), TEXT("Imagine it with the lamps lit.") };
				static const TCHAR* const Shy[] = { TEXT("You could get our whole street in here."), TEXT("It's too quiet for a room this size.") };
				Speak(Bold, Shy);
			}
			else if (Region->depths().light <= 0)
			{
				static const TCHAR* const Bold[] = { TEXT("Hand on my shoulder. We'll go by the wall.") };
				static const TCHAR* const Shy[] = { TEXT("I can't see my own hands. Say something, so I know where you are.") };
				Speak(Bold, Shy);
			}
			else
			{
				static const TCHAR* const Bold[] = { TEXT("Mind the edge there."), TEXT("Which way? I'd say that one, but I always say that one."), TEXT("Somebody's been here before us. Not lately.") };
				static const TCHAR* const Shy[] = { TEXT("Did you hear that? No? Good. Neither did I."), TEXT("It smells like wet stone and old coats."), TEXT("How many torches did you say we had?") };
				Speak(Bold, Shy);
			}
		}
	}
	Draw(DeltaTime);
}

void AHorizonCompany::Draw(float DeltaTime)
{
	using hz::figure::Pose;
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const bool bLit = bDeep && Sim->GetTorchlight() > 0;
	bool bCarried = false;
	if (Folk.IsValid())
	{
		for (const hz::follow::Member& M : Band.all)
		{
			FLook& Self = Looks.FindOrAdd(M.id);
			const FVector At = FVector(M.x, M.y, M.z) * 100.0, Went = Self.bNew ? FVector::ZeroVector : At - Self.At;
			const float Seed = (M.id % 97) * 0.37f, Far = F(Went.Size2D()), Speed = DeltaTime > 0.f && Far < 250.f ? Far / DeltaTime : 0.f;
			if (Self.bNew) { Self.Yaw = M.yaw; }
			Self.Pace += (FMath::Min(1.f, Speed / 75.f) - Self.Pace) * (1.f - FMath::Exp(-DeltaTime * 9.f));
			Self.Yaw = FRotator::NormalizeAxis(Self.Yaw + FRotator::NormalizeAxis(M.yaw - Self.Yaw) * (1.f - FMath::Exp(-DeltaTime * 9.f)));
			Self.Roll += ((M.up() ? 0.f : 1.f) - Self.Roll) * (1.f - FMath::Exp(-DeltaTime * (M.up() ? 2.5f : 6.f)));
			// Long strides at a run.
			if (Far < 250.f) { Self.Stride = FMath::Frac(Self.Stride + Far / (hz::figure::StrideLength * (1.f + 0.7f * FMath::Clamp((Speed - 250.f) / 300.f, 0.f, 1.f)))); }
			Self.At = At;
			Self.bNew = false;
			const bool bFights = M.doing != Doing::Follow && M.up();
			Pose Now = bFights ? hz::figure::brawl(Self.Stride, Self.Pace, M.draw, M.swipe, Seconds, Seed, true) : hz::figure::pose(hz::figure::Doing::Stand, 0.f, M.up() ? Seconds : 0.f, Seed);
			if (!bFights) { Now.towards(hz::figure::pose(hz::figure::Doing::Walk, Self.Stride, Seconds, Seed), Self.Pace); }
			if (Speed > 330.f) { Now.v[Pose::Bend] += 9.f; }
			if (M.up() && M.hurt > 0.4f) { Now.v[Pose::Bend] += 12.f; Now.v[Pose::Tilt] += 5.f; if (!bFights) { Now.v[Pose::ShoulderL] = 30.f; Now.v[Pose::ElbowL] = 110.f; } }
			const float Sore = FMath::Max(0.f, 1.f - M.sore / 0.3f);
			Now.v[Pose::Bend] -= 12.f * Sore;
			if (!bFights && M.up()) { Now.v[Pose::ShoulderR] = 22.f + 0.3f * Now.v[Pose::ShoulderR]; Now.v[Pose::ElbowR] = 40.f; Now.v[Pose::OutR] = 12.f; }  // whatever they carry, in front of them
			const bool bTorch = bLit && !bCarried && M.up();
			if (bTorch) { bCarried = true; Now.v[Pose::ShoulderL] = 42.f; Now.v[Pose::ElbowL] = 72.f; Now.v[Pose::OutL] = 26.f; }
			else if (bFights) { Now.v[Pose::ElbowL] *= 0.8f; }
			const hz::host::Kit Arms[] = { hz::host::Kit::Staff, hz::host::Kit::Axe, hz::host::Kit::Staff, hz::host::Kit::Sword };
			const hz::host::Kit Arm = M.mettle > 1.7f ? hz::host::Kit::Sword : Arms[M.id % 3];
			Folk->Visit(Town, M.id, At, Self.Yaw, Now, Self.Roll + 0.05f * Sore, M.up() ? static_cast<int32>(Arm) : -1, bTorch, bFights);
		}
		for (const FBody& Each : Bodies) { Folk->Visit(Each.Town, Each.Id, Each.At, Each.Yaw, hz::figure::pose(hz::figure::Doing::Stand, 0.f, 0.f, 1.f), 1.f); }
	}
	const bool bBurns = bCarried && Folk.IsValid() && !Folk->GetTorches().IsEmpty();
	Light->SetVisibility(bBurns);
	if (bBurns)
	{
		const FVector Top = Folk->GetTorches()[0];
		Light->SetWorldLocation(Top + FVector(0, 0, 14));
		Light->SetIntensity(750.f * (1.f + 0.2f * FMath::PerlinNoise1D(Seconds * 5.3f + 40.f)));
		if (Fire.IsValid() && React.IsValid()) { Fire->Small.Add({ Top, 0.13f, 0.8f, 611 }); }
	}
}
