#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorizonOldPlace.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class UProceduralMeshComponent;

/** Draws the halls of the ruin, barrow, lair or holy house that the player is in. There is never more than one. */
UCLASS()
class HORIZONWORLD_API AHorizonOldPlace : public AActor
{
	GENERATED_BODY()

public:
	AHorizonOldPlace();
	virtual void Tick(float DeltaTime) override;

	/** Triangles drawn, for the walls and for what lies between them. */
	int32 GetWalls() const;
	int32 GetThings() const;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Rock;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Hull;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Walls;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Things;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lights;
	UPROPERTY() TObjectPtr<UMaterialInterface> Paint;
	UPROPERTY() TObjectPtr<UMaterialInterface> Shine;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Water;
	uint32 WallsShown = 0, ThingsShown = 0;
	struct FLamp { FVector Where; FLinearColor Color; float Lumens; };
	TArray<FLamp> Lamps;

	UProceduralMeshComponent* Fresh(UProceduralMeshComponent* Old, const FVector& Origin);
};
