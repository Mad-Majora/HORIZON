#include "HorizonWalker.h"

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "HorizonBeasts.h"
#include "HorizonClimb.h"
#include "HorizonHosts.h"
#include "HorizonCompany.h"
#include "HorizonKept.h"
#include "HorizonMages.h"
#include "HorizonReactor.h"
#include "HorizonSound.h"
#include "HorizonWork.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "InputCoreTypes.h"
#include "PhysicsEngine/PhysicsHandleComponent.h"

namespace
{
constexpr int32 GryphonKin = 11, SerpentKin = 12;  // in the order of hz::Kin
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
	Climb = CreateDefaultSubobject<UHorizonClimb>(TEXT("Climb"));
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
	Input->BindKey(EKeys::SpaceBar, IE_Pressed, this, &AHorizonWalker::Leap);
	Input->BindKey(EKeys::SpaceBar, IE_Released, this, &AHorizonWalker::EndLeap);
	Input->BindKey(EKeys::LeftShift, IE_Pressed, this, &AHorizonWalker::Run);
	Input->BindKey(EKeys::LeftShift, IE_Released, this, &AHorizonWalker::Walk);
	Input->BindKey(EKeys::E, IE_Pressed, this, &AHorizonWalker::Use);
	Input->BindKey(EKeys::E, IE_Released, this, &AHorizonWalker::StopUsing);
	Input->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AHorizonWalker::Throw);
	Input->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &AHorizonWalker::RaiseShield);
	Input->BindKey(EKeys::RightMouseButton, IE_Released, this, &AHorizonWalker::LowerShield);
	Input->BindKey(EKeys::F, IE_Pressed, this, &AHorizonWalker::ToggleLantern);
	Input->BindKey(EKeys::M, IE_Pressed, this, &AHorizonWalker::Hush);
	Input->BindKey(EKeys::T, IE_Pressed, this, &AHorizonWalker::HurryTime);
	Input->BindKey(EKeys::T, IE_Released, this, &AHorizonWalker::NormalTime);

	Input->BindKey(EKeys::Tab, IE_Pressed, this, &AHorizonWalker::TurnPage);
	Input->BindKey(EKeys::Q, IE_Pressed, this, &AHorizonWalker::TurnBack);
	Input->BindKey(EKeys::F5, IE_Pressed, this, &AHorizonWalker::PressSave);
	Input->BindKey(EKeys::F9, IE_Pressed, this, &AHorizonWalker::PressLoad);

	const FKey Numbers[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
	for (int32 I = 0; I < UE_ARRAY_COUNT(Numbers); ++I)
	{
		FInputKeyBinding Binding(FInputChord(Numbers[I]), IE_Pressed);
		Binding.KeyDelegate.GetDelegateForManualSet().BindUObject(this, &AHorizonWalker::Choose, I);
		Input->KeyBindings.Add(Binding);
	}
}

void AHorizonWalker::Forward(float Value) { AddMovementInput(bAloft ? GetViewRotation().Vector() : GetActorForwardVector(), Value); }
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

void AHorizonWalker::Run() { bRuns = true; }
void AHorizonWalker::Walk() { bRuns = false; }
void AHorizonWalker::Leap()
{
	bRising = true;
	if (bAloft) { return; }
	const FVector Want = GetPendingMovementInputVector() + GetLastMovementInputVector();
	// Not with both hands full, and not from the saddle.
	if (!IsHolding() && Mount < 0 && !IsAfloat() && Climb->Reach(Want)) { return; }
	Jump();
}
void AHorizonWalker::EndLeap() { bRising = false; StopJumping(); }

