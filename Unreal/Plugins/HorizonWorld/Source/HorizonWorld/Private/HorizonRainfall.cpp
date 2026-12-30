#include "HorizonRainfall.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HorizonTownSubsystem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(HorizonRainfall)

namespace
{
constexpr int32 MostDrops = 2200, MostSplashes = 240;
constexpr double Reach = 1400.0, Above = 900.0, Below = 1500.0;  // around the viewer, in centimetres
constexpr double RainSpeed = 850.0, SnowSpeed = 130.0;
}

AHorizonRainfall::AHorizonRainfall()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	auto Make = [this](const TCHAR* Name, UStaticMesh* Mesh)
	{
		UInstancedStaticMeshComponent* C = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		C->SetupAttachment(RootComponent);
		C->SetUsingAbsoluteLocation(true);
		C->SetStaticMesh(Mesh);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetMobility(EComponentMobility::Movable);
		return C;
	};
	Rain = Make(TEXT("Rain"), Cube.Object);
	Snow = Make(TEXT("Snow"), Cube.Object);
	Splashes = Make(TEXT("Splashes"), Sphere.Object);
}

void AHorizonRainfall::BeginPlay()
{
	Super::BeginPlay();
	auto Coat = [this](UInstancedStaticMeshComponent* To, const TCHAR* Path, const FLinearColor& Color, float Opacity)
	{
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Base) { return; }
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this);
		M->SetVectorParameterValue(TEXT("Color"), Color);
		M->SetScalarParameterValue(TEXT("Opacity"), Opacity);
		To->SetMaterial(0, M);
	};
	Coat(Rain, TEXT("/Game/Horizon/M_Drop.M_Drop"), FLinearColor(0.7f, 0.75f, 0.8f), 0.22f);
	Coat(Splashes, TEXT("/Game/Horizon/M_Drop.M_Drop"), FLinearColor(0.7f, 0.75f, 0.8f), 0.3f);
	Coat(Snow, TEXT("/Game/Horizon/M_Paint.M_Paint"), FLinearColor(0.85f, 0.88f, 0.92f), 1.f);
	Dice.Initialize(41);
	Splashing.SetNum(MostSplashes);
}

void AHorizonRainfall::Clear()
{
	Drops.Reset();
	Shapes.Reset();
	Rain->ClearInstances();
	Snow->ClearInstances();
}

void AHorizonRainfall::Start(FDrop& Drop, const FVector& Eye, const FVector& Wind, bool bPartWay)
{
	const double Fall = bSnowing ? SnowSpeed : RainSpeed;
	Drop.Speed = FVector(Wind.X, Wind.Y, 0) * (bSnowing ? 0.5 : 0.7) + FVector(0, 0, -Fall * Dice.FRandRange(0.85f, 1.15f));
	Drop.Seed = Dice.FRandRange(0.f, 100.f);
	const float Angle = Dice.FRandRange(0.f, UE_TWO_PI);
	const FVector Aim = Eye + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0) * (Reach * FMath::Sqrt(Dice.FRand()));
	// Follow the drop's slanting path down from above the rooftops to whatever it meets first.
	const FVector Down = Drop.Speed / -Drop.Speed.Z;
	const FVector From = Aim - Down * 2500.0, To = Aim + Down * Below;
	FHitResult Hit;
	Drop.Floor = GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility) ? Hit.ImpactPoint.Z : To.Z;
	const double Top = Eye.Z + Above;
	Drop.bFalling = Drop.Floor < Top;
	if (!Drop.bFalling) { Drop.Wait = Dice.FRandRange(0.2f, 0.8f); return; }  // caught by something overhead
	const double Z = bPartWay ? FMath::Lerp(Drop.Floor, Top, static_cast<double>(Dice.FRand())) : Top;
	Drop.Where = Aim + Down * (Aim.Z - Z);
}

