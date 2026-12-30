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
	/** Whatever falls, falls as snow. */
	UPROPERTY(BlueprintReadOnly, Category = "Horizon") bool bSnow = false;
	/** In Celsius. */
	UPROPERTY(BlueprintReadOnly, Category = "Horizon") float Temperature = 12.f;
};

/** Owns the simulated town for this world and keeps its clock running. */
UCLASS(Config = Game)
class HORIZONWORLD_API UHorizonTownSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	UHorizonTownSubsystem();
	virtual ~UHorizonTownSubsystem() override;

	/** Real hours that a full day and night last. Set it in Config/DefaultGame.ini. */
	UPROPERTY(Config, BlueprintReadOnly, Category = "Horizon") float HoursPerDay = 2.f;
	/**
	 * Simulated minutes per real second, worked out from HoursPerDay when play starts.
	 * Speeding it up during play also makes people move faster.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Horizon") float MinutesPerSecond = 0.2f;
	static constexpr int64 DefaultSeed = 7;
	/** How fast townspeople walk, in centimetres per real second. */
	static constexpr float WalkSpeed = 140.f;

	UFUNCTION(BlueprintCallable, Category = "Horizon") void CreateTown(int64 Seed, bool bPeopleAge = true);
	UFUNCTION(BlueprintPure, Category = "Horizon") bool HasTown() const;
	UFUNCTION(BlueprintPure, Category = "Horizon") FString GetTownName() const;
	/** 0 to 24. Drive the sun from this. */
	UFUNCTION(BlueprintPure, Category = "Horizon") float GetHour() const;
	UFUNCTION(BlueprintPure, Category = "Horizon") FHorizonWeather GetWeather() const;
	/** The wind at this moment in centimetres per second, with gusts. */
	FVector GetWind() const;
	/** 0 dry to 1 soaked, for anything in the open. */
	UFUNCTION(BlueprintPure, Category = "Horizon") float GetGroundWet() const { return GroundWet; }
	/** 0 bare to 1 deep. */
	UFUNCTION(BlueprintPure, Category = "Horizon") float GetSnowCover() const { return SnowCover; }
	/** Shows this weather instead of the town's own, with the ground already wet or white to match. The people do not notice it. */
	UFUNCTION(BlueprintCallable, Category = "Horizon") void ForceWeather(const FHorizonWeather& Weather);
	UFUNCTION(BlueprintCallable, Category = "Horizon") void StopForcingWeather() { Forced.Reset(); }
	/** A spot in the street facing the tavern's front door, on the ground. */
	bool GetStart(FVector& OutFeet, FRotator& OutFacing) const;
	/** Tells the town where the player stands, so that deeds are seen by whoever is there. Takes no simulated time. */
	void PlacePlayer(const FVector& Feet);
	/** The name of that place. */
	FString GetPlayerPlace() const;
	/** The person nearest the middle of the view, or -1. */
	int32 FindResident(const FVector& Eye, const FVector& Direction, float Range) const;
	/** Where the stairs within reach of these feet lead. With a choice of both, bUp decides. */
	bool FindStairs(const FVector& Feet, bool bUp, FVector& OutFeet) const;
	/** Sets the building nearest this spot on fire. The town decides how it spreads and who fights it. */
	UFUNCTION(BlueprintCallable, Category = "Horizon") void Ignite(const FVector& Near);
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

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	static constexpr float FloorHeight = 300.f;
	/** Streets lie this far below the ground floors of houses. */
	static constexpr float StreetDrop = 15.f;

private:
	TUniquePtr<hz::Town> Town;
	double Fraction = 0.0;
	int32 PlayerPlace = -1;
	TOptional<FHorizonWeather> Forced;
	float GroundWet = 0.f, SnowCover = 0.f;

	void SettleGround();
	/** Metres walked per simulated minute, so that people look natural at this day length. */
	float WalkPace() const;
	void WeatherGround(float Hours);
};
