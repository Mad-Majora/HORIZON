#include "HorizonClimb.h"

#include "Components/CapsuleComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HorizonNoise.h"
#include "HorizonSound.h"
#include "HorizonTownSubsystem.h"

namespace
{
constexpr float Wide = 30.f, Half = 90.f;     // the player, as the floor and the walls know them
constexpr float Arms = 235.f;                 // how far above their feet an edge can be
constexpr float ClimbSpeed = 105.f, HoistSpeed = 290.f;
constexpr double Steepest = 0.72;             // anything flatter is walked on
const FCollisionShape Slim = FCollisionShape::MakeCapsule(Wide - 4.f, Half - 4.f);

/** How far the middle of the player is from a surface that they are flat against. */
double Off(const FVector& Out) { return Wide + (Half - Wide) * FMath::Abs(Out.Z) + 5.0; }
}

ACharacter* UHorizonClimb::Me() const { return CastChecked<ACharacter>(GetOwner()); }

bool UHorizonClimb::IsClear(const FVector& From, const FVector& To) const
{
	FHitResult Hit;
	FCollisionQueryParams Query(FName(TEXT("Climb")), false, GetOwner());
	return !GetWorld()->SweepSingleByObjectType(Hit, From, To, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), Slim, Query);
}

bool UHorizonClimb::FindHold(const FVector& From, const FVector& Toward, float Far, FHitResult& Hit) const
{
	FCollisionQueryParams Query(FName(TEXT("Climb")), false, GetOwner());
	return GetWorld()->LineTraceSingleByObjectType(Hit, From, From + Toward.GetSafeNormal() * Far, FCollisionObjectQueryParams(ECC_WorldStatic), Query)
		&& !Hit.bStartPenetrating && Hit.ImpactNormal.Z < Steepest && Hit.ImpactNormal.Z > -0.35;
}

bool UHorizonClimb::FindEdge(const FVector& From, const FVector& Out, float Highest, TArray<FVector>& Way) const
{
	const UWorld* World = GetWorld();
	const FVector Flat = Out.GetSafeNormal2D();
	if (Flat.IsZero()) { return false; }
	FCollisionQueryParams Query(FName(TEXT("Climb")), false, GetOwner());
	const FCollisionObjectQueryParams Still(ECC_WorldStatic);
	const double Feet = From.Z - Half;
	// Straight up, or leaning out around the eaves.
	for (const double Lean : { 0.0, 35.0, 70.0, 105.0 })
	{
		const FVector Foot = From + Flat * Lean;
		if (Lean > 0.0 && !IsClear(From, Foot)) { return false; }
		FHitResult Roof;
		const bool bRoof = World->SweepSingleByObjectType(Roof, Foot, Foot + FVector(0, 0, Highest + 12.0), FQuat::Identity, Still, Slim, Query);
		const double Rise = bRoof ? Roof.Distance - 2.0 : Highest + 12.0;
		if (Rise < 20.0) { continue; }
		for (const double In : { 58.0, 90.0, 125.0 })
		{
			const FVector Above = Foot - Flat * In + FVector(0, 0, Rise);
			FHitResult Floor;
			if (!World->LineTraceSingleByObjectType(Floor, Above, FVector(Above.X, Above.Y, Feet + 30.0), Still, Query) || Floor.bStartPenetrating) { continue; }
			if (!Me()->GetCharacterMovement()->IsWalkable(Floor) || Floor.ImpactPoint.Z - Feet > Highest) { continue; }
			const double High = Floor.ImpactPoint.Z + Half + Wide * (1.0 / FMath::Max(0.4, Floor.ImpactNormal.Z) - 1.0) + 3.0;
			const FVector Over(Foot.X, Foot.Y, High + 6.0), Stand(Above.X, Above.Y, High), On = Stand + FVector(0, 0, 6);
			if (High + 6.0 - From.Z > Rise || !IsClear(Over, On) || World->OverlapAnyTestByObjectType(On, FQuat::Identity, Still, Slim, Query)) { continue; }
			Way.Reset();
			if (Lean > 0.0) { Way.Add(Foot); }
			Way.Add(Over);
			Way.Add(On);
			Way.Add(Stand);
			return true;
		}
	}
	return false;
}

