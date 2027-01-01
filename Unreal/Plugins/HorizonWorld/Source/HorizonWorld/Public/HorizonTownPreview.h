#pragma once

#include "CoreMinimal.h"
#include "HorizonReact.h"
#include "GameFramework/Actor.h"
#include "HorizonTownPreview.generated.h"

namespace hz::masonry { struct Work; }

namespace hz { class Town; struct Place; }
class UBoxComponent;
class UHorizonCloth;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class UProceduralMeshComponent;
class UStaticMesh;

/** One sort and size of furniture, and whatever glows in it. */
USTRUCT()
struct FHorizonPiece
{
	GENERATED_BODY()
	UPROPERTY() TObjectPtr<UStaticMesh> Body;
	UPROPERTY() TObjectPtr<UStaticMesh> Glow;
};

/**
 * Draws one settlement with plain shapes: ground, river, trees, and every
 * building with its real rooms, doors, windows and stairs. People are simple
 * figures, barrels and crates are loose, and hearths and lanterns give light.
 * It is scaffolding for real art to replace.
 */
UCLASS()
class HORIZONWORLD_API AHorizonTownPreview : public AActor
{
	GENERATED_BODY()

public:
	AHorizonTownPreview();

	UPROPERTY(EditAnywhere, Category = "Horizon") int64 Seed = 7;
	UPROPERTY(EditAnywhere, Category = "Horizon") bool bPeopleAge = true;
	/** Which settlement of the country to draw. Below zero is the one the player starts in. */
	UPROPERTY(EditAnywhere, Category = "Horizon") int32 TownIndex = -1;
	/** Turn off to look down into the rooms. */
	UPROPERTY(EditAnywhere, Category = "Horizon") bool bDrawRoofs = true;

	virtual void Tick(float DeltaTime) override;

	/** Loose objects the player can pick up. */
	int32 GetPropCount() const { return Props.Num(); }
	const TArray<TObjectPtr<AActor>>& GetProps() const { return Props; }
	/** Every hearth and open fire. */
	void GetFires(TArray<FVector>& Out) const;
	/** How many buildings have their painted roofs on. */
	int32 GetDressedCount() const { return RoofCrowns.Num(); }
	int32 GetLitCount() const;
	/** Buildings that are going up, or pegged out, and tents. */
	int32 GetSiteCount() const { return SitesShown; }
	int32 GetTentCount() const { return TentsShown; }
	/** Tables and the like that were put out for a festival. */
	int32 GetFeastCount() const { return Laid.Num(); }
	const TArray<TObjectPtr<UHorizonCloth>>& GetCloths() const { return Cloths; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void Furnish(const hz::Place& Place, hz::masonry::Work& Lamps);
	/** Open to the sky, sheltered from it, or standing where the wind sways it. */
	enum class EFinish : uint8 { Open, Sheltered, Swaying, Water, Smooth };
	struct FFlame { FVector Where; bool bLantern; float Strong = 1.f; bool bHung = false; };

	UPROPERTY() TObjectPtr<UStaticMesh> Cube;
	UPROPERTY() TObjectPtr<UStaticMesh> Cylinder;
	UPROPERTY() TObjectPtr<UStaticMesh> Sphere;
	UPROPERTY() TObjectPtr<UMaterialInterface> Paint;
	UPROPERTY() TMap<FName, TObjectPtr<UInstancedStaticMeshComponent>> Parts;
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> WareShapes;
	UPROPERTY() TMap<FName, FHorizonPiece> Pieces;  // furniture, by sort and size
	UPROPERTY() TObjectPtr<UMaterialInterface> WareSkin;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lights;
	UPROPERTY() TArray<TObjectPtr<AActor>> Props;
	UPROPERTY() TArray<TObjectPtr<UHorizonCloth>> Cloths;
	/** Paint out in the open, which rain and snow change, and paint that the wind sways. */
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Exposed;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Swaying;
	UPROPERTY() TObjectPtr<UMaterialInterface> ClothPaint;
	UPROPERTY() TObjectPtr<UMaterialInterface> LeafPaint;
	UPROPERTY() TObjectPtr<UMaterialInterface> Masonry;  // whatever carries its own colours
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> LampLight;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Crowns;  // one section for each roof
	float ShownWet = -1.f, ShownSnow = -1.f;
	TArray<FFlame> Flames;
	struct FRoof { int32 Place; int32 Instance; FTransform Whole; bool bFallen = false; };
	struct FCrown { int32 Place; int32 Section; bool bFallen = false; };
	struct FGrown { int32 Kind, Instance; float X, Y, Luck; };
	TArray<FRoof> RoofHalves;
	TArray<FCrown> RoofCrowns;
	TArray<FGrown> Grown;
	float ShownAutumn = -1.f;
	TArray<int32> LitFlames;
	/** What stood here when it was last drawn, and how far the unfinished things were. */
	uint32 Stands = 0, Rises = 0;
	TMap<int32, uint32> Stocked;  // loose things are put out once for each place, and again only if its rooms change
	TMultiMap<int32, TWeakObjectPtr<AActor>> Loose;
	int32 Stocking = -1, SitesShown = 0, TentsShown = 0, SteadyFlames = 0;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Works;
	UPROPERTY() TArray<TObjectPtr<UBoxComponent>> Laid;
	UPROPERTY() TArray<TObjectPtr<UBoxComponent>> Fences;
	float UntilRelight = 0.f, LitHour = 0.f;

	const hz::Town* GetTown() const;
	/** A camp, a hamlet or a village that the player started, in the order of hz::Colony::stage, or -1 for anywhere else. */
	int32 GetStage() const;
	uint32 WhatStands() const;
	uint32 WhatRises() const;
	void Build();
	void Raze();
	void BuildWorks();
	void BuildTown();
	void BuildGround();
	void Adorn();
	void DyeTrees();
	void HangCloth(const FVector& Metres, double Yaw, float Width, float Height, const FLinearColor& Color, bool bLaundry);
	void UpdateWeather(float DeltaTime, const TArray<FVector>& People);
	void UpdateRoofs();
	void UpdateLights(float DeltaTime, float Hour);
	UInstancedStaticMeshComponent* Part(FName Name, UStaticMesh* Mesh, const FLinearColor& Color, bool bSolid = true, EFinish Finish = EFinish::Open);
	/** Metres in, with X, Y the corner and Z the base. */
	static void AddBox(UInstancedStaticMeshComponent* To, double X, double Y, double Z, double W, double D, double H);
	AActor* AddProp(UStaticMesh* Mesh, const FVector& Metres, const FVector& Size, const FLinearColor& Color, float Kilograms, bool bOutside, hz::react::Ware Ware = hz::react::Ware::Crate);
	/** Something to carry and use, standing on its foot. */
	void AddWare(hz::react::Ware Ware, const FVector& Metres, bool bOutside);
	UMaterialInstanceDynamic* Mix(UObject* Owner, UMaterialInterface* Base, const FLinearColor& Color, EFinish Finish);
};
