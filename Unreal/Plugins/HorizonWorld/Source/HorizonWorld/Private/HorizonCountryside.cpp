#include "HorizonCountryside.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HorizonCountry.h"
#include "HorizonFray.h"
#include "HorizonShapes.h"
#include "HorizonTownPreview.h"
#include "HorizonTownSubsystem.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(HorizonCountryside)

namespace
{
// All in metres.
constexpr double Biggest = 1600.0, Margin = 3200.0;       // the largest squares of land, and how far land is drawn beyond the map
constexpr int32 Finest = 6, Steps = 32, SolidFrom = 5;    // squares of 50 m and less can be walked on
constexpr double GroveSize = 96.0, GroveReach = 1200.0, GroveNear = 110.0, TreeEvery = 8.0;
constexpr double SwardSize = 12.0, SwardReach = 52.0;
constexpr double SightReach = 1600.0, SightSolid = 450.0;
constexpr double TownIn = 1100.0, TownOut = 1500.0, BeastReach = 700.0;

double Square(int32 Level) { return Biggest / static_cast<double>(1 << Level); }
float F(double V) { return static_cast<float>(V); }

}

AHorizonCountryside::AHorizonCountryside()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeAsset(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderAsset(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneAsset(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> PaintAsset(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	Cube = CubeAsset.Object;
	Plane = PlaneAsset.Object;
	Cylinder = CylinderAsset.Object;
	Paint = PaintAsset.Object;
}

UMaterialInstanceDynamic* AHorizonCountryside::Coat(UMaterialInterface* Base, const FLinearColor& Color, float Grain, float Sway)
{
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this);
	M->SetVectorParameterValue(TEXT("Color"), Color);
	M->SetScalarParameterValue(TEXT("Grain"), Grain);
	M->SetScalarParameterValue(TEXT("Sway"), Sway);
	return M;
}

UInstancedStaticMeshComponent* AHorizonCountryside::Part(UStaticMesh* Mesh, bool bSolid)
{
	UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this);
	C->SetupAttachment(RootComponent);
	C->SetStaticMesh(Mesh);
	C->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
	return C;
}

void AHorizonCountryside::BeginPlay()
{
	Super::BeginPlay();
	UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	if (!Sim) { return; }
	if (!Sim->HasTown()) { Sim->CreateTown(UHorizonTownSubsystem::DefaultSeed); }
	UMaterialInterface* Land = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Horizon/M_Land.M_Land"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (UMaterialInterface* Found = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Horizon/M_Paint.M_Paint"), nullptr, LOAD_NoWarn | LOAD_Quiet)) { Paint = Found; }
	Ground = Coat(Land ? Land : Paint.Get(), FLinearColor(0.08f, 0.17f, 0.04f), 0.8f);
	Water = Coat(Paint, FLinearColor(0.02f, 0.05f, 0.06f), 0.f);
	Water->SetScalarParameterValue(TEXT("Rough"), 0.08f);
	Water->SetScalarParameterValue(TEXT("Ripple"), 0.05f);
	UMaterialInterface* Leafy = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Horizon/M_Leaf.M_Leaf"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Leafy) { Leafy = Paint; }
	Leaves = Coat(Leafy, FLinearColor::White, 0.f, 0.06f);
	Shrubs = Coat(Leafy, FLinearColor::White, 0.f, 1.5f);
	Blades = Coat(Leafy, FLinearColor::White, 0.f, 13.f);
	Ancient = Coat(Leafy, FLinearColor::White, 0.f, 0.003f);
	if (UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Horizon/M_Moon.M_Moon"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		Lit = UMaterialInstanceDynamic::Create(Glow, this);
		Lit->SetScalarParameterValue(TEXT("Flat"), 1.f);
		Shining = UMaterialInstanceDynamic::Create(Glow, this);
		Shining->SetScalarParameterValue(TEXT("Flat"), 1.f);
		for (int32 I = 0; I < hz::plants::Shapes; ++I) { GlowShapes.Add(HorizonShapes::Sculpted(this, [I] { hz::figure::Mesh M = hz::plants::glowgrass(I); for (hz::figure::V3& P : M.at) { P = P * 100.f; } return M; }())); }
	}
	Stone = Coat(Paint, FLinearColor(0.2f, 0.19f, 0.18f), 1.f);
	Timber = Coat(Paint, FLinearColor(0.23f, 0.13f, 0.06f), 0.8f);
	for (const bool bFar : { false, true })
	{
		for (int32 I = 0; I < hz::plants::Trees * hz::plants::Shapes; ++I) { TreeShapes.Add(HorizonShapes::Planted(this, hz::plants::tree(static_cast<hz::plants::Tree>(I / hz::plants::Shapes), I % hz::plants::Shapes, bFar), !bFar)); }
	}
	for (int32 I = 0; I < hz::plants::Herbs * hz::plants::Shapes; ++I) { HerbShapes.Add(HorizonShapes::Planted(this, hz::plants::herb(static_cast<hz::plants::Herb>(I / hz::plants::Shapes), I % hz::plants::Shapes))); }
	BoulderShape = HorizonShapes::Boulder(this);
	Lay = Sim->GetLay();
	BuildWater();
	BuildBridges();
	BuildBeasts();
	FVector Feet = GetActorLocation();
	FRotator Unused;
	Sim->GetStart(Feet, Unused);
	Settle(Feet);
}

