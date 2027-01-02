#include "HorizonGameMode.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "HorizonCountryside.h"
#include "HorizonFire.h"
#include "HorizonMages.h"
#include "HorizonSpell.h"
#include "HorizonFolk.h"
#include "HorizonKept.h"
#include "HorizonReactor.h"
#include "HorizonHosts.h"
#include "HorizonCompany.h"
#include "HorizonBeasts.h"
#include "HorizonSound.h"
#include "HorizonEvidence.h"
#include "HorizonHUD.h"
#include "HorizonOldPlace.h"
#include "HorizonPhotographer.h"
#include "HorizonRainfall.h"
#include "HorizonSky.h"
#include "HorizonTownPreview.h"
#include "HorizonTownSubsystem.h"
#include "HorizonWalker.h"
#include "HorizonWork.h"

AHorizonGameMode::AHorizonGameMode()
{
	DefaultPawnClass = AHorizonWalker::StaticClass();
	HUDClass = AHorizonHUD::StaticClass();
}

void AHorizonGameMode::StartPlay()
{
	UWorld* World = GetWorld();
	if (!TActorIterator<AHorizonTownPreview>(World)) { World->SpawnActor<AHorizonTownPreview>(); }
	if (!TActorIterator<AHorizonCountryside>(World)) { World->SpawnActor<AHorizonCountryside>(); }
	if (!TActorIterator<AHorizonFolk>(World)) { World->SpawnActor<AHorizonFolk>(); }
	if (!TActorIterator<AHorizonKept>(World)) { World->SpawnActor<AHorizonKept>(); }
	if (!TActorIterator<AHorizonEvidence>(World)) { World->SpawnActor<AHorizonEvidence>(); }
	if (!TActorIterator<AHorizonSky>(World)) { World->SpawnActor<AHorizonSky>(); }
	if (!TActorIterator<AHorizonRainfall>(World)) { World->SpawnActor<AHorizonRainfall>(); }
	if (!TActorIterator<AHorizonFire>(World)) { World->SpawnActor<AHorizonFire>(); }
	if (!TActorIterator<AHorizonSpell>(World)) { World->SpawnActor<AHorizonSpell>(); }
	if (!TActorIterator<AHorizonMages>(World)) { World->SpawnActor<AHorizonMages>(); }
	if (!TActorIterator<AHorizonWork>(World)) { World->SpawnActor<AHorizonWork>(); }
	if (!TActorIterator<AHorizonReact>(World)) { World->SpawnActor<AHorizonReact>(); }
	if (!TActorIterator<AHorizonHosts>(World)) { World->SpawnActor<AHorizonHosts>(); }
	if (!TActorIterator<AHorizonBeasts>(World)) { World->SpawnActor<AHorizonBeasts>(); }
	if (!TActorIterator<AHorizonCompany>(World)) { World->SpawnActor<AHorizonCompany>(); }
	if (!TActorIterator<AHorizonSound>(World)) { World->SpawnActor<AHorizonSound>(); }
	if (!TActorIterator<AHorizonOldPlace>(World)) { World->SpawnActor<AHorizonOldPlace>(); }
	if (AHorizonPhotographer::Wanted()) { World->SpawnActor<AHorizonPhotographer>(); }
	Super::StartPlay();
}

void AHorizonGameMode::RestartPlayer(AController* NewPlayer)
{
	// Players arrive before play starts, so the town may not exist yet.
	UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	FVector Feet;
	FRotator Facing;
	if (Sim && !Sim->HasTown())
	{
		TActorIterator<AHorizonTownPreview> Placed(GetWorld());
		Sim->CreateTown(Placed ? Placed->Seed : UHorizonTownSubsystem::DefaultSeed, Placed ? Placed->bPeopleAge : true);
	}
	if (Sim && Sim->GetStart(Feet, Facing)) { RestartPlayerAtTransform(NewPlayer, FTransform(Facing, Feet + FVector(0, 0, 95))); }
	else { Super::RestartPlayer(NewPlayer); }
}
