#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Templates/UniquePtr.h"
#include "HorizonTownSubsystem.generated.h"

namespace hz { class Town; class Region; class Country; struct DeedResult; namespace depths { struct Plan; } namespace feast { struct Ground; } }

UENUM(BlueprintType)
enum class EHorizonTopic : uint8 { Greeting, Self, Work, Family, Feelings, News, Dream, About, Town, Farewell };

UENUM(BlueprintType)
enum class EHorizonDeed : uint8 { Chat, Compliment, Joke, Insult, Gift, Flirt, HelpWork, Threaten, Fight, Rumour, Steal, AskWork, Apologise };

UENUM(BlueprintType)
enum class EHorizonStance : uint8 { Fight, Run, Hide, Feed };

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
	/** Feet position in the world, in centimetres. */
	UPROPERTY(BlueprintReadOnly, Category = "Horizon") FVector Location = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly, Category = "Horizon") bool bWalking = false;
	UPROPERTY(BlueprintReadOnly, Category = "Horizon") bool bAsleep = false;
};

/** Someone alive and in town, and where. */
struct FHorizonStanding
{
	int32 Id = -1;
	FVector Location = FVector::ZeroVector;
	bool bWalking = false;
	/** What they do at a festival, in the order of hz::feast::Part, or at a trial, in the order of hz::court::Way, and which way they look. Below zero is anywhere else. */
	int32 Feasting = -1, Trying = -1;
	float Yaw = 0.f;
};

/** Something left behind at a crime: which case, which of its clues, what it is in the order of hz::ClueKind, and where it lies. */
struct FHorizonLeft { int32 Case = -1, Index = -1, Kind = 0, Value = 0; bool bFound = false; FVector At = FVector::ZeroVector; float Yaw = 0.f; };

/** One list of things the player can do now, numbered from 0. */
struct FHorizonSheet { FString Title, Note; TArray<FString> Labels; TArray<bool> Dark; bool bNext = false; };  // bNext: the last choice led here

/** Where the player works. Refusal says why there is nothing to do there just now. */
struct FHorizonPost { int32 Place = -1, Trade = 0; float Skill = 0.f; FString Refusal; };

/** The last magic that the player tried. Serial goes up each time. Schools are in the order of hz::School. */
struct FHorizonSpell { int32 Serial = 0, School = 0, Other = 0; bool bWorked = false; TOptional<FVector> On; };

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

