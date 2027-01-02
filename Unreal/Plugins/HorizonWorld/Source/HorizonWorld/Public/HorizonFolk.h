#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorizonCrowd.h"
#include "HorizonHost.h"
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
	/** Somebody who is in a fight stands and moves as it says, for one frame. Afterwards they pick themselves up and walk back to what they were doing. */
	void Hold(int32 Id, const FVector& At, float Yaw, const hz::figure::Pose& Pose, float Roll);
	/** Draws somebody who is not in the town where the player is, for one frame: whoever has come along. Ready to strike, or leaning on what they carry. */
	void Visit(int32 InTown, int32 Id, const FVector& At, float Yaw, const hz::figure::Pose& Pose, float Roll, int32 Weapon = -1, bool bTorch = false, bool bReady = false) { Guests.Add({ InTown, Id, Weapon, bTorch, bReady, { At, Pose, Yaw, Roll } }); }
	/** Where the torches burn that were carried a moment ago. */
	const TArray<FVector>& GetTorches() const { return Torches; }
	int32 GetGuestCount() const { return Visitors; }
	/** Which way somebody faces, as they are drawn. */
	float GetYaw(int32 Id) const { const FSoul* Soul = Souls.Find(Id); return Soul ? Soul->Yaw : 0.f; }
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
		// Left over from a fight.
		FVector Off = FVector::ZeroVector;
		float Roll = 0.f;
	};
	FHorizonCrowd Parts[hz::figure::Bits];
	TMap<int32, FSoul> Souls;
	struct FHeld { FVector At; hz::figure::Pose Pose; float Yaw, Roll; };
	TMap<int32, FHeld> Helds;
	struct FGuest { int32 Town, Id, Weapon; bool bTorch, bReady; FHeld Held; };
	TArray<FGuest> Guests;
	TArray<FVector> Torches;
	FHorizonCrowd Kits[hz::host::Kits], Torch;
	UPROPERTY() TObjectPtr<UMaterialInterface> Hide;
	int32 Town = -1, Near = 0, Far = 0, Others = 0, Visitors = 0;
	int32 Doings[static_cast<int32>(hz::figure::Doing::Count)] = {};
};