void AHorizonCountryside::BuildWater()
{
	const hz::Country& Land = *GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->GetCountry();
	UInstancedStaticMeshComponent* Sea = Part(Plane, false);
	Sea->SetMaterial(0, Water);
	Sea->SetCastShadow(false);
	Sea->RegisterComponent();
	Laid.Add(Sea);
	const double Middle = Land.size / 2.0;
	UInstancedStaticMeshComponent* Pools = Part(Cylinder, false);
	Pools->SetMaterial(0, Water);
	Pools->SetCastShadow(false);
	Pools->RegisterComponent();
	Laid.Add(Pools);
	for (const hz::Country::Landmark& L : Land.landmarks)
	{
		if (L.pool > 0.f) { Pools->AddInstance(FTransform(FQuat::Identity, FVector(L.x, L.y, hz::Country::poolLevel(L) - 0.05) * 100.0, FVector(L.pool * 2, L.pool * 2, 0.1))); }
	}
	Sea->AddInstance(FTransform(FQuat::Identity, FVector(Land.left + Middle, Land.top + Middle, Land.sea) * 100.0, FVector(Land.size + 30000.0, Land.size + 30000.0, 1.0)));

	UProceduralMeshComponent* Rivers = NewObject<UProceduralMeshComponent>(this);
	Laid.Add(Rivers);
	Rivers->SetupAttachment(RootComponent);
	Rivers->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Rivers->SetCastShadow(false);
	Rivers->RegisterComponent();
	int32 Section = 0;
	for (const hz::Country::Line& Line : Land.rivers)
	{
		// In stretches, so that only those in view are drawn.
		for (size_t From = 0; From + 1 < Line.size(); From += 60)
		{
			TArray<FVector> At, Up;
			TArray<FVector2D> Marks;
			TArray<int32> Order;
			for (size_t I = From; I <= From + 60 && I < Line.size(); ++I)
			{
				const hz::Country::Point &P = Line[I], &A = Line[I > 0 ? I - 1 : 0], &B = Line[FMath::Min(I + 1, Line.size() - 1)];
				const FVector Along = FVector(B.x - A.x, B.y - A.y, 0).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
				const FVector Side = FVector(-Along.Y, Along.X, 0) * (P.half + 1.2);
				const int32 First = At.Num();
				for (int32 S = -1; S <= 1; S += 2)
				{
					At.Add((FVector(P.x, P.y, P.z - 0.02) + Side * S) * 100.0);
					Up.Add(FVector::UpVector);
					Marks.Add(FVector2D::ZeroVector);
				}
				// Side is to the right of the way along, and front faces are clockwise.
				if (First > 0) { Order.Append({ First - 2, First, First - 1, First - 1, First, First + 1 }); }
			}
			Rivers->CreateMeshSection(Section, At, Order, Up, Marks, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
			Rivers->SetMaterial(Section, Water);
			++Section;
		}
	}
}

void AHorizonCountryside::BuildBridges()
{
	const hz::Country& Land = *GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->GetCountry();
	UInstancedStaticMeshComponent* Planks = Part(Cube, true);
	Planks->SetMaterial(0, Timber);
	Planks->RegisterComponent();
	Laid.Add(Planks);
	for (const hz::Country::Bridge& B : Land.bridges)
	{
		const FTransform Whole(FRotator(0, FMath::RadiansToDegrees(B.turn), 0), FVector(B.x, B.y, B.z) * 100.0);
		auto Beam = [&](const FVector& Middle, const FVector& Size) { Planks->AddInstance(FTransform(FQuat::Identity, Middle * 100.0, Size) * Whole); };
		Beam(FVector(0, 0, -0.12), FVector(B.length, B.width, 0.3));
		for (int32 S = -1; S <= 1; S += 2)
		{
			const double Edge = S * (B.width / 2 - 0.1);
			Beam(FVector(0, Edge, 1.0), FVector(B.length, 0.12, 0.12));
			const int32 Posts = FMath::Max(2, FMath::RoundToInt32(B.length / 2.f));
			for (int32 I = 0; I <= Posts; ++I) { Beam(FVector((I / double(Posts) - 0.5) * (B.length - 0.2), Edge, 0.5), FVector(0.14, 0.14, 1.0)); }
			for (int32 E = -1; E <= 1; ++E) { Beam(FVector(E * B.length * 0.3, Edge, -1.5), FVector(0.3, 0.3, 2.8)); }
		}
	}
}

void AHorizonCountryside::BuildBeasts()
{
	UMaterialInterface* Skin = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Horizon/M_Folk.M_Folk"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Skin) { Skin = UMaterial::GetDefaultMaterial(MD_Surface); }
	for (int32 L = 0; L < hz::figure::Limbs; ++L)
	{
		Kinds[L].SetNum(hz::kBeasts);
		for (int32 K = 0; K < hz::kBeasts; ++K) { Kinds[L][K].Make(this, hz::figure::shape(K, static_cast<hz::figure::Limb>(L)), Skin); }
	}
}

FBox2D AHorizonCountryside::Bounds(const FPatchKey& Key) const
{
	const hz::Country& Land = *GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->GetCountry();
	const double Size = Square(Key.Level);
	const FVector2D Corner(Land.left - Margin + Key.X * Size, Land.top - Margin + Key.Y * Size);
	return FBox2D(Corner, Corner + FVector2D(Size, Size));
}

void AHorizonCountryside::Want(const FPatchKey& Key, const FVector2D& Eye, TSet<FPatchKey>& Out) const
{
	const FBox2D Box = Bounds(Key);
	if (Key.Level < Finest && FMath::Sqrt(Box.ComputeSquaredDistanceToPoint(Eye)) < 1.5 * Square(Key.Level))
	{
		for (int32 I = 0; I < 4; ++I) { Want({ Key.Level + 1, Key.X * 2 + I % 2, Key.Y * 2 + I / 2 }, Eye, Out); }
	}
	else { Out.Add(Key); }
}

UProceduralMeshComponent* AHorizonCountryside::BuildPatch(const FPatchKey& Key)
{
	const hz::Country& Land = *GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->GetCountry();
	const double Size = Square(Key.Level), Step = Size / Steps;
	const FVector2D Corner = Bounds(Key).Min;
	constexpr int32 Side = Steps + 1, Wide = Steps + 3;
	// One more all round, for the slopes at the edge.
	TArray<float> Heights;
	Heights.SetNumUninitialized(Wide * Wide);
	for (int32 Y = 0; Y < Wide; ++Y)
	{
		for (int32 X = 0; X < Wide; ++X) { Heights[Y * Wide + X] = Land.height(F(Corner.X + (X - 1) * Step), F(Corner.Y + (Y - 1) * Step)); }
	}
	TArray<FVector> At, Up;
	TArray<FVector2D> Marks;
	TArray<FColor> Colours;
	TArray<int32> Order;
	const FVector Middle(Corner.X + Size / 2, Corner.Y + Size / 2, Heights[(Wide / 2) * Wide + Wide / 2]);
	auto Shade = [](float V) { return static_cast<uint8>(FMath::RoundToInt32(255.f * FMath::Sqrt(FMath::Clamp(V, 0.f, 1.f)))); };
	auto Add = [&](int32 X, int32 Y, double Drop)
	{
		const int32 I = (Y + 1) * Wide + X + 1;
		const FVector Slope((Heights[I - 1] - Heights[I + 1]) / (2 * Step), (Heights[I - Wide] - Heights[I + Wide]) / (2 * Step), 1);
		const FVector Normal = Slope.GetSafeNormal();
		const double Ex = Corner.X + X * Step, Ny = Corner.Y + Y * Step;
		At.Add((FVector(Ex, Ny, Heights[I] - Drop) - Middle) * 100.0);
		Up.Add(Normal);
		Marks.Add(FVector2D::ZeroVector);
		const hz::Country::Colour C = Land.colour(F(Ex), F(Ny), Heights[I], F(1.0 - Normal.Z));
		Colours.Add(FColor(Shade(C.r), Shade(C.g), Shade(C.b), static_cast<uint8>(FMath::RoundToInt32(255.f * FMath::Clamp(C.white, 0.f, 1.f)))));
	};
	for (int32 Y = 0; Y < Side; ++Y) { for (int32 X = 0; X < Side; ++X) { Add(X, Y, 0); } }
	auto Quad = [&Order](int32 A, int32 B, int32 C, int32 D) { Order.Append({ A, C, B, B, C, D }); };  // clockwise from above
	// A settlement lays its own ground, and has cellars beneath it, so leave a hole there.
	auto InTown = [&](int32 X, int32 Y) { return Land.toSettlement(F(Corner.X + X * Step), F(Corner.Y + Y * Step)) < -4.f; };
	for (int32 Y = 0; Y < Steps; ++Y)
	{
		for (int32 X = 0; X < Steps; ++X)
		{
			const int32 I = Y * Side + X;
			if (InTown(X, Y) && InTown(X + 1, Y) && InTown(X, Y + 1) && InTown(X + 1, Y + 1)) { continue; }
			Quad(I, I + 1, I + Side, I + Side + 1);
		}
	}
	// Skirts hide the cracks where fine squares meet coarse ones.
	for (int32 Edge = 0; Edge < 4; ++Edge)
	{
		const int32 First = At.Num();
		for (int32 I = 0; I < Side; ++I) { Add(Edge < 2 ? I : Edge == 2 ? 0 : Steps, Edge < 2 ? (Edge == 0 ? 0 : Steps) : I, 0.3 + Step * 0.8); }
		for (int32 I = 0; I < Steps; ++I)
		{
			auto Rim = [&](int32 K) { return Edge == 0 ? K : Edge == 1 ? Steps * Side + K : Edge == 2 ? K * Side : K * Side + Steps; };
			if (Edge == 0 || Edge == 3) { Quad(First + I, First + I + 1, Rim(I), Rim(I + 1)); }
			else { Quad(Rim(I), Rim(I + 1), First + I, First + I + 1); }
		}
	}
	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this);
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetRelativeLocation(Middle * 100.0);
	const bool bSolid = Key.Level >= SolidFrom;
	Mesh->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
	Mesh->RegisterComponent();
	Mesh->CreateMeshSection(0, At, Order, Up, Marks, Colours, TArray<FProcMeshTangent>(), bSolid);
	Mesh->SetMaterial(0, Ground);
	return Mesh;
}