void AHorizonWalker::Ride(float DeltaTime)
{
	UHorizonTownSubsystem* Town = Sim();
	UCharacterMovementComponent* Move = GetCharacterMovement();
	int32 Kind = 0;
	const int32 Under = Mount;
	if (Town && Town->GetMount(Mount, &Kind) && Town->IsInside()) { Say(Town->Ride(-1)); Town->GetMount(Mount); }
	const bool bUp = Mount >= 0, bWings = bUp && Kind == GryphonKin, bSwims = bUp && Kind == SerpentKin;
	if (bUp && Under != Mount)
	{
		// Sitting, the eyes are 74 above the back of it. Standing, they are 165 above the ground.
		Saddle = FMath::Max(0.f, AHorizonKept::GetBack(Kind) + 74.f - 165.f);
	}
	const float High = bUp && !bSwims ? Saddle : 0.f, Was = static_cast<float>(Eyes->GetRelativeLocation().Z);
	Eyes->SetRelativeLocation(FVector(0, 0, FMath::FInterpTo(Was, 75.f + High, DeltaTime, 6.f)));
	const float Pace = bUp ? Town->GetRidePace() : 1.f;
	Move->MaxWalkSpeed = (bRuns ? RunSpeed : WalkSpeed) * Pace;

	if (!bWings)
	{
		if (bAloft) { bAloft = false; Move->SetMovementMode(MOVE_Falling); }
		if (bUp) { Climb->LetGo(); }
		Move->MaxFlySpeed = bSwims ? SwimSpeed * 4.f : SwimSpeed;
		Move->BrakingDecelerationFlying = 400.f;
		return;
	}
	const FVector At = GetActorLocation();
	const double Ground = FMath::Max(Town->GetLandHeight(At), Town->GetWaterHeight(At)), Above = At.Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Ground;
	if (!bAloft)
	{
		if (!bRising || Town->IsInside()) { return; }
		bAloft = true;
		StopJumping();
		Move->SetMovementMode(MOVE_Flying);
		Move->Velocity.Z = 600.0;
	}
	Move->MaxFlySpeed = (bRuns ? 620.f : 400.f) * Pace;
	Move->BrakingDecelerationFlying = 700.f;
	if (bRising) { AddMovementInput(FVector::UpVector, 0.8f); }
	else if (Above < 160.0 && Move->Velocity.Z <= 10.0) { bAloft = false; Move->SetMovementMode(MOVE_Falling); return; }
	if (Above > 60000.0) { Move->Velocity.Z = FMath::Min(Move->Velocity.Z, 0.0); }
}
void AHorizonWalker::Hush()
{
	for (TActorIterator<AHorizonSound> Ears(GetWorld()); Ears; ++Ears) { Ears->ToggleMute(); Say(Ears->IsMute() ? TEXT("Sound is off.") : TEXT("Sound is on.")); }
}

void AHorizonWalker::ToggleLantern()
{
	if (Sim() && Sim()->IsInside() && Sim()->GetTorchlight() <= 0) { Say(TEXT("You have nothing left to burn.")); return; }
	Lantern->ToggleVisibility();
}

void AHorizonWalker::HurryTime()
{
	if (UHorizonTownSubsystem* Town = Sim()) { NormalClock = Town->MinutesPerSecond; Town->MinutesPerSecond = 20.f; }
}

void AHorizonWalker::NormalTime()
{
	if (UHorizonTownSubsystem* Town = Sim()) { Town->MinutesPerSecond = NormalClock; }
}

bool AHorizonWalker::IsAfloat() const { return !bAloft && GetCharacterMovement()->IsFlying(); }

void AHorizonWalker::Follow()
{
	UHorizonTownSubsystem* Town = Sim();
	FVector Feet;
	if (!Town || !Town->TakeMove(Feet)) { return; }
	Hands->ReleaseComponent();
	Climb->LetGo();
	TeleportTo(Feet + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 4.f), GetActorRotation(), false, true);
	GetCharacterMovement()->StopMovementImmediately();
	if (IsAfloat()) { GetCharacterMovement()->SetMovementMode(MOVE_Falling); }
	Placed = Feet;
	// The way in is in the north wall.
	if (Town->IsInside() && !bDelving && Controller) { Controller->SetControlRotation(FRotator(0, 90, 0)); }
	APlayerController* Player = Cast<APlayerController>(Controller);
	if (Player && Player->PlayerCameraManager) { Player->PlayerCameraManager->StartCameraFade(1.f, 0.f, 1.5f, FLinearColor::Black); }
}

