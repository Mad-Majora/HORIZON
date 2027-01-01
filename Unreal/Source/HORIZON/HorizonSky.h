#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorizonSky.generated.h"

class ADirectionalLight;
class AExponentialHeightFog;
class APostProcessVolume;
class ASkyLight;
class UMaterialInstanceDynamic;
class USkyAtmosphereComponent;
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
	/** And towards the great moon or the small one, each at its own stage: 0 is new, beside the sun, and 0.5 is full, across from it. */
	static FVector MoonDirection(float Hour, float Stage, bool bSmall);
	/** The great moon takes 24 days from full to full, and the small one 9, so they are seldom full together. */
	static float GetStage(double Minutes, bool bSmall);
	/** Holds both moons at one stage, for pictures and tests. Less than 0 lets them go. */
	void ForceStage(float Stage) { Forced = Stage; }
	/** How strong the light of the moons is now, in lux, before any cloud. */
	float GetMoonlight() const { return Moonlight; }
	bool HasStars() const { return Stars != nullptr; }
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
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Stars;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> StarPaint;
	UPROPERTY() TObjectPtr<APostProcessVolume> Eye;
	UPROPERTY() TObjectPtr<USkyAtmosphereComponent> Air;
	bool bCrooked = false;
	float Forced = -1.f, Moonlight = 0.f;
	float Mana = 0.f, Overcast = 0.f, LastHour = 0.f, Valley = 0.f, Shelter = 0.f;
};
