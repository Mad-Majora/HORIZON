#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorizonLabour.h"
#include "HorizonTownSubsystem.h"
#include "HorizonWork.generated.h"

class UMaterialInstanceDynamic;
class UPointLightComponent;
class UProceduralMeshComponent;

/** The player's trade, done by hand: shows where the next piece of work is, puts the tool in their hands, and keeps time. */
UCLASS()
class HORIZONWORLD_API AHorizonWork : public AActor
{
	GENERATED_BODY()

public:
	AHorizonWork();
	virtual void Tick(float DeltaTime) override;

	/** The work key went down. True when it meant something here. */
	bool Press();
	void Release();
	/** In the middle of something. */
	bool IsBusy() const { return Bout.going; }
	/** What the work key would do just now, or empty. */
	const FString& GetPrompt() const { return Prompt; }
	/** Where the work goes on, once it has been started. */
	const FString& GetNext() const { return Next; }
	/** Something to tell the player, once. */
	FString TakeWord() { return MoveTemp(Word); }
	const hz::labour::Bout& GetBout() const { return Bout; }
	float GetMark() const;
	void GetAim(float& Low, float& High) const;
	/** How many things there are to do in one piece of work. */
	static int32 GetStepCount(int32 Trade);
	/** How many pieces were finished since the player began. */
	int32 GetPieces() const { return Pieces; }
	/** Where the next thing is to be done. */
	bool GetSpot(FVector& Out) const;
	int32 GetDustCount() const { return Specks.Num(); }
	/** For pictures: stands still in the middle of a stroke. */
	bool Stage(int32 Place, int32 Trade, int32 Step, const FVector& Eye, const FRotator& View);

protected:
	virtual void BeginPlay() override;

private:
	struct FSpeck { FVector At, Speed; float Size, Age, Life; hz::figure::V3 Colour; bool bGlows, bFalls; };

	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Flying;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Tools;
	UPROPERTY() TObjectPtr<UPointLightComponent> Light;
	UPROPERTY() TObjectPtr<UMaterialInterface> Paint;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Glow;
	hz::labour::Bout Bout;
	hz::labour::Spot Spot;
	hz::labour::Tool Carried = hz::labour::Tool::None;
	FHorizonPost Post;
	TArray<FSpeck> Specks;
	FString Prompt, Next, Word;
	FRandomStream Dice;
	FVector Origin = FVector::ZeroVector, Flash = FVector::ZeroVector;
	float UntilLook = 0.f, Swing = 1.f, Shining = 0.f, Care = 0.f;
	int32 Step = 0, Pieces = 0;
	bool bOn = false, bSpot = false, bNear = false, bStaged = false;

	const hz::labour::Step* Current() const;
	void Choose(const FVector& Feet);
	void Begin();
	void Stop(const FString& Why);
	/** A stroke ended: dust flies, and when it was the last, the next step comes. */
	void Land();
	void Burst(const hz::labour::Step& Of, float How);
	void DrawFlying(float DeltaTime);
	void HoldTool(const FVector& Eye, const FRotator& View);
};
