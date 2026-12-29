#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorizonTownPreview.generated.h"

class UInstancedStaticMeshComponent;

/**
 * Drop one of these into an empty level and press Play: it grows a town and
 * draws it with plain blocks, every wall, floor and door gap in its real place,
 * with a marker for each person. It is scaffolding for real art to replace.
 */
UCLASS()
class HORIZONWORLD_API AHorizonTownPreview : public AActor
{
	GENERATED_BODY()

public:
	AHorizonTownPreview();

	UPROPERTY(EditAnywhere, Category = "Horizon") int64 Seed = 7;
	UPROPERTY(EditAnywhere, Category = "Horizon") bool bPeopleAge = true;
	UPROPERTY(EditAnywhere, Category = "Horizon", meta = (ClampMin = "0")) float MinutesPerSecond = 1.f;
	/** Leave off to look down into the rooms. */
	UPROPERTY(EditAnywhere, Category = "Horizon") bool bDrawRoofs = false;

	virtual void Tick(float DeltaTime) override;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Horizon") TObjectPtr<UInstancedStaticMeshComponent> Walls;
	UPROPERTY(VisibleAnywhere, Category = "Horizon") TObjectPtr<UInstancedStaticMeshComponent> Floors;
	UPROPERTY(VisibleAnywhere, Category = "Horizon") TObjectPtr<UInstancedStaticMeshComponent> Furniture;
	UPROPERTY(VisibleAnywhere, Category = "Horizon") TObjectPtr<UInstancedStaticMeshComponent> Residents;

	void BuildTown();
	static void AddBox(UInstancedStaticMeshComponent* To, double X, double Y, double Z, double W, double D, double H);
};
