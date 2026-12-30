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
constexpr float WalkSpeed = 220.f, RunSpeed = 550.f, Reach = 280.f, HoldAt = 150.f, LookSpeed = 2.5f;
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

	const TPair<FKey, EHorizonTopic> Topics[] = {
		{ EKeys::One, EHorizonTopic::Self }, { EKeys::Two, EHorizonTopic::Work }, { EKeys::Three, EHorizonTopic::Family },
		{ EKeys::Four, EHorizonTopic::Feelings }, { EKeys::Five, EHorizonTopic::News }, { EKeys::Six, EHorizonTopic::Dream },
		{ EKeys::Seven, EHorizonTopic::Town }, { EKeys::Eight, EHorizonTopic::Farewell } };
	for (const TPair<FKey, EHorizonTopic>& Topic : Topics)
	{
		FInputKeyBinding Binding(FInputChord(Topic.Key), IE_Pressed);
		Binding.KeyDelegate.GetDelegateForManualSet().BindUObject(this, &AHorizonWalker::Ask, Topic.Value);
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

void AHorizonWalker::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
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
