#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "HorizonClimb.generated.h"

class ACharacter;
class AHorizonSound;

/**
 * Hands and feet on whatever stands in the way. A low edge is climbed onto at
 * once. Anything taller is held onto, for as long as the player's grip lasts.
 */
UCLASS()
class HORIZON_API UHorizonClimb : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Once a frame, before anything else moves the player. Want is where they are trying to go. */
	void Update(float DeltaTime, const FVector& Want, bool bReaching, bool bMayHold);
	/** Pulls up onto an edge in front, or takes hold of the wall, or jumps off it. False if there is nothing to climb. */
	bool Reach(const FVector& Toward);
	void LetGo();

	/** The player is being moved by this, and not by their feet. */
	bool IsBusy() const { return bHolding || Hoist.Num() > 0; }
	bool IsHolding() const { return bHolding; }
	/** From 1, rested, to 0. */
	float GetGrip() const { return Grip; }
	/** True once, when their fingers gave out. */
	bool TakeSlip();

private:
	bool bHolding = false, bSlipped = false;
	float Grip = 1.f, Since = 0.f, Gone = 0.f, Tired = 0.f;
	FVector Face = FVector::ForwardVector;  // out of whatever is held
	TArray<FVector> Hoist;  // the way up and over an edge, still to go
	TWeakObjectPtr<AHorizonSound> Ears;

	ACharacter* Me() const;
	/** Somewhere to stand, above and behind whatever faces along Out. */
	bool FindEdge(const FVector& From, const FVector& Out, float Highest, TArray<FVector>& Way) const;
	bool FindHold(const FVector& From, const FVector& Toward, float Far, FHitResult& Hit) const;
	bool IsClear(const FVector& From, const FVector& To) const;
	void Start();
	void Scrape(float Volume);
};
