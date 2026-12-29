#include "HorizonPhotographer.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#include "HorizonTownSubsystem.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

namespace
{
// Bounced light builds up over many frames, so let each view settle before taking the picture.
constexpr int32 SettleFrames = 48, SaveFrames = 4;

struct FView { const TCHAR* Name; float Hour; FVector Offset; float Pitch; float Turn; };
// Offsets are from the start spot in the street: forward to the tavern door, right, and up, in centimetres.
const FView Views[] = {
	{ TEXT("1-street-afternoon"), 16.5f, FVector(-350, -700, 170), 3.f, 38.f },
	{ TEXT("2-tavern-night"), 20.5f, FVector(420, 0, 185), -4.f, 12.f },
	{ TEXT("3-above-morning"), 8.f, FVector(-5500, 0, 3200), -24.f, 0.f },
};
}

AHorizonPhotographer::AHorizonPhotographer() { PrimaryActorTick.bCanEverTick = true; }

bool AHorizonPhotographer::Wanted()
{
	FString Unused;
	return FParse::Value(FCommandLine::Get(), TEXT("HorizonPhotos="), Unused);
}

bool AHorizonPhotographer::SetUpShot()
{
	UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	FVector Feet;
	FRotator Facing;
	if (!Sim || !Player || !Sim->GetStart(Feet, Facing)) { return false; }
	const FView& View = Views[Shot];
	Sim->SkipToHour(View.Hour);
	if (Player->GetHUD()) { Player->GetHUD()->bShowHUD = false; }
	const FVector Where = Feet + FRotationMatrix(Facing).TransformVector(View.Offset);
	ACameraActor* Camera = GetWorld()->SpawnActor<ACameraActor>(Where, FRotator(View.Pitch, Facing.Yaw + View.Turn, 0));
	if (!Camera) { return false; }
	Camera->GetCameraComponent()->SetFieldOfView(80.f);
	Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
	Player->SetViewTarget(Camera);
	return true;
}

void AHorizonPhotographer::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (Shot < 0)
	{
		FParse::Value(FCommandLine::Get(), TEXT("HorizonPhotos="), Folder);
		Shot = 0;
		if (!SetUpShot()) { FPlatformMisc::RequestExit(false); }
		return;
	}
	++Frames;
#if WITH_EDITOR
	if (GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
	{
		// Pictures taken before this is done would show grey stand-in materials.
		GShaderCompilingManager->FinishAllCompilation();
		Frames = 0;
	}
#endif
	if (Frames % 10 == 0) { UE_LOG(LogTemp, Display, TEXT("Picture %d, frame %d"), Shot + 1, Frames); }
	if (Frames == SettleFrames) { FScreenshotRequest::RequestScreenshot(FPaths::Combine(Folder, FString(Views[Shot].Name) + TEXT(".png")), false, false); }
	if (Frames < SettleFrames + SaveFrames) { return; }
	Frames = 0;
	if (++Shot >= UE_ARRAY_COUNT(Views) || !SetUpShot()) { FPlatformMisc::RequestExit(false); Shot = 0; SetActorTickEnabled(false); }
}
