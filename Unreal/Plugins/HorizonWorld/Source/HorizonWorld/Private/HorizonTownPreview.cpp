#include "HorizonTownPreview.h"

#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "HorizonCloth.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HorizonCountry.h"
#include "HorizonFeast.h"
#include "HorizonFurnish.h"
#include "HorizonHost.h"
#include "HorizonMasonry.h"
#include "HorizonShapes.h"
#include "HorizonTownSubsystem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "horizon/region.h"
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
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereAsset(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> PaintAsset(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	Cube = CubeAsset.Object;
	Cylinder = CylinderAsset.Object;
	Sphere = SphereAsset.Object;
	Paint = PaintAsset.Object;
}

void AHorizonTownPreview::BeginPlay()
{
	Super::BeginPlay();
	UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	if (!Sim) { return; }
	// The project's own materials. Without them the engine's plain one still shows the colours.
	if (UMaterialInterface* Found = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Horizon/M_Paint.M_Paint"), nullptr, LOAD_NoWarn | LOAD_Quiet)) { Paint = Found; }
	ClothPaint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Horizon/M_Cloth.M_Cloth"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!ClothPaint) { ClothPaint = Paint; }
	LeafPaint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Horizon/M_Leaf.M_Leaf"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!LeafPaint) { LeafPaint = Paint; }
	if (!Sim->HasTown()) { Sim->CreateTown(Seed, bPeopleAge); }
	if (TownIndex < 0) { TownIndex = Sim->GetHomeIndex(); }
	// Everything below is placed from the corner of this settlement's map.
	SetActorLocation(Sim->GetTownOrigin(TownIndex));
	for (int32 I = 0; I < LightCount; ++I)
	{
		UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(RootComponent);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetLightColor(FLinearColor(1.f, 0.55f, 0.22f));
		Light->SetIntensityUnits(ELightUnits::Lumens);
		Light->SetAttenuationRadius(900.f);
		Light->SetSourceRadius(12.f);
		Light->SetCastShadows(true);  // without shadows a hearth shines through the walls into the street
		Light->SetVisibility(false);
		Light->RegisterComponent();
		Lights.Add(Light);
	}
	Build();
}

void AHorizonTownPreview::Build()
{
	Stands = WhatStands();
	BuildGround();
	BuildTown();
	Adorn();
	SteadyFlames = Flames.Num();
	BuildWorks();
}

void AHorizonTownPreview::Raze()
{
	TInlineComponentArray<UMeshComponent*> Meshes(this);
	for (UMeshComponent* C : Meshes)
	{
		C->DestroyComponent();
		C->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);  // so that the new ones can have their names
	}
	Parts.Reset();
	Cloths.Reset();
	Exposed.Reset();
	Swaying.Reset();
	Flames.Reset();
	RoofHalves.Reset();
	RoofCrowns.Reset();
	Grown.Reset();
	LitFlames.Reset();
	Crowns = nullptr;
	Works = nullptr;
	ShownWet = ShownSnow = ShownAutumn = -1.f;
	for (AActor* Prop : Props)
	{
		// Their paint has to hear about the rain again.
		const AStaticMeshActor* Still = Cast<AStaticMeshActor>(Prop);
		if (UMaterialInstanceDynamic* Coat = Still ? Cast<UMaterialInstanceDynamic>(Still->GetStaticMeshComponent()->GetMaterial(0)) : nullptr; Coat && Prop->ActorHasTag(TEXT("Outside"))) { Exposed.Add(Coat); }
	}
}

int32 AHorizonTownPreview::GetStage() const
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::Region* Region = Sim ? Sim->GetRegion() : nullptr;
	const int32 Colony = Region ? Region->colonyOf(TownIndex) : -1;
	return Colony < 0 ? -1 : Region->realm().list[static_cast<size_t>(Colony)].stage;
}

namespace
{
uint32 RoomsOf(const hz::Place& Pl)
{
	uint32 H = GetTypeHash(static_cast<int32>(Pl.rooms.size()));
	for (const hz::Room& R : Pl.rooms) { H = HashCombine(H, HashCombine(GetTypeHash(R.x + 100.f * R.w), GetTypeHash(R.y + 100.f * R.h + 1000.f * R.floor))); }
	for (const hz::Furn& F : Pl.furniture) { H = HashCombine(H, HashCombine(GetTypeHash(static_cast<int32>(F.kind)), GetTypeHash(F.x * 31.f + F.y))); }
	return H;
}
}

uint32 AHorizonTownPreview::WhatStands() const
{
	const hz::Town* Town = GetTown();
	if (!Town) { return 0; }
	uint32 H = GetTypeHash(GetStage());
	for (const hz::Place& Pl : Town->places()) { if (Pl.built && !Pl.outdoor) { H = HashCombine(H, HashCombine(GetTypeHash(Pl.id), RoomsOf(Pl))); } }
	return H;
}

uint32 AHorizonTownPreview::WhatRises() const
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::Town* Town = GetTown();
	if (!Town) { return 0; }
	const hz::Region& Region = *Sim->GetRegion();
	uint32 H = 1;
	hz::feast::Ground Square;
	if (Sim->GetFeast(Square, TownIndex)) { H = HashCombine(H, GetTypeHash(Square.seed)); }
	for (const hz::Dwelling& D : Region.homestead().houses) { if (D.town == TownIndex && !D.done) { H = HashCombine(H, GetTypeHash(D.place * 1000 + FMath::CeilToInt32(D.work / 8.f))); } }
	if (const int32 I = Region.colonyOf(TownIndex); I >= 0)
	{
		const hz::Colony& C = Region.realm().list[static_cast<size_t>(I)];
		H = HashCombine(H, GetTypeHash(C.project * 1000 + FMath::CeilToInt32(C.done / 8.f)));
		H = HashCombine(H, GetTypeHash(Region.underCanvas(TownIndex) - Region.journeysTo(TownIndex)));
		H = HashCombine(H, GetTypeHash(Region.homeTown()));
	}
	return H;
}

