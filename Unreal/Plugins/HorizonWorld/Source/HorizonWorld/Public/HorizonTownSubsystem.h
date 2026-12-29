#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Templates/UniquePtr.h"
#include "HorizonTownSubsystem.generated.h"

namespace hz { class Town; }

UENUM(BlueprintType)
enum class EHorizonTopic : uint8 { Greeting, Self, Work, Family, Feelings, News, Dream, About, Town, Farewell };

UENUM(BlueprintType)
enum class EHorizonDeed : uint8 { Chat, Compliment, Joke, Insult, Gift, Flirt, HelpWork, Threaten, Fight, Rumour, Steal, AskWork, Apologise };

/** Where one person is and what they are doing, ready to drive a character. */
USTRUCT(BlueprintType)
struct HORIZONWORLD_API FHorizonResident
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Horizon") int32 Id = -1;
	UPROPERTY(BlueprintReadOnly, Category = "Horizon") FString Name;
	UPROPERTY(BlueprintReadOnly, Category = "Horizon") int32 Age = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Horizon") FString Job;
	UPROPERTY(BlueprintReadOnly, Category = "Horizon") FString Doing;
	UPROPERTY(BlueprintReadOnly, Category = "Horizon") FString Reason;
	UPROPERTY(BlueprintReadOnly, Category = "Horizon") FString Personality;
	UPROPERTY(BlueprintReadOnly, Category = "Horizon") float Mood = 0.f;
	/** Feet position relative to the town origin, in centimetres. */
	UPROPERTY(BlueprintReadOnly, Category = "Horizon") FVector Location = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly, Category = "Horizon") bool bWalking = false;
	UPROPERTY(BlueprintReadOnly, Category = "Horizon") bool bAsleep = false;
};

USTRUCT(BlueprintType)
struct HORIZONWORLD_API FHorizonWeather
{
	GENERATED_BODY()

	/** All 0 to 1. */
	UPROPERTY(BlueprintReadOnly, Category = "Horizon") float Rain = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Horizon") float Cloud = 0.3f;
	UPROPERTY(BlueprintReadOnly, Category = "Horizon") float Wind = 0.2f;
	UPROPERTY(BlueprintReadOnly, Category = "Horizon") bool bSnow = false;
};

/** Owns the simulated town for this world and keeps its clock running. */
UCLASS()
class HORIZONWORLD_API UHorizonTownSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	UHorizonTownSubsystem();
	virtual ~UHorizonTownSubsystem() override;

	/**
	 * Simulated minutes per real second. At 0.1 a day lasts four real hours.
	 * People cover ground in simulated time, so a faster clock also makes them move faster.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Horizon") float MinutesPerSecond = 0.1f;
	static constexpr int64 DefaultSeed = 7;

	UFUNCTION(BlueprintCallable, Category = "Horizon") void CreateTown(int64 Seed, bool bPeopleAge = true);
	UFUNCTION(BlueprintPure, Category = "Horizon") bool HasTown() const;
	UFUNCTION(BlueprintPure, Category = "Horizon") FString GetTownName() const;
	/** 0 to 24. Drive the sun from this. */
	UFUNCTION(BlueprintPure, Category = "Horizon") float GetHour() const;
	UFUNCTION(BlueprintPure, Category = "Horizon") FHorizonWeather GetWeather() const;
	/** A spot in the street facing the tavern's front door, on the ground. */
	bool GetStart(FVector& OutFeet, FRotator& OutFacing) const;
	/** The person nearest the middle of the view, or -1. */
	int32 FindResident(const FVector& Eye, const FVector& Direction, float Range) const;
	/** Where the stairs within reach of these feet lead. With a choice of both, bUp decides. */
	bool FindStairs(const FVector& Feet, bool bUp, FVector& OutFeet) const;
	UFUNCTION(BlueprintCallable, Category = "Horizon") void SkipDays(int32 Days);

	/** Runs the town forward to the next time the clock shows this hour, 0 to 24. */
	UFUNCTION(BlueprintCallable, Category = "Horizon") void SkipToHour(float Hour);

	UFUNCTION(BlueprintPure, Category = "Horizon") int32 GetResidentCount() const;
	UFUNCTION(BlueprintPure, Category = "Horizon") FHorizonResident GetResident(int32 Id) const;
	/** Positions only, for everyone alive and in town. Cheap enough to call every frame. */
	void GetResidentLocations(TArray<int32>& OutIds, TArray<FVector>& OutLocations) const;

	UFUNCTION(BlueprintCallable, Category = "Horizon") FString Talk(int32 Id, EHorizonTopic Topic, int32 About = -1);
	UFUNCTION(BlueprintCallable, Category = "Horizon") FString DoDeed(EHorizonDeed Deed, int32 Target, int32 About = -1, int32 Coins = 0);
	/** Newest first. */
	UFUNCTION(BlueprintPure, Category = "Horizon") TArray<FString> GetChronicle(int32 Max = 20) const;

	UFUNCTION(BlueprintCallable, Category = "Horizon") void SaveTown(TArray<uint8>& OutBytes) const;
	UFUNCTION(BlueprintCallable, Category = "Horizon") bool LoadTown(const TArray<uint8>& Bytes);

	const hz::Town* GetTown() const { return Town.Get(); }

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	static constexpr float FloorHeight = 300.f;
	/** Streets lie this far below the ground floors of houses. */
	static constexpr float StreetDrop = 15.f;

private:
	TUniquePtr<hz::Town> Town;
	double Fraction = 0.0;
};
