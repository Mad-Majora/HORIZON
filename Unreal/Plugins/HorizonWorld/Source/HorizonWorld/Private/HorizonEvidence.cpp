#include "HorizonEvidence.h"

#include "Engine/World.h"
#include "HorizonClue.h"
#include "HorizonTownSubsystem.h"
#include "Materials/Material.h"
#include "horizon/justice.h"

AHorizonEvidence::AHorizonEvidence()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.3f;  // nothing here moves
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AHorizonEvidence::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	Drawn = 0;
	if (Sim && Sim->HasTown())
	{
		if (!Skin)
		{
			Skin = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Horizon/M_Folk.M_Folk"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!Skin) { Skin = UMaterial::GetDefaultMaterial(MD_Surface); }
		}
		for (const FHorizonLeft& L : Sim->GetLeft())
		{
			const int32 Key = L.Kind * 64 + L.Value;
			if (!Kinds.Contains(Key)) { Kinds.Add(Key).Make(this, hz::clue::shape({ static_cast<hz::ClueKind>(L.Kind), static_cast<uint8_t>(L.Value) }), Skin, false); }
			Kinds[Key].Add(FTransform(FRotator(0, L.Yaw, 0), L.At, FVector(100.0)), FLinearColor::White);
			++Drawn;
		}
	}
	for (TPair<int32, FHorizonCrowd>& Each : Kinds) { Each.Value.Flush(); }
}