// What is not finished yet: plots, frames going up, and a camp round its fire.
void AHorizonTownPreview::BuildWorks()
{
	Rises = WhatRises();
	SitesShown = TentsShown = 0;
	Flames.SetNum(SteadyFlames);
	if (Works) { Works->DestroyComponent(); }
	Works = nullptr;
	for (UBoxComponent* Each : Laid) { if (Each) { Each->DestroyComponent(); } }
	Laid.Reset();
	const hz::Town* Town = GetTown();
	if (!Town || !Masonry) { return; }
	const hz::Region& Region = *GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->GetRegion();
	const int32 Colony = Region.colonyOf(TownIndex);
	hz::masonry::Work All;
	for (const hz::Place& Pl : Town->places())
	{
		if (Pl.built || Pl.outdoor) { continue; }
		float Far = 0.f;
		bool bShown = Colony < 0;
		if (const int32 House = Region.houseAt(TownIndex, Pl.id); House >= 0)
		{
			const hz::Dwelling& D = Region.homestead().houses[static_cast<size_t>(House)];
			bShown = true;
			Far = FMath::Clamp(D.work / FMath::Max(1.f, Region.houseHours(House)), D.have[0] > 0.f ? 0.03f : 0.f, 1.f);
		}
		else if (Colony >= 0)
		{
			const hz::Colony& C = Region.realm().list[static_cast<size_t>(Colony)];
			if (C.project == Pl.id) { bShown = true; Far = FMath::Clamp(C.done / FMath::Max(1.f, C.hours), 0.03f, 1.f); }
		}
		if (!bShown) { continue; }
		hz::masonry::join(All.walls, hz::masonry::site(Pl, Far));
		++SitesShown;
	}
	if (Colony >= 0 && Region.realm().list[static_cast<size_t>(Colony)].stage < 2)
	{
		for (const hz::Place& Pl : Town->places())
		{
			if (Pl.kind != hz::PlaceKind::Square) { continue; }
			const FVector2D Middle((Pl.tx + Pl.tw / 2.0) * hz::kTile, (Pl.ty + Pl.th / 2.0) * hz::kTile);
			auto At = [&](double X, double Y) { return hz::figure::V3{ static_cast<float>(Middle.X + X), static_cast<float>(Middle.Y + Y), static_cast<float>(Street) }; };
			hz::masonry::campfire(All, At(0, 0));
			Flames.Add({ GetActorLocation() + FVector(Middle.X, Middle.Y, Street + 0.9) * 100.0, false });
			// One for each household without a roof, and one for the founder until they have a home here. They all face the fire.
			TentsShown = FMath::Clamp(Region.underCanvas(TownIndex) - Region.journeysTo(TownIndex) + (Region.homeTown() != TownIndex ? 1 : 0), 0, 22);
			for (int32 I = 0; I < TentsShown; ++I)
			{
				const bool bInner = I < 9;
				const double Turn = (bInner ? I * 4 % 9 : (I - 9) + 0.5) * UE_DOUBLE_TWO_PI / (bInner ? 9 : 13) + 0.35, Reach = bInner ? 7.2 : 12.2;
				hz::masonry::join(All.walls, hz::masonry::tent(At(FMath::Cos(Turn) * Reach, FMath::Sin(Turn) * Reach), static_cast<float>(Turn + UE_DOUBLE_PI + 0.3 * FMath::Sin(I * 2.1)), static_cast<uint32>(I * 7 + TownIndex)));
			}
			break;
		}
	}
	hz::feast::Ground Square;
	if (GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->GetFeast(Square, TownIndex))
	{
		const hz::masonry::Work Dressed = hz::feast::dress(Square);
		hz::masonry::join(All.walls, Dressed.walls);
		hz::masonry::join(All.glow, Dressed.glow);
		auto At = [this](const hz::figure::V3& P) { return GetActorLocation() + FVector(P.x, P.y, P.z) * 100.0; };
		for (const hz::feast::Light& Each : hz::feast::lights(Square)) { Flames.Add({ At(Each.at), !Each.fire, Each.strong }); }
		for (const hz::feast::Box& Each : hz::feast::solid(Square))
		{
			UBoxComponent* Box = NewObject<UBoxComponent>(this);
			Box->SetupAttachment(RootComponent);
			Box->SetBoxExtent((At(Each.high) - At(Each.low)) / 2.0);
			Box->SetCollisionProfileName(TEXT("BlockAll"));
			Box->RegisterComponent();
			Box->SetWorldLocation((At(Each.high) + At(Each.low)) / 2.0);
			Laid.Add(Box);
		}
		UntilRelight = 0.f;
	}
	if (All.walls.faces.empty()) { return; }
	Works = NewObject<UProceduralMeshComponent>(this);
	Works->SetupAttachment(RootComponent);
	Works->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Works->RegisterComponent();
	HorizonShapes::Lay(Works, All.walls, Masonry, false);
	if (LampLight && !All.glow.faces.empty()) { HorizonShapes::Lay(Works, All.glow, LampLight, false); }
}

void AHorizonTownPreview::EndPlay(const EEndPlayReason::Type Reason)
{
	for (AActor* Prop : Props) { if (IsValid(Prop)) { Prop->Destroy(); } }
	Props.Reset();
	Super::EndPlay(Reason);
}

const hz::Town* AHorizonTownPreview::GetTown() const
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	return Sim ? Sim->GetTown(TownIndex) : nullptr;
}

UMaterialInstanceDynamic* AHorizonTownPreview::Mix(UObject* Owner, UMaterialInterface* Base, const FLinearColor& Color, EFinish Finish)
{
	UMaterialInstanceDynamic* Coat = UMaterialInstanceDynamic::Create(Base, Owner);
	Coat->SetVectorParameterValue(TEXT("Color"), Color);
	// The grain is fixed in the world, so things that move stay plain.
	Coat->SetScalarParameterValue(TEXT("Grain"), Finish == EFinish::Smooth || Finish == EFinish::Water ? 0.f : 0.8f);
	if (Finish == EFinish::Water)
	{
		Coat->SetScalarParameterValue(TEXT("Rough"), 0.08f);
		Coat->SetScalarParameterValue(TEXT("Ripple"), 0.05f);
	}
	if (Finish == EFinish::Open || Finish == EFinish::Swaying) { Exposed.Add(Coat); }
	if (Finish == EFinish::Swaying)
	{
		Coat->SetScalarParameterValue(TEXT("Sway"), 0.06f);
		Swaying.Add(Coat);
	}
	return Coat;
}

UInstancedStaticMeshComponent* AHorizonTownPreview::Part(FName Name, UStaticMesh* Mesh, const FLinearColor& Color, bool bSolid, EFinish Finish)
{
	if (const TObjectPtr<UInstancedStaticMeshComponent>* Found = Parts.Find(Name)) { return *Found; }
	UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this, Name);
	C->SetupAttachment(RootComponent);
	C->SetStaticMesh(Mesh);
	C->SetMaterial(0, Mix(this, Paint, Color, Finish));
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

