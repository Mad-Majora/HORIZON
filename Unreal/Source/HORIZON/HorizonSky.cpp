#include "HorizonSky.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HorizonShapes.h"
#include "HorizonTownSubsystem.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
constexpr float SkyGlow = 1.7f;
constexpr double MoonAway = 2.0e7;  // beyond the clouds
}

AHorizonSky::AHorizonSky()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

FVector AHorizonSky::SunDirection(float Hour)
{
	const double Angle = (Hour - 6.0) / 12.0 * UE_DOUBLE_PI;
	// Leaning to one side keeps noon shadows from vanishing.
	return FVector(FMath::Cos(Angle), 0.6 * FMath::Sin(Angle), 0.8 * FMath::Sin(Angle));
}

FVector AHorizonSky::MoonDirection(float Hour, float Stage, bool bSmall)
{
	const double Angle = ((Hour - 6.0) / 12.0 - 2.0 * Stage) * UE_DOUBLE_PI;
	// Neither goes quite the way of the sun, or they would cover it every time they were new.
	return (bSmall ? FVector(FMath::Cos(Angle), -0.35 * FMath::Sin(Angle) - 0.15, 0.937 * FMath::Sin(Angle)) : FVector(FMath::Cos(Angle), 0.42 * FMath::Sin(Angle) + 0.16, 0.9 * FMath::Sin(Angle))).GetSafeNormal();
}

float AHorizonSky::GetStage(double Minutes, bool bSmall)
{
	// The first nights have a great moon that is nearly full, to find one's feet by.
	const double Days = Minutes / 1440.0;
	return static_cast<float>(FMath::Frac(bSmall ? Days / 9.0 + 0.3 : Days / 24.0 + 0.44));
}

void AHorizonSky::BeginPlay()
{
	Super::BeginPlay();
	UWorld* World = GetWorld();
	auto MakeLight = [World](int32 Index, const FLinearColor& Color)
	{
		ADirectionalLight* Light = World->SpawnActor<ADirectionalLight>();
		Light->GetRootComponent()->SetMobility(EComponentMobility::Movable);
		UDirectionalLightComponent* Beam = CastChecked<UDirectionalLightComponent>(Light->GetLightComponent());
		Beam->SetAtmosphereSunLight(true);
		Beam->SetAtmosphereSunLightIndex(Index);
		Beam->SetLightColor(Color);
		return Light;
	};
	Sun = MakeLight(0, FLinearColor::White);
	Moon = MakeLight(1, FLinearColor(0.55f, 0.68f, 1.f));

	if (UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Horizon/M_Moon.M_Moon"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		for (const int32 Which : { 0, 2, 1 })
		{
			UStaticMeshComponent* Body = NewObject<UStaticMeshComponent>(this);
			Body->SetupAttachment(RootComponent);
			Body->SetStaticMesh(HorizonShapes::Moon(this, Which));
			Body->SetCollisionProfileName(TEXT("NoCollision"));
			Body->SetCastShadow(false);
			Body->SetAffectDistanceFieldLighting(false);
			Body->RegisterComponent();
			UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(Glow, this);
			Paint->SetScalarParameterValue(TEXT("Flat"), Which == 2 ? 1.f : 0.f);
			Body->SetMaterial(0, Paint);
			Body->SetWorldScale3D(FVector(Which == 1 ? 260.0 : 1250.0));
			Moons.Add(Body);
			MoonPaint.Add(Paint);
		}
	}

	if (UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Horizon/M_Moon.M_Moon"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		Stars = NewObject<UStaticMeshComponent>(this);
		Stars->SetupAttachment(RootComponent);
		Stars->SetStaticMesh(HorizonShapes::Stars(this));
		Stars->SetCollisionProfileName(TEXT("NoCollision"));
		Stars->SetCastShadow(false);
		Stars->SetAffectDistanceFieldLighting(false);
		Stars->RegisterComponent();
		StarPaint = UMaterialInstanceDynamic::Create(Glow, this);
		StarPaint->SetScalarParameterValue(TEXT("Flat"), 1.f);
		Stars->SetMaterial(0, StarPaint);
		Stars->SetWorldScale3D(FVector(MoonAway / 1000.0 * 1.3));
	}

	// Distance turns things blue sooner than it really would, so that hills stand in layers behind each other.
	Air = World->SpawnActor<ASkyAtmosphere>()->FindComponentByClass<USkyAtmosphereComponent>();
	Air->SetAerialPespectiveViewDistanceScale(2.6f);
	World->SpawnActor<AVolumetricCloud>();
	ASkyLight* Ambient = World->SpawnActor<ASkyLight>();
	Ambient->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Ambient->GetLightComponent()->SetRealTimeCaptureEnabled(true);
	Ambient->GetLightComponent()->SetIntensity(SkyGlow);  // soft shadows full of sky
	SkyFill = Ambient;
	Haze = World->SpawnActor<AExponentialHeightFog>();
	Haze->GetComponent()->SetVolumetricFog(true);  // shafts of light through windows and between trees

	// The eye adapts, but not all the way: noon should feel bright and midnight dark.
	Eye = World->SpawnActor<APostProcessVolume>();
	Eye->bUnbound = true;
	FPostProcessSettings& Look = Eye->Settings;
	Look.bOverride_AutoExposureBias = true;
	Look.AutoExposureBias = 0.f;
	Look.bOverride_AutoExposureMinBrightness = true;
	Look.AutoExposureMinBrightness = 1.f;
	// A painter's light: richer colours, gentler contrast, and a glow about whatever is bright.
	Look.bOverride_ColorSaturation = Look.bOverride_ColorContrast = Look.bOverride_ColorGainHighlights = Look.bOverride_ColorGainShadows = true;
	Look.ColorSaturation = FVector4(1.0, 1.0, 1.0, 1.1);
	Look.ColorContrast = FVector4(1.0, 1.0, 1.0, 0.93);
	Look.ColorGainHighlights = FVector4(1.05, 1.0, 0.94, 1.0);
	Look.ColorGainShadows = FVector4(0.95, 1.0, 1.08, 1.0);
	Look.bOverride_BloomIntensity = true;
	Look.BloomIntensity = 0.9f;
	Tick(0.f);
}

