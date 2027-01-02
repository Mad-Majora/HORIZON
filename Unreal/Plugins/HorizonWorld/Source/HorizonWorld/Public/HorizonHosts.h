#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorizonCrowd.h"
#include "HorizonHost.h"
#include "HorizonNoise.h"
#include "horizon/campaign.h"
#include "HorizonHosts.generated.h"

class AHorizonFire;
class AHorizonSound;
class UBoxComponent;
class UProceduralMeshComponent;

/** Draws the war where the simulation says it is: armies in camp, on the road, in battle and around a town, the gates shut against them, and whoever has not been buried yet. */
UCLASS()
class HORIZONWORLD_API AHorizonHosts : public AActor
{
	GENERATED_BODY()

public:
	AHorizonHosts();
	virtual void Tick(float DeltaTime) override;

	/** Soldiers drawn now, and how many of those are fighting. */
	int32 GetCount() const { return Drawn; }
	int32 GetFightingCount() const { return Fighting; }
	int32 GetFallenCount() const { return Fallen; }
	int32 GetGearCount() const { return Stood; }
	/** Whether the gates of the town nearest the player are shut. */
	bool AreGatesShut() const { return bShut; }
	int32 GetGateCount() const { return Gates.Num(); }
	/** The middle of the opening of a gate of that town, at street level, and the way out. */
	void GetGate(int32 Index, FVector& OutAt, FVector& OutWay) const;
	/** The foot of a ladder in a battle over a wall, and the way out from it. */
	bool GetLadder(FVector& OutAt, FVector& OutWay) const;
	/** Where somebody would stand on the wall at the head of it. */
	bool GetPost(FVector& OutAt) const;
	/** Whether the player has come up over the edge of a wall that their own side is storming. */
	bool IsOver() const { return bAtop; }
	/** How many ladders the player has pushed away. */
	int32 GetPushed() const { return Pushed.Num(); }
	/** How many have come over the wall at the player. */
	int32 GetOverCount() const { return Overs.Num(); }
	/** Where the armies near a settlement meet, and the middle of a camp there. */
	FVector GetField(int32 Town, float& OutTurn);
	FVector GetCamp(int32 Town, int32 Side);
	/** Where the head of an army on the road is at some moment. */
	FVector GetHead(const hz::Host& Host, double Minutes) const;

	/** Shows this war instead of the real one, for pictures and tests. Minute is how far a battle in it has gone, counted from its start. */
	void Pretend(const hz::Campaign& War, float Minute = 0.f) { Pretended = War; PretendedMinute = Minute; }
	void StopPretending() { Pretended.Reset(); Battles.Reset(); Forget(); }

	// ---- the player among them
	/** The soldier nearest the middle of the view, or -1. */
	int32 FindSoldier(const FVector& From, const FVector& Direction, float Range) const;
	/** The nearest enemy of the player who is on their feet in a battle, or the nearest of anybody who is down, or -1. */
	int32 FindNear(const FVector& Near, bool bFallen, FVector& OutAt) const;
	/** Who that is, and what E would do. */
	bool GetSoldier(int32 Key, FString& OutName, FString& OutDeed) const;
	bool IsCaptain(int32 Key) const;
	/** Speaks to them and returns what they say, or begins to help somebody who is down, which takes as long as the key is held. */
	FString Use(int32 Key);
	void StopUsing() { Tending = -1; }
	/** 0 to 1, below zero while nobody is being helped. */
	float GetTending() const { return Tending < 0 ? -1.f : FMath::Clamp(TendedFor / TendTime, 0.f, 1.f); }
	/** True while the player stands in a battle with something in their hands. */
	bool IsArmed() const { return bArmed; }
	/** Strikes or shoots. True when somebody was hit, or may be once the arrow lands. */
	bool Strike(const FVector& From, const FVector& Direction);
	void Guard(bool bUp) { bGuard = bUp; }
	/** What the player should know about the battle they promised to be in, or empty. */
	const FString& GetOrders() const { return Orders; }
	/** Something to tell the player, once. */
	FString TakeWord() { return MoveTemp(Word); }
	/** True once after a blow has landed on the player. */
	bool TakeBlow() { const bool bLanded = Blown > 0; Blown = 0; return bLanded; }
	/** How far somebody at these feet is pushed aside by the soldiers around them. */
	FVector Shove(const FVector& Feet) const;
	int32 GetFelled() const { return Felled; }
	int32 GetSaved() const { return Saved; }
	int32 GetBlows() const { return Blows; }
	int32 GetBlocked() const { return Blocked; }
	/** How many are galloping just now, and how often one of them has ridden at the player. */
	int32 GetCharging() const { return Galloping; }
	int32 GetRidden() const { return Ridden; }

private:
	struct FStance { hz::figure::Pose Pose; FVector At = FVector::ZeroVector; float Yaw = 0.f, Stride = 0.f, Pace = 0.f; uint64 Seen = 0; bool bPosed = false, bNew = true; };
	struct FCamp { TArray<hz::host::Thing> Things; int32 Men = -1, Guns = -1; bool bSiege = false; };
	struct FBattle { hz::host::Battle Plan; double Starts = 0.0; bool bSettled = false; std::vector<hz::host::Foot> Feet; FVector2D From = FVector2D::ZeroVector; bool bFence = false; bool bHorn = false, bEnd = false; float Minute = -99.f; };
	struct FShot { FVector At, Speed; double Until = 0.0; };

