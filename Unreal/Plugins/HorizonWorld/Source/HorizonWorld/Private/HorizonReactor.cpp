#include "HorizonReactor.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HorizonFire.h"
#include "HorizonShapes.h"
#include "HorizonSound.h"
#include "HorizonTownPreview.h"
#include "HorizonTownSubsystem.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "horizon/region.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(HorizonReactor)

using hz::noise::Hit;
using hz::react::Stuff;
using hz::react::Ware;
using hz::react::WareInfo;

namespace
{
constexpr double Near = 2600.0;
constexpr float StepTime = 0.1f;

hz::react::V3 Metres(const FVector& V) { return { static_cast<float>(V.X / 100.0), static_cast<float>(V.Y / 100.0), static_cast<float>(V.Z / 100.0) }; }
FVector Centimetres(const hz::react::V3& V) { return FVector(V.x, V.y, V.z) * 100.0; }
}

AHorizonReact::AHorizonReact()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AHorizonReact::Prepare()
{
	UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Horizon/M_Paint.M_Paint"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UMaterialInterface* Skin = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Horizon/M_Leaf.M_Leaf"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Paint) { Paint = UMaterial::GetDefaultMaterial(MD_Surface); }
	if (!Skin) { Skin = Paint; }
	for (int32 I = 0; I < 3; ++I)
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Paint, this);
		M->SetVectorParameterValue(TEXT("Color"), I == 0 ? FLinearColor(0.03f, 0.036f, 0.036f) : I == 1 ? FLinearColor(0.055f, 0.036f, 0.01f) : FLinearColor(0.38f, 0.47f, 0.53f));
		M->SetScalarParameterValue(TEXT("Grain"), 0.f);
		M->SetScalarParameterValue(TEXT("Rough"), I == 2 ? 0.2f : 0.06f);
		M->SetScalarParameterValue(TEXT("Ripple"), I == 0 ? 0.01f : 0.f);
		Wets.Add(M);
	}
	for (int32 I = 0; I < 3; ++I) { Shapes.Add(HorizonShapes::Sculpted(this, hz::react::puddle(I))); }
	auto Bits = [&](bool bGlass)
	{
		UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this);
		C->SetupAttachment(RootComponent);
		C->SetStaticMesh(HorizonShapes::Sculpted(this, hz::react::shard(bGlass ? 1 : 2, bGlass)));
		C->SetMaterial(0, Skin);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->RegisterComponent();
		return C;
	};
	Clay = Bits(false);
	Glass = Bits(true);
}

AHorizonReact::FThing* AHorizonReact::Get(const AActor* Thing)
{
	if (!Thing) { return nullptr; }
	for (TPair<int32, FThing>& Each : Things) { if (Each.Value.Actor.Get() == Thing) { return &Each.Value; } }
	return nullptr;
}

AActor* AHorizonReact::Find(Ware Kind) const
{
	for (const TPair<int32, FThing>& Each : Things) { if (Each.Value.Ware == Kind && Each.Value.Actor.IsValid()) { return Each.Value.Actor.Get(); } }
	return nullptr;
}

float AHorizonReact::GetBlaze(const FVector& At, float Reach) const { return Scene.blaze(Metres(At), Reach / 100.f); }
bool AHorizonReact::IsBurning(const AActor* Thing) const { const FThing* T = Get(Thing); return T && T->Body.burning; }

int32 AHorizonReact::GetBurningCount() const
{
	int32 Count = 0;
	for (const TPair<int32, FThing>& Each : Things) { Count += Each.Value.Body.burning ? 1 : 0; }
	for (const hz::react::Pool& P : Scene.pools) { Count += P.burning ? 1 : 0; }
	return Count;
}

void AHorizonReact::Ring(Hit Which, const FVector& At, float Volume) { if (Sound.IsValid()) { Sound->Play(Which, At, Volume, 3500.f); } }

FVector AHorizonReact::Under(const FVector& At) const
{
	FHitResult Floor;
	FCollisionObjectQueryParams Still(ECC_WorldStatic);
	if (GetWorld()->LineTraceSingleByObjectType(Floor, At + FVector(0, 0, 20), At - FVector(0, 0, 600), Still)) { return Floor.ImpactPoint; }
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	return FVector(At.X, At.Y, Sim ? FMath::Max(Sim->GetLandHeight(At), static_cast<float>(At.Z) - 300.f) : At.Z);
}

