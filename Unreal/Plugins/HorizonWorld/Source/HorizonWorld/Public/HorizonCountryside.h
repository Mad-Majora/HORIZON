#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorizonCrowd.h"
#include "HorizonPlants.h"
#include "HorizonCountryside.generated.h"

class AHorizonTownPreview;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class UProceduralMeshComponent;
class UStaticMesh;

/** An animal of a band, where it is now. */
struct FHorizonSeen { int32 Which = 0; FVector At = FVector::ZeroVector; float Yaw = 0.f; };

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
	/** Stops drawing a band, because something else does, and says where each of them was. */
	TArray<FHorizonSeen> Lend(int32 Band);
	/** Draws it again, once this many seconds have passed and they have had time to go somewhere else. */
	void GiveBack(int32 Band, float After);
	/** The animal in the way of a blow or an arrow, or false. At is its middle. */
	bool FindBeast(const FVector& From, const FVector& Direction, float Range, int32& OutBand, int32& OutWhich, FVector& OutAt) const;
	/** A band of something dangerous that the player has come too close to, or -1. */
	int32 FindRoused(const FVector& Feet) const;
	int32 GetSightCount() const { return Sights.Num(); }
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
	struct FGrove { TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> Parts; bool bNear = false; int32 Trees = 0; float Autumn = 0.f; };
	struct FSight { TWeakObjectPtr<UProceduralMeshComponent> Mesh; bool bSolid = false; TWeakObjectPtr<UPointLightComponent> Lamp; };
	struct FBeast { int32 Kind = 0; double Z = 0.0; FVector2D At = FVector2D::ZeroVector; float Yaw = 0.f, Stride = 0.f, Pace = 0.f, Graze = 0.f, Rest = 0.f; uint64 Seen = 0; bool bNew = true; };

	UPROPERTY() TObjectPtr<UStaticMesh> Cube;
	UPROPERTY() TObjectPtr<UStaticMesh> Plane;
	UPROPERTY() TObjectPtr<UStaticMesh> Cylinder;
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> TreeShapes;  // every shape of every kind, first the fine ones and then the plain ones for far away
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> HerbShapes;
	UPROPERTY() TObjectPtr<UStaticMesh> BoulderShape;
	UPROPERTY() TObjectPtr<UMaterialInterface> Paint;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Ground;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Water;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Leaves;   // the same paint, giving way to the wind in different ways
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Shrubs;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Blades;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Ancient;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Shining;  // glowgrass
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> GlowShapes;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Lit;  // a light that nobody tends
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Stone;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Timber;
	UPROPERTY() TMap<int32, TObjectPtr<AHorizonTownPreview>> Towns;
	TMap<FPatchKey, TWeakObjectPtr<UProceduralMeshComponent>> Patches;
	TMap<FIntPoint, FGrove> Groves;
	TMap<FIntPoint, FGrove> Swards;
	TArray<FHorizonCrowd> Kinds[hz::figure::Limbs];  // for each limb, one for each kind of beast
	TMap<int64, FBeast> Beasts;
	TMap<int32, double> Lent;  // bands that something else draws, and until when
	TMap<int32, FSight> Sights;
	TMap<int32, TSharedPtr<hz::plants::Plant>> SightShapes;
	UPROPERTY() TArray<TObjectPtr<UPrimitiveComponent>> Laid;  // water and bridges
	int32 Drawn = 0, Lay = 0;
	FVector LastEye = FVector(UE_BIG_NUMBER);
	float ShownWet = -1.f, ShownSnow = -1.f, UntilLook = 0.f;

	UMaterialInstanceDynamic* Coat(UMaterialInterface* Base, const FLinearColor& Color, float Grain, float Sway = 0.f);
	UInstancedStaticMeshComponent* Part(UStaticMesh* Mesh, bool bSolid);
	/** Takes down everything that stands on the land, and puts it up again as the land is now. */
	void Anew(const FVector& Eye);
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
	/** Many copies of one plant, each with its own place and colour. */
	void Sow(FGrove& Out, UStaticMesh* Shape, UMaterialInterface* Coat, const TArray<FTransform>& Where, const TArray<FLinearColor>& Dyes, bool bSolid, bool bShadow);
	void BuildSight(int32 Index, bool bSolid);
	void UpdateSights(const FVector& Eye, bool bAll);
	void UpdateTowns(const FVector& Eye);
	void UpdateBeasts(const FVector& Eye, float DeltaTime);
	void UpdateWeather();
};
