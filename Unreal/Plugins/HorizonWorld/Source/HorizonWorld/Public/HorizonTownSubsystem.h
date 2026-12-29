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

/** Owns the simulated town for this world and keeps its clock running. */
UCLASS()
class HORIZONWORLD_API UHorizonTownSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	UHorizonTownSubsystem();
	virtual ~UHorizonTownSubsystem() override;

	/** Simulated minutes per real second. 1 makes a day last 24 real minutes. */
	UPROPERTY(BlueprintReadWrite, Category = "Horizon") float MinutesPerSecond = 1.f;

	UFUNCTION(BlueprintCallable, Category = "Horizon") void CreateTown(int64 Seed, bool bPeopleAge = true);
	UFUNCTION(BlueprintPure, Category = "Horizon") bool HasTown() const;
	UFUNCTION(BlueprintPure, Category = "Horizon") FString GetTownName() const;
	/** 0 to 24. Drive the sun from this. */
	UFUNCTION(BlueprintPure, Category = "Horizon") float GetHour() const;
	UFUNCTION(BlueprintCallable, Category = "Horizon") void SkipDays(int32 Days);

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

private:
	TUniquePtr<hz::Town> Town;
	double Fraction = 0.0;
};