void AHorizonWalker::Wade()
{
	const UHorizonTownSubsystem* Town = Sim();
	if (!Town || !Town->HasTown()) { return; }
	if (Town->IsInside())
	{
		const FVector Up(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), Feet = GetActorLocation() - Up, Kept = Town->KeepInHall(Feet);
		if (!Kept.Equals(Feet, 0.1))
		{
			SetActorLocation(Kept + Up + FVector(0, 0, Kept.Z > Feet.Z + 1.0 ? 4.0 : 0.0));
			GetCharacterMovement()->StopMovementImmediately();
		}
		return;
	}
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
	if (bAloft || Climb->IsBusy()) { return; }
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
	if (IsHolding())
	{
		if (React.IsValid() && React->Fill(GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()))) { Say(TEXT("You fill the pail.")); return; }
		Hands->ReleaseComponent();
		return;
	}
	if (Work.IsValid() && (Work->IsBusy() || (Facing < 0 && Page < 0)) && Work->Press()) { return; }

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
	if (Soldier >= 0 && Hosts.IsValid())
	{
		const bool bCaptain = Hosts->IsCaptain(Soldier);
		if (const FString Told = Hosts->Use(Soldier); !Told.IsEmpty()) { Say(Told); }
		if (bCaptain)
		{
			// There is business to be done with a captain.
			ReadPages();
			Page = Pages.IndexOfByPredicate([](const FHorizonSheet& S) { return S.Title == TEXT("The war"); });
		}
		return;
	}
	if (Facing >= 0) { Ask(EHorizonTopic::Greeting); return; }
	if (Fellow >= 0 && Company.IsValid()) { Say(Company->Use(Fellow)); return; }
	if (Sim())
	{
		if (const FString Told = Sim()->UseAtHand(From, Ahead); !Told.IsEmpty()) { Say(Told); Follow(); return; }
	}
	if (Pet >= 0 && Sim()) { Say(Sim()->Touch(Pet)); return; }

	const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FVector Feet;
	if (Sim() && Sim()->FindStairs(GetActorLocation() - FVector(0, 0, Half), Ahead.Z >= -0.2, Feet))
	{
		TeleportTo(Feet + FVector(0, 0, Half + 3.f), GetActorRotation(), false, Sim()->IsInside());
		GetCharacterMovement()->StopMovementImmediately();
		return;
	}
	if (Mount >= 0 && Sim()) { Say(bAloft ? FString(TEXT("Not up here. Look down, and come to the ground first.")) : Sim()->Ride(-1)); }
}

const AHorizonWork* AHorizonWalker::GetWork() const { return Work.Get(); }
void AHorizonWalker::StopUsing()
{
	if (Work.IsValid()) { Work->Release(); }
	if (Hosts.IsValid()) { Hosts->StopUsing(); }
}

void AHorizonWalker::RaiseShield()
{
	if (Hosts.IsValid()) { Hosts->Guard(true); }
	if (Beasts.IsValid()) { Beasts->Guard(true); }
}

void AHorizonWalker::LowerShield()
{
	if (Hosts.IsValid()) { Hosts->Guard(false); }
	if (Beasts.IsValid()) { Beasts->Guard(false); }
}

void AHorizonWalker::Brave()
{
	if (!Beasts.IsValid()) { if (const TActorIterator<AHorizonBeasts> Found(GetWorld()); Found) { Beasts = *Found; } }
	if (!Beasts.IsValid()) { return; }
	APlayerController* Player = Cast<APlayerController>(Controller);
	APlayerCameraManager* Camera = Player ? Player->PlayerCameraManager.Get() : nullptr;
	if (Beasts->IsPeople() && Beasts->IsFighting() && Beasts->GetAge() < 0.3f) { Page = -1; }  // put that away
	if (Beasts->TakeBlow() && Camera) { Camera->StartCameraFade(0.45f, 0.f, 0.6f, FLinearColor(0.25f, 0.f, 0.f)); }
	if (const FVector Thrown = Beasts->TakeShove(); !Thrown.IsNearlyZero() && Mount < 0)
	{
		Climb->LetGo();
		LaunchCharacter(Thrown, true, true);
	}
	if (Beasts->TakeFall())
	{
		Hands->ReleaseComponent();
		GetCharacterMovement()->StopMovementImmediately();
		if (Camera) { Camera->StartCameraFade(1.f, 0.f, 4.f, FLinearColor::Black); }
	}
	if (const FString Told = Beasts->TakeWord(); !Told.IsEmpty()) { Say(Told); }
	if (!Mages.IsValid()) { if (const TActorIterator<AHorizonMages> Found(GetWorld()); Found) { Mages = *Found; } }
	if (Mages.IsValid() && Page < 0) { if (const FString Told = Mages->TakeWord(); !Told.IsEmpty()) { Say(Told); } }
}