void AHorizonCountryside::Sow(FGrove& Out, UStaticMesh* Shape, UMaterialInterface* Dress, const TArray<FTransform>& Where, const TArray<FLinearColor>& Dyes, bool bSolid, bool bShadow)
{
	if (Where.IsEmpty()) { return; }
	UInstancedStaticMeshComponent* C = Part(Shape, bSolid);
	C->SetNumCustomDataFloats(3);
	C->SetMaterial(0, Dress);
	C->SetCastShadow(bShadow);
	if (!bShadow)  // grass and flowers are too fine to bounce light
	{
		C->SetAffectDynamicIndirectLighting(false);
		C->SetAffectDistanceFieldLighting(false);
	}
	C->RegisterComponent();
	C->AddInstances(Where, false);
	for (int32 I = 0; I < Dyes.Num(); ++I)
	{
		const float Dye[] = { Dyes[I].R, Dyes[I].G, Dyes[I].B };
		C->SetCustomData(I, MakeArrayView(Dye), I + 1 == Dyes.Num());
	}
	Out.Parts.Add(C);
}

void AHorizonCountryside::PlantGrove(const FIntPoint& Where, bool bNear, FGrove& Out)
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::Country& Land = *Sim->GetCountry();
	const float Autumn = Sim->GetAutumn();
	constexpr int32 Sorts = hz::plants::Trees * hz::plants::Shapes;
	TArray<FTransform> Trees[Sorts], Rocks, Tufts[hz::plants::Shapes];
	TArray<FLinearColor> Dyes[Sorts];
	Out.Trees = 0;
	const int32 Across = FMath::RoundToInt32(GroveSize / TreeEvery);
	for (int32 I = 0; I < Across * Across; ++I)
	{
		FRandomStream Dice(static_cast<int32>(HashCombine(HashCombine(::GetTypeHash(Where.X), ::GetTypeHash(Where.Y)), ::GetTypeHash(I))));
		Dice.FRand();
		const float X = F(Where.X * GroveSize + (I % Across + Dice.FRand()) * TreeEvery), Y = F(Where.Y * GroveSize + (I / Across + Dice.FRand()) * TreeEvery);
		const float Chance = Dice.FRand(), Yaw = Dice.FRandRange(0.f, 360.f), Big = Dice.FRandRange(0.65f, 1.5f), Which = Dice.FRand(), Rocky = Dice.FRand();
		const hz::Land Soil = Land.land(X, Y);
		const bool bHigh = Soil == hz::Land::Hill || Soil == hz::Land::Mountain;
		if (Chance < Land.trees(X, Y))
		{
			const float Z = Land.height(X, Y);
			if (Z < Land.sea + 1.5f) { continue; }
			const int32 Kind = Land.treeKind(X, Y, Z, Which), Sort = Kind * hz::plants::Shapes + I % hz::plants::Shapes;
			const hz::Country::Colour Green = Land.leaves(Kind, X, Y, Rocky, Autumn);
			Trees[Sort].Add(FTransform(FRotator(0, Yaw, 0), FVector(X, Y, Z) * 100.0, FVector(Big, Big, Big * (0.9f + 0.2f * Rocky))));
			Dyes[Sort].Add(FLinearColor(Green.r, Green.g, Green.b));
			++Out.Trees;
		}
		else if (Rocky < (bHigh ? 0.07f : 0.006f) && Land.toRoad(X, Y) > 3.f && Land.toSettlement(X, Y) > 6.f)
		{
			const float R = 0.6f + 5.f * FMath::Pow(Which, 5.f);
			Rocks.Add(FTransform(FRotator(Big * 14, Yaw, 0), FVector(X, Y, Land.height(X, Y)) * 100.0, FVector(R, R, R * 0.9f)));
		}
		if (Shining && Soil == hz::Land::Meadow)
		{
			const float Glow = Land.glow(X, Y);
			for (int32 K = 0; K < 5 && Glow > 0.f; ++K)
			{
				const float Gx = X + Dice.FRandRange(-4.f, 4.f), Gy = Y + Dice.FRandRange(-4.f, 4.f), Turn = Dice.FRandRange(0.f, 360.f), Large = Dice.FRandRange(0.7f, 1.3f);
				if (Dice.FRand() > Glow) { continue; }
				Tufts[K % hz::plants::Shapes].Add(FTransform(FRotator(0, Turn, 0), FVector(Gx, Gy, Land.height(Gx, Gy)) * 100.0, FVector(Large)));
			}
		}
	}
	Out.bNear = bNear;
	Out.Autumn = Autumn;
	for (int32 K = 0; K < hz::plants::Shapes; ++K) { if (Shining) { Sow(Out, GlowShapes[K], Shining, Tufts[K], {}, false, false); } }
	for (int32 K = 0; K < Sorts; ++K) { Sow(Out, TreeShapes[K + (bNear ? 0 : Sorts)], Leaves, Trees[K], Dyes[K], bNear, true); }
	if (!Rocks.IsEmpty())
	{
		UInstancedStaticMeshComponent* C = Part(BoulderShape, bNear);
		C->SetMaterial(0, Stone);
		C->RegisterComponent();
		C->AddInstances(Rocks, false);
		Out.Parts.Add(C);
	}
}

