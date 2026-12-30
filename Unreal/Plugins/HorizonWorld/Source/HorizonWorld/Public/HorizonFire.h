#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorizonFire.generated.h"

class UInstancedStaticMeshComponent;
class UPointLightComponent;

/** Draws every building that the town says is on fire: flames, sparks, smoke on the wind, and the light they throw. */
UCLASS()
class HORIZONWORLD_API AHorizonFire : public AActor
{
	GENERATED_BODY()

public:
	AHorizonFire();
	virtual void Tick(float DeltaTime) override;

	int32 GetFlameCount() const { return FlameShapes.Num(); }
	int32 GetSmokeCount() const { return SmokeShapes.Num(); }
	int32 GetLitCount() const;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Flames;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Smoke;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lights;
	TArray<FTransform> FlameShapes, SmokeShapes;
};
