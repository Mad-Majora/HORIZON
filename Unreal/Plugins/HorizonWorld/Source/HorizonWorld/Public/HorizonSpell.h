#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorizonThreads.h"
#include "HorizonTownSubsystem.h"
#include "HorizonSpell.generated.h"

class UMaterialInstanceDynamic;
class UPointLightComponent;
class UProceduralMeshComponent;

/** Draws the magic that the player casts: threads of Mana that gather at the hands and then become the thing itself. */
UCLASS()
class HORIZONWORLD_API AHorizonSpell : public AActor
{
	GENERATED_BODY()

public:
	AHorizonSpell();
	virtual void Tick(float DeltaTime) override;

	/** Casts from this spot on the ground. With a moment, in seconds, it stays frozen there. */
	void Show(const FHorizonSpell& Spell, const FVector& Feet, double Yaw, float Moment = -1.f);
	void Stop();
	/** This one shows what somebody other than the player casts. */
	void Lend() { bMine = false; }
	bool IsMine() const { return bMine; }
	/** How many threads' corners are drawn just now. */
	int32 GetThreadCount() const { return Drawn; }

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Threads;
	UPROPERTY() TObjectPtr<UPointLightComponent> Light;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Paint;
	hz::weaving::Cast Work;
	float Seconds = -1.f, Held = -1.f;
	int32 Seen = 0, Drawn = 0;
	bool bMine = true;

	void Draw();
};
