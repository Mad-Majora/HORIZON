#include "HorizonOldPlace.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HorizonDepths.h"
#include "HorizonShapes.h"
#include "HorizonTownSubsystem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "horizon/region.h"

#include <vector>

#include UE_INLINE_GENERATED_CPP_BY_NAME(HorizonOldPlace)

namespace
{
constexpr int32 LightCount = 7;

int32 Triangles(UProceduralMeshComponent* Of)
{
	int32 Count = 0;
	for (int32 I = 0; Of && I < Of->GetNumSections(); ++I) { Count += Of->GetProcMeshSection(I)->ProcIndexBuffer.Num() / 3; }
	return Count;
}
}

AHorizonOldPlace::AHorizonOldPlace()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Plain(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	Paint = Plain.Object;
	auto Make = [this](const TCHAR* Name)
	{
		UInstancedStaticMeshComponent* C = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		C->SetupAttachment(RootComponent);
		C->SetStaticMesh(Cube.Object);
		C->SetCollisionProfileName(TEXT("BlockAll"));
		return C;
	};
	Rock = Make(TEXT("Rock"));
	Hull = Make(TEXT("Hull"));
	Hull->SetVisibility(false);
	Hull->SetCastShadow(false);
}

void AHorizonOldPlace::BeginPlay()
{
	Super::BeginPlay();
	auto Load = [](const TCHAR* Path) { return LoadObject<UMaterialInterface>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet); };
	UMaterialInterface* Stone = Load(TEXT("/Game/Horizon/M_Paint.M_Paint"));
	UMaterialInterface* Leaf = Load(TEXT("/Game/Horizon/M_Leaf.M_Leaf"));
	UMaterialInterface* Glow = Load(TEXT("/Game/Horizon/M_Moon.M_Moon"));
	auto Mix = [this](UMaterialInterface* Base, const FLinearColor& Color)
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this);
		M->SetVectorParameterValue(TEXT("Color"), Color);
		return M;
	};
	UMaterialInterface* Ground = Stone ? Stone : Paint.Get();
	Rock->SetMaterial(0, Mix(Ground, FLinearColor(0.045f, 0.04f, 0.035f)));
	Water = Mix(Ground, FLinearColor(0.01f, 0.02f, 0.022f));
	Water->SetScalarParameterValue(TEXT("Grain"), 0.f);
	Water->SetScalarParameterValue(TEXT("Rough"), 0.05f);
	Water->SetScalarParameterValue(TEXT("Ripple"), 0.015f);
	if (Glow)
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Glow, this);
		M->SetScalarParameterValue(TEXT("Flat"), 1.f);
		M->SetScalarParameterValue(TEXT("Strength"), 6.f);
		Shine = M;
	}
	else { Shine = Paint; }
	Paint = Mix(Leaf ? Leaf : Paint.Get(), FLinearColor::White);
	for (int32 I = 0; I < LightCount; ++I)
	{
		UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(RootComponent);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetIntensityUnits(ELightUnits::Lumens);
		Light->SetAttenuationRadius(800.f);
		Light->SetSourceRadius(14.f);
		Light->SetCastShadows(I < 3);
		Light->SetVisibility(false);
		Light->RegisterComponent();
		Lights.Add(Light);
	}
}

int32 AHorizonOldPlace::GetWalls() const { return Triangles(Walls); }
int32 AHorizonOldPlace::GetThings() const { return Triangles(Things); }

UProceduralMeshComponent* AHorizonOldPlace::Fresh(UProceduralMeshComponent* Old, const FVector& Origin)
{
	if (Old) { Old->DestroyComponent(); }
	UProceduralMeshComponent* New = NewObject<UProceduralMeshComponent>(this);
	New->SetupAttachment(RootComponent);
	New->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	New->RegisterComponent();
	New->SetWorldLocation(Origin);
	return New;
}

