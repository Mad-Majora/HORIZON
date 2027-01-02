#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorizonCrowd.h"
#include "HorizonFollow.h"
#include "HorizonFray.h"
#include "HorizonHost.h"
#include "HorizonVermin.h"
#include "HorizonNoise.h"
#include "HorizonBeasts.generated.h"

class AHorizonCountryside;
class AHorizonFolk;
class AHorizonSound;

/**
 * Wild animals, people with a grudge, or whatever lives in the old places, that have noticed the player, or that the player has gone for. They come out of the country around them,
 * fight by the rules in HorizonFray, and go back to it. The simulation is told how it ended.
 */
UCLASS()
class HORIZONWORLD_API AHorizonBeasts : public AActor
{
	GENERATED_BODY()

public:
	AHorizonBeasts();
	virtual void Tick(float DeltaTime) override;

	/** True while something means the player harm. */
	bool IsFighting() const { return bOn && !bSettled; }
	/** How long this has been going on, in seconds. */
	float GetAge() const { return Age; }
	/** True when it is people: somebody who has their fists up, robbers, or whoever a power has sent. */
	bool IsPeople() const { return Against != 0; }
	/** What they say as they come up, or empty. */
	const FString& GetDare() const { return Dare; }
	/** What is in the player's hands is up and ready. */
	bool IsReady() const { return Ready > 0.f; }
	/** What the player can do about it, or empty. */
	const FString& GetOrders() const { return Orders; }

	/** Swings or shoots. Does nothing in a town, unless somebody there has picked a fight. True when something was hit, or may be once the arrow lands. */
	bool Strike(const FVector& From, const FVector& Direction);
	void Guard(bool bUp) { bGuard = bUp; }
	/** Throws them something to eat, or hands over what they ask for, and says what they think of it. */
	FString ThrowFood();

	/** Something to tell the player, once. */
	FString TakeWord() { return MoveTemp(Word); }
	/** True once after a blow has landed on the player. */
	bool TakeBlow() { const bool bLanded = bHurt; bHurt = false; return bLanded; }
	/** How the last heavy blow throws them, once. */
	FVector TakeShove() { const FVector Was = Thrown; Thrown = FVector::ZeroVector; return Was; }
	/** True once when the player has gone down and woken hours later. */
	bool TakeFall() { const bool bFell = bFallen; bFallen = false; return bFell; }

	/** Nothing notices the player while this is on. For tests and pictures. */
	void SetPeace(bool bOnNow) { bPeace = bOnNow; }
	/** Puts some animals there that the simulation knows nothing of. */
	void Stage(int32 Kind, int32 Count, const FVector& At, float Apart = 160.f);
	void Forget();

	/** Whoever has come along with the player, and may be gone for instead. */
	void SetFriends(std::vector<hz::fray::Other> Them) { Fray.others = MoveTemp(Them); }
	/** What they are up against, in the order that Aid() counts in. Nobody takes sides in a fist fight. */
	std::vector<hz::follow::Foe> GetFoes() const;
	/** One of them strikes one of the foes. */
	void Aid(int32 Who, float Force) { if (bOn && !bSettled) { Hit(Who, Force, false); } }
	/** What has landed on them since the last time: whom, and how hard. */
	TArray<TPair<int32, float>> TakeFriendBlows() { return MoveTemp(FriendBlows); }

	int32 GetCount() const { return Drawn; }
	int32 GetFelled() const { return Fray.felled(); }
	int32 GetBlows() const { return Blows; }
	int32 GetBlocked() const { return Blocked; }
	/** The nearest that is still on its feet, or -1. */
	int32 FindNear(const FVector& Near, FVector& OutAt) const;
	/** 0 to 1 while one of them is drawing back for a blow, below zero otherwise. */
	float GetWarning() const;
	bool IsAnyStriking() const;

private:
	struct FLook { float Yaw = 0.f, Stride = 0.f, Pace = 0.f, Draw = 0.f, Swipe = 0.f, Roll = 0.f; FVector At = FVector::ZeroVector; bool bNew = true; };
	struct FShot { FVector At, Speed; double Until = 0.0; };
	struct FLoosed { double Until = 0.0; int32 Band = -1, Which = -1; float Force = 0.f; bool bHits = false; };

	hz::fray::Fray Fray;
	TArray<FLook> Looks;
	TArray<int32> Whiches;  // which animal of its band each one is
	TArray<FHorizonCrowd> Kinds[hz::figure::Limbs];
	FHorizonCrowd Kits[hz::host::Kits], Bits[hz::figure::Bits], Vermin[hz::vermin::Parts];
	UPROPERTY() TObjectPtr<UMaterialInterface> Skin;
	TWeakObjectPtr<AHorizonCountryside> Land;
	TWeakObjectPtr<AHorizonFolk> Folk;
	TWeakObjectPtr<AHorizonSound> Sound;
	TArray<FShot> Shots;
	TArray<FLoosed> Loosed;
	TArray<TPair<int32, float>> FriendBlows;
	FString Orders, Word, Dare;
	FVector Eye = FVector::ZeroVector, Feet = FVector::ZeroVector, Thrown = FVector::ZeroVector;
	FRotator Look = FRotator::ZeroRotator;
	int32 Band = -1, Drawn = 0, Blows = 0, Blocked = 0, Howls = 0;
	float Age = 0.f, Ready = 0.f, SinceStrike = 9.f, Raised = 0.f, FakeInjury = 0.f, UntilLook = 0.f, UntilGrowl = 0.f, UntilHelp = 0.f, Seconds = 0.f;
	bool bDeep = false, bStreet = false;
	/** hz::Region::Quarrel, and who it is when it is somebody from the town. */
	int32 Against = 0, Whom = -1;
	float Settled = 0.f;
	float Floor = 0.f;
	bool bOn = false, bSettled = false, bPeace = false, bGuard = false, bHurt = false, bFallen = false, bWarned = false;

	/** Takes over a band from the countryside. */
	bool Begin(int32 Which);
	/** Takes over whatever has noticed the player in an old place. */
	void BeginDeep();
	/** Takes over whoever has a quarrel with the player. */
	void BeginPeople();
	/** The ground, or the floor, that somebody near the player would stand on. */
	bool FindFloor(double X, double Y, double& OutZ) const;
	/** Whether a person fits there. */
	bool IsRoom(float X, float Y) const;
	void DrawTough(const hz::fray::Animal& Who, const FLook& Self, const FVector& At, float Seed, float Sore);
	void DrawSmall(const hz::fray::Animal& Who, const FLook& Self, const FTransform& Whole, float Seed, const FLinearColor& Tint);
	void DrawDead(const hz::fray::Animal& Who, const FLook& Self, const FTransform& Whole, float Seed, float Sore);
	bool CanFight() const;
	void Settle(bool bDown);
	void Fight(float DeltaTime);
	void Hit(int32 Who, float Force, bool bArrow);
	void Draw(float DeltaTime);
	void DrawHands();
	void Ring(hz::noise::Hit Which, const FVector& At, float Volume, float Reach, float Pitch = 1.f);
	FVector Place(const hz::fray::Animal& Who) const;
};