void AHorizonCountryside::SowSward(const FIntPoint& Where, FGrove& Out)
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::Country& Land = *Sim->GetCountry();
	FRandomStream Dice(static_cast<int32>(HashCombine(::GetTypeHash(Where.X), ::GetTypeHash(Where.Y))));
	Dice.FRand();
	using hz::plants::Herb;
	constexpr int32 Sorts = hz::plants::Herbs * hz::plants::Shapes;
	TArray<FTransform> Plants[Sorts];
	TArray<FLinearColor> Dyes[Sorts];
	Out.Trees = 0;
	const FLinearColor Petals[] = { FLinearColor(0.75f, 0.72f, 0.62f), FLinearColor(0.75f, 0.5f, 0.05f), FLinearColor(0.55f, 0.06f, 0.05f), FLinearColor(0.2f, 0.16f, 0.6f), FLinearColor(0.55f, 0.2f, 0.45f) };
	const FLinearColor Petal = Petals[Dice.RandHelper(UE_ARRAY_COUNT(Petals))];  // flowers of a kind grow together
	const bool bFlowers = Dice.FRand() < 0.6f;
	for (int32 I = 0; I < 420; ++I)
	{
		const float X = F((Where.X + Dice.FRand()) * SwardSize), Y = F((Where.Y + Dice.FRand()) * SwardSize), Yaw = Dice.FRandRange(0.f, 360.f), Luck = Dice.FRand(), Tint = Dice.FRand();
		float Z = 0.f, Tall = Dice.FRandRange(0.6f, 1.3f);
		Herb Kind = Herb::Grass;
		FLinearColor Dye(0.1f, 0.165f, 0.058f);
		if (Land.toSettlement(X, Y) < 0.f)
		{
			// Lawns and yards in town are short.
			bool bGreen = false;
			for (int32 T = 0; T < Sim->GetTownCount() && !bGreen; ++T)
			{
				const hz::Country::Settlement& S = Land.settlements[static_cast<size_t>(T)];
				if (X < S.x || Y < S.y || X >= S.x + S.w || Y >= S.y + S.h) { continue; }
				const hz::TownMap& Map = Sim->GetTown(T)->map();
				const hz::Tile Tile = Map.at(static_cast<int>((X - S.x) / hz::kTile), static_cast<int>((Y - S.y) / hz::kTile));
				bGreen = Tile == hz::Tile::Grass || Tile == hz::Tile::Pasture || Tile == hz::Tile::Tree;
				Z = S.level - hz::Country::Street;
			}
			if (!bGreen || Luck > 0.7f) { continue; }
			Tall *= 0.6f;
		}
		else
		{
			const float Shore = Land.toWater(X, Y);
			if (Land.toRoad(X, Y) < 0.6f + Luck || Shore < 0.2f) { continue; }
			Z = Land.height(X, Y);
			const float Steep = FMath::Abs(Land.height(X + 1.f, Y) - Z) + FMath::Abs(Land.height(X, Y + 1.f) - Z);
			if (Z < Land.sea + 2.f || Steep > 1.1f) { continue; }
			const hz::Country::Colour Soil = Land.colour(X, Y, Z, 0.f);
			if (Soil.white > 0.3f) { continue; }
			Dye = FLinearColor(Soil.r, Soil.g, Soil.b);
			const hz::Land Lie = Land.land(X, Y);
			if (Shore < 2.2f) { if (Luck > 0.3f) { continue; } Kind = Herb::Reed; Dye = FLinearColor(0.16f, 0.19f, 0.06f); }
			else if (Lie == hz::Land::Forest)
			{
				if (Luck < 0.09f) { Kind = Herb::Fern; Dye = FLinearColor(0.075f, 0.16f, 0.035f); }
				else if (Luck < 0.1f) { Kind = Herb::Bush; }
				else if (Luck > 0.5f) { continue; }
				Dye *= 1.25f;
				Tall *= 0.85f;
			}
			else if (Lie == hz::Land::Mountain && Luck > 0.45f) { continue; }
			else if (Lie == hz::Land::Hill && Luck > 0.85f) { continue; }
			else if (Luck < 0.004f) { Kind = Herb::Bush; Dye = FLinearColor(0.14f, 0.22f, 0.075f); }
			else if (bFlowers && Luck < (Lie == hz::Land::Meadow ? 0.1f : 0.04f)) { Kind = Herb::Flower; Dye = Tint < 0.8f ? Petal : Petals[0]; }
			else if (Lie == hz::Land::Meadow) { Tall *= 1.3f; }
		}
		const int32 Sort = static_cast<int32>(Kind) * hz::plants::Shapes + I % hz::plants::Shapes;
		Plants[Sort].Add(FTransform(FRotator(0, Yaw, 0), FVector(X, Y, Z) * 100.0, FVector(1.f, 1.f, Tall)));
		Dyes[Sort].Add(Dye * (0.9f + 0.2f * Tint));
		++Out.Trees;
	}
	for (int32 K = 0; K < Sorts; ++K)
	{
		const Herb Kind = static_cast<Herb>(K / hz::plants::Shapes);
		const bool bStiff = Kind == Herb::Bush || Kind == Herb::Reed;
		Sow(Out, HerbShapes[K], bStiff ? Shrubs : Blades, Plants[K], Dyes[K], false, Kind == Herb::Bush);
	}
}