void AHorizonTownPreview::GetFires(TArray<FVector>& Out) const
{
	for (const FFlame& Each : Flames) { if (!Each.bLantern && !Each.bHung) { Out.Add(Each.Where); } }
}

void AHorizonTownPreview::AddWare(hz::react::Ware Ware, const FVector& Metres, bool bOutside)
{
	if (WareShapes.IsEmpty())
	{
		WareShapes.SetNum(static_cast<int32>(hz::react::Ware::Count));
		WareSkin = Mix(this, LeafPaint ? LeafPaint : Paint, FLinearColor::White, EFinish::Smooth);
	}
	TObjectPtr<UStaticMesh>& Shape = WareShapes[static_cast<int32>(Ware)];
	if (!Shape) { Shape = HorizonShapes::Sculpted(this, hz::react::wareShape(Ware)); }
	const hz::react::WareInfo& Info = hz::react::ware(Ware);
	AActor* Prop = AddProp(Cylinder, Metres, FVector(Info.radius * 2, Info.radius * 2, Info.height), FLinearColor::White, Info.kilograms, bOutside, Ware);
	if (!Prop) { return; }
	// The plain cylinder only bumps into things. What is seen hangs on it.
	UStaticMeshComponent* Body = CastChecked<AStaticMeshActor>(Prop)->GetStaticMeshComponent();
	Body->SetVisibility(false);
	UStaticMeshComponent* Seen = NewObject<UStaticMeshComponent>(Prop, TEXT("Seen"));
	Seen->SetupAttachment(Body);
	Seen->SetUsingAbsoluteScale(true);
	Seen->SetRelativeLocation(FVector(0, 0, -50));
	Seen->SetStaticMesh(Shape);
	Seen->SetMaterial(0, WareSkin);
	Seen->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Seen->SetCullDistance(3000.f);
	Seen->RegisterComponent();
}

AActor* AHorizonTownPreview::AddProp(UStaticMesh* Mesh, const FVector& Metres, const FVector& Size, const FLinearColor& Color, float Kilograms, bool bOutside, hz::react::Ware Ware)
{
	if (Stocking < 0) { return nullptr; }
	const FTransform Where(FRotator::ZeroRotator, GetActorLocation() + (Metres + FVector(0, 0, Size.Z / 2 + 0.01)) * 100.0, Size);
	AStaticMeshActor* Prop = GetWorld()->SpawnActorDeferred<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Where, this);
	if (!Prop) { return nullptr; }
	Prop->Tags.Add(FName(TEXT("Ware"), static_cast<int32>(Ware) + 1));
	UStaticMeshComponent* Body = Prop->GetStaticMeshComponent();
	Body->SetMobility(EComponentMobility::Movable);
	Body->SetStaticMesh(Mesh);
	UMaterialInstanceDynamic* Coat = Mix(Prop, Paint, Color, EFinish::Smooth);
	if (bOutside) { Exposed.Add(Coat); Prop->Tags.Add(TEXT("Outside")); }
	Body->SetMaterial(0, Coat);
	Body->SetCollisionProfileName(TEXT("PhysicsActor"));
	Body->BodyInstance.bStartAwake = false;  // hundreds of these rest until something touches them
	Body->BodyInstance.SetMassOverride(Kilograms);
	Body->SetSimulatePhysics(true);
	Prop->FinishSpawning(Where);
	Props.Add(Prop);
	Loose.Add(Stocking, Prop);
	return Prop;
}

