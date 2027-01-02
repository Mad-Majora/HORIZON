#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorizonCrowd.h"
#include "HorizonEvidence.generated.h"

/** Draws what was left behind where a crime was done: a hair on the latch, a footprint, pipe ash. Each lies where it fell until the town has walked it away. */
UCLASS()
class HORIZONWORLD_API AHorizonEvidence : public AActor
{
	GENERATED_BODY()

public:
	AHorizonEvidence();
	virtual void Tick(float DeltaTime) override;

	/** How many things lie in this town now. */
	int32 GetCount() const { return Drawn; }

private:
	UPROPERTY() TObjectPtr<UMaterialInterface> Skin;
	TMap<int32, FHorizonCrowd> Kinds;  // by what it is, made when first needed
	int32 Drawn = 0;
};