bool AHorizonReact::IsRoofed(const FVector& At) const
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	if (Sim && Sim->IsInside()) { return true; }
	FHitResult Roof;
	FCollisionObjectQueryParams Still(ECC_WorldStatic);
	return GetWorld()->LineTraceSingleByObjectType(Roof, At + FVector(0, 0, 60), At + FVector(0, 0, 1800), Still);
}

// Only what is close to the player is minded. Anything that burns is minded until it is out.
void AHorizonReact::Gather(const FVector& Eye)
{
	const FName Tag(TEXT("Ware"));
	for (TActorIterator<AHorizonTownPreview> Town(GetWorld()); Town; ++Town)
	{
		for (AActor* Prop : Town->GetProps())
		{
			if (!IsValid(Prop) || FVector::DistSquared(Prop->GetActorLocation(), Eye) > Near * Near) { continue; }
			const int32 Id = static_cast<int32>(Prop->GetUniqueID());
			if (const FThing* Old = Things.Find(Id); Old && Old->Actor.Get() == Prop) { continue; }
			FThing New;
			New.Actor = Prop;
			for (const FName& Each : Prop->Tags) { if (Each.GetComparisonIndex() == Tag.GetComparisonIndex() && Each.GetNumber() > 0) { New.Ware = static_cast<Ware>(Each.GetNumber() - 1); } }
			const WareInfo& Info = hz::react::ware(New.Ware);
			New.First = Prop->GetActorLocation();
			New.Body.id = Id;
			New.Body.size = Info.radius * 2;
			New.Body.mass = Info.kilograms;
			New.Body.stuff = Info.stuff;
			if (New.Ware == Ware::Torch) { New.Body.oil = 1.f; New.Body.lasts = 16.f; New.Body.size = 0.2f; }
			if (New.Ware == Ware::Pail) { New.Litres = Info.litres; }
			if (const UStaticMeshComponent* Shape = Cast<UStaticMeshComponent>(Prop->GetRootComponent()))
			{
				if (UMaterialInstanceDynamic* Coat = Cast<UMaterialInstanceDynamic>(Shape->GetMaterial(0))) { New.Coat = Coat; New.Colour = Coat->K2_GetVectorParameterValue(TEXT("Color")); }
			}
			if (New.Ware == Ware::Pail)
			{
				UStaticMeshComponent* Water = NewObject<UStaticMeshComponent>(Prop, TEXT("Water"));
				Water->SetupAttachment(Prop->GetRootComponent());
				Water->SetUsingAbsoluteScale(true);
				Water->SetRelativeLocation(FVector(0, 0, 18));
				Water->SetWorldScale3D(FVector(0.28, 0.28, 0.3));
				Water->SetStaticMesh(Shapes[0]);
				Water->SetMaterial(0, Wets[0]);
				Water->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Water->RegisterComponent();
				New.Water = Water;
			}
			Things.Add(Id, New);
		}
	}
	for (auto It = Things.CreateIterator(); It; ++It)
	{
		const AActor* Prop = It.Value().Actor.Get();
		if (!Prop || (!It.Value().Body.burning && FVector::DistSquared(Prop->GetActorLocation(), Eye) > FMath::Square(Near * 1.3))) { It.RemoveCurrent(); }
	}
}

void AHorizonReact::Hold(AActor* Thing) { Held = Thing; }

FString AHorizonReact::GetHint() const
{
	const FThing* T = Get(Held.Get());
	if (!T) { return FString(); }
	const WareInfo& Info = hz::react::ware(T->Ware);
	FString Name = UTF8_TO_TCHAR(Info.name);
	if (T->Ware == Ware::Pail) { Name = T->Litres > 0.5f ? TEXT("pail of water") : TEXT("empty pail"); }
	if (T->Body.burning) { Name = TEXT("burning ") + Name; }
	else if (T->Body.oil > 0.5f && T->Ware != Ware::Torch) { Name += TEXT(", soaked in oil"); }
	else if (T->Body.fuel < 0.9f) { Name = TEXT("charred ") + Name; }
	const TCHAR* Ways = T->Ware == Ware::Pail ? (T->Litres > 0.5f ? TEXT("Click to pour it out   E put it down") : TEXT("E fill it at the water, or put it down")) : Info.breaks ? TEXT("Click to throw it. It will break   E put it down") : T->Ware == Ware::Torch && !T->Body.burning ? TEXT("Hold it to a fire to light it   E put it down") : TEXT("Click throw   E put it down");
	return Name.Left(1).ToUpper() + Name.Mid(1) + TEXT("\n") + Ways;
}

