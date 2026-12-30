#include "HorizonTownPreview.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HorizonTownSubsystem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "horizon/town.h"

#include <algorithm>
#include <vector>

#include UE_INLINE_GENERATED_CPP_BY_NAME(HorizonTownPreview)

namespace
{
constexpr double Storey = UHorizonTownSubsystem::FloorHeight / 100.0;
constexpr double Street = -UHorizonTownSubsystem::StreetDrop / 100.0;
constexpr double Thick = 0.15, DoorWidth = 1.1, DoorHeight = 2.2;
constexpr int32 LightCount = 16;
}

AHorizonTownPreview::AHorizonTownPreview()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeAsset(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderAsset(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeAsset(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereAsset(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> PaintAsset(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	Cube = CubeAsset.Object;
	Cylinder = CylinderAsset.Object;
	Cone = ConeAsset.Object;
	Sphere = SphereAsset.Object;
	Paint = PaintAsset.Object;
}

void AHorizonTownPreview::BeginPlay()
{
	Super::BeginPlay();
	UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	if (!Sim) { return; }
	Sim->MinutesPerSecond = MinutesPerSecond;
	if (!Sim->HasTown()) { Sim->CreateTown(Seed, bPeopleAge); }
	for (int32 I = 0; I < LightCount; ++I)
	{
		UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(RootComponent);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetLightColor(FLinearColor(1.f, 0.55f, 0.22f));
		Light->SetIntensityUnits(ELightUnits::Lumens);
		Light->SetAttenuationRadius(900.f);
		Light->SetSourceRadius(12.f);
		Light->SetCastShadows(I < 6);  // the nearest few; shadows are the costly part
		Light->SetVisibility(false);
		Light->RegisterComponent();
		Lights.Add(Light);
	}
	BuildGround(*Sim);
	BuildTown();
}

UInstancedStaticMeshComponent* AHorizonTownPreview::Part(FName Name, UStaticMesh* Mesh, const FLinearColor& Color, bool bSolid)
{
	if (const TObjectPtr<UInstancedStaticMeshComponent>* Found = Parts.Find(Name)) { return *Found; }
	UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this, Name);
	C->SetupAttachment(RootComponent);
	C->SetStaticMesh(Mesh);
	if (UMaterialInstanceDynamic* Coat = UMaterialInstanceDynamic::Create(Paint, this))
	{
		Coat->SetVectorParameterValue(TEXT("Color"), Color);
		C->SetMaterial(0, Coat);
	}
	C->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
	C->RegisterComponent();
	Parts.Add(Name, C);
	return C;
}

// The engine shapes are 100 cm across with the pivot in the middle.
void AHorizonTownPreview::AddBox(UInstancedStaticMeshComponent* To, double X, double Y, double Z, double W, double D, double H)
{
	To->AddInstance(FTransform(FRotator::ZeroRotator, FVector((X + W / 2) * 100, (Y + D / 2) * 100, (Z + H / 2) * 100), FVector(W, D, H)));
}

void AHorizonTownPreview::AddProp(UStaticMesh* Mesh, const FVector& Metres, const FVector& Size, const FLinearColor& Color, float Kilograms)
{
	const FTransform Where(FRotator::ZeroRotator, (Metres + FVector(0, 0, Size.Z / 2 + 0.01)) * 100.0, Size);
	AStaticMeshActor* Prop = GetWorld()->SpawnActorDeferred<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Where, this);
	if (!Prop) { return; }
	UStaticMeshComponent* Body = Prop->GetStaticMeshComponent();
	Body->SetMobility(EComponentMobility::Movable);
	Body->SetStaticMesh(Mesh);
	UMaterialInstanceDynamic* Coat = UMaterialInstanceDynamic::Create(Paint, Prop);
	Coat->SetVectorParameterValue(TEXT("Color"), Color);
	Body->SetMaterial(0, Coat);
	Body->SetCollisionProfileName(TEXT("PhysicsActor"));
	Body->BodyInstance.bStartAwake = false;  // hundreds of these rest until something touches them
	Body->BodyInstance.SetMassOverride(Kilograms);
	Body->SetSimulatePhysics(true);
	Prop->FinishSpawning(Where);
	Props.Add(Prop);
}

void AHorizonTownPreview::BuildGround(const UHorizonTownSubsystem& Sim)
{
	const hz::Town* Town = Sim.GetTown();
	if (!Town) { return; }
	const hz::TownMap& Map = Town->map();
	UInstancedStaticMeshComponent* Grass = Part(TEXT("Grass"), Cube, FLinearColor(0.08f, 0.17f, 0.04f));
	UInstancedStaticMeshComponent* Road = Part(TEXT("Road"), Cube, FLinearColor(0.21f, 0.15f, 0.09f));
	UInstancedStaticMeshComponent* Paving = Part(TEXT("Paving"), Cube, FLinearColor(0.25f, 0.24f, 0.22f));
	UInstancedStaticMeshComponent* Crop = Part(TEXT("Crop"), Cube, FLinearColor(0.36f, 0.27f, 0.06f));
	UInstancedStaticMeshComponent* Bed = Part(TEXT("Riverbed"), Cube, FLinearColor(0.1f, 0.08f, 0.05f));
	UInstancedStaticMeshComponent* Water = Part(TEXT("Water"), Cube, FLinearColor(0.02f, 0.09f, 0.13f), false);
	UInstancedStaticMeshComponent* Stone = Part(TEXT("Stone"), Cube, FLinearColor(0.23f, 0.23f, 0.24f));
	UInstancedStaticMeshComponent* Trunk = Part(TEXT("Trunks"), Cylinder, FLinearColor(0.12f, 0.07f, 0.03f));
	UInstancedStaticMeshComponent* Leaves = Part(TEXT("Leaves"), Cone, FLinearColor(0.03f, 0.11f, 0.03f), false);
	UInstancedStaticMeshComponent* Rock = Part(TEXT("Rocks"), Sphere, FLinearColor(0.2f, 0.2f, 0.2f));

	auto Surface = [&](hz::Tile T) -> UInstancedStaticMeshComponent*
	{
		switch (T)
		{
		case hz::Tile::Water: return Water;
		case hz::Tile::Road: return Road;
		case hz::Tile::Paving: case hz::Tile::Bridge: return Paving;
		case hz::Tile::Crop: return Crop;
		default: return Grass;
		}
	};
	const double Side = hz::kTile;
	for (int32 Y = 0; Y < Map.h; ++Y)
	{
		for (int32 X = 0; X < Map.w;)
		{
			// One long slab for each stretch of the same surface.
			UInstancedStaticMeshComponent* Kind = Surface(Map.at(X, Y));
			int32 End = X + 1;
			while (End < Map.w && Surface(Map.at(End, Y)) == Kind) { ++End; }
			const double W = (End - X) * Side;
			if (Kind == Water)
			{
				AddBox(Bed, X * Side, Y * Side, Street - 0.6, W, Side, 0.2);
				AddBox(Water, X * Side, Y * Side, Street - 0.4, W, Side, 0.28);
			}
			else { AddBox(Kind, X * Side, Y * Side, Street - 0.4, W, Side, 0.4); }
			X = End;
		}
		for (int32 X = 0; X < Map.w; ++X)
		{
			FRandomStream Dice(X * 7919 + Y * 104729);
			const double Cx = (X + Dice.FRandRange(0.3f, 0.7f)) * Side, Cy = (Y + Dice.FRandRange(0.3f, 0.7f)) * Side;
			switch (Map.at(X, Y))
			{
			case hz::Tile::Tree:
			{
				const double H = Dice.FRandRange(6.f, 12.f), R = H * 0.42;
				Trunk->AddInstance(FTransform(FRotator::ZeroRotator, FVector(Cx, Cy, Street + H * 0.2) * 100.0, FVector(0.4, 0.4, H * 0.4)));
				Leaves->AddInstance(FTransform(FRotator(0, Dice.FRandRange(0.f, 360.f), 0), FVector(Cx, Cy, Street + H * 0.62) * 100.0, FVector(R, R, H * 0.76)));
				break;
			}
			case hz::Tile::Rock:
			{
				const double R = Dice.FRandRange(0.8f, 2.2f);
				Rock->AddInstance(FTransform(FRotator(0, Dice.FRandRange(0.f, 360.f), 0), FVector(Cx, Cy, Street + R * 0.2) * 100.0, FVector(R, R * 0.8, R * 0.7)));
				break;
			}
			case hz::Tile::Grave: AddBox(Stone, Cx - 0.3, Cy - 0.06, Street, 0.6, 0.12, 0.9); break;
			case hz::Tile::Wall: AddBox(Stone, X * Side, Y * Side, Street, Side, Side, 5.0); break;
			default: break;
			}
		}
	}
}

void AHorizonTownPreview::BuildTown()
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::Town* Town = Sim ? Sim->GetTown() : nullptr;
	if (!Town) { return; }
	UInstancedStaticMeshComponent* Walls = Part(TEXT("Walls"), Cube, FLinearColor(0.42f, 0.37f, 0.29f));
	UInstancedStaticMeshComponent* Floors = Part(TEXT("Floors"), Cube, FLinearColor(0.17f, 0.1f, 0.05f));
	UInstancedStaticMeshComponent* Roofs = Part(TEXT("Roofs"), Cube, FLinearColor(0.2f, 0.06f, 0.035f));
	UInstancedStaticMeshComponent* Furniture = Part(TEXT("Furniture"), Cube, FLinearColor(0.23f, 0.12f, 0.05f));
	UInstancedStaticMeshComponent* Hearths = Part(TEXT("Hearths"), Cube, FLinearColor(0.12f, 0.11f, 0.1f));
	UInstancedStaticMeshComponent* Stairs = Part(TEXT("Stairs"), Cube, FLinearColor(0.32f, 0.2f, 0.09f), false);
	const FLinearColor Wood(0.28f, 0.15f, 0.06f);

	for (const hz::Place& Pl : Town->places())
	{
		if (Pl.outdoor || !Pl.built) { continue; }
		FBox2D Top(ForceInit);
		for (const hz::Room& R : Pl.rooms)
		{
			const double Z = R.floor * Storey;
			AddBox(Floors, R.x, R.y, Z - 0.1, R.w, R.h, 0.1);
			if (R.floor == Pl.floors - 1)
			{
				Top += FVector2D(R.x, R.y);
				Top += FVector2D(R.x + R.w, R.y + R.h);
				if (bDrawRoofs) { AddBox(Floors, R.x, R.y, Z + Storey - 0.1, R.w, R.h, 0.1); }
			}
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

				// A stretch of wall between two heights above this floor.
				auto Piece = [&](double A, double B, double Low, double High)
				{
					if (B - A < 0.02) { return; }
					if (bAlongX) { AddBox(Walls, A, Fixed - Thick / 2, Z + Low, B - A, Thick, High - Low); }
					else { AddBox(Walls, Fixed - Thick / 2, A, Z + Low, Thick, B - A, High - Low); }
				};
				const double Full = Storey - 0.1;
				auto Outside = [&](double Along)
				{
					const double Out = Fixed + (Side % 2 == 0 ? -0.4 : 0.4);
					const double X = bAlongX ? Along : Out, Y = bAlongX ? Out : Along;
					for (const hz::Room& O : Pl.rooms)
					{
						if (O.floor == R.floor && X > O.x && X < O.x + O.w && Y > O.y && Y < O.y + O.h) { return false; }
					}
					return true;
				};
				auto Wall = [&](double A, double B)
				{
					const double Mid = (A + B) / 2;
					if (R.floor >= 0 && B - A > 2.2 && Outside(Mid))
					{
						Piece(A, Mid - 0.5, 0, Full);
						Piece(Mid + 0.5, B, 0, Full);
						Piece(Mid - 0.5, Mid + 0.5, 0, 0.95);
						Piece(Mid - 0.5, Mid + 0.5, 2.0, Full);
					}
					else { Piece(A, B, 0, Full); }
				};
				double Cursor = From;
				for (double G : Gaps)
				{
					Wall(Cursor, G - DoorWidth / 2);
					Piece(FMath::Max(Cursor, G - DoorWidth / 2), G + DoorWidth / 2, DoorHeight, Full);
					Cursor = G + DoorWidth / 2;
				}
				Wall(Cursor, To);
			}
		}

		if (bDrawRoofs && Top.bIsValid)
		{
			// Two slopes that meet over the longer side.
			const FVector2D Size = Top.GetSize(), Mid = Top.GetCenter();
			const bool bRidgeX = Size.X >= Size.Y;
			const double Half = (bRidgeX ? Size.Y : Size.X) / 2 + 0.4, Rise = Half * 0.7, Length = (bRidgeX ? Size.X : Size.Y) + 0.8;
			const double Slope = FMath::Sqrt(Half * Half + Rise * Rise), Tilt = FMath::RadiansToDegrees(FMath::Atan2(Rise, Half));
			for (int32 S = -1; S <= 1; S += 2)
			{
				const FVector Centre(Mid.X + (bRidgeX ? 0 : S * Half / 2), Mid.Y + (bRidgeX ? S * Half / 2 : 0), Pl.floors * Storey + Rise / 2);
				// Local X runs down the slope, away from the ridge.
				const FRotator Turn(-Tilt, bRidgeX ? S * 90.0 : (S > 0 ? 0.0 : 180.0), 0);
				Roofs->AddInstance(FTransform(Turn, Centre * 100.0, FVector(Slope, Length, 0.12)));
			}
			// Close the triangular ends with courses that narrow towards the ridge.
			constexpr int32 Courses = 10;
			const double Wide = Half - 0.4, Tall = Rise * Wide / Half, Course = Tall / Courses, Base = Pl.floors * Storey - 0.1;
			for (int32 I = 0; I < Courses; ++I)
			{
				const double Reach = Wide * (1.0 - (I + 0.5) / Courses);
				for (const double End : { bRidgeX ? Top.Min.X : Top.Min.Y, bRidgeX ? Top.Max.X : Top.Max.Y })
				{
					if (bRidgeX) { AddBox(Walls, End - Thick / 2, Mid.Y - Reach, Base + I * Course, Thick, Reach * 2, Course); }
					else { AddBox(Walls, Mid.X - Reach, End - Thick / 2, Base + I * Course, Reach * 2, Thick, Course); }
				}
			}
		}

		for (const hz::Furn& F : Pl.furniture)
		{
			const double Z = Pl.rooms[static_cast<size_t>(F.room)].floor * Storey;
			switch (F.kind)
			{
			case hz::FurnKind::Barrel: AddProp(Cylinder, FVector(F.x + F.w / 2, F.y + F.h / 2, Z), FVector(F.w * 0.9, F.h * 0.9, 0.8), Wood, 25.f); break;
			case hz::FurnKind::Hearth:
			case hz::FurnKind::Oven:
				AddBox(Hearths, F.x, F.y, Z, F.w, F.h, 0.5);
				Flames.Add({ FVector(F.x + F.w / 2, F.y + F.h / 2, Z + 0.8) * 100.0, false });
				break;
			case hz::FurnKind::Shelf: AddBox(Furniture, F.x, F.y, Z, F.w, F.h, 1.8); break;
			case hz::FurnKind::Bed:
			case hz::FurnKind::DoubleBed:
			case hz::FurnKind::Pew: AddBox(Furniture, F.x, F.y, Z, F.w, F.h, 0.45); break;
			default: AddBox(Furniture, F.x, F.y, Z, F.w, F.h, 0.8); break;
			}
		}
		for (const hz::Stair& S : Pl.stairs)
		{
			// Steps that hint at the way up. The player climbs by pressing a key.
			const double Z = S.lowerFloor * Storey;
			for (int32 I = 0; I < 9; ++I) { AddBox(Stairs, S.x - 0.4, S.y - 0.7 + I * 0.15, Z, 0.8, 0.15, (I + 1) * 0.32); }
		}
		for (const hz::Door& D : Pl.doors)
		{
			if (D.b != -1) { continue; }
			const FVector Out = Pl.facing == 0 ? FVector(0, 1, 0) : Pl.facing == 1 ? FVector(-1, 0, 0) : Pl.facing == 2 ? FVector(0, -1, 0) : FVector(1, 0, 0);
			const FVector Along(Out.Y, Out.X, 0);
			const FVector At(D.x, D.y, 0);
			Flames.Add({ (At + Out * 0.4 + Along * 0.9 + FVector(0, 0, 2.3)) * 100.0, true });
			if (Pl.business != hz::None)
			{
				AddProp(Cube, At + Out * 0.6 - Along * 1.3 + FVector(0, 0, Street), FVector(0.55), Wood, 12.f);
				AddProp(Cube, At + Out * 0.6 - Along * 1.3 + FVector(0, 0, Street + 0.57), FVector(0.4), Wood, 6.f);
			}
		}
	}
}

