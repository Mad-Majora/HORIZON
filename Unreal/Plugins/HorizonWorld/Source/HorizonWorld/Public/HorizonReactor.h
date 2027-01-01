#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorizonNoise.h"
#include "HorizonReact.h"
#include "HorizonReactor.generated.h"

class AHorizonFire;
class AHorizonSound;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/** Lets loose things act on each other near the player: fire catches and spreads, jars break and spill, water puts out, and a fire by a wall takes the house. */
UCLASS()
class HORIZONWORLD_API AHorizonReact : public AActor
{
	GENERATED_BODY()

public:
	AHorizonReact();
	virtual void Tick(float DeltaTime) override;

	/** What the player has in their hands, or null. Call it every frame. */
	void Hold(AActor* Thing);
	/** What it is, and what can be done with it. Empty for anything that is not loose. */
	FString GetHint() const;
	/** Fills an empty pail where there is water. False when there is nothing to do but put it down. */
	bool Fill(const FVector& Feet);
	/** Pours out what is in an open pail. False when there is nothing to pour. */
	bool Pour(const FVector& From, const FVector& Ahead);

	/** Breaks something that can break, where it is. */
	bool Smash(AActor* Thing);
	void Spill(const FVector& At, hz::react::Fill What, float Litres, bool bAlight = false);
	/** Sudden heat, as from a spell. Reach in centimetres. */
	void Scorch(const FVector& At, float Reach, float Heat);

	/** How much burns near here besides buildings. */
	float GetBlaze(const FVector& At, float Reach) const;
	int32 GetBurningCount() const;
	int32 GetPoolCount() const { return static_cast<int32>(Scene.pools.size()); }
	int32 GetWatchedCount() const { return Things.Num(); }
	bool IsBurning(const AActor* Thing) const;
	/** The next thing of a kind near the player, for tests and pictures. */
	AActor* Find(hz::react::Ware Ware) const;

private:
	struct FThing
	{
		TWeakObjectPtr<AActor> Actor;
		hz::react::Ware Ware = hz::react::Ware::Crate;
		hz::react::Body Body;
		FVector First = FVector::ZeroVector, Looked = FVector::ZeroVector, Speed = FVector::ZeroVector;
		FLinearColor Colour = FLinearColor::White;
		float Litres = 0.f, Shown = -1.f;
		TWeakObjectPtr<UMaterialInstanceDynamic> Coat;
		TWeakObjectPtr<UStaticMeshComponent> Water;
	};
	struct FShard { FVector At, Speed; FRotator Turn, Spin; double Floor = 0.0, Until = 0.0; bool bGlass = false; };

	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Puddles;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Clay;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Glass;
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Shapes;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Wets;  // water, oil and ice
	TMap<int32, FThing> Things;
	TMap<int32, float> Risk;  // how near each building is to catching fire
	hz::react::Scene Scene;
	TArray<FShard> Shards;
	TWeakObjectPtr<AActor> Held;
	TWeakObjectPtr<AHorizonFire> Fire;
	TWeakObjectPtr<AHorizonSound> Sound;
	float UntilLook = 0.f, Behind = 0.f;
	int32 Spells = -1;
	bool bByPlayer = true;

	void Prepare();
	void Gather(const FVector& Eye);
	void Step(const FVector& Eye);
	void Keep();
	void Endanger(float Seconds);
	void Show(float DeltaTime);
	void Ring(hz::noise::Hit Hit, const FVector& At, float Volume);
	/** The floor under here. */
	FVector Under(const FVector& At) const;
	bool IsRoofed(const FVector& At) const;
	FThing* Get(const AActor* Thing);
	const FThing* Get(const AActor* Thing) const { return const_cast<AHorizonReact*>(this)->Get(Thing); }
};
