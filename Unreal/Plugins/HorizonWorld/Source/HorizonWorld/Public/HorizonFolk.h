#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorizonCrowd.h"
#include "HorizonFolk.generated.h"

/** Draws the people of the settlement nearest the player, moving as their day asks of them. */
UCLASS()
class HORIZONWORLD_API AHorizonFolk : public AActor
{
	GENERATED_BODY()

public:
	AHorizonFolk();
	virtual void Tick(float DeltaTime) override;

	/** People close enough to have moving limbs, and those far away who are drawn whole. */
	int32 GetNearCount() const { return Near; }
	int32 GetFarCount() const { return Far; }
	/** How many of the people close by are not human. */
	int32 GetOtherCount() const { return Others; }
	/** How many are doing this right now, of those near. */
	int32 GetDoingCount(hz::figure::Doing Doing) const { return Doings[static_cast<int32>(Doing)]; }

protected:
	virtual void BeginPlay() override;

private:
	/** What is remembered of someone from one frame to the next. */
	struct FSoul
	{
		FVector At = FVector::ZeroVector;
		hz::figure::Pose Pose;
		float Yaw = 0.f, Rest = 0.f, Stride = 0.f;
		int64 Arrived = -1;
		uint64 Seen = 0;
		bool bNew = true, bPosed = false;
	};
	FHorizonCrowd Parts[hz::figure::Bits];
	TMap<int32, FSoul> Souls;
	int32 Town = -1, Near = 0, Far = 0, Others = 0;
	int32 Doings[static_cast<int32>(hz::figure::Doing::Count)] = {};
};