int32 AHorizonTownPreview::GetLitCount() const
{
	int32 Count = 0;
	for (const UPointLightComponent* Light : Lights) { Count += Light->IsVisible() ? 1 : 0; }
	return Count;
}

// Hundreds of flames burn in a town, but only those nearest the player need to be real lights.
void AHorizonTownPreview::UpdateLights(float DeltaTime, float Hour)
{
	const bool bDark = Hour < 6.5f || Hour > 18.f;
	UntilRelight -= DeltaTime;
	if (UntilRelight <= 0.f)
	{
		UntilRelight = 0.5f;
		FVector Eye = GetActorLocation();
		if (const APlayerController* Player = GetWorld()->GetFirstPlayerController())
		{
			FRotator Unused;
			Player->GetPlayerViewPoint(Eye, Unused);
		}
		LitFlames.Reset();
		for (int32 I = 0; I < Flames.Num(); ++I)
		{
			if (bDark || !Flames[I].bLantern) { LitFlames.Add(I); }
		}
		LitFlames.Sort([this, &Eye](int32 A, int32 B) { return FVector::DistSquared(Flames[A].Where, Eye) < FVector::DistSquared(Flames[B].Where, Eye); });
		LitFlames.SetNum(FMath::Min(LitFlames.Num(), Lights.Num()));
	}
	const float Time = static_cast<float>(GetWorld()->GetTimeSeconds());
	for (int32 I = 0; I < Lights.Num(); ++I)
	{
		const bool bOn = I < LitFlames.Num();
		Lights[I]->SetVisibility(bOn);
		if (!bOn) { continue; }
		const FFlame& Flame = Flames[LitFlames[I]];
		Lights[I]->SetWorldLocation(Flame.Where);
		const float Flicker = 1.f + 0.18f * FMath::PerlinNoise1D(Time * 5.f + LitFlames[I] * 13.7f);
		Lights[I]->SetIntensity((Flame.bLantern ? 900.f : 2200.f) * Flicker);
	}
}