void UHorizonClimb::Start()
{
	Since = Gone = 0.f;
	Me()->GetCharacterMovement()->StopMovementImmediately();
	Me()->GetCharacterMovement()->SetMovementMode(MOVE_None);
}

void UHorizonClimb::Scrape(float Volume)
{
	if (!Ears.IsValid()) { if (const TActorIterator<AHorizonSound> Found(GetWorld()); Found) { Ears = *Found; } }
	if (Ears.IsValid()) { Ears->Play(hz::noise::Hit::StepWood, Me()->GetActorLocation(), Volume, 900.f, 0.8f); }
}

bool UHorizonClimb::Reach(const FVector& Toward)
{
	const FVector At = Me()->GetActorLocation(), Flat = Toward.GetSafeNormal2D();
	if (Hoist.Num() > 0) { return true; }
	if (bHolding)
	{
		if (!Flat.IsZero() && FVector::DotProduct(Flat, Face.GetSafeNormal2D()) < -0.3) { return true; }  // on up
		const FVector Away = Face.GetSafeNormal2D() * 330.0 + FVector(0, 0, 330);
		LetGo();
		Me()->LaunchCharacter(Away, true, true);
		return true;
	}
	if (Flat.IsZero()) { return false; }
	// Something in the way, at the height of the knees, the chest or the head.
	FHitResult Hit;
	bool bWall = false;
	for (const double Up : { -50.0, 20.0, 70.0 }) { if (!bWall) { bWall = FindHold(At + FVector(0, 0, Up), Flat, 85.f, Hit) && !Me()->GetCharacterMovement()->IsWalkable(Hit); } }
	if (!bWall || FVector::DotProduct(Flat, Hit.ImpactNormal) > -0.35) { return false; }
	if (TArray<FVector> Way; FindEdge(At, Hit.ImpactNormal, Arms, Way))
	{
		Start();
		Hoist = MoveTemp(Way);
		Scrape(0.35f);
		return true;
	}
	return false;
}

void UHorizonClimb::LetGo()
{
	if (!IsBusy()) { return; }
	bHolding = false;
	Hoist.Reset();
	Me()->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
}

bool UHorizonClimb::TakeSlip()
{
	const bool bWas = bSlipped;
	bSlipped = false;
	return bWas;
}