void AHorizonCountryside::Fell(FGrove& Grove)
{
	for (const TWeakObjectPtr<UInstancedStaticMeshComponent>& C : Grove.Parts) { if (C.IsValid()) { C->DestroyComponent(); } }
	Grove.Parts.Reset();
}

void AHorizonCountryside::Look(const FVector& Eye, bool bAll)
{
	const FVector2D Here = FVector2D(Eye) / 100.0;
	const hz::Country& Land = *GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->GetCountry();

	TSet<FPatchKey> Wanted;
	const int32 Roots = FMath::CeilToInt32((Land.size + 2 * Margin) / Biggest);
	for (int32 I = 0; I < Roots * Roots; ++I) { Want({ 0, I % Roots, I / Roots }, Here, Wanted); }
	TArray<FPatchKey> Missing;
	for (const FPatchKey& Key : Wanted) { if (!Patches.Contains(Key)) { Missing.Add(Key); } }
	Missing.Sort([](const FPatchKey& A, const FPatchKey& B) { return A.Level > B.Level; });  // what the player stands on comes first
	const int32 Now = bAll ? Missing.Num() : FMath::Min(Missing.Num(), 3);
	for (int32 I = 0; I < Now; ++I)
	{
		UProceduralMeshComponent* Mesh = BuildPatch(Missing[I]);
		Mesh->SetVisibility(false);  // until every square of the new view is ready
		Patches.Add(Missing[I], Mesh);
	}
	if (Now == Missing.Num())
	{
		for (auto It = Patches.CreateIterator(); It; ++It)
		{
			UProceduralMeshComponent* Mesh = It.Value().Get();
			if (!Mesh) { It.RemoveCurrent(); }
			else if (!Wanted.Contains(It.Key())) { Mesh->DestroyComponent(); It.RemoveCurrent(); }
			else if (!Mesh->IsVisible()) { Mesh->SetVisibility(true); }
		}
	}

	// The same for woods and for grass: whatever is near and not there yet, nearest first.
	auto Tend = [&](TMap<FIntPoint, FGrove>& Plots, double Size, double Reach, int32 Most, auto&& Fill, auto&& Outdated)
	{
		auto Away = [&](const FIntPoint& P) { return FVector2D::Distance((FVector2D(P) + 0.5) * Size, Here); };
		for (auto It = Plots.CreateIterator(); It; ++It) { if (Away(It.Key()) > Reach + Size * 1.5) { Fell(It.Value()); It.RemoveCurrent(); } }
		TArray<FIntPoint> Empty;
		for (int32 Y = FMath::FloorToInt32((Here.Y - Reach) / Size); Y <= FMath::FloorToInt32((Here.Y + Reach) / Size); ++Y)
		{
			for (int32 X = FMath::FloorToInt32((Here.X - Reach) / Size); X <= FMath::FloorToInt32((Here.X + Reach) / Size); ++X)
			{
				const FIntPoint P(X, Y);
				const FGrove* Found = Plots.Find(P);
				if (Away(P) < Reach && (!Found || Outdated(*Found, Away(P)))) { Empty.Add(P); }
			}
		}
		Empty.Sort([&](const FIntPoint& A, const FIntPoint& B) { return Away(A) < Away(B); });
		for (int32 I = 0; I < Empty.Num() && (bAll || I < Most); ++I)
		{
			FGrove& Plot = Plots.FindOrAdd(Empty[I]);
			Fell(Plot);
			Fill(Empty[I], Away(Empty[I]), Plot);
		}
	};
	Tend(Groves, GroveSize, GroveReach, 3,
		[&](const FIntPoint& P, double Away, FGrove& Plot) { PlantGrove(P, Away < GroveNear, Plot); },
		[Autumn = GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->GetAutumn()](const FGrove& Plot, double Away) { return (Plot.bNear ? Away > GroveNear + 40.0 : Away < GroveNear) || FMath::Abs(Plot.Autumn - Autumn) > 0.12f; });
	Tend(Swards, SwardSize, SwardReach, 4,
		[&](const FIntPoint& P, double, FGrove& Plot) { SowSward(P, Plot); },
		[](const FGrove&, double) { return false; });
}