void AHorizonWalker::Muster()
{
	if (!Company.IsValid()) { if (const TActorIterator<AHorizonCompany> Found(GetWorld()); Found) { Company = *Found; } }
	Fellow = Company.IsValid() && Page < 0 ? Company->Find(Eyes->GetComponentLocation(), GetViewRotation().Vector(), 260.f) : -1;
	if (Company.IsValid() && Page < 0) { if (const FString Told = Company->TakeWord(); !Told.IsEmpty()) { Say(Told); } }
	if (!Hosts.IsValid()) { if (const TActorIterator<AHorizonHosts> Found(GetWorld()); Found) { Hosts = *Found; } }
	Soldier = -1;
	if (!Hosts.IsValid()) { return; }
	const FVector Feet = GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	if (Mount < 0 && !bAloft && !Climb->IsBusy())
	{
		if (const FVector Push = Hosts->Shove(Feet); !Push.IsNearlyZero(0.5)) { AddActorWorldOffset(Push, true); }
	}
	if (Hosts->TakeBlow())
	{
		APlayerController* Player = Cast<APlayerController>(Controller);
		if (Player && Player->PlayerCameraManager) { Player->PlayerCameraManager->StartCameraFade(0.45f, 0.f, 0.6f, FLinearColor(0.25f, 0.f, 0.f)); }
	}
	if (const FString Told = Hosts->TakeWord(); !Told.IsEmpty()) { Say(Told); }
	if (Page < 0) { Soldier = Hosts->FindSoldier(Eyes->GetComponentLocation(), GetViewRotation().Vector(), 320.f); }
}

void AHorizonWalker::Throw()
{
	UPrimitiveComponent* Held = Hands->GetGrabbedComponent();
	if (!Held)
	{
		if (Hosts.IsValid() && Page < 0) { Hosts->Strike(Eyes->GetComponentLocation(), GetViewRotation().Vector()); }
		if (Beasts.IsValid() && Page < 0 && !(Hosts.IsValid() && Hosts->IsArmed())) { Beasts->Strike(Eyes->GetComponentLocation(), GetViewRotation().Vector()); }
		return;
	}
	if (React.IsValid() && React->Pour(Eyes->GetComponentLocation(), GetViewRotation().Vector())) { return; }
	Hands->ReleaseComponent();
	Held->AddImpulse(GetViewRotation().Vector() * FMath::Min(20000.f, 1200.f * Held->GetMass()));  // heavier things fly less far
}

void AHorizonWalker::Say(const FString& Text)
{
	Heard = Text;
	HeardFor = 4.f + Heard.Len() * 0.06f;
}

void AHorizonWalker::Meet(int32 Id)
{
	if (Id >= 0 && Id != Last) { Before = Last; Last = Id; }
}

void AHorizonWalker::Ask(EHorizonTopic Topic)
{
	UHorizonTownSubsystem* Town = Sim();
	if (!Town || Facing < 0) { return; }
	Meet(Facing);
	Say(Town->Talk(Facing, Topic));
}

void AHorizonWalker::ReadPages()
{
	Pages.Reset();
	PagesOld = 0.f;
	if (UHorizonTownSubsystem* Town = Sim()) { Pages = Town->GetDoings(Facing, Facing == Last ? Before : Last, GetActorLocation()); }
	Page = FMath::Min(Page, Pages.Num() - 1);
}

void AHorizonWalker::TurnPage()
{
	if (!Threat.IsEmpty() || (Beasts.IsValid() && Beasts->IsPeople() && Beasts->IsFighting())) { return; }
	if (Page < 0) { ReadPages(); }
	if (++Page >= Pages.Num()) { Page = -1; }
}

void AHorizonWalker::TurnBack()
{
	if (Page >= 0 && Threat.IsEmpty()) { --Page; }
}

