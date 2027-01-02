#include "HorizonSpell.h"

#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(HorizonSpell)

namespace
{
hz::figure::V3 Metres(const FVector& At) { return { static_cast<float>(At.X / 100.0), static_cast<float>(At.Y / 100.0), static_cast<float>(At.Z / 100.0) }; }
FVector Centimetres(const hz::figure::V3& At) { return FVector(At.x, At.y, At.z) * 100.0; }
}

AHorizonSpell::AHorizonSpell()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
	Threads = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Threads"));
	Threads->SetupAttachment(RootComponent);
	Threads->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Threads->SetCastShadow(false);
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(RootComponent);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetIntensityUnits(ELightUnits::Lumens);
	Light->SetAttenuationRadius(1400.f);
	Light->SetSourceRadius(12.f);
	Light->SetVisibility(false);
}

void AHorizonSpell::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Horizon/M_Thread.M_Thread"), nullptr, LOAD_NoWarn | LOAD_Quiet)) { Paint = UMaterialInstanceDynamic::Create(Base, this); }
	if (const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>()) { Seen = Sim->GetSpell().Serial; }
}

void AHorizonSpell::Show(const FHorizonSpell& Spell, const FVector& Feet, double Yaw, float Moment)
{
	// Everything is measured from the caster's feet, so that it stays exact far from the middle of the world.
	SetActorLocation(Feet);
	Work = hz::weaving::Cast();
	Work.a = Spell.School;
	Work.b = Spell.Other;
	Work.fails = !Spell.bWorked;
	Work.seed = static_cast<uint32>(Spell.Serial + 1);
	const FVector Ahead = FRotator(0, Yaw, 0).Vector();
	Work.ahead = { static_cast<float>(Ahead.X), static_cast<float>(Ahead.Y), 0.f };
	Work.hands = Metres(Ahead * 55.0 + FVector(0, 0, 125.0));
	Work.aim = Metres(Spell.On ? *Spell.On - Feet + FVector(0, 0, 95.0) : Ahead * 130.0 + FVector(0, 0, 95.0));
	Held = Moment;
	Seconds = FMath::Max(0.f, Moment);
	Draw();
}

void AHorizonSpell::Stop()
{
	Seconds = Held = -1.f;
	Drawn = 0;
	Threads->ClearAllMeshSections();
	Light->SetVisibility(false);
}

void AHorizonSpell::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const APawn* Body = Player ? Player->GetPawn() : nullptr;
	if (bMine && Sim && Body && Sim->GetSpell().Serial != Seen)
	{
		Seen = Sim->GetSpell().Serial;
		Show(Sim->GetSpell(), Body->GetActorLocation() - FVector(0, 0, Body->GetDefaultHalfHeight()), Body->GetControlRotation().Yaw);
	}
	if (Seconds < 0.f) { return; }
	if (Held < 0.f)
	{
		Seconds += DeltaTime;
		if (bMine && Body && Seconds < hz::weaving::Gather)
		{
			// Until it leaves them, it follows the hands.
			const FVector Feet = Body->GetActorLocation() - FVector(0, 0, Body->GetDefaultHalfHeight()), Ahead = FRotator(0, Body->GetControlRotation().Yaw, 0).Vector();
			const hz::figure::V3 Before = Work.hands;
			Work.hands = Metres(Feet - GetActorLocation() + Ahead * 55.0 + FVector(0, 0, 125.0));
			if (Work.a != 0 && Work.a != 4) { Work.aim = Work.aim + Work.hands - Before; }
			Work.self = Metres(Feet - GetActorLocation());
			Work.ahead = { static_cast<float>(Ahead.X), static_cast<float>(Ahead.Y), 0.f };
		}
	}
	if (Seconds > hz::weaving::Whole) { Stop(); return; }
	Draw();
}

void AHorizonSpell::Draw()
{
	FVector Eye = GetActorLocation() + FVector(0, 0, 165);
	if (const APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		FRotator Unused;
		Player->GetPlayerViewPoint(Eye, Unused);
	}
	const hz::weaving::Ribbons Shape = hz::weaving::weave(Work, Seconds, Metres(Eye - GetActorLocation()));
	TArray<FVector> At, Out;
	TArray<FVector2D> Uv;
	TArray<FColor> Colours;
	Drawn = static_cast<int32>(Shape.at.size());
	At.Reserve(Drawn);
	Out.Init(FVector::UpVector, Drawn);
	Uv.Reserve(Drawn);
	Colours.Reserve(Drawn);
	for (size_t I = 0; I < Shape.at.size(); ++I)
	{
		At.Add(Centimetres(Shape.at[I]));
		Uv.Add(FVector2D(Shape.across[I], Shape.dark[I]));
		Colours.Add(FLinearColor(Shape.colour[I].x, Shape.colour[I].y, Shape.colour[I].z, Shape.fade[I]).GetClamped().ToFColor(false));
	}
	Threads->ClearAllMeshSections();
	if (Drawn > 0)
	{
		Threads->CreateMeshSection(0, At, TArray<int32>(Shape.faces.data(), static_cast<int32>(Shape.faces.size())), Out, Uv, Colours, TArray<FProcMeshTangent>(), false);
		if (Paint) { Threads->SetMaterial(0, Paint); }
	}
	// Bright enough to see by day, and not blinding at night or indoors.
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const float Hour = Sim ? Sim->GetHour() : 12.f, Day = FMath::SmoothStep(5.8f, 8.f, Hour) * (1.f - FMath::SmoothStep(16.f, 18.2f, Hour)) * (Sim ? 1.f - 0.8f * Sim->GetShelter(Eye) : 1.f);
	if (Paint) { Paint->SetScalarParameterValue(TEXT("Strength"), FMath::Lerp(4.f, 13.f, Day)); }
	const float Shine = hz::weaving::shine(Seconds) * (Work.fails && Seconds > hz::weaving::Gather ? FMath::Max(0.f, 1.f - (Seconds - hz::weaving::Gather) * 2.f) : 1.f);
	const hz::figure::V3 Hue = hz::weaving::colour(Work.a);
	Light->SetVisibility(Shine > 0.01f);
	Light->SetLightColor(FLinearColor(Hue.x, Hue.y, Hue.z));
	Light->SetIntensity((hz::weaving::isDark(Work.a) ? 900.f : 1500.f) * Shine * (bMine ? 1.f + Day : 0.2f + 0.2f * Day));
	Light->SetRelativeLocation(Centimetres(hz::weaving::heart(Work, Seconds)) + Centimetres(Work.ahead) * (bMine ? 0.0 : 0.3));
}
