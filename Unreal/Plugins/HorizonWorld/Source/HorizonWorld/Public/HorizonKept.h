#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorizonCrowd.h"
#include "HorizonKept.generated.h"

/** Draws the animals that live with people: dogs at their owner's heels, cats and horses by the house, and whatever goes along with the player or carries them. */
UCLASS()
class HORIZONWORLD_API AHorizonKept : public AActor
{
	GENERATED_BODY()

public:
	AHorizonKept();
	virtual void Tick(float DeltaTime) override;

	/** How many are drawn now, and how many of those go with the player. */
	int32 GetCount() const { return Drawn; }
	int32 GetAlongCount() const { return Along; }
	/** Where an animal is drawn. */
	bool FindPet(int32 Id, FVector& Out) const;
	/** Any animal near enough to be heard: its kind, in the order of hz::Kin. False when there is none. */
	bool PickPet(const FVector& Near, double Reach, int32& OutKin, FVector& Out) const;
	/** The animal that someone looks at from close by, or -1. */
	int32 FindFacing(const FVector& Eye, const FVector& Direction) const;
	/** The black dog that walks behind somebody at night, when it can be seen from where the player is. Nobody hears it, and nobody gets near it. */
	bool FindOmen(FVector& Out) const;
	/** How high the back of an animal is, by its kind in the order of hz::Kin. */
	static float GetBack(int32 Kin);
	/** Shows one of a kind of body at a place, for pictures. One that flies has its wings open. A coat below zero is the black dog's. */
	void Stage(int32 Shape, int32 Coat, const FTransform& Where, float Graze, bool bSaddle, bool bFlies = false);
	void ClearStage() { Shown.Reset(); }

private:
	struct FPet
	{
		FVector At = FVector::ZeroVector, Goal = FVector::ZeroVector;
		float Yaw = 0.f, Face = 0.f, Speed = 0.f, Stride = 0.f, Pace = 0.f, Graze = 0.f, Rest = 0.f, Still = 0.f, Beat = 0.f;
		double Until = 0.0;
		int32 Owner = -1, Kin = 0;
		uint64 Seen = 0;
		bool bNew = true, bHere = false, bWaits = false;
	};
	struct FStaged { int32 Shape = 0, Coat = 0; FTransform Where; float Graze = 0.f; bool bSaddle = false, bFlies = false; };

	UPROPERTY() TObjectPtr<UMaterialInterface> Skin;
	TArray<FHorizonCrowd> Kinds[hz::figure::Limbs];  // for each limb, one for each kind of body, made when first needed
	TArray<bool> Made;
	FHorizonCrowd Saddles, Bridles, Reins;
	TMap<int32, FPet> Pets;
	FPet Omen;
	TArray<FStaged> Shown;
	int32 Town = -1, Drawn = 0, Along = 0;

	void DrawOmen(float DeltaTime, const FVector& Eye, const FRotator& View, const FVector& Feet, bool bPlayer);
	void Draw(int32 Shape, const FLinearColor& Coat, const FTransform& Whole, const hz::figure::BeastBody& Body, bool bSaddle, bool bReins = true);
};
