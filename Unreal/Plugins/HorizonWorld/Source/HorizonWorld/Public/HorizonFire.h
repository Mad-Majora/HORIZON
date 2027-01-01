#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorizonFire.generated.h"

class UInstancedStaticMeshComponent;
class UPointLightComponent;

/** A fire no bigger than a crate, and a cloud of smoke or steam that soon blows away. Metres across. */
struct FHorizonSmallFire { FVector At = FVector::ZeroVector; float Wide = 0.5f, Strong = 1.f; int32 Seed = 0; };
struct FHorizonPuff { FVector At = FVector::ZeroVector; double Began = 0.0; float Wide = 1.f; };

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
	/** Whatever burns besides the buildings. Whoever minds them sets these afresh every frame. */
	TArray<FHorizonSmallFire> Small;
	TArray<FHorizonPuff> Puffs;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Flames;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Smoke;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lights;
	TArray<FTransform> FlameShapes, SmokeShapes;
};
