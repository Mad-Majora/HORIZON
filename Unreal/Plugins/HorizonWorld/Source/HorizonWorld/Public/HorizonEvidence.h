#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorizonCrowd.h"
#include "HorizonEvidence.generated.h"

/** Draws what was left behind: a hair on the latch, a footprint or pipe ash where a crime was done, and the tracks of whatever the player is following. */
UCLASS()
class HORIZONWORLD_API AHorizonEvidence : public AActor
{
	GENERATED_BODY()

public:
	AHorizonEvidence();
	virtual void Tick(float DeltaTime) override;

	/** How many things lie in this town now. */
	int32 GetCount() const { return Drawn; }
	/** How many prints are drawn of the trail the player is on. */
	int32 GetTrackCount() const { return Tracks; }

private:
	UPROPERTY() TObjectPtr<UMaterialInterface> Skin;
	TMap<int32, FHorizonCrowd> Kinds;  // by what it is, made when first needed
	int32 Drawn = 0, Tracks = 0;
};