void AHorizonCountryside::BuildSight(int32 Index, bool bSolid)
{
	const hz::Country& Land = *GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->GetCountry();
	const hz::Country::Landmark& L = Land.landmarks[static_cast<size_t>(Index)];
	const hz::plants::Sight Kind = static_cast<hz::plants::Sight>(L.kind);
	TSharedPtr<hz::plants::Plant>& Shape = SightShapes.FindOrAdd(hz::plants::sightShape(Kind, L.look, L.ruined));
	if (!Shape) { Shape = MakeShared<hz::plants::Plant>(hz::plants::sight(Kind, L.look, L.ruined)); }
	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this);
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetRelativeLocationAndRotation(FVector(L.x, L.y, L.z) * 100.0, FRotator(0, FMath::RadiansToDegrees(L.turn), 0));
	Mesh->SetRelativeScale3D(FVector(L.size));
	Mesh->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
	Mesh->RegisterComponent();
	const hz::Country::Colour Green = Land.leaves(0, L.x, L.y, 0.5f, GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->GetAutumn());
	if (!Shape->wood.faces.empty()) { HorizonShapes::Lay(Mesh, Shape->wood, Ancient, bSolid); }
	if (!Shape->leaf.faces.empty()) { HorizonShapes::Lay(Mesh, Shape->leaf, Ancient, false, FLinearColor(Green.r, Green.g, Green.b)); }
	if (!Shape->glow.faces.empty()) { HorizonShapes::Lay(Mesh, Shape->glow, Lit ? Lit : Ancient, false); }
	UPointLightComponent* Lamp = nullptr;
	if (bSolid && !Shape->glow.at.empty())
	{
		FVector Middle = FVector::ZeroVector;
		for (const hz::figure::V3& P : Shape->glow.at) { Middle += FVector(P.x, P.y, P.z) * 100.0 / static_cast<double>(Shape->glow.at.size()); }
		Lamp = NewObject<UPointLightComponent>(this);
		Lamp->SetupAttachment(Mesh);
		Lamp->SetRelativeLocation(Middle);
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->SetLightColor(FLinearColor(1.f, 0.66f, 0.32f));
		Lamp->SetIntensityUnits(ELightUnits::Lumens);
		Lamp->SetAttenuationRadius(9000.f);
		Lamp->SetCastShadows(false);
		Lamp->SetVisibility(false);
		Lamp->RegisterComponent();
	}
	Sights.Add(Index, { Mesh, bSolid, Lamp });
}

// Landmarks are drawn from far beyond the last trees. Only near ones can be touched.
void AHorizonCountryside::UpdateSights(const FVector& Eye, bool bAll)
{
	const hz::Country& Land = *GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->GetCountry();
	int32 Made = 0;
	for (int32 I = 0; I < static_cast<int32>(Land.landmarks.size()); ++I)
	{
		const hz::Country::Landmark& L = Land.landmarks[static_cast<size_t>(I)];
		const double Away = FVector2D::Distance(FVector2D(L.x, L.y), FVector2D(Eye) / 100.0);
		const FSight* Old = Sights.Find(I);
		const bool bWanted = Away < FMath::Max(SightReach, static_cast<double>(L.reach)) + (Old ? 300.0 : 0.0), bSolid = Away < SightSolid + (Old && Old->bSolid ? 100.0 : 0.0);
		if (Old && bWanted && Old->bSolid == bSolid) { continue; }
		if (!Old && !bWanted) { continue; }
		if (bWanted && !bAll && ++Made > 1) { continue; }  // one at a time while playing
		if (Old)
		{
			if (UPointLightComponent* Lamp = Old->Lamp.Get()) { Lamp->DestroyComponent(); }
			if (UProceduralMeshComponent* Gone = Old->Mesh.Get()) { Gone->DestroyComponent(); }
			Sights.Remove(I);
		}
		if (bWanted) { BuildSight(I, bSolid); }
	}
}

void AHorizonCountryside::UpdateTowns(const FVector& Eye)
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::Country& Land = *Sim->GetCountry();
	for (int32 I = 0; I < Sim->GetTownCount(); ++I)
	{
		if (I == Sim->GetHomeIndex()) { continue; }  // the game puts that one up itself, and it stays
		const hz::Country::Settlement& S = Land.settlements[static_cast<size_t>(I)];
		const double Away = FVector2D::Distance(FVector2D(S.x + S.w / 2, S.y + S.h / 2) * 100.0, FVector2D(Eye)) / 100.0 - S.inner;
		if (Away > TownOut && Towns.Contains(I))
		{
			if (AHorizonTownPreview* Old = Towns[I]) { Old->Destroy(); }
			Towns.Remove(I);
		}
		else if (Away < TownIn && !Towns.Contains(I))
		{
			AHorizonTownPreview* Town = GetWorld()->SpawnActorDeferred<AHorizonTownPreview>(AHorizonTownPreview::StaticClass(), FTransform::Identity, this);
			if (!Town) { continue; }
			Town->TownIndex = I;
			Town->FinishSpawning(FTransform::Identity);
			Towns.Add(I, Town);
		}
	}
}

