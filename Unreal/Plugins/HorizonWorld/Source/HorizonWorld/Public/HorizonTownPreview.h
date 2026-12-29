#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorizonTownPreview.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UPointLightComponent;
class UStaticMesh;

/**
 * Grows a town and draws it with plain shapes: ground, river, trees, and every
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
	UPROPERTY(EditAnywhere, Category = "Horizon", meta = (ClampMin = "0")) float MinutesPerSecond = 0.1f;
	/** Turn off to look down into the rooms. */
	UPROPERTY(EditAnywhere, Category = "Horizon") bool bDrawRoofs = true;

	virtual void Tick(float DeltaTime) override;

	/** Loose objects the player can pick up. */
	int32 GetPropCount() const { return Props.Num(); }
	int32 GetLitCount() const;

protected:
	virtual void BeginPlay() override;

private:
	struct FFlame { FVector Where; bool bLantern; };

	UPROPERTY() TObjectPtr<UStaticMesh> Cube;
	UPROPERTY() TObjectPtr<UStaticMesh> Cylinder;
	UPROPERTY() TObjectPtr<UStaticMesh> Cone;
	UPROPERTY() TObjectPtr<UStaticMesh> Sphere;
	UPROPERTY() TObjectPtr<UMaterialInterface> Paint;
	UPROPERTY() TMap<FName, TObjectPtr<UInstancedStaticMeshComponent>> Parts;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lights;
	UPROPERTY() TArray<TObjectPtr<AActor>> Props;
	TArray<FFlame> Flames;
	TArray<int32> LitFlames;
	float UntilRelight = 0.f;

	void BuildTown();
	void BuildGround(const class UHorizonTownSubsystem& Sim);
	void UpdateLights(float DeltaTime, float Hour);
	UInstancedStaticMeshComponent* Part(FName Name, UStaticMesh* Mesh, const FLinearColor& Color, bool bSolid = true);
	/** Metres in, with X, Y the corner and Z the base. */
	static void AddBox(UInstancedStaticMeshComponent* To, double X, double Y, double Z, double W, double D, double H);
	void AddProp(UStaticMesh* Mesh, const FVector& Metres, const FVector& Size, const FLinearColor& Color, float Kilograms);
};
