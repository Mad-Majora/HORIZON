#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorizonRainfall.generated.h"

class UInstancedStaticMeshComponent;

/** Rain and snow around the viewer. Every drop falls along the wind until it meets a roof, a wall or the ground. */
UCLASS()
class HORIZONWORLD_API AHorizonRainfall : public AActor
{
	GENERATED_BODY()

public:
	AHorizonRainfall();
	virtual void Tick(float DeltaTime) override;

	/** Where every drop or flake now in the air is. */
	void GetFalling(TArray<FVector>& Out) const;
	int32 GetSplashCount() const;

protected:
	virtual void BeginPlay() override;

private:
	struct FDrop { FVector Where = FVector::ZeroVector, Speed = FVector::ZeroVector; double Floor = 0; float Wait = 0.f, Seed = 0.f; bool bFalling = false; };
	struct FSplash { FVector Where = FVector::ZeroVector; float Age = 1.f; };

	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Rain;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Snow;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Splashes;
	TArray<FDrop> Drops;
	TArray<FSplash> Splashing;
	TArray<FTransform> Shapes, SplashShapes;
	int32 NextSplash = 0;
	bool bSnowing = false;
	FRandomStream Dice;

	void Start(FDrop& Drop, const FVector& Eye, const FVector& Wind, bool bPartWay);
	void Clear();
};
