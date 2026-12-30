#include "HorizonCountryside.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HorizonCountry.h"
#include "HorizonShapes.h"
#include "HorizonTownPreview.h"
#include "HorizonTownSubsystem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(HorizonCountryside)

namespace
{
// All in metres.
constexpr double Biggest = 1600.0, Margin = 3200.0;       // the largest squares of land, and how far land is drawn beyond the map
constexpr int32 Finest = 6, Steps = 32, SolidFrom = 5;    // squares of 50 m and less can be walked on
constexpr double GroveSize = 96.0, GroveReach = 900.0, GroveNear = 170.0, TreeEvery = 8.0;
constexpr double SwardSize = 12.0, SwardReach = 44.0;
constexpr double TownIn = 1100.0, TownOut = 1500.0, BeastReach = 700.0;

double Square(int32 Level) { return Biggest / static_cast<double>(1 << Level); }
float F(double V) { return static_cast<float>(V); }

// In the order of hz::Beast.
const HorizonShapes::FBeastPlan Plans[] = {
	{ 42, 26, 9, 14, 7, 4, 0, false, false, FLinearColor(0.2f, 0.13f, 0.07f) },      // hare
	{ 125, 105, 21, 66, 13, 42, 38, false, false, FLinearColor(0.22f, 0.1f, 0.045f) },  // deer
	{ 125, 85, 27, 38, 21, 2, 0, false, false, FLinearColor(0.05f, 0.04f, 0.03f) },     // boar
	{ 105, 78, 20, 42, 11, 22, 26, false, false, FLinearColor(0.3f, 0.27f, 0.22f) },   // goat
	{ 230, 170, 45, 88, 27, 14, 42, false, false, FLinearColor(0.07f, 0.04f, 0.025f) }, // aurochs
	{ 115, 80, 18, 48, 14, 14, 0, false, false, FLinearColor(0.12f, 0.12f, 0.12f) },    // wolf
	{ 190, 125, 41, 55, 24, 10, 0, false, false, FLinearColor(0.08f, 0.045f, 0.025f) }, // bear
	{ 0, 330, 75, 120, 34, 0, 0, true, false, FLinearColor(0.12f, 0.15f, 0.1f) },       // troll
	{ 260, 180, 44, 95, 26, 46, 0, false, true, FLinearColor(0.25f, 0.16f, 0.07f) },   // gryphon
	{ 0, 185, 26, 82, 14, 0, 0, true, false, FLinearColor(0.16f, 0.19f, 0.2f) },        // wight
	{ 900, 330, 95, 150, 60, 150, 90, false, true, FLinearColor(0.12f, 0.03f, 0.02f) }, // wyrm
};
static_assert(UE_ARRAY_COUNT(Plans) == hz::kBeasts);

void Draw(UInstancedStaticMeshComponent* To, const TArray<FTransform>& At)
{
	if (To->GetInstanceCount() != At.Num())
	{
		To->ClearInstances();
		if (At.Num() > 0) { To->AddInstances(At, false, true); }
	}
	else if (At.Num() > 0) { To->BatchUpdateInstancesTransforms(0, At, true, true, true); }
}
}

