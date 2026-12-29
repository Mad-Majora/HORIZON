#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "HorizonGameMode.generated.h"

/**
 * Lets the project start from an empty level: it adds a sun, a sky and the town,
 * and puts the player in the air above it. Real levels will replace this.
 */
UCLASS()
class HORIZON_API AHorizonGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	virtual void StartPlay() override;
	virtual void RestartPlayer(AController* NewPlayer) override;
};
