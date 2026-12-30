#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorizonCountryside.generated.h"

class AHorizonTownPreview;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UProceduralMeshComponent;
class UStaticMesh;

/**
 * Draws the land between settlements around the player: hills, rivers, the sea, roads, bridges, woods, grass
 * and wild animals. Finely near the player, coarsely far away. Settlements appear as the player comes near them.
 */
UCLASS()
class HORIZONWORLD_API AHorizonCountryside : public AActor
{
	GENERATED_BODY()

public:
	AHorizonCountryside();
	virtual void Tick(float DeltaTime) override;

	/** Builds everything around this spot at once, instead of a little each frame. */
	void Settle(const FVector& Eye);

	int32 GetPatchCount() const { return Patches.Num(); }
	int32 GetTreeCount() const;
	int32 GetGrassCount() const;
	int32 GetBeastCount() const { return Drawn; }
	/** The settlements that are standing now. */
	const TMap<int32, TObjectPtr<AHorizonTownPreview>>& GetTowns() const { return Towns; }

protected:
	virtual void BeginPlay() override;

private:
	/** A square of land: how many times it has been halved, and which one it is. */
	struct FPatchKey
	{
		int32 Level = 0, X = 0, Y = 0;
		bool operator==(const FPatchKey& O) const { return Level == O.Level && X == O.X && Y == O.Y; }
		friend uint32 GetTypeHash(const FPatchKey& K) { return HashCombine(HashCombine(::GetTypeHash(K.Level), ::GetTypeHash(K.X)), ::GetTypeHash(K.Y)); }
	};
	struct FGrove { TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> Parts; bool bNear = false; int32 Trees = 0; };
	struct FKind { TObjectPtr<UInstancedStaticMeshComponent> Bodies, Legs; float Hip = 0, Track = 0, Stance = 0, Scale = 1; bool bUpright = false; };

	UPROPERTY() TObjectPtr<UStaticMesh> Cube;
	UPROPERTY() TObjectPtr<UStaticMesh> Plane;
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> TreeShapes;  // broadleaf, conifer, and the plain far versions of both
	UPROPERTY() TObjectPtr<UStaticMesh> GrassShape;
	UPROPERTY() TObjectPtr<UStaticMesh> BoulderShape;
	UPROPERTY() TObjectPtr<UMaterialInterface> Paint;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Ground;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Water;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Bark;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Leaves;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Needles;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Blades;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Stone;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Timber;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> BeastParts;
	UPROPERTY() TMap<int32, TObjectPtr<AHorizonTownPreview>> Towns;
	TMap<FPatchKey, TWeakObjectPtr<UProceduralMeshComponent>> Patches;
	TMap<FIntPoint, FGrove> Groves;
	TMap<FIntPoint, FGrove> Swards;
	TArray<FKind> Kinds;
	int32 Drawn = 0;
	FVector LastEye = FVector(UE_BIG_NUMBER);
	float ShownWet = -1.f, ShownSnow = -1.f, UntilLook = 0.f;

	UMaterialInstanceDynamic* Coat(UMaterialInterface* Base, const FLinearColor& Color, float Grain, float Sway = 0.f);
	UInstancedStaticMeshComponent* Part(UStaticMesh* Mesh, bool bSolid);
	void BuildWater();
	void BuildBridges();
	void BuildBeasts();
	void Look(const FVector& Eye, bool bAll);
	void Want(const FPatchKey& Key, const FVector2D& Eye, TSet<FPatchKey>& Out) const;
	FBox2D Bounds(const FPatchKey& Key) const;
	UProceduralMeshComponent* BuildPatch(const FPatchKey& Key);
	void PlantGrove(const FIntPoint& Where, bool bNear, FGrove& Out);
	void SowSward(const FIntPoint& Where, FGrove& Out);
	static void Fell(FGrove& Grove);
	void UpdateTowns(const FVector& Eye);
	void UpdateBeasts(const FVector& Eye);
	void UpdateWeather();
};