// The simulation says where each band is. Its members wander about there on their own.
void AHorizonCountryside::UpdateBeasts(const FVector& Eye, float DeltaTime)
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::Country& Land = *Sim->GetCountry();
	const hz::Region& Region = *Sim->GetRegion();
	const double Time = GetWorld()->GetTimeSeconds(), Now = Sim->GetMinutes();
	Drawn = 0;
	for (const hz::Band& B : Region.wilds().bands)
	{
		const hz::Vec2 Middle = Land.place(Region.where(B, Now));
		if (const double* Until = Lent.Find(B.id)) { if (Time < *Until) { continue; } Lent.Remove(B.id); }
		if (B.count <= 0 || FVector2D::Distance(FVector2D(Middle.x, Middle.y), FVector2D(Eye) / 100.0) > BeastReach) { continue; }
		const int32 K = static_cast<int32>(B.kind);
		const hz::figure::Frame& Build = hz::figure::frame(K);
		const FLinearColor Coat(Build.colour.x, Build.colour.y, Build.colour.z);
		const double Room = K == hz::figure::kSerpent ? 2.5 : 5.0 + 3.0 * FMath::Sqrt(double(B.count)) + (K == 0 ? 8.0 : 0.0);
		const bool bStill = B.act == hz::Roam::Rest || B.act == hz::Roam::Den;
		for (int32 I = 0; I < FMath::Min(B.count, 14); ++I)
		{
			const float Seed = B.id * 13.37f + I * 5.11f;
			auto Spot = [&](double T)
			{
				const float Slow = F(T * (bStill ? 0.0 : 0.035));
				FVector2D P(Middle.x + Room * 1.8 * FMath::PerlinNoise1D(Slow + Seed) + Room * FMath::Sin(Seed * 7.f), Middle.y + Room * 1.8 * FMath::PerlinNoise1D(Slow + Seed + 91.7f) + Room * FMath::Cos(Seed * 11.f));
				// Those that are eaten keep away from people. A boar does not, as it has other ideas.
				const FVector2D From = P - FVector2D(Eye) / 100.0;
				const double Near = From.Size();
				if (K <= 3 && K != static_cast<int32>(hz::Beast::Boar) && Near < 30.0) { P += From.GetSafeNormal() * FMath::Square(30.0 - Near) / 30.0; }
				return P;
			};
			const FVector2D P = Spot(Time);
			const float X = F(P.X), Y = F(P.Y);
			const bool bSwims = K == hz::figure::kSerpent;
			if (Land.toSettlement(X, Y) < 4.f || (Land.toWater(X, Y) < 0.5f) != bSwims) { continue; }
			// A serpent lies low in the water, and rises and sinks.
			const float Bed = Land.height(X, Y), Z = bSwims ? Land.waterAt(X, Y) - 0.45f + 0.3f * FMath::PerlinNoise1D(F(Time) * 0.12f + Seed) : Bed;
			if (bSwims ? Z < Bed + 0.1f : Z < Land.sea + 0.3f) { continue; }
			FBeast& Self = Beasts.FindOrAdd((static_cast<int64>(B.id) << 8) | I);
			Self.Seen = GFrameCounter;
			const FVector2D Went = Self.bNew ? FVector2D::ZeroVector : P - Self.At;
			const float Size = 0.88f + 0.24f * FMath::Frac(Seed * 3.3f), Far = F(Went.Size()) * 100.f / Size, Speed = DeltaTime > 0.f && Far < 500.f ? Far / DeltaTime : 0.f;
			// A walk takes about one full step a second. Faster than two and a half times that, they run.
			const float Stroll = hz::figure::strideOf(K, 1.f) * 0.9f;
			const float Pace = Speed < Stroll * 1.5f ? FMath::Min(1.f, Speed / (Stroll * 0.6f)) : 1.f + FMath::Clamp((Speed / Stroll - 1.5f) / 1.5f, 0.f, 1.f);
			const bool bEats = Pace < 0.6f && (B.act == hz::Roam::Graze || K <= 4) && FMath::PerlinNoise1D(F(Time) * 0.05f + Seed * 3.f) > -0.15f && FVector2D::Distance(P, FVector2D(Eye) / 100.0) > 14.0;
			const float Quick = Self.bNew ? 1.f : 1.f - FMath::Exp(-DeltaTime * 3.f);
			if (Self.bNew) { Self.Yaw = FRotator::NormalizeAxis(Seed * 100.f); }
			else if (Went.SizeSquared() > 1e-6) { Self.Yaw = FRotator::NormalizeAxis(Self.Yaw + FRotator::NormalizeAxis(F(FMath::RadiansToDegrees(FMath::Atan2(Went.Y, Went.X))) - Self.Yaw) * Quick); }
			Self.Pace += (Pace - Self.Pace) * Quick;
			Self.Graze += ((bEats && !bStill ? 1.f : 0.f) - Self.Graze) * Quick;
			Self.Rest += ((bStill ? 1.f : 0.f) - Self.Rest) * Quick;
			if (Far < 500.f) { Self.Stride = FMath::Frac(Self.Stride + Far / FMath::Max(1.f, hz::figure::strideOf(K, Self.Pace))); }
			Self.At = P;
			Self.Z = Z;
			Self.Kind = K;
			Self.bNew = false;

			using hz::figure::Limb;
			const hz::figure::BeastBody Body = hz::figure::assemble(K, Self.Stride, Self.Pace, Self.Graze, Self.Rest, F(Time), Seed);
			const FTransform Whole(FRotator(0, Self.Yaw, 0), FVector(X, Y, Z) * 100.0, FVector(Size));
			auto Put = [&](Limb Which, const hz::figure::Joint& J) { Kinds[static_cast<int32>(Which)][K].Add(FHorizonCrowd::Place(J, Whole), Coat); };
			Put(Limb::Trunk, Body.trunk);
			Put(Limb::Head, Body.head);
			if (!Build.upright) { Put(Limb::Tail, Body.tail); }
			for (int32 L = 0; L < 4; ++L)
			{
				Put(L < 2 ? Limb::Fore : Limb::Hind, Body.leg[L]);
				Put(L < 2 ? Limb::ForeShin : Limb::HindShin, Body.shin[L]);
			}
			if (Build.wings) { Put(Limb::Wing, Body.wing[0]); Put(Limb::Wing, Body.wing[1]); }
			++Drawn;
		}
	}
	for (TArray<FHorizonCrowd>& Limb : Kinds) { for (FHorizonCrowd& Part : Limb) { Part.Flush(); } }
	for (auto It = Beasts.CreateIterator(); It; ++It) { if (It.Value().Seen != GFrameCounter) { It.RemoveCurrent(); } }
}

TArray<FHorizonSeen> AHorizonCountryside::Lend(int32 Band)
{
	TArray<FHorizonSeen> Out;
	for (const TPair<int64, FBeast>& B : Beasts)
	{
		if (static_cast<int32>(B.Key >> 8) == Band) { Out.Add({ static_cast<int32>(B.Key & 255), FVector(B.Value.At.X, B.Value.At.Y, B.Value.Z) * 100.0, B.Value.Yaw }); }
	}
	Lent.Add(Band, TNumericLimits<double>::Max());
	return Out;
}

void AHorizonCountryside::GiveBack(int32 Band, float After) { Lent.Add(Band, GetWorld()->GetTimeSeconds() + After); }

bool AHorizonCountryside::FindBeast(const FVector& From, const FVector& Direction, float Range, int32& OutBand, int32& OutWhich, FVector& OutAt) const
{
	double Least = TNumericLimits<double>::Max();
	for (const TPair<int64, FBeast>& B : Beasts)
	{
		const hz::fray::Temper& How = hz::fray::temper(B.Value.Kind);
		const FVector Middle = FVector(B.Value.At.X, B.Value.At.Y, B.Value.Z + How.tall) * 100.0, To = Middle - From;
		const double Far = To.Size(), Along = To | Direction, Off = FVector::Dist(From + Direction * Along, Middle);
		if (Along <= 0.0 || Far > Range || Off > How.bulk * 100.0 + 30.0 + Far * 0.014) { continue; }
		if (const double Worth = Off + Far * 0.02; Worth < Least)
		{
			Least = Worth;
			OutBand = static_cast<int32>(B.Key >> 8);
			OutWhich = static_cast<int32>(B.Key & 255);
			OutAt = Middle;
		}
	}
	return Least < TNumericLimits<double>::Max();
}