void AHorizonTownPreview::BuildGround()
{
	const hz::Town* Town = GetTown();
	if (!Town) { return; }
	const hz::TownMap& Map = Town->map();
	UInstancedStaticMeshComponent* Grass = Part(TEXT("Grass"), Cube, FLinearColor(0.1f, 0.165f, 0.058f));
	UInstancedStaticMeshComponent* Road = Part(TEXT("Road"), Cube, FLinearColor(0.21f, 0.15f, 0.09f));
	UInstancedStaticMeshComponent* Paving = Part(TEXT("Paving"), Cube, FLinearColor(0.25f, 0.24f, 0.22f));
	UInstancedStaticMeshComponent* Crop = Part(TEXT("Crop"), Cube, FLinearColor(0.36f, 0.27f, 0.06f));
	UInstancedStaticMeshComponent* Bed = Part(TEXT("Riverbed"), Cube, FLinearColor(0.1f, 0.08f, 0.05f));
	UInstancedStaticMeshComponent* Water = Part(TEXT("Water"), Cube, FLinearColor(0.02f, 0.05f, 0.06f), false, EFinish::Water);
	UInstancedStaticMeshComponent* Stone = Part(TEXT("Stone"), Cube, FLinearColor(0.23f, 0.23f, 0.24f));
	UInstancedStaticMeshComponent* Trees[2];
	for (int32 K = 0; K < 2; ++K)
	{
		Trees[K] = Part(K == 0 ? TEXT("Broadleaves") : TEXT("Firs"), HorizonShapes::Planted(this, hz::plants::tree(K == 0 ? hz::plants::Tree::Oak : hz::plants::Tree::Fir, TownIndex % hz::plants::Shapes, false), true), FLinearColor::White);
		Trees[K]->SetNumCustomDataFloats(3);
		Trees[K]->SetMaterial(0, Mix(this, LeafPaint, FLinearColor::White, EFinish::Swaying));
	}
	UInstancedStaticMeshComponent* Rock = Part(TEXT("Rocks"), HorizonShapes::Boulder(this), FLinearColor(0.2f, 0.19f, 0.18f));

	// Where a settlement has only just been started, nobody has walked the grass away yet except between the houses.
	const int32 Stage = GetStage();
	TArray<FIntRect> Trodden;
	bool bFarm = Stage < 0;
	if (Stage >= 0)
	{
		for (const hz::Place& Pl : Town->places())
		{
			bFarm |= Pl.built && Pl.kind == hz::PlaceKind::Farm;
			if (Pl.built && (!Pl.outdoor || Pl.kind == hz::PlaceKind::Square)) { Trodden.Add(FIntRect(Pl.tx - 9, Pl.ty - 9, Pl.tx + Pl.tw + 9, Pl.ty + Pl.th + 9)); }
		}
	}
	auto Surface = [&](int32 X, int32 Y) -> UInstancedStaticMeshComponent*
	{
		switch (Map.at(X, Y))
		{
		case hz::Tile::Water: return Water;
		case hz::Tile::Road:
			if (Stage >= 0 && Stage < 2 && !Trodden.ContainsByPredicate([&](const FIntRect& R) { return R.Contains(FIntPoint(X, Y)); })) { return Grass; }
			return Road;
		case hz::Tile::Paving: return Stage == 0 ? Grass : Stage == 1 ? Road : Paving;
		case hz::Tile::Bridge: return Paving;
		case hz::Tile::Crop: return bFarm ? Crop : Grass;
		default: return Grass;
		}
	};
	const double Side = hz::kTile;
	for (int32 Y = 0; Y < Map.h; ++Y)
	{
		for (int32 X = 0; X < Map.w;)
		{
			// One long slab for each stretch of the same surface.
			UInstancedStaticMeshComponent* Kind = Surface(X, Y);
			int32 End = X + 1;
			while (End < Map.w && Surface(End, Y) == Kind) { ++End; }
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
				const double H = Dice.FRandRange(0.6f, 1.2f);
				const int32 Fir = Dice.FRand() < 0.3f ? 1 : 0;
				const int32 Number = Trees[Fir]->AddInstance(FTransform(FRotator(0, Dice.FRandRange(0.f, 360.f), 0), FVector(Cx, Cy, Street) * 100.0, FVector(H)));
				Grown.Add({ Fir, Number, static_cast<float>(GetActorLocation().X / 100.0 + Cx), static_cast<float>(GetActorLocation().Y / 100.0 + Cy), Dice.FRand() });
				break;
			}
			case hz::Tile::Rock:
			{
				const double R = Dice.FRandRange(0.8f, 2.2f);
				Rock->AddInstance(FTransform(FRotator(0, Dice.FRandRange(0.f, 360.f), 0), FVector(Cx, Cy, Street) * 100.0, FVector(R)));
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
	const hz::Town* Town = GetTown();
	if (!Town) { return; }
	UInstancedStaticMeshComponent* Walls = Part(TEXT("Walls"), Cube, FLinearColor(0.42f, 0.37f, 0.29f));
	UInstancedStaticMeshComponent* Floors = Part(TEXT("Floors"), Cube, FLinearColor(0.17f, 0.1f, 0.05f), true, EFinish::Sheltered);
	UInstancedStaticMeshComponent* Roofs = Part(TEXT("Roofs"), Cube, FLinearColor(0.2f, 0.06f, 0.035f));
	Roofs->SetWalkableSlopeOverride(FWalkableSlopeOverride(WalkableSlope_Increase, 60.f));  // for those who climb up there
	UInstancedStaticMeshComponent* Furniture = Part(TEXT("Furniture"), Cube, FLinearColor(0.23f, 0.12f, 0.05f), true, EFinish::Sheltered);
	UInstancedStaticMeshComponent* Hearths = Part(TEXT("Hearths"), Cube, FLinearColor(0.12f, 0.11f, 0.1f), true, EFinish::Sheltered);
	UInstancedStaticMeshComponent* Stairs = Part(TEXT("Stairs"), Cube, FLinearColor(0.32f, 0.2f, 0.09f), false, EFinish::Sheltered);
	UInstancedStaticMeshComponent* Poles = Part(TEXT("Poles"), Cylinder, FLinearColor(0.16f, 0.09f, 0.04f), false);
	const FLinearColor Dyes[] = { FLinearColor(0.3f, 0.03f, 0.03f), FLinearColor(0.04f, 0.09f, 0.28f), FLinearColor(0.36f, 0.22f, 0.03f), FLinearColor(0.05f, 0.18f, 0.07f), FLinearColor(0.2f, 0.05f, 0.2f) };
	TArray<FVector> GableAt, GableOut;
	TArray<int32> GableOrder;
	const FLinearColor Wood(0.28f, 0.15f, 0.06f);

	for (const hz::Place& Pl : Town->places())
	{
		if (Pl.outdoor || !Pl.built) { continue; }
		const uint32 Rooms = RoomsOf(Pl);
		const uint32* Before = Stocked.Find(Pl.id);
		Stocking = Before && *Before == Rooms ? -1 : Pl.id;
		if (Before && Stocking >= 0)
		{
			TArray<TWeakObjectPtr<AActor>> Old;
			Loose.MultiFind(Pl.id, Old);
			for (const TWeakObjectPtr<AActor>& Each : Old) { if (AActor* Prop = Each.Get()) { Props.Remove(Prop); Prop->Destroy(); } }
			Loose.Remove(Pl.id);
		}
		Stocked.Add(Pl.id, Rooms);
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
			const double Half = (bRidgeX ? Size.Y : Size.X) / 2 + 0.4, Rise = Half * hz::masonry::Pitch, Length = (bRidgeX ? Size.X : Size.Y) + 0.8;
			const double Slope = FMath::Sqrt(Half * Half + Rise * Rise), Tilt = FMath::RadiansToDegrees(FMath::Atan2(Rise, Half));
			for (int32 S = -1; S <= 1; S += 2)
			{
				const FVector Centre(Mid.X + (bRidgeX ? 0 : S * Half / 2), Mid.Y + (bRidgeX ? S * Half / 2 : 0), Pl.floors * Storey + Rise / 2);
				// Local X runs down the slope, away from the ridge.
				const FRotator Turn(-Tilt, bRidgeX ? S * 90.0 : (S > 0 ? 0.0 : 180.0), 0);
				const FTransform Whole(Turn, Centre * 100.0, FVector(Slope, Length, 0.12));
				RoofHalves.Add({ Pl.id, Roofs->AddInstance(Whole), Whole });
			}
			// Close the triangular ends.
			const double Wide = Half - 0.4, Tall = Rise * Wide / Half, Base = Pl.floors * Storey - 0.1;
			for (int32 S = -1; S <= 1; S += 2)
			{
				const double End = (bRidgeX ? (S < 0 ? Top.Min.X : Top.Max.X) : (S < 0 ? Top.Min.Y : Top.Max.Y)) + S * Thick / 2;
				const FVector Out = bRidgeX ? FVector(S, 0, 0) : FVector(0, S, 0);
				auto Corner = [&](double Across, double Up)
				{
					GableOrder.Add(GableAt.Num());
					GableAt.Add((bRidgeX ? FVector(End, Mid.Y + Across, Base + Up) : FVector(Mid.X + Across, End, Base + Up)) * 100.0);
					GableOut.Add(Out);
				};
				// Unreal's front faces are clockwise.
				const double Turn = (bRidgeX ? S : -S) * Wide;
				Corner(-Turn, 0);
				Corner(0, Tall + 0.1);
				Corner(Turn, 0);
			}
		}

		for (const hz::Furn& F : Pl.furniture)
		{
			const double Z = Pl.rooms[static_cast<size_t>(F.room)].floor * Storey;
			switch (F.kind)
			{
			case hz::FurnKind::Barrel: AddProp(Cylinder, FVector(F.x + F.w / 2, F.y + F.h / 2, Z), FVector(F.w * 0.9, F.h * 0.9, 0.8), Wood, 25.f, false, hz::react::Ware::Barrel); break;
			case hz::FurnKind::Hearth:
			case hz::FurnKind::Oven:
				AddBox(Hearths, F.x, F.y, Z, F.w, F.h, 0.5);
				Flames.Add({ GetActorLocation() + FVector(F.x + F.w / 2, F.y + F.h / 2, Z + 0.8) * 100.0, false });
				break;
			case hz::FurnKind::Shelf: AddBox(Furniture, F.x, F.y, Z, F.w, F.h, 1.8); break;
			case hz::FurnKind::Bed:
			case hz::FurnKind::DoubleBed:
			case hz::FurnKind::Pew: AddBox(Furniture, F.x, F.y, Z, F.w, F.h, 0.45); break;
			default: AddBox(Furniture, F.x, F.y, Z, F.w, F.h, 0.8); break;
			}
			// What stands on it.
			using hz::react::Ware;
			const uint32 Luck = HashCombine(GetTypeHash(Pl.id * 31 + static_cast<int32>(&F - Pl.furniture.data())), 77u);
			const double Fx = F.x + F.w / 2, Fy = F.y + F.h / 2, Ax = F.w > F.h ? F.w * 0.3 : 0.0, Ay = F.w > F.h ? 0.0 : F.h * 0.3;
			if (F.kind == hz::FurnKind::Table || F.kind == hz::FurnKind::Desk)
			{
				if (Luck % 3 == 0) { AddWare(Ware::Lamp, FVector(Fx, Fy, Z + 0.8), false); }
				if (Pl.kind == hz::PlaceKind::Tavern ? Luck % 2 == 0 : Luck % 7 == 1) { AddWare(Ware::Bottle, FVector(Fx + Ax, Fy + Ay, Z + 0.8), false); }
				else if (Luck % 4 == 1) { AddWare(Ware::Jug, FVector(Fx - Ax, Fy - Ay, Z + 0.8), false); }
			}
			else if (F.kind == hz::FurnKind::Counter && (Pl.kind == hz::PlaceKind::Store || Pl.kind == hz::PlaceKind::Tavern || Pl.kind == hz::PlaceKind::Apothecary))
			{
				AddWare(Pl.kind == hz::PlaceKind::Tavern ? Ware::Jug : Ware::OilJar, FVector(Fx + Ax, Fy + Ay, Z + 0.8), false);
				AddWare(Ware::Lamp, FVector(Fx - Ax, Fy - Ay, Z + 0.8), false);
			}
			else if (F.kind == hz::FurnKind::Workbench) { AddWare(Ware::Torch, FVector(Fx, Fy, Z + 0.8), false); }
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
			Flames.Add({ GetActorLocation() + (At + Out * 0.4 + Along * 0.9 + FVector(0, 0, 2.3)) * 100.0, true });
			if (Pl.business != hz::None)
			{
				AddProp(Cube, At + Out * 0.6 - Along * 1.3 + FVector(0, 0, Street), FVector(0.55), Wood, 12.f, true);
				AddProp(Cube, At + Out * 0.6 - Along * 1.3 + FVector(0, 0, Street + 0.57), FVector(0.4), Wood, 6.f, true);
				// Every shop keeps a pail of water by the door, in case of fire, and a torch or two for the dark.
				AddWare(hz::react::Ware::Pail, At + Out * 0.45 + Along * 1.25 + FVector(0, 0, Street), true);
				if (Pl.business % 2 == 0) { AddWare(hz::react::Ware::Torch, At + Out * 0.35 + Along * 1.6 + FVector(0, 0, Street), true); }
				if (Pl.kind == hz::PlaceKind::Farm || Pl.kind == hz::PlaceKind::Pasture || Pl.kind == hz::PlaceKind::Mill)
				{
					for (int32 Bale = 0; Bale < 3; ++Bale) { AddProp(Cube, At + Out * 0.8 + Along * (2.4 + 0.95 * (Bale % 2)) + FVector(0, 0, Street + 0.51 * (Bale / 2)), FVector(0.9, 0.6, 0.5), FLinearColor(0.42f, 0.3f, 0.08f), 9.f, true, hz::react::Ware::Bale); }
				}
				// A pole out from the wall with the shop's banner on it.
				const double Tall = Pl.floors > 1 ? 1.5 : 0.85, High = Pl.floors > 1 ? 4.7 : 2.85;
				const FVector Root = At - Along * 1.3 + FVector(0, 0, High);
				Poles->AddInstance(FTransform(FRotationMatrix::MakeFromZ(Out).ToQuat(), (Root + Out * 0.6) * 100.0, FVector(0.05, 0.05, 1.2)));
				HangCloth(Root + Out * 0.3, Out.Rotation().Yaw, 0.8f, static_cast<float>(Tall), Dyes[static_cast<uint32>(Pl.business) % UE_ARRAY_COUNT(Dyes)], false);
			}
		}
	}

	UProceduralMeshComponent* Gables = NewObject<UProceduralMeshComponent>(this);
	Gables->SetupAttachment(RootComponent);
	Gables->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Gables->RegisterComponent();
	TArray<FVector2D> Marks;
	Marks.SetNumZeroed(GableAt.Num());
	Gables->CreateMeshSection(0, GableAt, GableOrder, GableOut, Marks, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
	Gables->SetMaterial(0, Mix(this, ClothPaint, FLinearColor(0.42f, 0.37f, 0.29f), EFinish::Open));

	// Washing lines behind some of the houses, wherever there is a clear stretch of grass.
	const hz::TownMap& Map = Town->map();
	const FLinearColor Linen[] = { FLinearColor(0.55f, 0.52f, 0.45f), FLinearColor(0.35f, 0.38f, 0.45f), FLinearColor(0.5f, 0.38f, 0.25f) };
	int32 Lines = 0;
	for (const hz::Place& Pl : Town->places())
	{
		if (Pl.kind != hz::PlaceKind::House || !Pl.built || Lines >= 40) { continue; }
		const FVector Back = Pl.facing == 0 ? FVector(0, -1, 0) : Pl.facing == 1 ? FVector(1, 0, 0) : Pl.facing == 2 ? FVector(0, 1, 0) : FVector(-1, 0, 0);
		const FVector Side(FMath::Abs(Back.Y), FMath::Abs(Back.X), 0);
		const FVector Size(Pl.tw * hz::kTile, Pl.th * hz::kTile, 0);
		const FVector Mid = FVector(Pl.tx * hz::kTile, Pl.ty * hz::kTile, 0) + Size / 2 + Back * ((Size | Back.GetAbs()) / 2 + 2.0) + FVector(0, 0, Street);
		bool bClear = true;
		for (double Along = -2.0; Along <= 2.0; Along += 1.0)
		{
			const FVector P = (Mid + Side * Along) / hz::kTile;
			const int32 X = FMath::FloorToInt32(P.X), Y = FMath::FloorToInt32(P.Y);
			const hz::Tile T = X >= 0 && Y >= 0 && X < Map.w && Y < Map.h ? Map.at(X, Y) : hz::Tile::Wall;
			bClear &= T == hz::Tile::Grass || T == hz::Tile::Yard;
		}
		if (!bClear) { continue; }
		const double Yaw = Side.Rotation().Yaw;
		for (int32 S = -1; S <= 1; S += 2) { Poles->AddInstance(FTransform(FRotator::ZeroRotator, (Mid + Side * (S * 1.6) + FVector(0, 0, 0.95)) * 100.0, FVector(0.08, 0.08, 1.9))); }
		Poles->AddInstance(FTransform(FRotationMatrix::MakeFromZ(Side).ToQuat(), (Mid + FVector(0, 0, 1.85)) * 100.0, FVector(0.015, 0.015, 3.2)));
		HangCloth(Mid - Side * 1.35 + FVector(0, 0, 1.85), Yaw, 1.2f, 1.25f, Linen[Lines % 3], true);
		HangCloth(Mid + Side * 0.1 + FVector(0, 0, 1.85), Yaw, 1.0f, 0.95f, Linen[(Lines + 1) % 3], true);
		++Lines;
	}
}

// The plain boxes above are what people bump into. This is what they see: how the Vale builds.
void AHorizonTownPreview::Adorn()
{
	const hz::Town* Town = GetTown();
	if (!Town || LeafPaint == Paint) { return; }  // without the painted material there are no colours to show
	Masonry = Mix(this, LeafPaint, FLinearColor::White, EFinish::Open);
	if (UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Horizon/M_Moon.M_Moon"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		LampLight = UMaterialInstanceDynamic::Create(Glow, this);
		LampLight->SetScalarParameterValue(TEXT("Flat"), 1.f);
	}
	using hz::masonry::join;
	auto Make = [this](bool bShadow)
	{
		UProceduralMeshComponent* C = NewObject<UProceduralMeshComponent>(this);
		C->SetupAttachment(RootComponent);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(bShadow);
		C->RegisterComponent();
		return C;
	};
	// By quarters of the town, so that those out of sight cost nothing.
	constexpr int32 Quarter = 32;
	TMap<FIntPoint, hz::masonry::Work> Quarters;
	auto In = [&](int32 Tx, int32 Ty) -> hz::masonry::Work& { return Quarters.FindOrAdd(FIntPoint(Tx / Quarter, Ty / Quarter)); };
	Crowns = Make(true);
	for (const hz::Place& Pl : Town->places())
	{
		if (Pl.outdoor || !Pl.built) { continue; }
		const hz::masonry::Work Whole = hz::masonry::dress(Pl);
		hz::masonry::Work& Here = In(Pl.tx, Pl.ty);
		join(Here.walls, Whole.walls);
		join(Here.glow, Whole.glow);
		Furnish(Pl, Here);
		if (!bDrawRoofs || Whole.crown.faces.empty()) { continue; }
		RoofCrowns.Add({ Pl.id, Crowns->GetNumSections() });
		HorizonShapes::Lay(Crowns, Whole.crown, Masonry, false);
	}
	const hz::TownMap& Map = Town->map();
	const int32 Stage = GetStage();
	for (int32 Y = 0; Y < Map.h && (Stage < 0 || Stage > 1); ++Y)  // nobody has hung any in a camp
	{
		for (int32 X = 0; X < Map.w; ++X)
		{
			// Lamps hang in the trees beside the streets.
			if (Map.at(X, Y) != hz::Tile::Tree || (X * 31 + Y * 17) % 5 > 2) { continue; }
			bool bStreet = false;
			for (int32 Dy = -2; Dy <= 2; ++Dy)
			{
				for (int32 Dx = -2; Dx <= 2; ++Dx)
				{
					if (X + Dx < 0 || Y + Dy < 0 || X + Dx >= Map.w || Y + Dy >= Map.h) { continue; }
					const hz::Tile T = Map.at(X + Dx, Y + Dy);
					bStreet |= T == hz::Tile::Road || T == hz::Tile::Paving;
				}
			}
			if (!bStreet) { continue; }
			const double Turn = X * 1.7 + Y * 2.3;
			const FVector At((X + 0.5) * hz::kTile + FMath::Cos(Turn) * 1.1, (Y + 0.5) * hz::kTile + FMath::Sin(Turn) * 1.1, Street + 3.1);
			hz::masonry::treeLamp(In(X, Y), { static_cast<float>(At.X), static_cast<float>(At.Y), static_cast<float>(At.Z) }, static_cast<uint32>(X * 991 + Y));
			Flames.Add({ GetActorLocation() + (At - FVector(0, 0, 0.3)) * 100.0, true });
		}
	}
	const hz::masonry::Work Wall = hz::masonry::ramparts(Map);
	hz::masonry::Work& First = In(0, 0);
	join(First.walls, Wall.walls);
	join(First.walls, Wall.crown);
	join(First.glow, Wall.glow);
	// A town too small for a stone wall has a fence of logs, and both have gates where the roads go through.
	for (UBoxComponent* Each : Fences) { if (Each) { Each->DestroyComponent(); } }
	Fences.Reset();
	const hz::Region* Region = GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->GetRegion();
	const hz::SiteKind Kind = Region && Stage < 0 ? Region->sites()[static_cast<size_t>(TownIndex)].kind : hz::SiteKind::Village;
	if (Kind != hz::SiteKind::Village)
	{
		for (const hz::host::Gate& G : hz::host::gates(Map, Kind == hz::SiteKind::City)) { join(In(static_cast<int32>(G.x / hz::kTile), static_cast<int32>(G.y / hz::kTile)).walls, hz::host::gatehouse(G)); }
	}
	if (Kind == hz::SiteKind::Town)
	{
		for (int32 Y = 0; Y < Map.h; Y += Quarter) { for (int32 X = 0; X < Map.w; X += Quarter) { if (X == 0 || Y == 0 || X + Quarter >= Map.w || Y + Quarter >= Map.h) { join(In(X, Y).walls, hz::host::fence(Map, X, Y, Quarter, Quarter)); } } }
		for (const hz::host::Block& Each : hz::host::fenceBlocks(Map))
		{
			UBoxComponent* Box = NewObject<UBoxComponent>(this);
			Box->SetupAttachment(RootComponent);
			Box->SetBoxExtent(FVector(Each.half.x, Each.half.y, Each.half.z) * 100.0);
			Box->SetCollisionProfileName(TEXT("BlockAll"));
			Box->RegisterComponent();
			Box->SetWorldLocation(GetActorLocation() + FVector(Each.middle.x, Each.middle.y, Each.middle.z) * 100.0);
			Fences.Add(Box);
		}
	}
	for (const TPair<FIntPoint, hz::masonry::Work>& Q : Quarters)
	{
		UProceduralMeshComponent* C = Make(false);
		if (!Q.Value.walls.faces.empty()) { HorizonShapes::Lay(C, Q.Value.walls, Masonry, false); }
		if (LampLight && !Q.Value.glow.faces.empty()) { HorizonShapes::Lay(C, Q.Value.glow, LampLight, false); }
	}
	UE_LOG(LogTemp, Display, TEXT("Dressed %d roofs in %d quarters of town %d"), RoofCrowns.Num(), Quarters.Num(), TownIndex);
}

// The same shape of table stands in many houses, so each shape is made once and drawn wherever it is needed.
void AHorizonTownPreview::Furnish(const hz::Place& Place, hz::masonry::Work& Lamps)
{
	constexpr uint32 Sorts = 3;  // of each size
	for (const TCHAR* Plain : { TEXT("Furniture"), TEXT("Hearths") }) { if (UInstancedStaticMeshComponent* Boxes = Parts.FindRef(Plain)) { Boxes->SetVisibility(false); } }
	if (!WareSkin) { WareSkin = Mix(this, LeafPaint, FLinearColor::White, EFinish::Smooth); }
	for (size_t I = 0; I < Place.furniture.size(); ++I)
	{
		const hz::Furn& F = Place.furniture[I];
		if (F.kind == hz::FurnKind::Barrel) { continue; }
		const hz::masonry::Standing Stand = hz::masonry::stand(F, Place.rooms[static_cast<size_t>(F.room)]);
		const int32 Long = FMath::RoundToInt32(Stand.along * 10), Deep = FMath::RoundToInt32(Stand.deep * 10);
		const uint32 Sort = (static_cast<uint32>(Place.id) * 7 + static_cast<uint32>(I)) % Sorts;
		const FString Called = FString::Printf(TEXT("Piece%d_%d_%d_%u"), static_cast<int32>(F.kind), Long, Deep, Sort);
		const FTransform Where(FRotator(0, FMath::RadiansToDegrees(Stand.turn), 0), FVector(Stand.at.x, Stand.at.y, Stand.at.z) * 100.0, FVector(100.0));  // the shapes are in metres
		FHorizonPiece& Piece = Pieces.FindOrAdd(FName(*Called));
		if (!Piece.Body)
		{
			const hz::masonry::Work Made = hz::masonry::furnish(F.kind, Long / 10.f, Deep / 10.f, static_cast<uint32>(F.kind) * 31 + Sort * 7 + 5);
			if (Made.walls.faces.empty()) { continue; }
			Piece.Body = HorizonShapes::Sculpted(this, Made.walls);
			if (!Made.glow.faces.empty()) { Piece.Glow = HorizonShapes::Sculpted(this, Made.glow); }
		}
		auto Put = [&](UStaticMesh* Shape, const TCHAR* End, UMaterialInterface* Skin)
		{
			if (!Shape || !Skin) { return; }
			UInstancedStaticMeshComponent* C = Part(FName(*(Called + End)), Shape, FLinearColor::White, false);
			if (C->GetInstanceCount() == 0) { C->SetMaterial(0, Skin); C->SetCullDistances(6000, 7000); }
			C->AddInstance(Where);
		};
		Put(Piece.Body, TEXT("Body"), WareSkin);
		Put(Piece.Glow, TEXT("Glow"), LampLight);
	}
	for (const hz::figure::V3& At : hz::masonry::lampsOf(Place))
	{
		hz::masonry::hangLamp(Lamps, At);
		Flames.Add({ GetActorLocation() + FVector(At.x, At.y, At.z - 0.2) * 100.0, false, 1.1f, true });
	}
}

void AHorizonTownPreview::DyeTrees()
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const float Autumn = Sim->GetAutumn();
	if (FMath::Abs(Autumn - ShownAutumn) < 0.08f) { return; }
	ShownAutumn = Autumn;
	UInstancedStaticMeshComponent* Trees[] = { Parts.FindRef(TEXT("Broadleaves")), Parts.FindRef(TEXT("Firs")) };
	for (const FGrown& G : Grown)
	{
		const hz::Country::Colour Green = Sim->GetCountry()->leaves(G.Kind ? 3 : 0, G.X, G.Y, G.Luck, Autumn);
		const float Dye[] = { Green.r, Green.g, Green.b };
		if (Trees[G.Kind]) { Trees[G.Kind]->SetCustomData(G.Instance, MakeArrayView(Dye), false); }
	}
	for (UInstancedStaticMeshComponent* T : Trees) { if (T) { T->MarkRenderStateDirty(); } }
}

void AHorizonTownPreview::HangCloth(const FVector& Metres, double Yaw, float Width, float Height, const FLinearColor& Color, bool bLaundry)
{
	UHorizonCloth* Cloth = NewObject<UHorizonCloth>(this);
	Cloth->SetupAttachment(RootComponent);
	Cloth->SetRelativeLocationAndRotation(Metres * 100.0, FRotator(0, Yaw, 0));
	Cloth->bLaundry = bLaundry;
	Cloth->RegisterComponent();
	UMaterialInstanceDynamic* Dye = Mix(this, ClothPaint, Color, EFinish::Smooth);
	Exposed.Add(Dye);
	Cloth->Hang(Width * 100.f, Height * 100.f, Dye);
	Cloths.Add(Cloth);
}

void AHorizonTownPreview::UpdateWeather(float DeltaTime, const TArray<FVector>& People)
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const FVector Wind = Sim->GetWind();
	const float Wet = Sim->GetGroundWet(), White = Sim->GetSnowCover();
	if (FMath::Abs(Wet - ShownWet) > 0.01f || FMath::Abs(White - ShownSnow) > 0.01f)
	{
		ShownWet = Wet;
		ShownSnow = White;
		for (UMaterialInstanceDynamic* Coat : Exposed)
		{
			Coat->SetScalarParameterValue(TEXT("Wet"), Wet);
			Coat->SetScalarParameterValue(TEXT("Snow"), White);
		}
	}
	for (UMaterialInstanceDynamic* Coat : Swaying) { Coat->SetVectorParameterValue(TEXT("Wind"), FLinearColor(static_cast<float>(Wind.X), static_cast<float>(Wind.Y), 0.f)); }

	FVector Eye = GetActorLocation();
	TArray<FVector> Feet;
	if (const APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		FRotator Unused;
		Player->GetPlayerViewPoint(Eye, Unused);
		if (const APawn* Body = Player->GetPawn()) { Feet.Add(Body->GetActorLocation() - FVector(0, 0, 90)); }
	}
	for (const FVector& P : People) { if (FVector::DistSquared2D(P, Eye) < FMath::Square(4500.0)) { Feet.Add(P); } }
	const bool bTakenIn = Sim->GetWeather().Rain > 0.05f;  // nobody leaves washing out in the rain
	for (UHorizonCloth* Cloth : Cloths)
	{
		const bool bShown = !(Cloth->bLaundry && bTakenIn);
		if (Cloth->IsVisible() != bShown) { Cloth->SetVisibility(bShown); }
		if (bShown && FVector::DistSquared2D(Cloth->GetComponentLocation(), Eye) < FMath::Square(4000.0)) { Cloth->Blow(DeltaTime, Wind, Wet, Feet); }
	}
}