bool AHorizonReact::Fill(const FVector& Feet)
{
	FThing* T = Get(Held.Get());
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	if (!T || T->Ware != Ware::Pail || T->Litres > 0.5f || !Sim || !Sim->IsByWater(Feet)) { return false; }
	T->Litres = hz::react::ware(Ware::Pail).litres;
	Ring(Hit::StepWater, Feet, 0.5f);
	return true;
}

bool AHorizonReact::Pour(const FVector& From, const FVector& Ahead)
{
	FThing* T = Get(Held.Get());
	if (!T || T->Ware != Ware::Pail || T->Litres <= 0.5f) { return false; }
	FHitResult Wall;
	FCollisionObjectQueryParams Still(ECC_WorldStatic);
	FVector To = From + FVector(Ahead.X, Ahead.Y, FMath::Min(Ahead.Z, 0.2)) * 260.0;
	if (GetWorld()->LineTraceSingleByObjectType(Wall, From, To, Still)) { To = Wall.ImpactPoint + Wall.ImpactNormal * 25.0; }
	Spill(To, hz::react::Fill::Water, T->Litres);
	T->Litres = 0.f;
	return true;
}

void AHorizonReact::Spill(const FVector& At, hz::react::Fill What, float Litres, bool bAlight)
{
	const FVector On = Under(At);
	Scene.spill(Metres(On), What, Litres, IsRoofed(On), bAlight);
	Keep();
	if (What == hz::react::Fill::Water) { Ring(Hit::StepWater, On, 0.7f); }
}

void AHorizonReact::Scorch(const FVector& At, float Reach, float Heat) { Scene.scorch(Metres(At), Reach / 100.f, Heat); Keep(); }

// What befell each thing, before the scene is set out afresh.
void AHorizonReact::Keep() { for (const hz::react::Body& B : Scene.bodies) { if (FThing* T = Things.Find(B.id)) { T->Body = B; } } }

bool AHorizonReact::Smash(AActor* Thing)
{
	FThing* T = Get(Thing);
	if (!T || !hz::react::ware(T->Ware).breaks) { return false; }
	const WareInfo& Info = hz::react::ware(T->Ware);
	const FVector At = Thing->GetActorLocation(), On = Under(At);
	const double Until = GetWorld()->GetTimeSeconds() + 25.0;
	for (int32 I = 0; I < 9; ++I)
	{
		FShard S;
		S.At = At;
		S.Speed = T->Speed * 0.12 + FRotator(0, I * 40 + FMath::FRandRange(-20.f, 20.f), 0).Vector() * FMath::FRandRange(60.f, 260.f) + FVector(0, 0, FMath::FRandRange(40.f, 240.f));
		S.Turn = FRotator(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), 0);
		S.Spin = FRotator(FMath::FRandRange(-700.f, 700.f), FMath::FRandRange(-300.f, 300.f), 0);
		S.Floor = On.Z + 0.6;
		S.Until = Until;
		S.bGlass = Info.stuff == Stuff::Glass;
		Shards.Add(S);
	}
	if (Shards.Num() > 140) { Shards.RemoveAt(0, Shards.Num() - 140); }
	Ring(Hit::Smash, At, 0.7f);
	Spill(At, Info.fill, Info.litres, T->Ware == Ware::Lamp);
	Things.Remove(T->Body.id);
	Thing->Destroy();
	return true;
}