AHorizonCountryside::AHorizonCountryside()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeAsset(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneAsset(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> PaintAsset(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	Cube = CubeAsset.Object;
	Plane = PlaneAsset.Object;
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
	Bark = Coat(Paint, FLinearColor(0.1f, 0.065f, 0.035f), 0.8f, 0.06f);
	Leaves = Coat(Paint, FLinearColor(0.055f, 0.13f, 0.025f), 1.f, 0.06f);
	Needles = Coat(Paint, FLinearColor(0.022f, 0.07f, 0.03f), 1.f, 0.06f);
	Blades = { Coat(Paint, FLinearColor(0.09f, 0.2f, 0.045f), 0.6f, 13.f), Coat(Paint, FLinearColor(0.19f, 0.2f, 0.08f), 0.6f, 13.f) };
	Stone = Coat(Paint, FLinearColor(0.2f, 0.19f, 0.18f), 1.f);
	Timber = Coat(Paint, FLinearColor(0.23f, 0.13f, 0.06f), 0.8f);
	TreeShapes = { HorizonShapes::Tree(this, false, true), HorizonShapes::Tree(this, true, true), HorizonShapes::Tree(this, false, false), HorizonShapes::Tree(this, true, false) };
	GrassShape = HorizonShapes::Grass(this);
	BoulderShape = HorizonShapes::Boulder(this);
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
	const double Middle = Land.size / 2.0;
	Sea->AddInstance(FTransform(FQuat::Identity, FVector(Land.left + Middle, Land.top + Middle, Land.sea) * 100.0, FVector(Land.size + 30000.0, Land.size + 30000.0, 1.0)));

	UProceduralMeshComponent* Rivers = NewObject<UProceduralMeshComponent>(this, TEXT("Rivers"));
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
	UStaticMesh* Leg = HorizonShapes::Leg(this);
	for (const HorizonShapes::FBeastPlan& Plan : Plans)
	{
		UMaterialInstanceDynamic* Hide = Coat(Paint, Plan.Color, 0.f);
		FKind Kind;
		Kind.Bodies = Part(HorizonShapes::Beast(this, Plan), false);
		Kind.Legs = Part(Leg, false);
		for (UInstancedStaticMeshComponent* C : { Kind.Bodies.Get(), Kind.Legs.Get() })
		{
			C->SetMaterial(0, Hide);
			C->RegisterComponent();
			BeastParts.Add(C);
		}
		Kind.Hip = Plan.bUpright ? Plan.Legs + 10.f : FMath::Max(Plan.Legs, Plan.Tall - Plan.Thick * 1.1f);
		Kind.Track = Plan.Thick * (Plan.bUpright ? 0.45f : 0.5f);
		Kind.Stance = Plan.bUpright ? 0.f : Plan.Long * 0.34f;
		Kind.Scale = Plan.Thick / (Plan.bUpright ? 32.f : 28.f);
		Kind.bUpright = Plan.bUpright;
		Kinds.Add(Kind);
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
	if (Key.Level < Finest && FMath::Sqrt(Box.ComputeSquaredDistanceToPoint(Eye)) < 1.1 * Square(Key.Level))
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

void AHorizonCountryside::PlantGrove(const FIntPoint& Where, bool bNear, FGrove& Out)
{
	const hz::Country& Land = *GetWorld()->GetSubsystem<UHorizonTownSubsystem>()->GetCountry();
	TArray<FTransform> Trees[2], Rocks;
	const int32 Across = FMath::RoundToInt32(GroveSize / TreeEvery);
	for (int32 I = 0; I < Across * Across; ++I)
	{
		FRandomStream Dice(static_cast<int32>(HashCombine(HashCombine(::GetTypeHash(Where.X), ::GetTypeHash(Where.Y)), ::GetTypeHash(I))));
		Dice.FRand();
		const float X = F(Where.X * GroveSize + (I % Across + Dice.FRand()) * TreeEvery), Y = F(Where.Y * GroveSize + (I / Across + Dice.FRand()) * TreeEvery);
		const float Chance = Dice.FRand(), Yaw = Dice.FRandRange(0.f, 360.f), Big = Dice.FRandRange(0.65f, 1.35f), Kind = Dice.FRand(), Rocky = Dice.FRand();
		const hz::Land Soil = Land.land(X, Y);
		const bool bHigh = Soil == hz::Land::Hill || Soil == hz::Land::Mountain;
		if (Chance < Land.trees(X, Y))
		{
			const float Z = Land.height(X, Y);
			if (Z < Land.sea + 1.5f) { continue; }
			// Firs take over with height.
			const int32 Fir = Kind < FMath::GetMappedRangeValueClamped(FVector2f(20.f, 170.f), FVector2f(0.15f, 0.95f), Z - Land.sea) ? 1 : 0;
			Trees[Fir].Add(FTransform(FRotator(0, Yaw, 0), FVector(X, Y, Z) * 100.0, FVector(Big, Big, Big * (0.9f + 0.2f * Rocky))));
		}
		else if (Rocky < (bHigh ? 0.07f : 0.006f) && Land.toRoad(X, Y) > 3.f && Land.toSettlement(X, Y) > 6.f)
		{
			const float R = 0.6f + 5.f * FMath::Pow(Kind, 5.f);
			Rocks.Add(FTransform(FRotator(Big * 14, Yaw, 0), FVector(X, Y, Land.height(X, Y)) * 100.0, FVector(R, R, R * 0.9f)));
		}
	}
	Out.bNear = bNear;
	Out.Trees = Trees[0].Num() + Trees[1].Num();
	for (int32 K = 0; K < 2; ++K)
	{
		if (Trees[K].IsEmpty()) { continue; }
		UInstancedStaticMeshComponent* C = Part(TreeShapes[K + (bNear ? 0 : 2)], bNear);
		C->SetMaterial(0, Bark);
		C->SetMaterial(1, K == 0 ? Leaves : Needles);
		C->RegisterComponent();
		C->AddInstances(Trees[K], false);
		Out.Parts.Add(C);
	}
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
	TArray<FTransform> Tufts[2];
	FRandomStream Dice(static_cast<int32>(HashCombine(::GetTypeHash(Where.X), ::GetTypeHash(Where.Y))));
	for (int32 I = 0; I < 330; ++I)
	{
		const float X = F((Where.X + Dice.FRand()) * SwardSize), Y = F((Where.Y + Dice.FRand()) * SwardSize), Yaw = Dice.FRandRange(0.f, 360.f), Luck = Dice.FRand(), Tint = Dice.FRand();
		float Z = 0.f, Tall = Dice.FRandRange(0.6f, 1.3f);
		bool bDry = false;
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
			if (Land.toRoad(X, Y) < 0.6f + Luck || Land.toWater(X, Y) < 0.6f) { continue; }
			Z = Land.height(X, Y);
			const float Steep = FMath::Abs(Land.height(X + 1.f, Y) - Z) + FMath::Abs(Land.height(X, Y + 1.f) - Z);
			if (Z < Land.sea + 2.f || Steep > 1.1f) { continue; }
			switch (Land.land(X, Y))
			{
			case hz::Land::Forest: if (Luck > 0.35f) { continue; } Tall *= 0.8f; break;
			case hz::Land::Meadow: Tall *= 1.25f; bDry = Tint < 0.25f; break;
			case hz::Land::Hill: if (Luck > 0.7f) { continue; } bDry = Tint < 0.7f; break;
			case hz::Land::Mountain: if (Luck > 0.25f || Land.colour(X, Y, Z, 0.f).white > 0.3f) { continue; } bDry = true; break;
			default: bDry = Tint < 0.1f; break;
			}
		}
		Tufts[bDry ? 1 : 0].Add(FTransform(FRotator(0, Yaw, 0), FVector(X, Y, Z) * 100.0, FVector(1.f, 1.f, Tall)));
	}
	Out.Trees = Tufts[0].Num() + Tufts[1].Num();
	for (int32 K = 0; K < 2; ++K)
	{
		if (Tufts[K].IsEmpty()) { continue; }
		UInstancedStaticMeshComponent* C = Part(GrassShape, false);
		C->SetMaterial(0, Blades[K]);
		C->SetCastShadow(false);
		C->RegisterComponent();
		C->AddInstances(Tufts[K], false);
		Out.Parts.Add(C);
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
		[](const FGrove& Plot, double Away) { return Plot.bNear ? Away > GroveNear + 40.0 : Away < GroveNear; });
	Tend(Swards, SwardSize, SwardReach, 4,
		[&](const FIntPoint& P, double, FGrove& Plot) { SowSward(P, Plot); },
		[](const FGrove&, double) { return false; });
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
void AHorizonCountryside::UpdateBeasts(const FVector& Eye)
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::Country& Land = *Sim->GetCountry();
	const hz::Region& Region = *Sim->GetRegion();
	const double Time = GetWorld()->GetTimeSeconds(), Now = Sim->GetMinutes();
	TArray<FTransform> Bodies[hz::kBeasts], Legs[hz::kBeasts];
	Drawn = 0;
	for (const hz::Band& B : Region.wilds().bands)
	{
		const hz::Vec2 Middle = Land.place(Region.where(B, Now));
		if (B.count <= 0 || FVector2D::Distance(FVector2D(Middle.x, Middle.y), FVector2D(Eye) / 100.0) > BeastReach) { continue; }
		const int32 K = static_cast<int32>(B.kind);
		const FKind& Kind = Kinds[K];
		const double Room = 5.0 + 3.0 * FMath::Sqrt(double(B.count)) + (K == 0 ? 8.0 : 0.0);
		const bool bStill = B.act == hz::Roam::Rest || B.act == hz::Roam::Den;
		for (int32 I = 0; I < FMath::Min(B.count, 14); ++I)
		{
			const float Seed = B.id * 13.37f + I * 5.11f;
			auto Spot = [&](double T)
			{
				const float Slow = F(T * (bStill ? 0.0 : 0.035));
				FVector2D P(Middle.x + Room * 1.8 * FMath::PerlinNoise1D(Slow + Seed) + Room * FMath::Sin(Seed * 7.f), Middle.y + Room * 1.8 * FMath::PerlinNoise1D(Slow + Seed + 91.7f) + Room * FMath::Cos(Seed * 11.f));
				// Those that are eaten keep away from people.
				const FVector2D From = P - FVector2D(Eye) / 100.0;
				const double Near = From.Size();
				if (K <= 3 && Near < 30.0) { P += From.GetSafeNormal() * FMath::Square(30.0 - Near) / 30.0; }
				return P;
			};
			const FVector2D P = Spot(Time), Went = P - Spot(Time - 0.25);
			const float X = F(P.X), Y = F(P.Y);
			if (Land.toSettlement(X, Y) < 4.f || Land.toWater(X, Y) < 0.5f) { continue; }
			const float Z = Land.height(X, Y);
			if (Z < Land.sea + 0.3f) { continue; }
			const double Pace = Went.Size() / 0.25;
			const float Turn = Pace > 0.02 ? F(FMath::RadiansToDegrees(FMath::Atan2(Went.Y, Went.X))) : Seed * 100.f;
			const double Size = 0.85 + 0.3 * FMath::Frac(Seed * 3.3f);
			const FVector Feet = FVector(X, Y, Z) * 100.0;
			const FTransform Whole(FRotator(0, Turn, 0), Feet, FVector(Size));
			Bodies[K].Add(Whole);
			// Legs swing in time with the ground covered.
			const double Swing = FMath::Min(1.0, Pace / 0.8) * 24.0, Beat = Time * FMath::Clamp(Pace / FMath::Max(0.1, Kind.Hip / 100.0), 0.0, 4.0) * 2.5 + Seed;
			for (int32 L = 0; L < (Kind.bUpright ? 2 : 4); ++L)
			{
				const double Phase = Beat + (L == 0 || L == 3 ? 0.0 : UE_DOUBLE_PI);
				const FVector Hip(L < 2 ? Kind.Stance : -Kind.Stance, L % 2 ? Kind.Track : -Kind.Track, Kind.Hip);
				Legs[K].Add(FTransform(FRotator(Swing * FMath::Sin(Phase), 0, 0), Hip, FVector(Kind.Scale, Kind.Scale, Kind.Hip / 100.0)) * Whole);
			}
			++Drawn;
		}
	}
	for (int32 K = 0; K < hz::kBeasts; ++K)
	{
		Draw(Kinds[K].Bodies, Bodies[K]);
		Draw(Kinds[K].Legs, Legs[K]);
	}
}

void AHorizonCountryside::UpdateWeather()
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const FVector Wind = Sim->GetWind();
	TArray<UMaterialInstanceDynamic*> Growing = { Bark, Leaves, Needles, Blades[0], Blades[1] };
	for (UMaterialInstanceDynamic* M : Growing) { M->SetVectorParameterValue(TEXT("Wind"), FLinearColor(F(Wind.X), F(Wind.Y), 0.f)); }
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
	UpdateTowns(Eye);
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
	if (FVector::DistSquared2D(Eye, LastEye) > FMath::Square(15000.0)) { Settle(Eye); }  // carried off somewhere else
	else if (UntilLook <= 0.f)
	{
		UntilLook = 0.03f;
		LastEye = Eye;
		Look(Eye, false);
		UpdateTowns(Eye);
	}
	UpdateBeasts(Eye);
	UpdateWeather();
}

int32 AHorizonCountryside::GetTreeCount() const { int32 N = 0; for (const auto& G : Groves) { N += G.Value.Trees; } return N; }
int32 AHorizonCountryside::GetGrassCount() const { int32 N = 0; for (const auto& G : Swards) { N += G.Value.Trees; } return N; }