int32 AHorizonTownPreview::GetLitCount() const
{
	int32 Count = 0;
	for (const UPointLightComponent* Light : Lights) { Count += Light->IsVisible() ? 1 : 0; }
	return Count;
}

// A roof falls in once a fire has half ruined the building, and is back when it has been repaired.
void AHorizonTownPreview::UpdateRoofs()
{
	const hz::Town* Town = GetTown();
	const TObjectPtr<UInstancedStaticMeshComponent>* Roofs = Parts.Find(TEXT("Roofs"));
	if (!Town || !Roofs) { return; }
	for (FCrown& Crown : RoofCrowns)
	{
		if (Crown.Place >= static_cast<int32>(Town->places().size())) { continue; }
		const bool bFallen = Town->places()[static_cast<size_t>(Crown.Place)].damage >= 0.5f;
		if (bFallen == Crown.bFallen) { continue; }
		Crown.bFallen = bFallen;
		Crowns->SetMeshSectionVisible(Crown.Section, !bFallen);
	}
	for (FRoof& Half : RoofHalves)
	{
		if (Half.Place >= static_cast<int32>(Town->places().size())) { continue; }
		const bool bFallen = Town->places()[static_cast<size_t>(Half.Place)].damage >= 0.5f;
		if (bFallen == Half.bFallen) { continue; }
		Half.bFallen = bFallen;
		FTransform Shape = Half.Whole;
		if (bFallen) { Shape.SetScale3D(FVector(0.001)); }
		(*Roofs)->UpdateInstanceTransform(Half.Instance, Shape, false, true, true);
	}
}