void AHorizonOldPlace::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::Region* Region = Sim ? Sim->GetRegion() : nullptr;
	const int32 Mark = Region ? Region->depths().inside : -1;
	if (Mark < 0)
	{
		if (!WallsShown) { return; }
		WallsShown = ThingsShown = 0;
		Rock->ClearInstances();
		Hull->ClearInstances();
		if (Walls) { Walls->DestroyComponent(); }
		if (Things) { Things->DestroyComponent(); }
		Walls = Things = nullptr;
		Lamps.Reset();
		for (UPointLightComponent* Light : Lights) { Light->SetVisibility(false); }
		return;
	}
	const hz::Depths& Deep = Region->depths();
	const hz::Delve& Delve = Deep.delves[static_cast<size_t>(Mark)];
	const FVector Origin = Sim->GetHallOrigin();

	uint32 Shape = HashCombine(GetTypeHash(Mark + 1), GetTypeHash(Origin));
	for (const hz::Gap& G : Delve.gaps) { Shape = HashCombine(Shape, GetTypeHash(G.shut)); }
	for (const hz::Hall& H : Delve.halls) { Shape = HashCombine(Shape, GetTypeHash((H.sprung ? 2 : 0) + (H.trapSeen ? 1 : 0))); }
	Shape |= 1;
	if (Shape != WallsShown)
	{
		WallsShown = Shape;
		const hz::depths::Built Made = hz::depths::build(Delve, Region->history().marks[static_cast<size_t>(Mark)].kind, static_cast<uint32_t>(Mark));
		Walls = Fresh(Walls, Origin);
		HorizonShapes::Lay(Walls, Made.stone, Paint, false);
		HorizonShapes::Lay(Walls, Made.glow, Shine, false);
		if (!Made.water.faces.empty()) { HorizonShapes::Lay(Walls, Made.water, Water, false); }
		TArray<FTransform> Seen, Felt;
		for (const hz::depths::Box& B : Made.hull)
		{
			const FVector Low(B.low.x, B.low.y, B.low.z), High(B.high.x, B.high.y, B.high.z);
			(B.rock ? Seen : Felt).Add(FTransform(FQuat::Identity, Origin + (Low + High) * 50.0, High - Low));
		}
		Rock->ClearInstances();
		Hull->ClearInstances();
		Rock->AddInstances(Seen, false, true);
		Hull->AddInstances(Felt, false, true);
		Lamps.Reset();
		for (const hz::depths::Lamp& L : Made.lamps) { Lamps.Add({ Origin + FVector(L.at.x, L.at.y, L.at.z) * 100.0, FLinearColor(L.colour.x, L.colour.y, L.colour.z), L.strong * 130.f }); }
	}

	uint32 Loose = HashCombine(GetTypeHash(Mark + 1), GetTypeHash(Origin));
	for (const hz::Relic& R : Delve.relics) { Loose = HashCombine(Loose, GetTypeHash(!R.hidden && R.held == hz::Held::There)); }
	for (const hz::Haunt& H : Delve.haunts) { Loose = HashCombine(Loose, GetTypeHash(H.gone)); }
	// What is being fought is somebody else's to draw.
	const bool bByHand = Sim->IsByHand();
	const int32 Roused = bByHand ? Deep.haunt : -1;
	Loose = HashCombine(Loose, GetTypeHash(Roused));
	std::vector<int> Trapped;
	for (const hz::Missing& M : Deep.missing) { if (M.delve == Mark && M.until > 0) { Trapped.push_back(M.hall); Loose = HashCombine(Loose, GetTypeHash(M.hall)); } }
	const hz::Band* Beast = Deep.band >= 0 && !bByHand ? Region->wilds().find(Deep.band) : nullptr;
	if (Beast) { Loose = HashCombine(Loose, GetTypeHash(Deep.band * 64 + Deep.at)); }
	Loose |= 1;
	if (Loose != ThingsShown)
	{
		ThingsShown = Loose;
		const hz::depths::Litter Made = hz::depths::litter(Delve, static_cast<uint32_t>(Mark), Deep.at, Beast, Trapped, Roused);
		Things = Fresh(Things, Origin);
		if (!Made.things.faces.empty()) { HorizonShapes::Lay(Things, Made.things, Paint, false); }
		if (!Made.glow.faces.empty()) { HorizonShapes::Lay(Things, Made.glow, Shine, false); }
	}

	// The nearest lamps are lit. Each breathes a little.
	FVector Eye = Origin;
	if (const APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		FRotator Unused;
		Player->GetPlayerViewPoint(Eye, Unused);
	}
	Lamps.Sort([&Eye](const FLamp& A, const FLamp& B) { return FVector::DistSquared(A.Where, Eye) < FVector::DistSquared(B.Where, Eye); });
	const double Time = GetWorld()->GetTimeSeconds();
	for (int32 I = 0; I < Lights.Num(); ++I)
	{
		const bool bLit = Lamps.IsValidIndex(I);
		Lights[I]->SetVisibility(bLit);
		if (!bLit) { continue; }
		Lights[I]->SetWorldLocation(Lamps[I].Where);
		Lights[I]->SetLightColor(Lamps[I].Color);
		Lights[I]->SetIntensity(Lamps[I].Lumens * (1.f + 0.12f * FMath::PerlinNoise1D(static_cast<float>(Time * 0.9 + Lamps[I].Where.X * 0.01))));
	}
}