void AHorizonSky::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	if (!Sim || !Sun) { return; }
	const FHorizonWeather Weather = Sim->GetWeather();
	const float Target = FMath::Clamp(Weather.Cloud * 0.5f + Weather.Rain * 0.5f, 0.f, 1.f);
	// Clouds gather slowly, unless time has just jumped.
	const float Hour = Sim->GetHour();
	const bool bSteady = DeltaTime > 0.f && FMath::Abs(Hour - LastHour) < 0.5f;
	LastHour = Hour;
	Overcast = bSteady ? FMath::FInterpTo(Overcast, Target, DeltaTime, 0.2f) : Target;

	// The light of the sky finds its way through walls. Deep inside an old place there must be none.
	FVector Viewer = FVector::ZeroVector;
	FRotator Looking;
	if (const APlayerController* Who = GetWorld()->GetFirstPlayerController()) { Who->GetPlayerViewPoint(Viewer, Looking); }
	const float Deep = Sim->GetShelter(Viewer);
	Shelter = bSteady ? FMath::FInterpTo(Shelter, Deep, DeltaTime, 2.5f) : Deep;
	if (SkyFill) { SkyFill->GetLightComponent()->SetIntensity(SkyGlow * FMath::Lerp(1.f, 0.015f, Shelter)); }

	// The world shows which way the Mana leans. Towards the Light, dawns grow longer and colours stronger.
	const float Lean = Sim->GetMana();
	Mana = bSteady ? FMath::FInterpTo(Mana, Lean, DeltaTime, 0.1f) : Lean;
	const float Bright = FMath::Clamp((Mana - 0.1f) / 0.7f, 0.f, 1.f), Gloom = FMath::Clamp((-Mana - 0.1f) / 0.7f, 0.f, 1.f);
	FVector ToSun = SunDirection(Hour);
	ToSun.Z *= 1.0 - 0.5 * Bright * FMath::Exp(-FMath::Square(ToSun.Z / 0.3));
	ToSun.Normalize();
	Eye->Settings.ColorSaturation = FVector4(1.0, 1.0, 1.0, 1.1 + 0.16 * Bright - 0.2 * Gloom);
	// The light of the night comes from whichever moon gives more of it. A moon that is half lit gives much less than half.
	const float DayNow = FMath::SmoothStep(-0.08f, 0.12f, static_cast<float>(ToSun.Z));
	FVector Towards[2];
	float Lit[2], Gives[2];
	for (const int32 I : { 0, 1 })
	{
		Towards[I] = MoonDirection(Hour, Forced >= 0.f ? Forced : GetStage(Sim->GetMinutes(), I == 1), I == 1);
		Lit[I] = static_cast<float>(1.0 - FVector::DotProduct(Towards[I], ToSun)) / 2.f;
		Gives[I] = (I == 1 ? 0.45f : 2.4f) * FMath::Pow(Lit[I], 1.7f) * FMath::SmoothStep(-0.08f, 0.12f, static_cast<float>(Towards[I].Z));
	}
	Moonlight = Gives[0] + Gives[1];
	// With no moon at all, the stars give just enough to tell the ground from the sky.
	constexpr float Starlight = 0.14f;
	const FVector ToMoon = Moonlight < 0.05f ? FVector(0.2, 0.1, 0.97).GetSafeNormal() : Towards[Gives[1] > Gives[0] ? 1 : 0];
	// Towards the Dark, shadows fall slightly the wrong way: the light does not come from quite where the sun is.
	const float Crooked = 24.f * Gloom;
	bCrooked |= Crooked > 0.5f;
	if (bCrooked)
	{
		Air->OverrideAtmosphereLightDirection(0, ToSun);
		Air->OverrideAtmosphereLightDirection(1, ToMoon);
	}
	constexpr float Noon = 120.f;  // far dimmer than the real sun, but far brighter than any fire
	auto Aim = [this, Crooked](ADirectionalLight* Light, const FVector& Towards, float Lux)
	{
		const float Up = FMath::SmoothStep(-0.08f, 0.12f, static_cast<float>(Towards.Z));
		Light->SetActorRotation((-Towards.RotateAngleAxis(Crooked, FVector::UpVector)).Rotation());
		Light->GetLightComponent()->SetIntensity(Lux * Up * (1.f - 0.88f * Overcast));
		Light->GetLightComponent()->SetVisibility(Up > 0.f);
	};
	Aim(Sun, ToSun, Noon);
	Aim(Moon, ToMoon, 1.f);
	Moon->GetLightComponent()->SetIntensity((Moonlight + Starlight) * (1.f - DayNow) * (1.f - 0.88f * Overcast));
	Moon->GetLightComponent()->SetVisibility(DayNow < 1.f);
	// Under heavy cloud the haze reaches high up and glows grey, which hides the blue sky and the sun.
	const float High = FMath::Max(0.f, static_cast<float>(ToSun.Z)), Day = DayNow;
	UExponentialHeightFogComponent* Fog = Haze->GetComponent();
	Fog->SetFogDensity(0.003f + 0.025f * Overcast);
	Fog->SetFogHeightFalloff(FMath::Lerp(0.2f, 0.012f, FMath::SmoothStep(0.3f, 0.8f, Overcast)));
	if (const APlayerController* Watcher = GetWorld()->GetFirstPlayerController())
	{
		FVector Eyes;
		FRotator Unused;
		Watcher->GetPlayerViewPoint(Eyes, Unused);
		if (Stars)
		{
			// They turn with the sun and moon, and go out before it is light.
			const float Night = 1.f - FMath::SmoothStep(-0.22f, -0.02f, static_cast<float>(ToSun.Z));
			Stars->SetWorldLocationAndRotation(Eyes, FQuat(FVector(0, -0.8, 0.6), (Hour - 6.0) / 12.0 * UE_DOUBLE_PI));
			Stars->SetVisibility(Night > 0.01f);
			StarPaint->SetScalarParameterValue(TEXT("Strength"), 5.f * Night);
		}
		for (int32 I = 0; I < Moons.Num(); ++I)
		{
			const int32 Which = I == 2 ? 1 : 0;
			const FVector Way = Towards[Which];
			Moons[I]->SetWorldLocationAndRotation(Eyes + Way * MoonAway, (-Way).Rotation());
			// By day, the side in shadow would stand out darker than the sky.
			Moons[I]->SetVisibility(Way.Z > -0.2 && (Day < 0.3f || Lit[Which] > 0.8f));
			MoonPaint[I]->SetVectorParameterValue(TEXT("Sun"), FLinearColor(FVector3f(ToSun + Way * -0.2).GetSafeNormal()));
			MoonPaint[I]->SetScalarParameterValue(TEXT("Strength"), FMath::Lerp(3.5f, 26.f, Day));
		}
	}
	// Mist lies in the low ground at dawn and dusk, wherever the player is.
	if (const APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		FVector Eyes;
		FRotator Unused;
		Player->GetPlayerViewPoint(Eyes, Unused);
		float Low = Sim->GetLandHeight(Eyes);
		for (int32 I = 0; I < 16; ++I) { Low = FMath::Min(Low, Sim->GetLandHeight(Eyes + FRotator(0, I * 22.5, 0).Vector() * (I % 2 ? 25000.0 : 60000.0))); }
		// Below its floor the mist would thicken without end, so the floor never stays far above the player.
		Valley = bSteady && FMath::Abs(Valley - Low) < 6000.f ? FMath::Min(FMath::FInterpTo(Valley, Low, DeltaTime, 0.15f), Low + 300.f) : Low;
	}
	const float Early = FMath::Max(0.f, 1.f - FMath::Abs(Hour - 6.7f) / 2.6f), Late = FMath::Max(0.f, 1.f - FMath::Abs(Hour - 19.f) / 2.f) * 0.45f;
	Haze->SetActorLocation(FVector(0, 0, Valley));
	Fog->SetSecondFogDensity(FMath::Max(Early, Late) * 0.06f * (1.f - 0.6f * Weather.Wind));
	Fog->SetSecondFogHeightFalloff(0.9f);
	Fog->SetSecondFogHeightOffset(0.f);
	Fog->SetFogInscatteringColor(FLinearColor(0.86f, 0.93f, 1.f) * (Noon * (0.008f + 0.12f * High) * Day * Overcast));
}
