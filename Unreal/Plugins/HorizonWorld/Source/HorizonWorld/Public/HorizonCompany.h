#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorizonFollow.h"
#include "HorizonCompany.generated.h"

class AHorizonBeasts;
class AHorizonFire;
class AHorizonFolk;
class AHorizonReact;
class AHorizonSound;
class UHorizonTownSubsystem;
class UPointLightComponent;

/**
 * People who have come along with the player: out of the gate, across country, and down into the old places. They keep up, fight beside the player,
 * get hurt, carry a torch where it is dark, and say something now and then. Who they are is up to the simulation.
 */
UCLASS()
class HORIZONWORLD_API AHorizonCompany : public AActor
{
	GENERATED_BODY()

public:
	AHorizonCompany();
	virtual void Tick(float DeltaTime) override;

	int32 GetCount() const { return static_cast<int32>(Band.all.size()); }
	int32 GetDownCount() const;
	/** How often one of them has landed a blow, and been hit. */
	int32 GetStruck() const { return Struck; }
	int32 GetHits() const { return Hits; }
	/** Where one of them stands. */
	bool GetPlace(int32 Index, FVector& OutAt) const;
	/** The one the player is looking at, or -1. */
	int32 Find(const FVector& From, const FVector& Direction, float Range) const;
	/** Who that is, and what E does. */
	bool Get(int32 Index, FString& OutName, FString& OutUse) const;
	/** Helps them up, or passes a word with them. */
	FString Use(int32 Index);
	/** Something to tell the player, once. */
	FString TakeWord() { return MoveTemp(Word); }
	/** Stands them around a spot, looking this way, until told otherwise. For pictures. */
	void Stage(const FVector& At, float Yaw) { bStaged = true; Staged = At; StagedYaw = Yaw; }
	void ClearStage() { bStaged = false; }

private:
	struct FBody { int32 Town = -1, Id = -1; FVector At = FVector::ZeroVector; float Yaw = 0.f; };
	struct FLook { float Stride = 0.f, Pace = 0.f, Yaw = 0.f, Roll = 0.f; FVector At = FVector::ZeroVector; bool bNew = true; };
	hz::follow::Band Band;
	TMap<int32, FLook> Looks;
	TArray<FBody> Bodies;
	UPROPERTY() TObjectPtr<UPointLightComponent> Light;
	TWeakObjectPtr<AHorizonFolk> Folk;
	TWeakObjectPtr<AHorizonBeasts> Beasts;
	TWeakObjectPtr<AHorizonSound> Sound;
	TWeakObjectPtr<AHorizonFire> Fire;
	TWeakObjectPtr<AHorizonReact> React;
	FString Word;
	FVector Feet = FVector::ZeroVector;
	float UntilWord = 6.f, Seconds = 0.f;
	int32 Town = -1, Hall = -1, Said = 0, Struck = 0, Hits = 0;
	bool bDeep = false, bFought = false, bStaged = false;
	FVector Staged = FVector::ZeroVector;
	float StagedYaw = 0.f;

	bool Ground(float X, float Y, float Near, float& OutZ) const;
	FString NameOf(int32 InTown, int32 Id, bool bFull = false) const;
	/** One of them says something, unless somebody just has. */
	void Speak(TConstArrayView<const TCHAR*> Bold, TConstArrayView<const TCHAR*> Shy, bool bAnyway = false);
	/** Puts them around the player at once. */
	void Place(const FVector& At, float Yaw);
	void Draw(float DeltaTime);
};
