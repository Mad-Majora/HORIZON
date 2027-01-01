#include "HorizonFire.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HorizonMasonry.h"
#include "HorizonTownSubsystem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "horizon/town.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(HorizonFire)

namespace
{
constexpr int32 LightCount = 6, MostBurning = 12;  // buildings drawn at once
}

AHorizonFire::AHorizonFire()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Card(TEXT("/Engine/BasicShapes/Plane.Plane"));
	auto Make = [this](const TCHAR* Name)
	{
		UInstancedStaticMeshComponent* C = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		C->SetupAttachment(RootComponent);
		C->SetStaticMesh(Card.Object);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetMobility(EComponentMobility::Movable);
		return C;
	};
	Flames = Make(TEXT("Flames"));
	Smoke = Make(TEXT("Smoke"));
}

void AHorizonFire::BeginPlay()
{
	Super::BeginPlay();
	auto Coat = [this](UInstancedStaticMeshComponent* To, const TCHAR* Path, const FLinearColor& Color)
	{
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Base) { return; }
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this);
		M->SetVectorParameterValue(TEXT("Color"), Color);
		To->SetMaterial(0, M);
	};
	Coat(Flames, TEXT("/Game/Horizon/M_Flame.M_Flame"), FLinearColor(1.f, 0.2f, 0.025f));
	Coat(Smoke, TEXT("/Game/Horizon/M_Smoke.M_Smoke"), FLinearColor(0.05f, 0.045f, 0.04f));
	for (int32 I = 0; I < LightCount; ++I)
	{
		UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(RootComponent);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetLightColor(FLinearColor(1.f, 0.42f, 0.12f));
		Light->SetIntensityUnits(ELightUnits::Lumens);
		Light->SetAttenuationRadius(3500.f);
		Light->SetSourceRadius(120.f);
		Light->SetVisibility(false);
		Light->RegisterComponent();
		Lights.Add(Light);
	}
}

int32 AHorizonFire::GetLitCount() const
{
	int32 Count = 0;
	for (const UPointLightComponent* Light : Lights) { Count += Light->IsVisible() ? 1 : 0; }
	return Count;
}

