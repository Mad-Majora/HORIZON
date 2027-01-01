#include "HorizonPhotographer.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#include "EngineUtils.h"
#include "HorizonCountry.h"
#include "HorizonCountryside.h"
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

// Some pictures go looking for their subject. Then the offset is how far away and how high to stand.
// For a landmark that is in metres, and the second number is its kind.
enum class EFind : uint8 { Nothing, Street, Indoors, Deer, Aurochs, Sight, Glow };
struct FView { const TCHAR* Name; float Hour; FVector Offset; float Pitch; float Turn; FHorizonWeather Weather; bool bFire = false; bool bCountry = false; float Yaw = 0.f; EFind Find = EFind::Nothing; float Autumn = 0.f; };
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
// Out in the country they are metres east and south of the middle of town, and centimetres above the ground there.
const FView Views[] = {
	{ TEXT("1-town-from-the-hill"), 7.6f, FVector(-250, 150, 4200), -9.f, 0.f, Sky(0.25f, 0.2f), false, true, -28.f },
	{ TEXT("2-street-at-dusk"), 19.2f, FVector(-600, 0, 190), 5.f, 0.f, Sky(0.2f, 0.3f) },
	{ TEXT("3-the-other-way"), 10.f, FVector(-500, 0, 260), 9.f, 180.f, Sky(0.3f, 0.3f) },
	{ TEXT("4-autumn-woods"), 9.f, FVector(-900, -1100, 400), 1.f, 0.f, Sky(0.3f, 0.3f), false, true, 60.f, EFind::Nothing, 1.f },
	{ TEXT("6-two-moons"), 20.6f, FVector(-210, -90, 700), 15.f, 0.f, Sky(0.2f, 0.2f), false, true, 25.f },
	{ TEXT("5-glowgrass"), 21.5f, FVector(0, 0, 190), 2.f, 0.f, Sky(0.15f, 0.2f), false, false, 20.f, EFind::Glow },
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
	Sim->ForceAutumn(View.Autumn);
	if (Player->GetHUD()) { Player->GetHUD()->bShowHUD = false; }
	FVector Where = Feet + FRotationMatrix(Facing).TransformVector(View.Offset);
	if (View.bCountry)
	{
		Where = FVector(16600.0 + View.Offset.X * 100.0, 16600.0 + View.Offset.Y * 100.0, 0);
		Where.Z = FMath::Max(Sim->GetLandHeight(Where), Sim->GetWaterHeight(Where)) + View.Offset.Z;
		for (TActorIterator<AHorizonCountryside> Land(GetWorld()); Land; ++Land) { Land->Settle(Where); }
	}
	FRotator Aim(View.Pitch, View.bCountry ? View.Yaw : Facing.Yaw + View.Turn, 0);
	if (View.Find == EFind::Street || View.Find == EFind::Indoors)
	{
		// Whoever has the most company, seen from wherever nothing is in the way.
		TArray<int32> Ids;
		TArray<FVector> At;
		Sim->GetResidentLocations(Ids, At);
		int32 Most = -1;
		for (int32 I = 0; I < At.Num(); ++I)
		{
			const bool bInside = At[I].Z > -5.0;
			if (bInside != (View.Find == EFind::Indoors) || At[I].Z > 100.0 || At[I].Z < -50.0 || Sim->GetResident(Ids[I]).bAsleep) { continue; }
			int32 Company = 0;
			for (const FVector& Other : At) { Company += FVector::Dist(Other, At[I]) < 450.0 ? 1 : 0; }
			if (Company <= Most) { continue; }
			for (int32 Turn = 0; Turn < 360; Turn += 30)
			{
				const FVector Out = FRotator(0, Turn, 0).Vector(), Stand = At[I] + Out * View.Offset.X + FVector(0, 0, View.Offset.Z);
				FHitResult Hit;
				if (GetWorld()->LineTraceSingleByChannel(Hit, At[I] + FVector(0, 0, 140), Stand + Out * 40.0, ECC_Visibility)) { continue; }
				Most = Company;
				Where = Stand;
				Aim.Yaw = Turn + 180.0;
				break;
			}
		}
	}
	else if (View.Find == EFind::Glow)
	{
		// The widest shining meadow within reach of town.
		float Most = -1.f;
		for (int32 I = 0; I < 900; ++I)
		{
			const FVector Spot = FVector(Feet.X, Feet.Y, 0) + FRotator(0, I * 137.5, 0).Vector() * 10000.0 * FMath::Sqrt(double(I));
			float Shine = 0.f;
			for (int32 K = 1; K < 9; ++K) { for (int32 Side = -1; Side <= 1; ++Side) { Shine += Sim->GetMeadowGlow(Spot + FRotator(0, View.Yaw + Side * 25, 0).Vector() * K * 900.0); } }
			if (Shine > Most) { Most = Shine; Where = Spot; }
		}
		Where.Z = Sim->GetLandHeight(Where) + View.Offset.Z;
		Aim.Yaw = View.Yaw;
		for (TActorIterator<AHorizonCountryside> Land(GetWorld()); Land; ++Land) { Land->Settle(Where); }
	}
	else if (View.Find == EFind::Sight)
	{
		const hz::Country::Landmark* Best = nullptr;
		double Least = 1e12;
		for (const hz::Country::Landmark& L : Sim->GetCountry()->landmarks)
		{
			const double Away = FVector2D::Distance(FVector2D(L.x, L.y) * 100.0, FVector2D(Feet));
			if (L.kind == FMath::RoundToInt32(View.Offset.Y) && Away < Least) { Least = Away; Best = &L; }
		}
		if (Best)
		{
			// Somewhere a little higher than its foot, with the sun not behind it.
			const FVector Foot = FVector(Best->x, Best->y, Best->z) * 100.0;
			double Good = -1e12;
			for (int32 Turn = 0; Turn < 360; Turn += 15)
			{
				FVector Stand = Foot + FRotator(0, Turn, 0).Vector() * View.Offset.X * 100.0;
				Stand.Z = Sim->GetLandHeight(Stand) + View.Offset.Z;
				double Score = 0.0;
				const double Side = FMath::Cos(FMath::DegreesToRadians(Turn - (View.Hour < 12.f ? 40.0 : 140.0))) * 500.0, Front = View.Offset.Y == 8.0 ? FMath::Cos(FMath::DegreesToRadians(Turn) - Best->turn) * 3000.0 : 0.0;
				Score = FMath::Min(Stand.Z - Foot.Z, 900.0) + Side + Front;
				// Not from behind a wood.
				double Hidden = 0.0;
				for (int32 Step = 0; Step < 12; ++Step) { Hidden += Sim->GetTreeChance(FMath::Lerp(Stand, Foot, Step / 14.0)); }
				Score -= Hidden * 1200.0;
				if (Score > Good) { Good = Score; Where = Stand; Aim.Yaw = Turn + 180.0; }
			}
			for (TActorIterator<AHorizonCountryside> Land(GetWorld()); Land; ++Land) { Land->Settle(Where); }
		}
	}
	else if (View.Find != EFind::Nothing && Sim->FindBeasts(View.Find == EFind::Deer ? 1 : 4, Feet, Where))
	{
		const FVector Subject = Where;
		Where += FVector(-0.8, 0.6, 0) * View.Offset.X;
		Where.Z = Sim->GetLandHeight(Where) + View.Offset.Z;
		Aim = (Subject + FVector(0, 0, 80) - Where).Rotation();
		for (TActorIterator<AHorizonCountryside> Land(GetWorld()); Land; ++Land) { Land->Settle(Where); }
	}
	ACameraActor* Camera = GetWorld()->SpawnActor<ACameraActor>(Where, Aim);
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
	// The mist and the light in the air remember what they were. After a leap from day to night they have to forget it.
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Player && Player->PlayerCameraManager && (Frames < 3 || Frames == 13 || Frames == 14)) { Player->PlayerCameraManager->SetGameCameraCutThisFrame(); }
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