void AHorizonWalker::Choose(int32 Number)
{
	UHorizonTownSubsystem* Town = Sim();
	if (!Town) { return; }
	if (Beasts.IsValid() && Beasts->IsFighting() && (Beasts->IsPeople() || !Threat.IsEmpty()))
	{
		// This one is fought, and not chosen. But they may be hungry.
		if (Number == 3) { if (const FString Told = Beasts->ThrowFood(); !Told.IsEmpty()) { Say(Told); } }
		else if (Number > 3 && !Beasts->IsPeople()) { if (const FString Told = Town->SayName(Number - 4); !Told.IsEmpty()) { Say(Told); } }
		return;
	}
	if (!Threat.IsEmpty())
	{
		if (Number > 3)
		{
			if (const FString Told = Town->SayName(Number - 4); !Told.IsEmpty()) { Say(Told); }
			Threat = Town->GetThreat();
			return;
		}
		Say(Town->FaceThreat(static_cast<EHorizonStance>(Number)));
		Follow();
		Threat = Town->GetThreat();
		return;
	}
	if (Page < 0 && Facing < 0) { return; }
	const FString Title = Pages.IsValidIndex(Page) ? Pages[Page].Title : FString(), Label = Pages.IsValidIndex(Page) && Pages[Page].Labels.IsValidIndex(Number) ? Pages[Page].Labels[Number] : FString();
	ReadPages();
	const int32 On = FMath::Max(0, Page);
	// The list may have changed since it was last drawn. Never do something other than what was read.
	if (!Pages.IsValidIndex(On) || !Pages[On].Labels.IsValidIndex(Number) || (Page >= 0 && (Pages[On].Title != Title || Pages[On].Labels[Number] != Label))) { return; }
	const double Began = Town->GetMinutes();
	const int32 With = Facing, Lay = Town->GetLay(), Spells = Town->GetSpell().Serial;
	if (const FString Told = Town->DoThis(On, Number); !Told.IsEmpty()) { Say(Told); }
	Meet(With);
	Placed = FVector(UE_BIG_NUMBER);
	Follow();
	if (Town->GetLay() != Lay)
	{
		// The ground was levelled for a new settlement.
		const FVector At = GetActorLocation();
		SetActorLocation(FVector(At.X, At.Y, Town->GetLandHeight(At) + GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 20.f));
		GetCharacterMovement()->StopMovementImmediately();
	}
	if (Town->GetMinutes() - Began > 45.0)
	{
		// Hours went by.
		APlayerController* Player = Cast<APlayerController>(Controller);
		if (Player && Player->PlayerCameraManager) { Player->PlayerCameraManager->StartCameraFade(1.f, 0.f, 2.5f, FLinearColor::Black); }
	}
	if (Town->GetSpell().Serial != Spells) { Page = -1; }  // look up, and see it
	if (Page < 0) { return; }
	ReadPages();
	if (const int32 Next = Pages.IndexOfByPredicate([](const FHorizonSheet& S) { return S.bNext; }); Next != INDEX_NONE) { Page = Next; }
}

FString AHorizonWalker::SavePath() { return FPaths::ProjectSavedDir() / TEXT("SaveGames") / (GIsAutomationTesting ? TEXT("Test.sav") : TEXT("Horizon.sav")); }

bool AHorizonWalker::SaveGame()
{
	const UHorizonTownSubsystem* Town = Sim();
	if (!Town || !Town->HasTown()) { return false; }
	TArray<uint8> World, File;
	Town->SaveTown(World);
	int32 Version = 1;
	FVector At = GetActorLocation();
	double Yaw = GetViewRotation().Yaw;
	FMemoryWriter Out(File);
	Out << Version << At << Yaw << World;
	// Write beside the old one first, so that a crash never costs both.
	const FString Path = SavePath(), Fresh = Path + TEXT(".new");
	return FFileHelper::SaveArrayToFile(File, *Fresh) && IFileManager::Get().Move(*Path, *Fresh, true);
}

bool AHorizonWalker::LoadGame()
{
	UHorizonTownSubsystem* Town = Sim();
	TArray<uint8> World, File;
	if (!Town || !FPaths::FileExists(SavePath()) || !FFileHelper::LoadFileToArray(File, *SavePath())) { return false; }
	int32 Version = 0;
	FVector At = FVector::ZeroVector;
	double Yaw = 0.0;
	FMemoryReader In(File);
	In << Version;
	if (Version != 1) { return false; }
	In << At << Yaw << World;
	if (In.IsError() || At.ContainsNaN() || !Town->LoadTown(World)) { return false; }
	Hands->ReleaseComponent();
	Climb->LetGo();
	Page = Facing = Last = Before = -1;
	Pages.Reset();
	Threat.Reset();
	Placed = FVector(UE_BIG_NUMBER);
	if (Beasts.IsValid()) { Beasts->Forget(); }
	TeleportTo(At, FRotator(0, Yaw, 0), false, true);
	GetCharacterMovement()->StopMovementImmediately();
	if (Controller) { Controller->SetControlRotation(FRotator(0, Yaw, 0)); }
	return true;
}

void AHorizonWalker::PressSave() { Say(SaveGame() ? TEXT("Saved. Press F9 to come back to this moment.") : TEXT("The game could not be saved.")); }
void AHorizonWalker::PressLoad() { Say(LoadGame() ? TEXT("You are back where you saved.") : TEXT("There is no saved game that can be opened.")); }