void AHorizonFire::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::Town* Town = Sim ? Sim->GetTown() : nullptr;
	if (!Town) { return; }
	const double Time = GetWorld()->GetTimeSeconds();
	const FVector Wind = Sim->GetWind();
	FlameShapes.Reset();
	SmokeShapes.Reset();
	FVector Eye = GetActorLocation();
	if (const APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		FRotator Unused;
		Player->GetPlayerViewPoint(Eye, Unused);
	}
	// An upright card at this spot, turned to the viewer. Sizes are in metres.
	auto Card = [&Eye](const FVector& At, double Wide, double Tall)
	{
		const FVector Towards = FVector(Eye.X - At.X, Eye.Y - At.Y, 0).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		return FTransform(FRotationMatrix::MakeFromZX(Towards, FVector(-Towards.Y, Towards.X, 0)).ToQuat(), At, FVector(Wide, Tall, 1.0));
	};
	int32 Burning = 0;
	const FVector Origin = Sim->GetTownOrigin(Sim->GetTownIndex());
	for (const hz::Place& Pl : Town->places())
	{
		if (Pl.fire <= 0.f || Pl.outdoor || !Pl.built || Burning >= MostBurning) { continue; }
		FBox2D Plan(ForceInit);
		for (const hz::Room& R : Pl.rooms)
		{
			if (R.floor != Pl.floors - 1) { continue; }
			Plan += FVector2D(Origin) + FVector2D(R.x, R.y) * 100.0;
			Plan += FVector2D(Origin) + FVector2D(R.x + R.w, R.y + R.h) * 100.0;
		}
		if (!Plan.bIsValid) { continue; }
		const FVector2D Size = Plan.GetSize();
		const double Eaves = Origin.Z + Pl.floors * static_cast<double>(UHorizonTownSubsystem::FloorHeight);
		const double Strength = Pl.fire;

		// Every flame repeats a short life at its own spot: it swells, licks upwards, leans with the wind and shrinks.
		// Each kind has its own dice, so that more flames never move the smoke.
		FRandomStream Dice(Pl.id * 7907 + 13), SparkDice(Pl.id * 6101 + 29), SmokeDice(Pl.id * 4703 + 41);
		FVector2D Seats[8];
		for (FVector2D& Seat : Seats) { Seat = FVector2D(Dice.FRand(), Dice.FRand()); }
		const int32 Tongues = 26 + FMath::RoundToInt32(50 * Strength);
		for (int32 I = 0; I < Tongues; ++I)
		{
			const double Life = FMath::Frac(Time * Dice.FRandRange(0.7f, 1.3f) + Dice.FRand());
			// Flames gather around a few seats of fire, more of them as it grows.
			const FVector2D Seat = Seats[Dice.RandRange(0, FMath::Clamp(FMath::CeilToInt32(Strength * 8.0) + 2, 4, 8) - 1)];
			const double U = FMath::Clamp(Seat.X + Dice.FRandRange(-0.11f, 0.11f), 0.0, 1.0), V = FMath::Clamp(Seat.Y + Dice.FRandRange(-0.11f, 0.11f), 0.0, 1.0);
			const double Big = Dice.FRandRange(0.4f, 1.2f) * (0.6 + 0.7 * Strength);
			FVector At;
			if (I % 3 == 0)
			{
				// Out of the walls, at window height on some floor.
				const int32 Side = Dice.RandRange(0, 3), Floor = Dice.RandRange(0, Pl.floors - 1);
				At = Side < 2 ? FVector(Plan.Min.X + U * Size.X, Side == 0 ? Plan.Min.Y - 20 : Plan.Max.Y + 20, 0) : FVector(Side == 2 ? Plan.Min.X - 20 : Plan.Max.X + 20, Plan.Min.Y + U * Size.Y, 0);
				At.Z = Origin.Z + Floor * 300.0 + 150.0;
			}
			else
			{
				// Through the roof, which is highest along its middle.
				const bool bRidgeX = Size.X >= Size.Y;
				const double Slope = (1.0 - FMath::Abs((bRidgeX ? V : U) * 2.0 - 1.0)) * FMath::Min(Size.X, Size.Y) * 0.5 * hz::masonry::Pitch;
				At = FVector(Plan.Min.X + U * Size.X, Plan.Min.Y + V * Size.Y, Eaves + Slope + 40.0);
			}
			At += FVector(Wind.X * 0.25, Wind.Y * 0.25, 60.0 * Big) * Life;
			const double Swell = FMath::Sin(FMath::Sqrt(Life) * UE_DOUBLE_PI) * Big;
			FlameShapes.Add(Card(At + FVector(0, 0, 150.0 * Swell - 40.0), 2.6 * Swell, 3.8 * Swell));
		}
		for (int32 I = 0; I < 30; ++I)
		{
			// Sparks.
			const double Life = FMath::Frac(Time * SparkDice.FRandRange(0.2f, 0.45f) + SparkDice.FRand());
			const FVector From(Plan.Min.X + SparkDice.FRand() * Size.X, Plan.Min.Y + SparkDice.FRand() * Size.Y, Eaves + 100.0);
			const double Wander = FMath::Sin(Time * 3.0 + I) * 40.0;
			FlameShapes.Add(Card(From + FVector(Wind.X, Wind.Y, 0) * (Life * 2.2) + FVector(Wander, -Wander, 900.0 * Life), 0.1 * (1.0 - Life), 0.16 * (1.0 - Life)));
		}
		const int32 Clouds = 34 + FMath::RoundToInt32(40 * Strength);
		for (int32 I = 0; I < Clouds; ++I)
		{
			const double Life = FMath::Frac(Time * 0.11 + SmokeDice.FRand());
			const FVector From(Plan.Min.X + SmokeDice.FRand() * Size.X, Plan.Min.Y + SmokeDice.FRand() * Size.Y, Eaves + 150.0);
			const double Wide = (2.5 + 7.0 * Life) * FMath::Min(1.0, 5.0 * (1.0 - Life)) * (0.5 + 0.5 * Strength);
			SmokeShapes.Add(Card(From + FVector(Wind.X, Wind.Y, 0) * (Life * 5.0) + FVector(0, 0, 1900.0 * Life), Wide, Wide));
		}
		if (Burning < Lights.Num())
		{
			const float Flicker = 1.f + 0.3f * FMath::PerlinNoise1D(static_cast<float>(Time) * 6.f + Pl.id * 3.1f);
			Lights[Burning]->SetVisibility(true);
			Lights[Burning]->SetWorldLocation(FVector(Plan.GetCenter(), Eaves + FMath::Min(Size.X, Size.Y) * 0.5 * hz::masonry::Pitch + 450.0));
			Lights[Burning]->SetIntensity((8000.f + 60000.f * Pl.fire) * Flicker);
		}
		++Burning;
	}
	for (const FHorizonSmallFire& S : Small)
	{
		FRandomStream Dice(S.Seed * 5039 + 7);
		const int32 Tongues = 6 + FMath::RoundToInt32(9 * S.Wide);
		for (int32 I = 0; I < Tongues; ++I)
		{
			const double Life = FMath::Frac(Time * Dice.FRandRange(0.9f, 1.7f) + Dice.FRand()), Big = Dice.FRandRange(0.5f, 1.f) * (0.35 + 0.4 * S.Wide) * S.Strong, Swell = FMath::Sin(FMath::Sqrt(Life) * UE_DOUBLE_PI) * Big;
			const FVector From = S.At + FRotator(0, Dice.FRandRange(0.f, 360.f), 0).Vector() * (S.Wide * 42.0 * FMath::Sqrt(Dice.FRand())) + FVector(Wind.X * 0.1, Wind.Y * 0.1, 35.0) * Life;
			FlameShapes.Add(Card(From + FVector(0, 0, 62.0 * Swell), 1.1 * Swell, 1.6 * Swell));
		}
		for (int32 I = 0; I < 5; ++I)
		{
			const double Life = FMath::Frac(Time * 0.35 + Dice.FRand()), Wide = (0.3 + 1.1 * Life) * FMath::Min(1.0, 4.0 * (1.0 - Life)) * (0.4 + 0.5 * S.Wide);
			SmokeShapes.Add(Card(S.At + FVector(Wind.X, Wind.Y, 0) * (Life * 0.8) + FVector(0, 0, 60.0 + 240.0 * Life), Wide, Wide));
		}
		if (Burning < Lights.Num())
		{
			Lights[Burning]->SetVisibility(true);
			Lights[Burning]->SetWorldLocation(S.At + FVector(0, 0, 70));
			Lights[Burning]->SetIntensity(1500.f * S.Strong * (0.4f + S.Wide) * (1.f + 0.3f * FMath::PerlinNoise1D(static_cast<float>(Time) * 7.f + S.Seed * 2.3f)));
			++Burning;
		}
	}
	for (const FHorizonPuff& P : Puffs)
	{
		for (int32 I = 0; I < 6; ++I)
		{
			const double Life = (Time - P.Began) / 2.2 - I * 0.04;
			if (Life <= 0.0 || Life >= 1.0) { continue; }
			const double Wide = P.Wide * (0.4 + 1.3 * Life) * FMath::Min(1.0, 2.0 * (1.0 - Life));
			SmokeShapes.Add(Card(P.At + FRotator(0, I * 60, 0).Vector() * (P.Wide * 40.0 * Life) + FVector(Wind.X, Wind.Y, 0) * Life + FVector(0, 0, 40.0 + 170.0 * Life), Wide, Wide));
		}
	}
	for (int32 I = Burning; I < Lights.Num(); ++I) { if (Lights[I]->IsVisible()) { Lights[I]->SetVisibility(false); } }
	auto Draw = [](UInstancedStaticMeshComponent* To, const TArray<FTransform>& At)
	{
		if (To->GetInstanceCount() != At.Num())
		{
			To->ClearInstances();
			if (At.Num() > 0) { To->AddInstances(At, false, true); }
		}
		else if (At.Num() > 0) { To->BatchUpdateInstancesTransforms(0, At, true, true, true); }
	};
	Draw(Flames, FlameShapes);
	Draw(Smoke, SmokeShapes);
}
