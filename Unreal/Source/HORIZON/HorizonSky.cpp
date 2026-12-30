#include "HorizonSky.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "HorizonTownSubsystem.h"

AHorizonSky::AHorizonSky()
{
	PrimaryActorTick.bCanEverTick = true;
}

FVector AHorizonSky::SunDirection(float Hour)
{
	const double Angle = (Hour - 6.0) / 12.0 * UE_DOUBLE_PI;
	// Leaning to one side keeps noon shadows from vanishing.
	return FVector(FMath::Cos(Angle), 0.6 * FMath::Sin(Angle), 0.8 * FMath::Sin(Angle));
}

void AHorizonSky::BeginPlay()
{
	Super::BeginPlay();
	UWorld* World = GetWorld();
	auto MakeLight = [World](int32 Index, const FLinearColor& Color)
	{
		ADirectionalLight* Light = World->SpawnActor<ADirectionalLight>();
		Light->GetRootComponent()->SetMobility(EComponentMobility::Movable);
		UDirectionalLightComponent* Beam = CastChecked<UDirectionalLightComponent>(Light->GetLightComponent());
		Beam->SetAtmosphereSunLight(true);
		Beam->SetAtmosphereSunLightIndex(Index);
		Beam->SetLightColor(Color);
		return Light;
	};
	Sun = MakeLight(0, FLinearColor::White);
	Moon = MakeLight(1, FLinearColor(0.55f, 0.68f, 1.f));

	World->SpawnActor<ASkyAtmosphere>();
	World->SpawnActor<AVolumetricCloud>();
	ASkyLight* Ambient = World->SpawnActor<ASkyLight>();
	Ambient->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Ambient->GetLightComponent()->SetRealTimeCaptureEnabled(true);
	Haze = World->SpawnActor<AExponentialHeightFog>();
	Haze->GetComponent()->SetVolumetricFog(true);  // shafts of light through windows and between trees

	// The eye adapts, but not all the way: noon should feel bright and midnight dark.
	APostProcessVolume* Eye = World->SpawnActor<APostProcessVolume>();
	Eye->bUnbound = true;
	FPostProcessSettings& Look = Eye->Settings;
	Look.bOverride_AutoExposureBias = true;
	Look.AutoExposureBias = -1.f;
	Look.bOverride_AutoExposureMinBrightness = true;
	Look.AutoExposureMinBrightness = -2.f;
	Tick(0.f);
}

void AHorizonSky::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	if (!Sim || !Sun) { return; }
	const FHorizonWeather Weather = Sim->GetWeather();
	const float Target = FMath::Clamp(Weather.Cloud * 0.5f + Weather.Rain * 0.5f, 0.f, 1.f);
	// Clouds gather slowly, unless time has just jumped.
	const float Hour = Sim->GetHour();
	const bool bSteady = DeltaTime > 0.f && FMath::Abs(Hour - LastHour) < 0.5f;
	LastHour = Hour;
	Overcast = bSteady ? FMath::FInterpTo(Overcast, Target, DeltaTime, 0.2f) : Target;

	const FVector ToSun = SunDirection(Hour);
	auto Aim = [this](ADirectionalLight* Light, const FVector& Towards, float Lux)
	{
		const float Up = FMath::SmoothStep(-0.08f, 0.12f, static_cast<float>(Towards.Z));
		Light->SetActorRotation((-Towards).Rotation());
		Light->GetLightComponent()->SetIntensity(Lux * Up * (1.f - 0.75f * Overcast));
		Light->GetLightComponent()->SetVisibility(Up > 0.f);
	};
	Aim(Sun, ToSun, 10.f);
	Aim(Moon, -ToSun, 0.12f);
	Haze->GetComponent()->SetFogDensity(0.003f + 0.03f * Overcast);
}
