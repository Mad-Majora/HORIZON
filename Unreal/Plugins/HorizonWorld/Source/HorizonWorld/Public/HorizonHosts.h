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
	/** Where the armies near a settlement meet, and the middle of a camp there. */
	FVector GetField(int32 Town, float& OutTurn);
	FVector GetCamp(int32 Town, int32 Side);
	/** Where the head of an army on the road is at some moment. */
	FVector GetHead(const hz::Host& Host, double Minutes) const;

	/** Shows this war instead of the real one, for pictures and tests. Minute is how far a battle in it has gone, counted from its start. */
	void Pretend(const hz::Campaign& War, float Minute = 0.f) { Pretended = War; PretendedMinute = Minute; }
	void StopPretending() { Pretended.Reset(); Battles.Reset(); }

private:
	struct FStance { hz::figure::Pose Pose; FVector At = FVector::ZeroVector; float Yaw = 0.f, Stride = 0.f; uint64 Seen = 0; bool bPosed = false, bNew = true; };
	struct FCamp { TArray<hz::host::Thing> Things; int32 Men = -1, Guns = -1; bool bSiege = false; };
	struct FBattle { hz::host::Battle Plan; double Starts = 0.0; bool bSettled = false; std::vector<hz::host::Foot> Feet; FVector2D From = FVector2D::ZeroVector; bool bFence = false; bool bHorn = false, bEnd = false; };
	struct FShot { FVector At, Speed; double Until = 0.0; };

	FHorizonCrowd Parts[hz::figure::Bits], Kits[hz::host::Kits], Gears[hz::host::Gears], Horse[hz::figure::Limbs], Saddle;
	UPROPERTY() TObjectPtr<UMaterialInterface> Skin;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Doors;
	UPROPERTY() TArray<TObjectPtr<UBoxComponent>> Bars;
	TArray<hz::host::Gate> Gates;
	TMap<int32, hz::host::Field> Fields;
	TMap<int32, FCamp> Camps;     // by side
	TMap<int32, FBattle> Battles;  // by settlement
	TMap<int32, FStance> Stances;
	TArray<FShot> Shots;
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
	void DrawHorse(const FTransform& Whole, float Stride, float Pace, float Seed, int32 Coat, bool bSaddle);
	void DrawFlag(const FTransform& Pole, int32 Side, float Seed, bool bPole);
	void Put(hz::host::Gear What, double X, double Y, float Turn, const FLinearColor& Dye = FLinearColor::White, double Up = 0.0);
	void DrawCamp(const hz::Host& Host, float DeltaTime);
	void DrawMarch(const hz::Host& Host, double Minutes, float DeltaTime);
	void DrawBattle(int32 Town, FBattle& Battle, float Minute, float DeltaTime);
	void DrawFallen(int32 Town, const hz::Campaign& War, bool bFighting);
	void MindGates(const hz::Campaign& War, float DeltaTime);
	void MindBattles(const hz::Campaign& War, double Minutes);
	void Shoot(const FVector& From, const FVector& To);
	void Ring(hz::noise::Hit Hit, const FVector& At, float Volume, float Reach, float Pitch = 1.f);
};