int32 AHorizonCountryside::FindRoused(const FVector& Feet) const
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const float Hour = Sim->GetHour();
	for (const TPair<int64, FBeast>& B : Beasts)
	{
		const hz::Beast Kind = static_cast<hz::Beast>(B.Value.Kind);
		// The dead lie still by day, and a serpent cannot leave its lake.
		if (!hz::dangerous(Kind) || (Kind == hz::Beast::Wight && Hour > 5.f && Hour < 21.f)) { continue; }
		const double Close = Kind == hz::Beast::Boar ? 8.0 : Kind == hz::Beast::Serpent ? 9.0 : hz::monstrous(Kind) ? 20.0 : 14.0;
		if (FMath::Abs(Feet.Z / 100.0 - B.Value.Z) < 10.0 && FVector2D::DistSquared(B.Value.At, FVector2D(Feet) / 100.0) < Close * Close) { return static_cast<int32>(B.Key >> 8); }
	}
	return -1;
}

void AHorizonCountryside::UpdateWeather()
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const FVector Wind = Sim->GetWind();
	TArray<UMaterialInstanceDynamic*> Growing = { Leaves, Shrubs, Blades, Ancient };
	for (UMaterialInstanceDynamic* M : Growing) { M->SetVectorParameterValue(TEXT("Wind"), FLinearColor(F(Wind.X), F(Wind.Y), 0.f)); }
	// It is lit at dusk and goes out at dawn, and nobody has ever been seen to do either.
	const float Hour = Sim->GetHour(), Dark = FMath::Clamp(FMath::Max(Hour - 18.f, 6.5f - Hour) * 2.f, 0.f, 1.f);
	// Until the night it doesn't come on.
	const hz::Region* Region = Sim->GetRegion();
	const bool bOut = Region && !Region->vigil().lit();
	const float Breath = bOut ? Sim->GetBreath() : 0.f, Burning = bOut ? Breath * 1.6f : Dark;
	if (Lit) { Lit->SetScalarParameterValue(TEXT("Strength"), bOut ? 90.f * Breath : 3.f + 57.f * Dark); }
	if (Shining) { Shining->SetScalarParameterValue(TEXT("Strength"), 2.5f + 4.f * Dark * (1.f - 0.75f * FMath::Min(1.f, FMath::Abs(Sim->GetMana())))); }
	for (const TPair<int32, FSight>& S : Sights)
	{
		if (UPointLightComponent* Lamp = S.Value.Lamp.Get()) { Lamp->SetVisibility(Burning > 0.f); Lamp->SetIntensity(90000.f * Burning); }
	}
	const float Wet = Sim->GetGroundWet(), White = Sim->GetSnowCover();
	if (FMath::Abs(Wet - ShownWet) < 0.01f && FMath::Abs(White - ShownSnow) < 0.01f) { return; }
	ShownWet = Wet;
	ShownSnow = White;
	Growing.Append({ Ground, Stone, Timber });
	for (UMaterialInstanceDynamic* M : Growing)
	{
		M->SetScalarParameterValue(TEXT("Wet"), Wet);
		M->SetScalarParameterValue(TEXT("Snow"), White);
	}
}

void AHorizonCountryside::Settle(const FVector& Eye)
{
	LastEye = Eye;
	UntilLook = 0.2f;
	Look(Eye, true);
	UpdateSights(Eye, true);
	UpdateTowns(Eye);
}

void AHorizonCountryside::Anew(const FVector& Eye)
{
	const double Began = FPlatformTime::Seconds();
	for (const TPair<FPatchKey, TWeakObjectPtr<UProceduralMeshComponent>>& P : Patches) { if (UProceduralMeshComponent* Mesh = P.Value.Get()) { Mesh->DestroyComponent(); } }
	Patches.Reset();
	for (TMap<FIntPoint, FGrove>* Plots : { &Groves, &Swards })
	{
		for (TPair<FIntPoint, FGrove>& P : *Plots) { Fell(P.Value); }
		Plots->Reset();
	}
	for (const TPair<int32, FSight>& S : Sights)
	{
		if (UPointLightComponent* Lamp = S.Value.Lamp.Get()) { Lamp->DestroyComponent(); }
		if (UProceduralMeshComponent* Mesh = S.Value.Mesh.Get()) { Mesh->DestroyComponent(); }
	}
	Sights.Reset();
	for (const TPair<int32, TObjectPtr<AHorizonTownPreview>>& T : Towns) { if (T.Value) { T.Value->Destroy(); } }
	Towns.Reset();
	for (UPrimitiveComponent* C : Laid) { if (C) { C->DestroyComponent(); } }
	Laid.Reset();
	BuildWater();
	BuildBridges();
	Settle(Eye);
	UE_LOG(LogTemp, Display, TEXT("Drew the country again in %.0f ms"), (FPlatformTime::Seconds() - Began) * 1000.0);
}

void AHorizonCountryside::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	if (!Sim || !Sim->HasTown() || !Ground) { return; }
	FVector Eye = LastEye;
	if (const APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		FRotator Unused;
		Player->GetPlayerViewPoint(Eye, Unused);
	}
	UntilLook -= DeltaTime;
	if (Lay != Sim->GetLay())
	{
		Lay = Sim->GetLay();
		Anew(Eye);
	}
	else if (FVector::DistSquared2D(Eye, LastEye) > FMath::Square(15000.0)) { Settle(Eye); }  // carried off somewhere else
	else if (UntilLook <= 0.f)
	{
		UntilLook = 0.03f;
		LastEye = Eye;
		Look(Eye, false);
		UpdateSights(Eye, false);
		UpdateTowns(Eye);
	}
	UpdateBeasts(Eye, DeltaTime);
	UpdateWeather();
}

int32 AHorizonCountryside::GetTreeCount() const { int32 N = 0; for (const auto& G : Groves) { N += G.Value.Trees; } return N; }
int32 AHorizonCountryside::GetGrassCount() const { int32 N = 0; for (const auto& G : Swards) { N += G.Value.Trees; } return N; }
