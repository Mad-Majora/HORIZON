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
constexpr int32 SettleFrames = 24, SaveFrames = 4;

struct FView { const TCHAR* Name; float Hour; FVector Offset; float Pitch; float Turn; FHorizonWeather Weather; bool bFire = false; };
FHorizonWeather Sky(float Cloud, float Wind, float Rain = 0.f, bool bSnow = false)
{
	FHorizonWeather Out;
	Out.Cloud = Cloud;
	Out.Wind = Wind;
	Out.Rain = Rain;
	Out.bSnow = bSnow;
	Out.Temperature = bSnow ? -3.f : 12.f;
	return Out;
}
// Offsets are from the start spot in the street: forward to the tavern door, right, and up, in centimetres.
const FView Views[] = {
	{ TEXT("1-street-snow-morning"), 9.5f, FVector(0, -500, 170), 3.f, 72.f, Sky(0.7f, 0.35f, 0.7f, true) },
	{ TEXT("2-street-rain-day"), 13.f, FVector(0, -500, 170), 3.f, 72.f, Sky(0.9f, 0.8f, 0.8f) },
	{ TEXT("3-fire-night"), 21.f, FVector(-2600, -1200, 1300), -20.f, 20.f, Sky(0.3f, 0.6f), true },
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
	if (View.bFire)
	{
		Sim->SkipToHour(View.Hour - 0.05f);
		Sim->Ignite(Feet + Facing.Vector() * 600.0);
	}
	Sim->SkipToHour(View.Hour);
	Sim->ForceWeather(View.Weather);
	if (Player->GetHUD()) { Player->GetHUD()->bShowHUD = false; }
	const FVector Where = Feet + FRotationMatrix(Facing).TransformVector(View.Offset);
	ACameraActor* Camera = GetWorld()->SpawnActor<ACameraActor>(Where, FRotator(View.Pitch, Facing.Yaw + View.Turn, 0));
	if (!Camera) { return false; }
	Camera->GetCameraComponent()->SetFieldOfView(80.f);
	Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
	// The eye would need seconds to get used to a new hour, and each frame here is slow.
	FPostProcessSettings& Eye = Camera->GetCameraComponent()->PostProcessSettings;
	Eye.bOverride_AutoExposureSpeedUp = Eye.bOverride_AutoExposureSpeedDown = true;
	Eye.AutoExposureSpeedUp = Eye.AutoExposureSpeedDown = 20.f;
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