void AHorizonTownPreview::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	if (!Sim || !Sim->HasTown()) { return; }
	UpdateLights(DeltaTime, Sim->GetHour());

	TArray<int32> Ids;
	TArray<FVector> Where;
	Sim->GetResidentLocations(Ids, Where);
	auto Draw = [](UInstancedStaticMeshComponent* To, const TArray<FVector>& At, double Height, const FVector& Size)
	{
		TArray<FTransform> Transforms;
		Transforms.Reserve(At.Num());
		for (const FVector& P : At) { Transforms.Add(FTransform(FRotator::ZeroRotator, P + FVector(0, 0, Height), Size)); }
		if (To->GetInstanceCount() != Transforms.Num())
		{
			To->ClearInstances();
			To->AddInstances(Transforms, false);
		}
		else if (Transforms.Num() > 0) { To->BatchUpdateInstancesTransforms(0, Transforms, false, true, true); }
	};
	// Everyone keeps the same colour of clothes.
	static const FLinearColor Dyes[] = { FLinearColor(0.08f, 0.12f, 0.26f), FLinearColor(0.27f, 0.07f, 0.05f), FLinearColor(0.09f, 0.18f, 0.08f), FLinearColor(0.31f, 0.21f, 0.07f), FLinearColor(0.22f, 0.19f, 0.16f) };
	static const FName Names[] = { TEXT("Residents0"), TEXT("Residents1"), TEXT("Residents2"), TEXT("Residents3"), TEXT("Residents4") };
	TArray<FVector> Dressed[UE_ARRAY_COUNT(Dyes)];
	for (int32 I = 0; I < Ids.Num(); ++I) { Dressed[Ids[I] % UE_ARRAY_COUNT(Dyes)].Add(Where[I]); }
	for (int32 I = 0; I < UE_ARRAY_COUNT(Dyes); ++I) { Draw(Part(Names[I], Cylinder, Dyes[I], false), Dressed[I], 72, FVector(0.38, 0.38, 1.44)); }
	Draw(Part(TEXT("Heads"), Sphere, FLinearColor(0.55f, 0.33f, 0.22f), false), Where, 158, FVector(0.25, 0.25, 0.29));
}