/**
 * Owns the simulated country for this world, with all its settlements, and keeps its clock running.
 * The town the player starts in has the corner of its map at the world's origin and its ground floors at height zero.
 * "The town" in the functions below is the settlement nearest the player.
 */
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
	/** How large the country is drawn. The simulation thinks of one square of its map as 300 metres. */
	UPROPERTY(Config, BlueprintReadOnly, Category = "Horizon") float MetresPerCell = 100.f;
	static constexpr int64 DefaultSeed = 7;
	/** How fast townspeople walk, in centimetres per real second. */
	static constexpr float WalkSpeed = 140.f;

	UFUNCTION(BlueprintCallable, Category = "Horizon") void CreateTown(int64 Seed, bool bPeopleAge = true);
	UFUNCTION(BlueprintPure, Category = "Horizon") bool HasTown() const;
	UFUNCTION(BlueprintPure, Category = "Horizon") FString GetTownName() const;
	/** Where the player is, in a few words. */
	UFUNCTION(BlueprintPure, Category = "Horizon") FString GetWhereabouts() const;
	UFUNCTION(BlueprintPure, Category = "Horizon") int32 GetTownCount() const;
	/** The settlement nearest the player, and the one they started in. */
	UFUNCTION(BlueprintPure, Category = "Horizon") int32 GetTownIndex() const { return Here; }
	UFUNCTION(BlueprintPure, Category = "Horizon") int32 GetHomeIndex() const { return Home; }
	/** The corner of a settlement's map, at the height of its ground floors. */
	UFUNCTION(BlueprintPure, Category = "Horizon") FVector GetTownOrigin(int32 Index) const;
	/** Centimetres from the edge of the nearest settlement, below zero inside it. */
	UFUNCTION(BlueprintPure, Category = "Horizon") float GetDistanceToTown(const FVector& At) const;
	/** The height of the land here, and of the water, which is far below the land where there is none. */
	UFUNCTION(BlueprintPure, Category = "Horizon") float GetLandHeight(const FVector& At) const;
	/** Chance, 0 to 1, that a spot of about 60 square metres has a tree. */
	float GetTreeChance(const FVector& Where) const;
	UFUNCTION(BlueprintPure, Category = "Horizon") float GetWaterHeight(const FVector& At) const;
	/** Keeps a spot within the country. */
	FVector KeepInside(const FVector& At) const;
	/** 0 to 24. Drive the sun from this. */
	UFUNCTION(BlueprintPure, Category = "Horizon") float GetHour() const;
	/** How far the leaves have turned, from 0 in spring and summer to 1 at the height of autumn. */
	UFUNCTION(BlueprintPure, Category = "Horizon") float GetAutumn() const;
	/** Shows the leaves of another season, for pictures. Below zero goes back to the real one. */
	void ForceAutumn(float Share) { ForcedAutumn = Share; }
	/** Which way the Mana leans: -1 all Dark, 1 all Light. */
	float GetMana() const;
	void ForceMana(TOptional<float> Lean) { ForcedMana = Lean; }
	const FHorizonSpell& GetSpell() const { return Spell; }
	/** How strongly the meadow shines at night here. */
	float GetMeadowGlow(const FVector& Where) const;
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
	/** Tells the simulation where the player stands, so that deeds are seen by whoever is there. Takes no simulated time. */
	void PlacePlayer(const FVector& Feet, bool bCareful = true);

	// Inside an old place. Its halls are built high over the spot where it stands, out of sight of everything else.
	bool IsInside() const;
	/** The corner its halls are measured from. */
	FVector GetHallOrigin() const;
	/** 0 under the open sky, 1 in a hall where no daylight comes. */
	float GetShelter(const FVector& Eye) const;
	/** Where somebody would stand in the middle of a hall of the place the player is in, and how wide and deep it is. */
	bool GetHall(int32 Index, FVector& OutFeet, FVector2D& OutSize) const;
	/** Minutes of torchlight left. */
	int32 GetTorchlight() const;
	/** True once when the player has to be somewhere else: going in, coming out, or driven back. */
	bool TakeMove(FVector& OutFeet);
	/** Keeps these feet in the hall where something is facing the player, and on a floor. */
	FVector KeepInHall(const FVector& Feet) const;
	/** What is within reach of someone inside who looks this way, in a few words, or empty. */
	FString GetAtHand(const FVector& Eye, const FVector& Direction) const;
	/** Takes, reads, opens or climbs it, and says how that went. */
	FString UseAtHand(const FVector& Eye, const FVector& Direction);
	/** What was left behind at every crime in this town that is still fresh. Found or not, it stays where it lies. */
	TArray<FHorizonLeft> GetLeft() const;
	/** The marks within reach of these feet that whatever the player is tracking has left, and what kind it is, in the order of hz::Beast. */
	TArray<FTransform> GetTracks(const FVector& Near, double Within, int32& OutKind) const;
	/** What the player can tell of the trail they are on, or empty when they follow nothing. */
	FString GetTrailText() const;
	/** Where the trail goes next from the furthest mark that the player has found. False when they follow nothing. */
	bool GetTrailAhead(FVector& Out) const;
	/** Takes up the trail of a band of animals from here, or gives up the one there was, for -1. */
	void Track(int32 Band);
	/** Names of the dead that the player has read here, to call out to whatever stands before them. */
	TArray<FString> GetNamesKnown() const;
	FString SayName(int32 Which);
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
	/** Positions only, for everyone alive and in this town, or in the one nearest the player. Cheap enough to call every frame. */
	void GetResidentLocations(TArray<int32>& OutIds, TArray<FVector>& OutLocations, int32 Index = -1) const;

	/** The same, with who is walking. Worked out once for each moment, however often it is asked for. */
	const TArray<FHorizonStanding>& GetStanding(int32 Index = -1) const;
	/** The hall where a trial is being heard just now, or -1. */
	int32 GetCourt(int32 Index = -1) const;
	/** Until the next festival, in the square or in the temple. */
	int32 GetDaysToFestival() const;
	/** The square, if it is dressed for a festival today. */
	bool GetFeast(hz::feast::Ground& Out, int32 Index = -1) const;

	UFUNCTION(BlueprintCallable, Category = "Horizon") FString Talk(int32 Id, EHorizonTopic Topic, int32 About = -1);
	/** What stands in the player's way out in the country, or empty. */
	UFUNCTION(BlueprintPure, Category = "Horizon") FString GetThreat() const;
	UFUNCTION(BlueprintCallable, Category = "Horizon") FString FaceThreat(EHorizonStance Stance);
	/** Where the nearest band of one kind of beast is, in the order of hz::Beast. */
	bool FindBeasts(int32 Kind, const FVector& Near, FVector& Out) const;
	/** Something the player should be told, once. */
	FString TakeNotice() { return MoveTemp(Notice); }
	UFUNCTION(BlueprintCallable, Category = "Horizon") FString DoDeed(EHorizonDeed Deed, int32 Target, int32 About = -1, int32 Coins = 0);
	/** Everything the player can do with the person in front of them, or with nobody there when Id is -1. Other is somebody else they may speak of. */
	TArray<FHorizonSheet> GetDoings(int32 Id, int32 Other, const FVector& At);
	/** Does one of the things last listed, and says how it went. It may take hours. */
	FString DoThis(int32 Sheet, int32 Which);
	/** True when somebody standing here could start on their own trade. */
	bool GetPost(const FVector& Feet, FHorizonPost& Out) const;
	/** One piece of work is done, with care from 0 to 1. Says what came of it. */
	FString WorkByHand(int32 Minutes, float Care);
	/** What the player rides, by the number of the animal and its kind in the order of hz::Kin. False on foot. */
	bool GetMount(int32& OutId, int32* OutKind = nullptr) const;
	/** How many times faster than on foot the player goes. */
	float GetRidePace() const;
	/** Gets on, or down when Id is below zero. */
	FString Ride(int32 Id);
	/** An animal's name, and what Touch would do. */
	bool GetPet(int32 Id, FString& OutName, FString& OutDeed) const;
	/** Rides the player's own if it will have them, else sits with it, else has a look at it. */
	FString Touch(int32 Id);
	/** The player has set a building on fire, whether they meant to or not. Whoever is there will know. */
	void SetAlight(int32 Place, bool bByPlayer);
	/** Whether somebody here could reach water: a river, the sea, or water in the street. */
	bool IsByWater(const FVector& Feet) const;
	/** In a battle: a blow lands on the player, from 0 to 1. Says how badly hurt they are afterwards, and GetInjury says it at any time. */
	float Struck(float Hit);
	float GetInjury() const;
	/** Wild animals, fought by hand. These pass on what hz::Region says about it. */
	bool Rouse(int32 Band);
	/** Where the simulation has a band now, on the ground or the water there. */
	FVector GetBandSpot(int32 Band) const;
	float GetForce() const;
	float Mauled(float Hit, FString& OutTold);
	FString ThrowFood(bool& bOutTaken);
	FString Faced(int32 Band, int32 Felled, bool bDown);
	/** The same inside an old place, where it is always the one thing that has noticed the player. How: 0 beaten, 1 fed, 2 the player went down. */
	float DeepMauled(float Hit, FString& OutTold);
	/** The same, for somebody who has come along. Below zero when it has killed them. */
	float FellowStruck(int32 Id, float Hit, FString& OutTold);
	/** Asks people of the player's town to come along until there are this many, and says how many there are. For tests and pictures. */
	int32 AskAnyAlong(int32 Many);
	/** How many have said they will come, and whether they are on their way. */
	int32 GetCompanySize() const;
	bool IsCompanyOut() const;
	FString DeepFaced(int32 How);
	FString DeepThrow(bool& bOutTaken);
	/** The same for people, who are in hz::Region::foes(). How: 0 beaten, 1 nobody won, 2 the player went down. */
	void FightByHand();
	float FoesStruck(float Hit, FString& OutTold);
	FString FoesOver(int32 Felled, int32 How);
	FString PayFoes(bool& bOutTaken);
	/** While something in an old place is fought by hand, the player may run from it, and it is drawn by whatever moves it. */
	void SetByHand(bool bOn) { bByHand = bOn; }
	bool IsByHand() const { return bByHand; }
	/** Inside: whether this spot is on the floor of the hall the player is in, and not right against a wall. */
	bool IsInHall(const FVector& Feet, float Rim = 0.4f) const;
	const hz::depths::Plan* GetHalls() const { return Halls.Get(); }
	/** The battle is over for the player. Says what came of it. */
	FString AfterBattle(bool bStood, int32 Felled, int32 Saved);
	/** Puts the player down somewhere else, as if somebody had carried them. */
	void Carry(const FVector& Feet) { Move = Feet; }
	/** The empty building plot the player stands on, or -1. */
	int32 GetPlot(const FVector& At) const;
	/** Goes up when the country itself has changed: a new settlement, or a new road. */
	int32 GetLay() const { return Lay; }
	/** The great landmark the player stands at, or -1. */
	int32 GetLandmark(const FVector& At) const;
	/** Newest first. */
	UFUNCTION(BlueprintPure, Category = "Horizon") TArray<FString> GetChronicle(int32 Max = 20) const;

	UFUNCTION(BlueprintCallable, Category = "Horizon") void SaveTown(TArray<uint8>& OutBytes) const;
	UFUNCTION(BlueprintCallable, Category = "Horizon") bool LoadTown(const TArray<uint8>& Bytes);

	/** The one nearest the player unless told otherwise. */
	const hz::Town* GetTown(int32 Index = -1) const;
	const hz::Region* GetRegion() const { return Region.Get(); }
	const hz::Country* GetCountry() const { return Country.Get(); }
	/** Simulated minutes, with the part of a minute. */
	double GetMinutes() const;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	static constexpr float FloorHeight = 300.f;
	/** Where the Lantern Spire stands, in its own metres to the world's centimetres. False when there is none. */
	bool GetSpire(FTransform& Out) const;
	/** 0 to 1: the light that comes for one breath when somebody puts a hand in the hollow while it is dark. */
	float GetBreath() const;
	/** Whether somebody in this town has lately lost something to the Spire, and keeps looking for it. */
	bool IsForgetting(int32 Id) const;
	/** Streets lie this far below the ground floors of houses. */
	static constexpr float StreetDrop = 15.f;

