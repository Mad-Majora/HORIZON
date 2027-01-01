#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorizonSky.generated.h"

class ADirectionalLight;
class AExponentialHeightFog;
class ASkyLight;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/** Sun, moon, sky, clouds and haze, all driven by the town's clock and weather. */
UCLASS()
class HORIZON_API AHorizonSky : public AActor
{
	GENERATED_BODY()

public:
	AHorizonSky();
	virtual void Tick(float DeltaTime) override;

	/** Unit vector towards the sun. It rises in the east (+X) at 6 and sets at 18. */
	static FVector SunDirection(float Hour);
	/** And towards the small moon, which keeps its own time. */
	static FVector SmallMoonDirection(float Hour);
	int32 GetMoonCount() const { return Moons.Num(); }
	const ADirectionalLight* GetSun() const { return Sun; }

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<ADirectionalLight> Sun;
	UPROPERTY() TObjectPtr<ADirectionalLight> Moon;
	UPROPERTY() TObjectPtr<AExponentialHeightFog> Haze;
	UPROPERTY() TObjectPtr<ASkyLight> SkyFill;
	/** The great moon, its ring and the small moon, drawn far off and carried along with whoever looks. */
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Moons;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> MoonPaint;
	float Overcast = 0.f, LastHour = 0.f, Valley = 0.f, Shelter = 0.f;
};
