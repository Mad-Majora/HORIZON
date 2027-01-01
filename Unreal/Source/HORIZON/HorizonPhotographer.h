#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorizonPhotographer.generated.h"

/** Started with -HorizonPhotos=<folder>: takes a few pictures of the town, then quits. -HorizonShots=78 takes only those whose names start with 7 or 8. */
UCLASS()
class HORIZON_API AHorizonPhotographer : public AActor
{
	GENERATED_BODY()

public:
	AHorizonPhotographer();
	static bool Wanted();
	virtual void Tick(float DeltaTime) override;

private:
	FString Folder, Only;
	int32 Shot = -1;
	int32 Frames = 0;

	bool SetUpShot();
	/** The next view that was asked for, from this one on, or -1. */
	int32 Pick(int32 From) const;
};
