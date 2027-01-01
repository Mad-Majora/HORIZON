#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"
#include "GameFramework/Actor.h"
#include "HorizonNoise.h"
#include "HorizonSound.generated.h"

class AHorizonKept;
class AHorizonReact;
class AHorizonWork;
class UAudioComponent;
class USoundWaveProcedural;

/** What the player hears: the weather, water, fire and people all around, and everything nearby that makes a noise. */
UCLASS(Config = Game)
class HORIZONWORLD_API AHorizonSound : public AActor
{
	GENERATED_BODY()

public:
	AHorizonSound();
	virtual void Tick(float DeltaTime) override;

	/** From 0 to 1. Set it in Config/DefaultGame.ini. */
	UPROPERTY(Config) float Loudness = 0.8f;
	void ToggleMute() { bMute = !bMute; }
	bool IsMute() const { return bMute; }

	/** True once every sound has been worked out, a moment after play starts. */
	bool IsReady() const { return bReady; }
	/** How loud a sound that goes on is meant to be now. */
	float GetBed(hz::noise::Bed Bed) const { return Wanted[static_cast<int32>(Bed)]; }
	/** How often a sound has been heard. */
	int32 GetHeard(hz::noise::Hit Hit) const { return Heard[static_cast<int32>(Hit)]; }

	/** Something happens once. Reach is how far off it dies away, in centimetres. */
	void Play(hz::noise::Hit Hit, const FVector& At, float Volume, float Reach, float Pitch = 1.f);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	using FSamples = TArray<uint8>;  // 16 bits each
	struct FLibrary { TSharedPtr<FSamples, ESPMode::ThreadSafe> Beds[hz::noise::Beds]; FSamples Hits[hz::noise::Hits][hz::noise::Takes]; };
	struct FVoice { double Until = 0.0; };

	UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Round;
	UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Voices;
	UPROPERTY() TArray<TObjectPtr<USoundWaveProcedural>> Waves;  // one for each voice, and then one for each bed
	TArray<FVoice> Busy;
	TSharedPtr<FLibrary, ESPMode::ThreadSafe> Library;
	TFuture<TSharedPtr<FLibrary, ESPMode::ThreadSafe>> Coming;
	TWeakObjectPtr<AHorizonKept> Kept;
	TWeakObjectPtr<AHorizonWork> Work;
	TWeakObjectPtr<AHorizonReact> React;
	float Wanted[hz::noise::Beds] = {}, Now[hz::noise::Beds] = {};
	int32 Heard[hz::noise::Hits] = {};
	bool bReady = false, bMute = false, bCovered = false, bWet = false, bAir = false;
	float UntilLook = 0.f, UntilBird = 3.f, UntilPet = 6.f, UntilThunder = 9.f, UntilStep = 0.f, UntilHammer = 1.f, Walked = 0.f;
	int32 Hour = -1, Spells = -1, Strokes = 0;
	FVector LastFeet = FVector(UE_BIG_NUMBER);

	USoundWaveProcedural* MakeWave();
	void Start();
	void LookAround(const FVector& Eye, const FVector& Feet, float Speed);
};