void AHorizonReact::Step(const FVector& Eye)
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const FHorizonWeather Sky = Sim->GetWeather();
	const FVector Wind = Sim->GetWind();
	hz::react::Air Air;
	Air.rain = Sky.bSnow ? Sky.Rain * 0.3f : Sky.Rain;
	Air.windX = static_cast<float>(Wind.X / 100.0);
	Air.windY = static_cast<float>(Wind.Y / 100.0);
	Air.warmth = Sky.Temperature;

	// Hearths, and houses that are burning already.
	Scene.flames.clear();
	TArray<FVector> Hearths;
	for (TActorIterator<AHorizonTownPreview> Town(GetWorld()); Town; ++Town) { Town->GetFires(Hearths); }
	for (const FVector& At : Hearths) { if (FVector::DistSquared(At, Eye) < Near * Near) { Scene.flames.push_back({ Metres(At), 1.1f, 1.f, true }); } }
	if (const hz::Town* Town = Sim->IsInside() ? nullptr : Sim->GetTown())
	{
		const FVector Origin = Sim->GetTownOrigin(Sim->GetTownIndex());
		bool bAny = false;
		for (const hz::Place& Pl : Town->places())
		{
			if (Pl.fire < 0.15f) { continue; }
			bAny = true;
			const FVector Middle = Origin + FVector((Pl.tx + Pl.tw / 2.0) * hz::kTile, (Pl.ty + Pl.th / 2.0) * hz::kTile, 1.0) * 100.0;
			Scene.flames.push_back({ Metres(Middle), 1.5f + FMath::Max(Pl.tw, Pl.th) * hz::kTile * 0.55f, 2.f * Pl.fire, false });
		}
		// Whatever starts while the town is burning could have come from there.
		if (bAny) { bByPlayer = false; } else if (GetBurningCount() == 0) { bByPlayer = true; }
	}

	Scene.bodies.clear();
	for (TPair<int32, FThing>& Each : Things)
	{
		FThing& T = Each.Value;
		const AActor* Prop = T.Actor.Get();
		if (!Prop) { continue; }
		const FVector At = Prop->GetActorLocation();
		if (T.Looked.IsZero() || FVector::DistSquared(At, T.Looked) > 1e4) { T.Looked = At; T.Body.roofed = IsRoofed(At); }
		T.Body.at = Metres(T.Ware == Ware::Torch ? At + Prop->GetActorUpVector() * 24.0 : At);
		T.Body.moved = T.Body.moved && T.Body.fuel < 1.f ? true : Held.Get() == Prop || FVector::DistSquared(At, T.First) > 900.0;
		Scene.bodies.push_back(T.Body);
	}
	Scene.step(StepTime, Air);
	Keep();

	const double Now = GetWorld()->GetTimeSeconds();
	for (const hz::react::Event& E : Scene.events)
	{
		const FVector At = Centimetres(E.at);
		switch (E.kind)
		{
		case hz::react::Event::Caught: Ring(Hit::Catch, At, 0.6f); break;
		case hz::react::Event::Hiss:
		case hz::react::Event::Out:
			Ring(Hit::Hiss, At, 0.55f);
			if (Fire.IsValid()) { Fire->Puffs.Add({ At, Now, 1.2f }); }
			break;
		default:
			if (Fire.IsValid()) { Fire->Puffs.Add({ At, Now, 1.f }); }
			if (FThing* T = Things.Find(E.body)) { if (AActor* Prop = T->Actor.Get()) { if (Held.Get() == Prop) { Held = nullptr; } Prop->Destroy(); } Things.Remove(E.body); }
			break;
		}
	}
	Scene.events.clear();
	Endanger(StepTime);
}

