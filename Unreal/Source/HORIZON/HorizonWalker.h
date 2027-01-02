#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "HorizonTownSubsystem.h"
#include "HorizonWalker.generated.h"

class AHorizonBeasts;
class AHorizonMages;
class AHorizonHosts;
class AHorizonCompany;
class AHorizonKept;
class AHorizonReact;
class AHorizonWork;
class UCameraComponent;
class UHorizonClimb;
class UPhysicsHandleComponent;
class UPointLightComponent;

/** The player on foot, seeing through their own eyes. */
UCLASS()
class HORIZON_API AHorizonWalker : public ACharacter
{
	GENERATED_BODY()

public:
	AHorizonWalker();
	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(UInputComponent* Input) override;

	/** Climb stairs in reach, else pick up or put down, else greet whoever is in view. */
	void Use();
	void StopUsing();
	/** Jumps, or rises for as long as the key is held on something with wings. */
	void Leap();
	void EndLeap();
	void Throw();
	void Ask(EHorizonTopic Topic);
	/** What the number keys do: choose how to meet a beast, else do that thing on the open page, or on the first page. */
	void Choose(int32 Number);
	/** Opens the list of things to do, turns its page, and closes it after the last. */
	void TurnPage();
	void TurnBack();
	bool SaveGame();
	bool LoadGame();
	bool IsHolding() const;
	bool IsAfloat() const;
	const UHorizonClimb* GetClimb() const { return Climb; }
	/** In the air, on something with wings. */
	bool IsAloft() const { return bAloft; }

	/** Who the player is looking at, or -1. */
	int32 GetFacing() const { return Facing; }
	const FString& GetHeard() const { return Heard; }
	const FString& GetThreat() const { return Threat; }
	/** What E would do here, inside an old place. */
	const FString& GetAtHand() const { return AtHand; }
	/** Their trade, or nothing where it is not to be had. */
	const AHorizonWork* GetWork() const;
	/** The animal the player is looking at, or -1. */
	int32 GetPet() const { return Pet; }
	/** The soldier the player is looking at, or -1. */
	int32 GetSoldier() const { return Soldier; }
	/** Whoever has come along that the player is looking at, or -1. */
	int32 GetFellow() const { return Fellow; }
	const AHorizonCompany* GetCompany() const { return Company.Get(); }
	const AHorizonHosts* GetHosts() const { return Hosts.Get(); }
	const AHorizonBeasts* GetBeasts() const { return Beasts.Get(); }
	/** What is in the player's hands, and on the next line what can be done with it. */
	const FString& GetHolding() const { return Holding; }
	/** The open page, or -1. */
	int32 GetPage() const { return Page; }
	const TArray<FHorizonSheet>& GetPages() const { return Pages; }

private:
	UPROPERTY(VisibleAnywhere, Category = "Horizon") TObjectPtr<UCameraComponent> Eyes;
	UPROPERTY(VisibleAnywhere, Category = "Horizon") TObjectPtr<UPhysicsHandleComponent> Hands;
	UPROPERTY(VisibleAnywhere, Category = "Horizon") TObjectPtr<UPointLightComponent> Lantern;
	UPROPERTY(VisibleAnywhere, Category = "Horizon") TObjectPtr<UHorizonClimb> Climb;
	int32 Facing = -1, Page = -1, Pet = -1, Soldier = -1, Fellow = -1;
	/** The person last spoken to, and the one before, who can be spoken about. */
	int32 Last = -1, Before = -1;
	TArray<FHorizonSheet> Pages;
	float PagesOld = 0.f;
	FVector Placed = FVector(UE_BIG_NUMBER);
	TWeakObjectPtr<AHorizonWork> Work;
	TWeakObjectPtr<AHorizonKept> Animals;
	TWeakObjectPtr<AHorizonReact> React;
	TWeakObjectPtr<AHorizonHosts> Hosts;
	TWeakObjectPtr<AHorizonCompany> Company;
	TWeakObjectPtr<AHorizonBeasts> Beasts;
	TWeakObjectPtr<AHorizonMages> Mages;
	FString Heard, Threat, AtHand, Holding;
	float HeardFor = 0.f;
	float NormalClock = 0.2f;
	bool bWelcomed = false, bDelving = false, bRuns = false, bRising = false, bAloft = false;
	int32 Mount = -1;
	float Saddle = 0.f;

	UHorizonTownSubsystem* Sim() const;
	void Forward(float Value);
	void Right(float Value);
	void Turn(float Value);
	void Look(float Value);
	void Run();
	void Walk();
	/** Sits in the saddle, goes as fast as what is under it, and takes to the air on a gryphon. */
	void Ride(float DeltaTime);
	void RaiseShield();
	void LowerShield();
	/** Stands among soldiers: is pushed aside by them, struck by them, and hears how a battle ended. */
	void Muster();
	/** Is hurt and thrown about by wild animals, and hears how it ended. */
	void Brave();
	void ToggleLantern();
	void Hush();
	void HurryTime();
	void PressSave();
	void PressLoad();
	void Say(const FString& Text);
	void ReadPages();
	void Meet(int32 Id);
	static FString SavePath();
	void NormalTime();
	/** Swims in deep water, and stays within the country and above its ground. */
	void Wade();
	/** Goes in or out of an old place, and back from whatever drove the player off. */
	void Follow();
};