void UHorizonClimb::Update(float DeltaTime, const FVector& Want, bool bReaching, bool bMayHold)
{
	ACharacter* Who = Me();
	UCharacterMovementComponent* Move = Who->GetCharacterMovement();
	const FVector At = Who->GetActorLocation(), Flat = Want.GetSafeNormal2D();
	Since += DeltaTime;
	if (Hoist.Num() > 0)
	{
		double Left = HoistSpeed * DeltaTime;
		FVector Now = At;
		while (Left > 0.0 && Hoist.Num() > 0)
		{
			const double Far = FVector::Dist(Now, Hoist[0]);
			if (Far > Left) { Now += (Hoist[0] - Now) * (Left / Far); Left = 0.0; }
			else { Now = Hoist[0]; Left -= Far; Hoist.RemoveAt(0); }
		}
		Who->SetActorLocation(Now);
		if (Hoist.Num() == 0) { Move->SetMovementMode(MOVE_Falling); }
		return;
	}
	if (!bHolding)
	{
		if (Move->IsMovingOnGround()) { Grip = FMath::Min(1.f, Grip + DeltaTime * 0.35f); }
		Tired = FMath::Max(0.f, Tired - DeltaTime);
		// In the air, or walking up to a wall with the key held down.
		if (!bReaching || Flat.IsZero() || (!Move->IsFalling() && !Move->IsMovingOnGround())) { return; }
		if (Reach(Flat)) { return; }
		FHitResult Hit;
		if (!bMayHold || Tired > 0.f || Grip < 0.1f || !FindHold(At + FVector(0, 0, 30), Flat, 75.f, Hit) || Move->IsWalkable(Hit) || FVector::DotProduct(Flat, Hit.ImpactNormal.GetSafeNormal2D()) > -0.5) { return; }
		const FVector On = Hit.ImpactPoint + Hit.ImpactNormal * Off(Hit.ImpactNormal) - FVector(0, 0, 30);
		if (!IsClear(At, On)) { return; }
		Start();
		bHolding = true;
		Face = Hit.ImpactNormal;
		Scrape(0.4f);
		return;
	}

	// Holding on. Into the wall is up, and out of it is down.
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const float Wet = Sim && !Sim->IsInside() ? Sim->GetWeather().Rain : 0.f;
	const double Up = -FVector::DotProduct(Want.GetClampedToMaxSize(1.0), Face.GetSafeNormal2D());
	const FVector Aside = FVector::CrossProduct(FVector::UpVector, Face).GetSafeNormal(), Along = FVector::CrossProduct(Face, Aside).GetSafeNormal();
	const double Over = FVector::DotProduct(Want.GetClampedToMaxSize(1.0), Aside);
	const bool bMoves = FMath::Abs(Up) + FMath::Abs(Over) > 0.15;
	Grip -= DeltaTime * (bMoves ? 0.07f : 0.03f) * (1.f + 1.5f * Wet) * (Face.Z > 0.3 ? 0.5f : 1.f);
	if (Grip <= 0.f || !bMayHold)
	{
		bSlipped = Grip <= 0.f;
		Grip = FMath::Max(0.f, Grip);
		Tired = 1.5f;
		LetGo();
		return;
	}
	if (!bMoves) { return; }

	if (Up > 0.3)
	{
		if (TArray<FVector> Way; FindEdge(At, Face, 225.f, Way)) { bHolding = false; Start(); Hoist = MoveTemp(Way); Scrape(0.35f); return; }
	}
	const FVector Step = (Along * Up + Aside * Over * 0.8) * (ClimbSpeed * DeltaTime);
	FVector Next = At + Step;
	// The surface may turn, so look for it again from where the hands will be.
	FHitResult Hit;
	if (!FindHold(Next + FVector(0, 0, 30), -Face, 130.f, Hit) && !FindHold(Next - FVector(0, 0, 30), -Face, 130.f, Hit))
	{
		// Nothing more to hold on that side, except the ground.
		if (Up < -0.3) { LetGo(); }
		return;
	}
	if (Up > 0.0 && Move->IsWalkable(Hit))
	{
		// Over the eaves, onto a roof that can be walked on.
		const FVector Stand = Hit.ImpactPoint + FVector(0, 0, Half + Wide * (1.0 / FMath::Max(0.3, Hit.ImpactNormal.Z) - 1.0) + 4.0);
		if (IsClear(At, Stand)) { bHolding = false; Start(); Hoist = { Stand }; Scrape(0.35f); return; }
	}
	const FVector Was = Face;
	Face = FMath::VInterpNormalRotationTo(Face, Hit.ImpactNormal, DeltaTime, 220.f);
	const double Gap = FVector::DotProduct(Next - Hit.ImpactPoint, Hit.ImpactNormal);
	Next += Hit.ImpactNormal * FMath::Clamp(Off(Hit.ImpactNormal) - Gap, -200.0 * DeltaTime, 200.0 * DeltaTime);
	if (!IsClear(At, Next))
	{
		Face = Was;
		if (Up < -0.3) { LetGo(); }  // feet on the ground
		return;
	}
	Who->SetActorLocation(Next);
	Gone += static_cast<float>(Step.Size());
	if (Gone > 60.f) { Gone = 0.f; Scrape(0.22f); }
}