void AHorizonWalker::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Follow();
	Ride(DeltaTime);
	{
		const FVector Pending = GetPendingMovementInputVector(), Want = Pending.IsNearlyZero() ? GetLastMovementInputVector() : Pending;
		const bool bFree = !IsHolding() && Mount < 0;
		if (bFree || Climb->IsBusy()) { Climb->Update(DeltaTime, Want, bRising && bFree, bFree && Sim() && !Sim()->IsInside()); }
		if (Climb->TakeSlip()) { Say(TEXT("Your fingers give out.")); }
	}
	Wade();
	if (IsHolding())
	{
		Hands->SetTargetLocationAndRotation(Eyes->GetComponentLocation() + GetViewRotation().Vector() * HoldAt, FRotator(0, GetViewRotation().Yaw, 0));
	}
	if (!React.IsValid()) { if (const TActorIterator<AHorizonReact> Found(GetWorld()); Found) { React = *Found; } }
	if (React.IsValid())
	{
		const UPrimitiveComponent* Held = Hands->GetGrabbedComponent();
		React->Hold(Held ? Held->GetOwner() : nullptr);
		Holding = React->GetHint();
	}
	HeardFor -= DeltaTime;
	if (HeardFor <= 0.f) { Heard.Reset(); }
	Muster();
	Brave();

	if (!bWelcomed)
	{
		bWelcomed = true;
		if (IsPlayerControlled() && FPaths::FileExists(SavePath())) { Say(TEXT("Press F9 to go on from where you saved.")); }
	}

	const int32 With = Facing;
	Facing = -1;
	if (UHorizonTownSubsystem* Town = Sim())
	{
		const FVector Feet = GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		if (FVector::DistSquared(Feet, Placed) > FMath::Square(50.0)) { Placed = Feet; Town->PlacePlayer(Feet, GetVelocity().Size2D() < (WalkSpeed + RunSpeed) / 2.f); }
		AtHand = Town->GetAtHand(Eyes->GetComponentLocation(), GetViewRotation().Vector());
		if (const bool bIn = Town->IsInside(); bIn || bDelving)
		{
			// Torches are lit on the way in, and burn down whether the player looks at them or not.
			if (bIn != bDelving) { bDelving = bIn; Lantern->SetVisibility(bIn && Town->GetTorchlight() > 0); }
			if (bIn && Town->GetTorchlight() <= 0 && Lantern->IsVisible()) { Lantern->SetVisibility(false); Say(TEXT("The last of your torches goes out.")); }
			if (bIn) { Lantern->SetIntensity(1100.f * (1.f + 0.18f * FMath::PerlinNoise1D(static_cast<float>(GetWorld()->GetTimeSeconds()) * 5.f))); }
			else { Lantern->SetIntensity(700.f); }
		}
		Threat = Town->GetThreat();
		const FString Notice = Town->TakeNotice();
		if (!Notice.IsEmpty()) { Say(Notice); }
		if (!Work.IsValid()) { if (const TActorIterator<AHorizonWork> Found(GetWorld()); Found) { Work = *Found; } }
		if (Work.IsValid()) { if (const FString Told = Work->TakeWord(); !Told.IsEmpty()) { Say(Told); } }
		const FVector From = Eyes->GetComponentLocation();
		if (!Animals.IsValid()) { if (const TActorIterator<AHorizonKept> Found(GetWorld()); Found) { Animals = *Found; } }
		Pet = Animals.IsValid() && Page < 0 ? Animals->FindFacing(From, GetViewRotation().Vector()) : -1;
		const int32 Id = Soldier >= 0 ? -1 : Town->FindResident(From, GetViewRotation().Vector(), 350.f);
		if (Id >= 0)
		{
			// Not through walls.
			FHitResult Hit;
			FCollisionQueryParams Query;
			Query.AddIgnoredActor(this);
			const FVector Head = Town->GetResident(Id).Location + FVector(0, 0, 150);
			if (!GetWorld()->LineTraceSingleByChannel(Hit, From, Head, ECC_Visibility, Query)) { Facing = Id; }
		}
		if (Page >= 0)
		{
			// While the list is open, stay with whoever it is about until they are out of reach.
			if (With < 0) { Facing = -1; }
			else if (FVector::DistSquared(Town->GetResident(With).Location, Feet) < FMath::Square(500.0)) { Facing = With; }
			PagesOld += DeltaTime;
			if (Facing != With || !Threat.IsEmpty()) { Page = -1; }
			else if (PagesOld > 1.f) { ReadPages(); }
		}
	}
}