// Something that burns long enough indoors or against a wall sets the building alight, and then it is the town's fire.
void AHorizonReact::Endanger(float Seconds)
{
	UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::Town* Town = Sim->IsInside() ? nullptr : Sim->GetTown();
	if (!Town) { Risk.Reset(); return; }
	const hz::react::V3 Origin = Metres(Sim->GetTownOrigin(Sim->GetTownIndex()));
	const float Rain = Sim->GetWeather().Rain;
	TMap<int32, float> Gets;
	auto Warm = [&](const hz::react::V3& World, float Strong, bool bRoofed)
	{
		const hz::react::V3 At = World - Origin;
		for (const hz::Place& Pl : Town->places())
		{
			if (Pl.outdoor || !Pl.built || Pl.fire > 0.f || Pl.damage >= 1.f) { continue; }
			if (At.x < Pl.tx * hz::kTile - 1.f || At.y < Pl.ty * hz::kTile - 1.f || At.x > (Pl.tx + Pl.tw) * hz::kTile + 1.f || At.y > (Pl.ty + Pl.th) * hz::kTile + 1.f) { continue; }
			for (const hz::Room& R : Pl.rooms)
			{
				if (At.x < R.x - 0.7f || At.y < R.y - 0.7f || At.x > R.x + R.w + 0.7f || At.y > R.y + R.h + 0.7f || At.z < R.floor * 3.f - 0.6f || At.z > R.floor * 3.f + 2.9f) { continue; }
				Gets.FindOrAdd(Pl.id) += Strong * (bRoofed ? 1.f : 0.7f * (1.f - Rain));
				break;
			}
		}
	};
	for (const hz::react::Body& B : Scene.bodies) { if (B.burning && B.mass > 2.f) { Warm(B.at, 0.5f + B.size, B.roofed); } }
	for (const hz::react::Pool& P : Scene.pools) { if (P.burning) { Warm(P.at, 0.4f + 0.5f * P.size, P.roofed); } }
	for (const TPair<int32, float>& Each : Gets)
	{
		float& So = Risk.FindOrAdd(Each.Key);
		So += FMath::Min(Each.Value, 2.5f) * Seconds;
		if (So > 15.f) { So = -40.f; Sim->SetAlight(Each.Key, bByPlayer); }
	}
	for (auto It = Risk.CreateIterator(); It; ++It)
	{
		if (Gets.Contains(It.Key())) { continue; }
		It.Value() = FMath::FInterpConstantTo(It.Value(), 0.f, Seconds, 0.5f);
		if (It.Value() == 0.f) { It.RemoveCurrent(); }
	}
}

void AHorizonReact::Show(float DeltaTime)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Fire.IsValid())
	{
		Fire->Small.Reset();
		Fire->Puffs.RemoveAll([Now](const FHorizonPuff& P) { return Now - P.Began > 2.5; });
	}
	for (TPair<int32, FThing>& Each : Things)
	{
		FThing& T = Each.Value;
		AActor* Prop = T.Actor.Get();
		if (!Prop) { continue; }
		if (T.Body.burning && Fire.IsValid())
		{
			const FVector Top = T.Ware == Ware::Torch ? Prop->GetActorLocation() + Prop->GetActorUpVector() * 24.0 : Prop->GetActorLocation() + FVector(0, 0, 8);
			Fire->Small.Add({ Top, FMath::Max(0.12f, T.Body.size), FMath::Min(1.f, 0.35f + 4.f * T.Body.fuel), Each.Key % 1000 });
		}
		// Soaked wood is darker, and burnt wood is black.
		const float Look = T.Body.fuel + 10.f * FMath::RoundToFloat(T.Body.wet * 8.f);
		if (T.Coat.IsValid() && FMath::Abs(Look - T.Shown) > 0.02f)
		{
			T.Shown = Look;
			FLinearColor Colour = T.Colour * (FMath::Lerp(0.06f, 1.f, FMath::Square(T.Body.fuel)) * (1.f - 0.4f * T.Body.wet));
			Colour.A = 1.f;
			T.Coat->SetVectorParameterValue(TEXT("Color"), Colour);
		}
		if (T.Water.IsValid()) { T.Water->SetVisibility(T.Litres > 0.5f); }
	}
	int32 Used = 0;
	for (const hz::react::Pool& P : Scene.pools)
	{
		if (!Puddles.IsValidIndex(Used))
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetupAttachment(RootComponent);
			C->SetUsingAbsoluteLocation(true);
			C->SetStaticMesh(Shapes[Used % Shapes.Num()]);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCastShadow(false);
			C->RegisterComponent();
			Puddles.Add(C);
		}
		UStaticMeshComponent* C = Puddles[Used];
		const float Size = P.size * FMath::Sqrt(FMath::Min(1.f, P.left * 2.5f));
		C->SetVisibility(true);
		C->SetWorldLocation(Centimetres(P.at) + FVector(0, 0, 0.3 + 0.1 * (Used % 5)));
		C->SetWorldScale3D(FVector(Size, Size, 1.0));
		C->SetMaterial(0, Wets[P.what == hz::react::Fill::Water ? (P.ice ? 2 : 0) : 1]);
		if (P.burning && Fire.IsValid()) { Fire->Small.Add({ Centimetres(P.at), Size, FMath::Min(1.f, 0.4f + 2.f * P.left), 300 + Used }); }
		++Used;
	}
	for (int32 I = Used; I < Puddles.Num(); ++I) { Puddles[I]->SetVisibility(false); }

	TArray<FTransform> Bits[2];
	for (FShard& S : Shards)
	{
		if (S.At.Z > S.Floor || S.Speed.Z > 0.0)
		{
			S.Speed.Z -= 980.0 * DeltaTime;
			S.At += S.Speed * DeltaTime;
			S.Turn += S.Spin * DeltaTime;
			if (S.At.Z <= S.Floor)
			{
				S.At.Z = S.Floor;
				if (S.Speed.Z < -140.0) { S.Speed = FVector(S.Speed.X * 0.5, S.Speed.Y * 0.5, S.Speed.Z * -0.3); }
				else { S.Speed = FVector::ZeroVector; S.Turn = FRotator(0, S.Turn.Yaw, 0); }
			}
		}
		Bits[S.bGlass].Add(FTransform(S.Turn, S.At));
	}
	Shards.RemoveAll([Now](const FShard& S) { return S.Until < Now; });
	for (int32 I = 0; I < 2; ++I)
	{
		UInstancedStaticMeshComponent* C = I ? Glass : Clay;
		if (C->GetInstanceCount() != Bits[I].Num()) { C->ClearInstances(); if (!Bits[I].IsEmpty()) { C->AddInstances(Bits[I], false, true); } }
		else if (!Bits[I].IsEmpty()) { C->BatchUpdateInstancesTransforms(0, Bits[I], true, true, true); }
	}
}

