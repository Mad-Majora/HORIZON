#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorizonPhotographer.generated.h"

/** Started with -HorizonPhotos=<folder>: takes a few pictures of the town, then quits. */
UCLASS()
class HORIZON_API AHorizonPhotographer : public AActor
{
	GENERATED_BODY()

public:
	AHorizonPhotographer();
	static bool Wanted();
	virtual void Tick(float DeltaTime) override;

private:
	FString Folder;
	int32 Shot = -1;
	int32 Frames = 0;

	bool SetUpShot();
};
