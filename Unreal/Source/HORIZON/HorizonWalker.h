#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "HorizonTownSubsystem.h"
#include "HorizonWalker.generated.h"

class UCameraComponent;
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
	void Throw();
	void Ask(EHorizonTopic Topic);
	bool IsHolding() const;

	/** Who the player is looking at, or -1. */
	int32 GetFacing() const { return Facing; }
	const FString& GetHeard() const { return Heard; }

private:
	UPROPERTY(VisibleAnywhere, Category = "Horizon") TObjectPtr<UCameraComponent> Eyes;
	UPROPERTY(VisibleAnywhere, Category = "Horizon") TObjectPtr<UPhysicsHandleComponent> Hands;
	UPROPERTY(VisibleAnywhere, Category = "Horizon") TObjectPtr<UPointLightComponent> Lantern;
	int32 Facing = -1;
	FString Heard;
	float HeardFor = 0.f;
	float NormalClock = 0.1f;

	UHorizonTownSubsystem* Sim() const;
	void Forward(float Value);
	void Backward(float Value) { Forward(-Value); }
	void Right(float Value);
	void Left(float Value) { Right(-Value); }
	void Turn(float Value);
	void Look(float Value);
	void Run();
	void Walk();
	void ToggleLantern();
	void HurryTime();
	void NormalTime();
};
