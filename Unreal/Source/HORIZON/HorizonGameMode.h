#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "HorizonGameMode.generated.h"

/**
 * Lets the project start from an empty level: it adds the sky and the town,
 * and stands the player outside the tavern. Real levels will replace this.
 */
UCLASS()
class HORIZON_API AHorizonGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AHorizonGameMode();
	virtual void StartPlay() override;
	virtual void RestartPlayer(AController* NewPlayer) override;
};
