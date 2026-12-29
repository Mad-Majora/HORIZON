#include "HorizonTownPreview.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HorizonTownSubsystem.h"
#include "UObject/ConstructorHelpers.h"
#include "horizon/town.h"

#include <algorithm>
#include <vector>

AHorizonTownPreview::AHorizonTownPreview()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	auto Make = [this](const TCHAR* Name, UStaticMesh* Mesh)
	{
		UInstancedStaticMeshComponent* C = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		C->SetupAttachment(RootComponent);
		C->SetStaticMesh(Mesh);
		return C;
	};
	Walls = Make(TEXT("Walls"), Cube.Object);
	Floors = Make(TEXT("Floors"), Cube.Object);
	Furniture = Make(TEXT("Furniture"), Cube.Object);
	Residents = Make(TEXT("Residents"), Cylinder.Object);
	Residents->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AHorizonTownPreview::BeginPlay()
{
	Super::BeginPlay();
	UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	if (!Sim) { return; }
	Sim->MinutesPerSecond = MinutesPerSecond;
	if (!Sim->HasTown()) { Sim->CreateTown(Seed, bPeopleAge); }
	BuildTown();
}

// Metres in, with X, Y the corner and Z the base; the engine cube is 100 cm with its pivot in the middle.
void AHorizonTownPreview::AddBox(UInstancedStaticMeshComponent* To, double X, double Y, double Z, double W, double D, double H)
{
	To->AddInstance(FTransform(FRotator::ZeroRotator, FVector((X + W / 2) * 100, (Y + D / 2) * 100, (Z + H / 2) * 100), FVector(W, D, H)));
}

void AHorizonTownPreview::BuildTown()
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::Town* Town = Sim ? Sim->GetTown() : nullptr;
	if (!Town) { return; }
	constexpr double Storey = UHorizonTownSubsystem::FloorHeight / 100.0, Thick = 0.15, DoorWidth = 1.0;
	const double Size = Town->map().w * hz::kTile;
	AddBox(Floors, 0, 0, -0.35, Size, Town->map().h * hz::kTile, 0.2);

	for (const hz::Place& Pl : Town->places())
	{
		if (Pl.outdoor || !Pl.built) { continue; }
		for (const hz::Room& R : Pl.rooms)
		{
			if (R.floor < 0) { continue; }  // cellars need a hole in the ground, which this preview does not dig
			const double Z = R.floor * Storey;
			AddBox(Floors, R.x, R.y, Z - 0.1, R.w, R.h, 0.1);
			if (bDrawRoofs && R.floor == Pl.floors - 1) { AddBox(Floors, R.x, R.y, Z + Storey - 0.1, R.w, R.h, 0.1); }
			// Four walls, each broken wherever a door on this floor sits on it.
			for (int32 Side = 0; Side < 4; ++Side)
			{
				const bool bAlongX = Side < 2;
				const double Fixed = Side == 0 ? R.y : Side == 1 ? R.y + R.h : Side == 2 ? R.x : R.x + R.w;
				const double From = bAlongX ? R.x : R.y, To = bAlongX ? R.x + R.w : R.y + R.h;
				std::vector<double> Gaps;
				for (const hz::Door& D : Pl.doors)
				{
					const double Across = bAlongX ? D.y : D.x, Along = bAlongX ? D.x : D.y;
					if (D.floor == R.floor && FMath::Abs(Across - Fixed) < 0.2 && Along > From && Along < To) { Gaps.push_back(Along); }
				}
				std::sort(Gaps.begin(), Gaps.end());
				double Cursor = From;
				auto Wall = [&](double A, double B)
				{
					if (B - A < 0.05) { return; }
					if (bAlongX) { AddBox(Walls, A, Fixed - Thick / 2, Z, B - A, Thick, Storey - 0.1); }
					else { AddBox(Walls, Fixed - Thick / 2, A, Z, Thick, B - A, Storey - 0.1); }
				};
				for (double G : Gaps) { Wall(Cursor, G - DoorWidth / 2); Cursor = G + DoorWidth / 2; }
				Wall(Cursor, To);
			}
		}
		for (const hz::Furn& F : Pl.furniture)
		{
			const int32 Floor = Pl.rooms[static_cast<size_t>(F.room)].floor;
			if (Floor >= 0) { AddBox(Furniture, F.x, F.y, Floor * Storey, F.w, F.h, F.kind == hz::FurnKind::Shelf ? 1.8 : 0.7); }
		}
	}
}

void AHorizonTownPreview::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	if (!Sim || !Sim->HasTown()) { return; }
	TArray<int32> Ids;
	TArray<FVector> Where;
	Sim->GetResidentLocations(Ids, Where);
	TArray<FTransform> Transforms;
	Transforms.Reserve(Where.Num());
	for (const FVector& P : Where) { Transforms.Add(FTransform(FRotator::ZeroRotator, P + FVector(0, 0, 85), FVector(0.4, 0.4, 1.7))); }
	if (Residents->GetInstanceCount() != Transforms.Num())
	{
		Residents->ClearInstances();
		Residents->AddInstances(Transforms, false);
	}
	else if (Transforms.Num() > 0)
	{
		Residents->BatchUpdateInstancesTransforms(0, Transforms, false, true, true);
	}
}
