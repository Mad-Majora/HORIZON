#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "HorizonHUD.generated.h"

/** Plain text on screen: the time, who you are facing, and what they say. */
UCLASS()
class HORIZON_API AHorizonHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void Line(const FString& Text, float Y, const FLinearColor& Color, float Size, float X = -1.f);
};