void AHorizonReact::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	if (!Sim || !Sim->HasTown()) { return; }
	if (Wets.IsEmpty()) { Prepare(); }
	if (!Fire.IsValid()) { if (const TActorIterator<AHorizonFire> Found(GetWorld()); Found) { Fire = *Found; } }
	if (!Sound.IsValid()) { if (const TActorIterator<AHorizonSound> Found(GetWorld()); Found) { Sound = *Found; } }
	FVector Eye = GetActorLocation();
	FRotator View = FRotator::ZeroRotator;
	if (const APlayerController* Mind = GetWorld()->GetFirstPlayerController()) { Mind->GetPlayerViewPoint(Eye, View); }
	UntilLook -= DeltaTime;
	if (UntilLook <= 0.f) { UntilLook = 0.5f; Gather(Eye); }

	// Whatever stops short in its flight has hit something.
	TArray<AActor*> Broken;
	for (TPair<int32, FThing>& Each : Things)
	{
		FThing& T = Each.Value;
		const AActor* Prop = T.Actor.Get();
		const UStaticMeshComponent* Shape = Prop ? Cast<UStaticMeshComponent>(Prop->GetRootComponent()) : nullptr;
		if (!Shape || !hz::react::ware(T.Ware).breaks) { continue; }
		const FVector Speed = Shape->GetComponentVelocity();
		if (Held.Get() != Prop && T.Speed.Size() > 330.0 && (T.Speed - Speed).Size() > 260.0) { Broken.Add(T.Actor.Get()); }
		else { T.Speed = Held.Get() == Prop ? FVector::ZeroVector : Speed; }
	}
	for (AActor* Each : Broken) { Smash(Each); }

	if (const FHorizonSpell& Spell = Sim->GetSpell(); Spell.Serial != Spells)
	{
		if (Spells >= 0 && Spell.bWorked && Spell.School == static_cast<int32>(hz::School::Fire)) { Scorch(Spell.On ? *Spell.On : Eye + View.Vector() * 320.0 - FVector(0, 0, 80), 260.f, 2.2f); }
		Spells = Spell.Serial;
	}

	Behind = FMath::Min(Behind + DeltaTime, 0.5f);
	while (Behind >= StepTime) { Behind -= StepTime; Step(Eye); }
	Show(DeltaTime);
}