// Hundreds of flames burn in a town, but only those nearest the player need to be real lights.
void AHorizonTownPreview::UpdateLights(float DeltaTime, float Hour)
{
	const bool bDark = Hour < 6.5f || Hour > 18.f;
	UntilRelight = FMath::Abs(Hour - LitHour) > 0.5f ? 0.f : UntilRelight - DeltaTime;
	LitHour = Hour;
	if (UntilRelight <= 0.f)
	{
		UntilRelight = 0.5f;
		if (WhatStands() != Stands)
		{
			const double Began = FPlatformTime::Seconds();
			Raze();
			Build();
			UE_LOG(LogTemp, Display, TEXT("Drew town %d again in %.0f ms"), TownIndex, (FPlatformTime::Seconds() - Began) * 1000.0);
		}
		else if (WhatRises() != Rises) { BuildWorks(); }
		UpdateRoofs();
		DyeTrees();
		// A lamp in every window, from dusk until dawn.
		if (LampLight) { LampLight->SetScalarParameterValue(TEXT("Strength"), 0.25f + 13.75f * FMath::Clamp(FMath::Max(Hour - 17.5f, 7.f - Hour) * 1.5f, 0.f, 1.f)); }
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
		// Lamps in the rooms of other houses matter less than those in the street.
		auto Far = [this, &Eye](int32 Which) { const double D = FVector::DistSquared(Flames[Which].Where, Eye); return Flames[Which].bHung && (D > 800.0 * 800.0 || FMath::Abs(Flames[Which].Where.Z - Eye.Z) > 220.0) ? D * 9 : D; };
		LitFlames.Sort([&Far](int32 A, int32 B) { return Far(A) < Far(B); });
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
		Lights[I]->SetIntensity((Flame.bLantern ? 700.f : 1300.f) * Flame.Strong * Flicker);
		const float Wide = 900.f * FMath::Sqrt(FMath::Max(1.f, Flame.Strong));
		if (Lights[I]->AttenuationRadius != Wide) { Lights[I]->SetAttenuationRadius(Wide); }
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
	Sim->GetResidentLocations(Ids, Where, TownIndex);
	UpdateWeather(DeltaTime, Where);
}
