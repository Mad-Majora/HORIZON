#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorizonMages.generated.h"

class AHorizonFolk;
class AHorizonSound;
class AHorizonSpell;
class UHorizonTownSubsystem;
struct FHorizonStanding;

/**
 * Shows the magic that other people do. Whatever the simulation says somebody has just cast nearby is seen as it happens.
 * Those who are known for it also do small things with it as they go about their day, where the town doesn't mind.
 * Those who keep it secret do so only when they think that nobody is there.
 */
UCLASS()
class HORIZONWORLD_API AHorizonMages : public AActor
{
	GENERATED_BODY()

public:
	AHorizonMages();
	virtual void Tick(float DeltaTime) override;

	/** How many are casting just now, and how many have since the start. */
	int32 GetCasting() const;
	int32 GetCastCount() const { return Count; }
	/** Whoever cast last, or -1. */
	int32 GetLast() const { return Last; }
	/** Has somebody cast now, for pictures and tests. With a moment, in seconds, they stay frozen there. */
	bool Stage(int32 Id, int32 School, float Moment = -1.f);
	void ClearStage();
	/** Whether somebody in the town where the player is has grown up. */
	static bool IsGrown(const UHorizonTownSubsystem& Sim, int32 Id);
	/** Something to tell the player, once. */
	FString TakeWord() { return MoveTemp(Word); }

private:
	struct FCast
	{
		TWeakObjectPtr<AHorizonSpell> Spell;
		int32 Who = -1;
		float Seconds = 0.f, Yaw = 0.f, Held = -1.f;
	};
	static constexpr int32 Most = 3;
	FCast Casts[Most];
	TMap<int32, double> Next;  // when each of them will do it again
	TSet<int32> Told;
	TWeakObjectPtr<AHorizonFolk> Folk;
	TWeakObjectPtr<AHorizonSound> Sound;
	FString Word;
	float UntilLook = 0.f;
	int32 Town = -1, Count = 0, Last = -1;
	int32 Event = -1;          // the last thing that happened here which has been looked at
	bool bStaged = false;

	bool Begin(const FHorizonStanding& Who, int32 School, const TOptional<FVector>& On, float Moment);
	void Look(const FVector& Eye);
};