	FHorizonCrowd Parts[hz::figure::Bits], Kits[hz::host::Kits], Gears[hz::host::Gears], Horse[hz::figure::Limbs], Saddle[2], Bridle, Reins;
	UPROPERTY() TObjectPtr<UMaterialInterface> Skin;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Doors;
	UPROPERTY() TArray<TObjectPtr<UBoxComponent>> Bars;
	TArray<hz::host::Gate> Gates;
	TMap<int32, hz::host::Field> Fields;
	TMap<int32, FCamp> Camps;     // by side
	TMap<int32, FBattle> Battles;  // by settlement
	TMap<int32, FStance> Stances;
	TArray<FShot> Shots;
	/** Everybody drawn this frame who is near enough to matter to the player. */
	struct FSpot { int32 Key = -1; FVector At = FVector::ZeroVector; int32 Side = 0; hz::host::Arm Arm = hz::host::Arm::Spear; hz::host::Way Way = hz::host::Way::Stand; bool bBattle = false, bRides = false; };
	struct FDown { FVector At; float Yaw; double Since = 0.0; };
	struct FLoosed { int32 Key; double Until; bool bHits; };
	static constexpr float TendTime = 2.2f;
	TArray<FSpot> Spots;
	TMap<int32, FDown> Downed;     // by the player
	TSet<int32> Helped, OnLadders;
	TMap<int32, float> Pushed;     // ladders, and the minute and the moment they went over
	TMap<int32, double> PushedAt;
	TMap<int32, int32> Overs;      // those who got over the wall beside the player, and which ladder they came up
	static constexpr int32 LadderKey = 9000;  // and up: a ladder, among the spots
	bool bWall = false;            // the player's part is on the wall
	bool bStorm = false;           // or is to get over it from outside
	TMap<int32, int32> Cuts, Turns;
	TArray<FLoosed> Loosed;
	FString Orders, Word;
	FRotator Look = FRotator::ZeroRotator;
	int32 Part = -1, PartSide = -1, Foe = -1, Tending = -1, Felled = 0, Saved = 0, Blows = 0, Blocked = 0, Blown = 0;
	float FoeFor = 0.f, Rest = 1.5f, TendedFor = 0.f, Lasted = 0.f, Raised = 0.f, SinceStrike = 9.f, FakeInjury = 0.f;
	/** The ladder nearest the player, or -1, and how far along the ground it is. */
	int32 NearLadder(const FBattle& Battle, int32 Town, double& OutFar) const;
	FVector HeadOf(const FBattle& Battle, int32 Town, int32 Ladder, double In) const;
	bool bAtop = false, bToldOver = false;
	int32 Galloping = 0, Ridden = 0, Warned = -1;
	float SinceRidden = 9.f, UntilHoof = 0.f;
	bool bArmed = false, bGuard = false, bDrawingBattle = false, bDone = false;
	TOptional<hz::Campaign> Pretended;
	TWeakObjectPtr<AHorizonFire> Fire;
	TWeakObjectPtr<AHorizonSound> Sound;
	FVector Eye = FVector::ZeroVector;
	float PretendedMinute = 0.f, Seconds = 0.f, UntilShot = 5.f, UntilClash = 0.f, UntilShout = 0.f;
	int32 GateTown = -1, GateLay = -1, Drawn = 0, Fighting = 0, Fallen = 0, Stood = 0;
	bool bShut = false;

	const hz::host::Field& FieldOf(int32 Town);
	FVector OnLand(double X, double Y, double Up = 0.0) const;
	void Draw(int32 Key, const hz::host::Soldier& Who, const FVector& At, float Yaw, int32 Side, float DeltaTime);
	void DrawHorse(const FTransform& Whole, float Stride, float Pace, float Seed, int32 Coat, bool bSaddle, int32 Side = 0);
	void DrawFlag(const FTransform& Pole, int32 Side, float Seed, bool bPole);
	void Put(hz::host::Gear What, double X, double Y, float Turn, const FLinearColor& Dye = FLinearColor::White, double Up = 0.0);
	void DrawCamp(const hz::Host& Host, float DeltaTime);
	void DrawMarch(const hz::Host& Host, double Minutes, float DeltaTime);
	void DrawBattle(int32 Town, FBattle& Battle, float Minute, float DeltaTime);
	void DrawFallen(int32 Town, const hz::Campaign& War, bool bFighting);
	void MindGates(const hz::Campaign& War, float DeltaTime);
	void MindBattles(const hz::Campaign& War, double Minutes);
	const hz::Campaign& GetWar() const;
	const FSpot* SpotOf(int32 Key) const { return Spots.FindByPredicate([Key](const FSpot& S) { return S.Key == Key; }); }
	void Forget();
	/** The player's own part in a battle: who comes for them, what lands, who they help, and how it ends. */
	void MindPlayer(const hz::Campaign& War, float DeltaTime);
	void DrawHands();
	void TakeHit(float Power);
	void Settle(bool bStood);
	void Fell(const FSpot& Who);
	void Shoot(const FVector& From, const FVector& To);
	void Ring(hz::noise::Hit Hit, const FVector& At, float Volume, float Reach, float Pitch = 1.f);
};