private:
	TUniquePtr<hz::Region> Region;
	TUniquePtr<hz::Country> Country;
	TUniquePtr<hz::depths::Plan> Halls;
	int32 Inside = -1, Hall = -1;  // as of the last look
	TOptional<FVector> Move, Doorstep;
	bool bByHand = false;
	int32 Home = 0, Here = 0, Lay = 0, Roads = -1;
	double Fraction = 0.0;
	struct FOffered;
	TUniquePtr<FOffered> Offered;
	int32 Lives = 0;  // how many people the player has been
	int32 PlayerPlace = -1;
	FString Notice;
	FString WarWord;  // the last news of the war that came to where the player is
	TMap<int32, int32> Heard;  // how much of each trial the player has been told: 1 the charge, 2 the verdict
	struct FGlance;
	mutable TMap<int32, TUniquePtr<FGlance>> Glances;
	int64 Changes = 0;  // counts whatever may move people without the clock moving
	TOptional<FHorizonWeather> Forced;
	float GroundWet = 0.f, SnowCover = 0.f;

	/** Tells a player who is in the hall what the case is, and how it ends. */
	void Listen();
	/** Notices that the player has gone in or out, or is in another hall. */
	void Attend(bool bMove = true);
	/** Just inside the front door of a building of this town, or the middle of an open place. */
	TOptional<FVector> GetFoothold(int32 Place) const;
	FString Reach(const FVector& Eye, const FVector& Direction, TFunction<hz::DeedResult()>* Act) const;
	/** What there is to do at the Spire: climb it, touch the hollow, go down. */
	enum class ESpire : uint8 { Nothing, Up, Hollow, Down };
	ESpire AtSpire(const FVector& Eye, const FVector& Direction) const;
	double Breath = -100.0;
	/** The one of those things that the player is bending over, if they have not looked at it yet. */
	TOptional<FHorizonLeft> Notices(const FVector& Eye, const FVector& Direction) const;
	struct FFollowed;
	TUniquePtr<FFollowed> Followed;
	/** Lays the trail a little further, or ends it. */
	void FollowOn();
	TSet<int32> Scenes;  // crimes the player has been told of on going in
	mutable TSet<int32> Forgetting;
	mutable int64 ForgettingAt = -1;
	void SettleGround();
	void LayOut();
	void Survey();
	hz::Town* Local() const;
	FVector ToLocal(const FVector& At) const { return At - GetTownOrigin(Here); }
	/** Metres walked per simulated minute, so that people look natural at this day length. */
	float WalkPace() const;
	void WeatherGround(float Hours);
	float ForcedAutumn = -1.f;
	TOptional<float> ForcedMana;
	FHorizonSpell Spell;
};
