#include "HorizonWalker.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "InputCoreTypes.h"
#include "PhysicsEngine/PhysicsHandleComponent.h"

namespace
{
constexpr float SwimSpeed = 140.f, WalkSpeed = 220.f, RunSpeed = 550.f, Reach = 280.f, HoldAt = 150.f, LookSpeed = 2.5f;
}

AHorizonWalker::AHorizonWalker()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(30.f, 90.f);
	bUseControllerRotationYaw = true;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->MaxWalkSpeed = WalkSpeed;
	Move->JumpZVelocity = 480.f;
	Move->bRunPhysicsWithNoController = true;
	Move->MaxStepHeight = 45.f;
	Move->MaxFlySpeed = SwimSpeed;
	Move->BrakingDecelerationFlying = 400.f;

	Eyes = CreateDefaultSubobject<UCameraComponent>(TEXT("Eyes"));
	Eyes->SetupAttachment(GetCapsuleComponent());
	Eyes->SetRelativeLocation(FVector(0.f, 0.f, 75.f));
	Eyes->bUsePawnControlRotation = true;
	Hands = CreateDefaultSubobject<UPhysicsHandleComponent>(TEXT("Hands"));
	Lantern = CreateDefaultSubobject<UPointLightComponent>(TEXT("Lantern"));
	Lantern->SetupAttachment(Eyes);
	Lantern->SetRelativeLocation(FVector(35.f, 30.f, -35.f));
	Lantern->SetIntensityUnits(ELightUnits::Lumens);
	Lantern->SetIntensity(700.f);
	Lantern->SetLightColor(FLinearColor(1.f, 0.6f, 0.3f));
	Lantern->SetVisibility(false);
}

UHorizonTownSubsystem* AHorizonWalker::Sim() const { return GetWorld()->GetSubsystem<UHorizonTownSubsystem>(); }
bool AHorizonWalker::IsHolding() const { return Hands->GetGrabbedComponent() != nullptr; }

void AHorizonWalker::SetupPlayerInputComponent(UInputComponent* Input)
{
	Super::SetupPlayerInputComponent(Input);
	// The keys for these are in Config/DefaultInput.ini.
	Input->BindAxis(TEXT("Forward"), this, &AHorizonWalker::Forward);
	Input->BindAxis(TEXT("Right"), this, &AHorizonWalker::Right);
	Input->BindAxis(TEXT("Turn"), this, &AHorizonWalker::Turn);
	Input->BindAxis(TEXT("Look"), this, &AHorizonWalker::Look);
	Input->BindKey(EKeys::SpaceBar, IE_Pressed, this, &ACharacter::Jump);
	Input->BindKey(EKeys::SpaceBar, IE_Released, this, &ACharacter::StopJumping);
	Input->BindKey(EKeys::LeftShift, IE_Pressed, this, &AHorizonWalker::Run);
	Input->BindKey(EKeys::LeftShift, IE_Released, this, &AHorizonWalker::Walk);
	Input->BindKey(EKeys::E, IE_Pressed, this, &AHorizonWalker::Use);
	Input->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AHorizonWalker::Throw);
	Input->BindKey(EKeys::F, IE_Pressed, this, &AHorizonWalker::ToggleLantern);
	Input->BindKey(EKeys::T, IE_Pressed, this, &AHorizonWalker::HurryTime);
	Input->BindKey(EKeys::T, IE_Released, this, &AHorizonWalker::NormalTime);

	const FKey Numbers[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight };
	for (int32 I = 0; I < UE_ARRAY_COUNT(Numbers); ++I)
	{
		FInputKeyBinding Binding(FInputChord(Numbers[I]), IE_Pressed);
		Binding.KeyDelegate.GetDelegateForManualSet().BindUObject(this, &AHorizonWalker::Choose, I);
		Input->KeyBindings.Add(Binding);
	}
}

void AHorizonWalker::Forward(float Value) { AddMovementInput(GetActorForwardVector(), Value); }
void AHorizonWalker::Right(float Value) { AddMovementInput(GetActorRightVector(), Value); }

void AHorizonWalker::Turn(float Value)
{
	if (Controller && Value != 0.f) { Controller->SetControlRotation(Controller->GetControlRotation() + FRotator(0.f, Value * LookSpeed, 0.f)); }
}

void AHorizonWalker::Look(float Value)
{
	if (!Controller || Value == 0.f) { return; }
	FRotator View = Controller->GetControlRotation();
	View.Pitch = FMath::Clamp(FRotator::NormalizeAxis(View.Pitch) + Value * LookSpeed, -88.0, 88.0);
	Controller->SetControlRotation(View);
}

void AHorizonWalker::Run() { GetCharacterMovement()->MaxWalkSpeed = RunSpeed; }
void AHorizonWalker::Walk() { GetCharacterMovement()->MaxWalkSpeed = WalkSpeed; }
void AHorizonWalker::ToggleLantern() { Lantern->ToggleVisibility(); }

void AHorizonWalker::HurryTime()
{
	if (UHorizonTownSubsystem* Town = Sim()) { NormalClock = Town->MinutesPerSecond; Town->MinutesPerSecond = 20.f; }
}

void AHorizonWalker::NormalTime()
{
	if (UHorizonTownSubsystem* Town = Sim()) { Town->MinutesPerSecond = NormalClock; }
}

bool AHorizonWalker::IsAfloat() const { return GetCharacterMovement()->IsFlying(); }

