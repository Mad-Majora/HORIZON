#include "HorizonGameMode.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/LightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HorizonTownPreview.h"

void AHorizonGameMode::StartPlay()
{
	UWorld* World = GetWorld();
	if (!TActorIterator<AHorizonTownPreview>(World))
	{
		World->SpawnActor<AHorizonTownPreview>();
	}
	if (!TActorIterator<ADirectionalLight>(World))
	{
		ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(FVector::ZeroVector, FRotator(-50.f, 35.f, 0.f));
		Sun->GetRootComponent()->SetMobility(EComponentMobility::Movable);
		Cast<UDirectionalLightComponent>(Sun->GetLightComponent())->SetAtmosphereSunLight(true);

		World->SpawnActor<ASkyAtmosphere>();

		ASkyLight* Sky = World->SpawnActor<ASkyLight>();
		Sky->GetLightComponent()->SetMobility(EComponentMobility::Movable);
		Sky->GetLightComponent()->SetRealTimeCaptureEnabled(true);
	}
	Super::StartPlay();
}

void AHorizonGameMode::RestartPlayer(AController* NewPlayer)
{
	// The empty start level has no PlayerStart. Begin outside the town's corner, looking in and down.
	const FTransform Start(FRotator(-25.f, 45.f, 0.f), FVector(-2000.0, -2000.0, 5000.0));
	RestartPlayerAtTransform(NewPlayer, Start);
}