void AHorizonRainfall::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	if (!Sim) { return; }
	const FHorizonWeather Weather = Sim->GetWeather();
	if (Weather.bSnow != bSnowing) { Clear(); bSnowing = Weather.bSnow; }

	FVector Eye = GetActorLocation();
	if (const APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		FRotator Unused;
		Player->GetPlayerViewPoint(Eye, Unused);
	}
	const FVector Wind = Sim->GetWind();
	const float Time = static_cast<float>(GetWorld()->GetTimeSeconds());
	const int32 Wanted = Weather.Rain > 0.02f ? FMath::RoundToInt32(MostDrops * FMath::Clamp(0.25f + 0.75f * Weather.Rain, 0.f, 1.f)) : 0;
	if (Drops.Num() > Wanted) { Drops.SetNum(Wanted); }
	while (Drops.Num() < Wanted) { Start(Drops.AddDefaulted_GetRef(), Eye, Wind, true); }

	const FTransform Hidden(FQuat::Identity, Eye, FVector::ZeroVector);
	Shapes.SetNum(Drops.Num());
	for (int32 I = 0; I < Drops.Num(); ++I)
	{
		FDrop& D = Drops[I];
		if (!D.bFalling)
		{
			D.Wait -= DeltaTime;
			if (D.Wait <= 0.f) { Start(D, Eye, Wind, bSnowing); }
		}
		else
		{
			D.Where += D.Speed * DeltaTime;
			if (D.Where.Z <= D.Floor)
			{
				if (!bSnowing)
				{
					FSplash& S = Splashing[NextSplash];
					NextSplash = (NextSplash + 1) % MostSplashes;
					S.Where = D.Where + D.Speed * ((D.Floor - D.Where.Z) / D.Speed.Z);
					S.Age = 0.f;
				}
				Start(D, Eye, Wind, false);
			}
			else if (FVector::Dist2D(D.Where, Eye) > Reach * 2.0) { Start(D, Eye, Wind, true); }  // the viewer moved on
		}
		if (!D.bFalling) { Shapes[I] = Hidden; continue; }
		if (bSnowing)
		{
			const FVector Drift(FMath::Sin(Time * 1.3f + D.Seed) * 9.0, FMath::Cos(Time * 1.1f + D.Seed * 1.7f) * 9.0, 0);
			Shapes[I] = FTransform(FRotator(Time * 60.f + D.Seed * 50.f, D.Seed * 77.f, 0), D.Where + Drift, FVector(0.013, 0.013, 0.006));
		}
		else { Shapes[I] = FTransform(FQuat::FindBetweenVectors(FVector::UpVector, D.Speed), D.Where, FVector(0.006, 0.006, 0.38)); }
	}
	auto Draw = [](UInstancedStaticMeshComponent* To, const TArray<FTransform>& At)
	{
		if (To->GetInstanceCount() != At.Num())
		{
			To->ClearInstances();
			if (At.Num() > 0) { To->AddInstances(At, false, true); }
		}
		else if (At.Num() > 0) { To->BatchUpdateInstancesTransforms(0, At, true, true, true); }
	};
	Draw(bSnowing ? Snow : Rain, Shapes);

	SplashShapes.Reset();
	for (FSplash& S : Splashing)
	{
		S.Age += DeltaTime;
		const double Grown = FMath::Clamp(S.Age / 0.16, 0.0, 1.0);
		SplashShapes.Add(Grown < 1.0 ? FTransform(FQuat::Identity, S.Where, FVector(0.02 + 0.06 * Grown, 0.02 + 0.06 * Grown, 0.03 * (1.0 - Grown))) : Hidden);
	}
	if (GetSplashCount() > 0 || Splashes->GetInstanceCount() > 0) { Draw(Splashes, SplashShapes); }
}

void AHorizonRainfall::GetFalling(TArray<FVector>& Out) const
{
	Out.Reset();
	for (const FDrop& D : Drops) { if (D.bFalling) { Out.Add(D.Where); } }
}

int32 AHorizonRainfall::GetSplashCount() const
{
	int32 Count = 0;
	for (const FSplash& S : Splashing) { Count += S.Age < 0.16f ? 1 : 0; }
	return Count;
}