void AHorizonWalker::Wade()
{
	const UHorizonTownSubsystem* Town = Sim();
	if (!Town || !Town->HasTown()) { return; }
	const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Kept = Town->KeepInside(GetActorLocation());
	if (!Kept.Equals(GetActorLocation(), 0.1)) { SetActorLocation(Kept); }
	if (Town->GetDistanceToTown(Kept) < 0.f)
	{
		if (IsAfloat()) { GetCharacterMovement()->SetMovementMode(MOVE_Falling); }
		return;
	}
	const float Land = Town->GetLandHeight(Kept), Surface = Town->GetWaterHeight(Kept);
	if (Kept.Z - Half < Land - 100.f)
	{
		// Fell through ground that was not there yet.
		SetActorLocation(FVector(Kept.X, Kept.Y, Land + Half + 5.f));
		GetCharacterMovement()->StopMovementImmediately();
		return;
	}
	// Water up to the chest carries a person.
	const float Deep = Surface - Land, Float = Surface - 130.f + Half;
	if (IsAfloat())
	{
		if (Deep < 125.f) { GetCharacterMovement()->SetMovementMode(MOVE_Falling); return; }
		GetCharacterMovement()->Velocity.Z = FMath::Clamp((Float - Kept.Z) * 3.f, -150.f, 150.f);
	}
	else if (Deep > 135.f && Kept.Z < Float + 10.f) { GetCharacterMovement()->SetMovementMode(MOVE_Flying); }
}

void AHorizonWalker::Use()
{
	if (IsHolding()) { Hands->ReleaseComponent(); return; }

	const FVector From = Eyes->GetComponentLocation(), Ahead = GetViewRotation().Vector();
	FHitResult Hit;
	FCollisionQueryParams Query;
	Query.AddIgnoredActor(this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, From, From + Ahead * Reach, ECC_Visibility, Query)
		&& Hit.GetComponent() && Hit.GetComponent()->IsSimulatingPhysics() && Hit.GetComponent()->GetMass() < 60.f)
	{
		Hands->GrabComponentAtLocationWithRotation(Hit.GetComponent(), NAME_None, Hit.GetComponent()->GetComponentLocation(), Hit.GetComponent()->GetComponentRotation());
		return;
	}
	if (Facing >= 0) { Ask(EHorizonTopic::Greeting); return; }

	const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FVector Feet;
	if (Sim() && Sim()->FindStairs(GetActorLocation() - FVector(0, 0, Half), Ahead.Z >= -0.2, Feet))
	{
		TeleportTo(Feet + FVector(0, 0, Half + 3.f), GetActorRotation());
		GetCharacterMovement()->StopMovementImmediately();
	}
}

void AHorizonWalker::Throw()
{
	UPrimitiveComponent* Held = Hands->GetGrabbedComponent();
	if (!Held) { return; }
	Hands->ReleaseComponent();
	Held->AddImpulse(GetViewRotation().Vector() * 20000.f);  // heavier things fly less far
}

void AHorizonWalker::Ask(EHorizonTopic Topic)
{
	UHorizonTownSubsystem* Town = Sim();
	if (!Town || Facing < 0) { return; }
	Heard = Town->Talk(Facing, Topic);
	HeardFor = 4.f + Heard.Len() * 0.06f;
}

void AHorizonWalker::Choose(int32 Number)
{
	UHorizonTownSubsystem* Town = Sim();
	if (Town && !Threat.IsEmpty())
	{
		if (Number > 3) { return; }
		Heard = Town->FaceThreat(static_cast<EHorizonStance>(Number));
		HeardFor = 4.f + Heard.Len() * 0.06f;
		Threat = Town->GetThreat();
		return;
	}
	static const EHorizonTopic Topics[] = { EHorizonTopic::Self, EHorizonTopic::Work, EHorizonTopic::Family, EHorizonTopic::Feelings, EHorizonTopic::News, EHorizonTopic::Dream, EHorizonTopic::Town, EHorizonTopic::Farewell };
	if (Number >= 0 && Number < UE_ARRAY_COUNT(Topics)) { Ask(Topics[Number]); }
}

void AHorizonWalker::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Wade();
	if (IsHolding())
	{
		Hands->SetTargetLocationAndRotation(Eyes->GetComponentLocation() + GetViewRotation().Vector() * HoldAt, FRotator(0, GetViewRotation().Yaw, 0));
	}
	HeardFor -= DeltaTime;
	if (HeardFor <= 0.f) { Heard.Reset(); }

	Facing = -1;
	if (UHorizonTownSubsystem* Town = Sim())
	{
		const FVector Feet = GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		if (FVector::DistSquared(Feet, Placed) > FMath::Square(50.0)) { Placed = Feet; Town->PlacePlayer(Feet); }
		Threat = Town->GetThreat();
		const FString Notice = Town->TakeNotice();
		if (!Notice.IsEmpty()) { Heard = Notice; HeardFor = 5.f + Heard.Len() * 0.06f; }
		const FVector From = Eyes->GetComponentLocation();
		const int32 Id = Town->FindResident(From, GetViewRotation().Vector(), 350.f);
		if (Id >= 0)
		{
			// Not through walls.
			FHitResult Hit;
			FCollisionQueryParams Query;
			Query.AddIgnoredActor(this);
			const FVector Head = Town->GetResident(Id).Location + FVector(0, 0, 150);
			if (!GetWorld()->LineTraceSingleByChannel(Hit, From, Head, ECC_Visibility, Query)) { Facing = Id; }
		}
	}
}
