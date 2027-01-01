#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/LightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/InputSettings.h"
#include "GameFramework/PlayerController.h"
#include "HorizonSky.h"
#include "HorizonTownSubsystem.h"
#include "HorizonWalker.h"

// Walks the player's own character through the tavern door, then lifts, throws, talks and climbs.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHorizonWalkTest, "Horizon.Player.Walks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FHorizonWalkTest::RunTest(const FString& Parameters)
{
	UGameInstance* Game = NewObject<UGameInstance>(GEngine);
	Game->AddToRoot();
	Game->InitializeStandalone();
	UWorld* World = Game->GetWorld();
	World->SetGameMode(FURL());
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	auto Pass = [World](float Seconds, TFunctionRef<void()> Each) { for (float T = 0.f; T < Seconds; T += 1.f / 30.f) { Each(); ++GFrameCounter; World->Tick(LEVELTICK_All, 1.f / 30.f); } };
	auto Wait = [&Pass](float Seconds) { Pass(Seconds, [] {}); };

	UHorizonTownSubsystem* Sim = World->GetSubsystem<UHorizonTownSubsystem>();
	FVector Feet;
	FRotator Facing;
	if (TestTrue(TEXT("There is a place to start"), Sim && Sim->GetStart(Feet, Facing)))
	{
		// The controller turns the camera, as it does for a player.
		APlayerController* Mind = World->SpawnActor<APlayerController>();
		AHorizonWalker* Me = World->SpawnActor<AHorizonWalker>(Feet + FVector(0, 0, 95), Facing);
		if (TestNotNull(TEXT("The player appears"), Me) && TestNotNull(TEXT("The controller appears"), Mind))
		{
			const float Half = Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			Wait(1.f);
			TestTrue(FString::Printf(TEXT("The player stands on the street (feet at %.1f)"), Me->GetActorLocation().Z - Half), FMath::Abs(Me->GetActorLocation().Z - Half - Feet.Z) < 8.f);

			const FVector Ahead = Facing.Vector();
			const UCharacterMovementComponent* Legs = Me->GetCharacterMovement();
			auto Report = [&](const TCHAR* When)
			{
				TArray<FOverlapResult> Touching;
				FCollisionQueryParams NotMe;
				NotMe.AddIgnoredActor(Me);
				World->OverlapMultiByProfile(Touching, Me->GetActorLocation(), FQuat::Identity, TEXT("Pawn"), FCollisionShape::MakeCapsule(30.f, 90.f), NotMe);
				FString Names;
				for (const FOverlapResult& Touch : Touching) { if (Touch.bBlockingHit) { Names += GetNameSafe(Touch.GetComponent()) + TEXT(" "); } }
				AddInfo(FString::Printf(TEXT("%s: at %s, %s, floor %s, speed %.0f, local %d, input off %d, inside [%s]"), When, *Me->GetActorLocation().ToCompactString(), *Legs->GetMovementName(),
					*GetNameSafe(Legs->CurrentFloor.HitResult.GetComponent()), Me->GetVelocity().Size(), Me->IsLocallyControlled(), Me->IsMoveInputIgnored(), *Names));
			};
			Report(TEXT("Before walking"));
			Pass(3.f, [&] { Me->AddMovementInput(Ahead, 1.f); });
			Report(TEXT("After walking"));
			AddInfo(FString::Printf(TEXT("The town thinks the player is at %s"), *Sim->GetPlayerPlace()));
			const double Went = (Me->GetActorLocation() - Feet) | Ahead;
			TestTrue(FString::Printf(TEXT("The player walks in through the tavern door (3.0 m away, went %.1f m)"), Went / 100.0), Went > 345.0);  // well past the doorway; a table or a customer may be standing just inside
			TestTrue(TEXT("The tavern floor holds"), FMath::Abs(Me->GetActorLocation().Z - Half) < 8.f);

			Mind->SetAsLocalPlayerController();  // there is no real player behind it
			Mind->Possess(Me);
			Mind->SetControlRotation(Facing);
			TestTrue(TEXT("The player's controls are connected"), Me->InputComponent && Me->InputComponent->AxisBindings.Num() == 4);
			for (const TCHAR* Axis : { TEXT("Forward"), TEXT("Right"), TEXT("Turn"), TEXT("Look") })
			{
				TArray<FInputAxisKeyMapping> Keys;
				GetDefault<UInputSettings>()->GetAxisMappingByName(Axis, Keys);
				TestTrue(FString::Printf(TEXT("%s has keys"), Axis), Keys.Num() >= 2);
			}
			const FVector Turned = Me->GetActorLocation();
			Pass(0.5f, [&] { Me->AddMovementInput(-Ahead, 1.f); });
			Report(TEXT("With a controller"));
			TestTrue(TEXT("The player also walks with a controller"), FVector::Dist2D(Me->GetActorLocation(), Turned) > 40.0);

			// Stand in front of a loose crate, wherever there is room.
			bool bLifted = false;
			for (TActorIterator<AStaticMeshActor> It(World); It && !bLifted; ++It)
			{
				UStaticMeshComponent* Body = It->GetStaticMeshComponent();
				if (!Body->IsSimulatingPhysics() || It->GetActorLocation().Z < -50.0) { continue; }
				for (int32 Turn = 0; Turn < 360 && !bLifted; Turn += 90)
				{
					const FVector Side = FRotator(0, Turn, 0).Vector();
					FVector Stand = It->GetActorLocation() - Side * 130.0;
					Stand.Z = FMath::FloorToDouble((Stand.Z + 20.0) / 300.0) * 300.0 + Half + 5.f;
					if (!Me->TeleportTo(Stand, FRotator(0, Turn, 0), true)) { continue; }
					Me->TeleportTo(Stand, FRotator(0, Turn, 0));
					Mind->SetControlRotation((It->GetActorLocation() - (Stand + FVector(0, 0, 75))).Rotation());
					Wait(0.2f);
					if (Me->GetFacing() >= 0) { continue; }
					Me->Use();
					if (!Me->IsHolding()) { continue; }
					bLifted = true;
					const double Before = It->GetActorLocation().Z;
					Mind->SetControlRotation(FRotator(10, Turn, 0));
					Wait(1.f);
					TestTrue(FString::Printf(TEXT("A crate can be lifted (rose %.0f cm)"), It->GetActorLocation().Z - Before), It->GetActorLocation().Z - Before > 30.0);
					Me->Throw();
					TestFalse(TEXT("Throwing lets go"), Me->IsHolding());
					Wait(0.1f);
					TestTrue(FString::Printf(TEXT("A thrown crate flies (%.0f cm/s)"), Body->GetComponentVelocity().Size()), Body->GetComponentVelocity().Size() > 200.0);
				}
			}
			TestTrue(TEXT("Something could be picked up"), bLifted);

			// Find someone awake with room beside them, and talk.
			TArray<int32> Ids;
			TArray<FVector> Where;
			Sim->MinutesPerSecond = 0.f;
			Sim->GetResidentLocations(Ids, Where);
			bool bSpoke = false;
			for (int32 I = 0; I < Ids.Num() && !bSpoke; ++I)
			{
				if (Sim->GetResident(Ids[I]).bAsleep) { continue; }
				const FVector Stand = Where[I] + FVector(-150, 0, Half + 5.f);
				if (!Me->TeleportTo(Stand, FRotator::ZeroRotator, true)) { continue; }
				Me->TeleportTo(Stand, FRotator::ZeroRotator);
				Mind->SetControlRotation(FRotator::ZeroRotator);
				Wait(0.1f);
				if (Me->GetFacing() < 0) { continue; }
				const float Began = Sim->GetHour();
				Me->Ask(EHorizonTopic::Work);
				const float Took = (Sim->GetHour() - Began) * 60.f;
				TestTrue(FString::Printf(TEXT("Asking takes a moment, not a walk across town (%.1f minutes, at %s)"), Took, *Sim->GetPlayerPlace()), Took >= 0.f && Took <= 5.f);
				bSpoke = !Me->GetHeard().IsEmpty();
				if (bSpoke) { AddInfo(FString::Printf(TEXT("%s: %s"), *Sim->GetResident(Me->GetFacing()).Name, *Me->GetHeard())); }
			}
			TestTrue(TEXT("Someone can be spoken to"), bSpoke);
		}

		TActorIterator<AHorizonSky> Sky(World);
		if (TestTrue(TEXT("There is a sky"), static_cast<bool>(Sky)) && TestNotNull(TEXT("There is a sun"), Sky->GetSun()))
		{
			TestTrue(TEXT("The sun is high at noon"), AHorizonSky::SunDirection(12.f).Z > 0.7);
			TestTrue(TEXT("The sun is down at midnight"), AHorizonSky::SunDirection(0.f).Z < -0.7);
			Sky->Tick(0.f);  // the conversation took a minute or two
			const FVector Light = Sky->GetSun()->GetActorForwardVector(), Wanted = -AHorizonSky::SunDirection(Sim->GetHour());
			TestTrue(TEXT("Sunlight follows the town clock"), (Light | Wanted) > 0.999);
		}
	}

	World->EndPlay(EEndPlayReason::Quit);
	Game->Shutdown();
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	Game->RemoveFromRoot();
	return !HasAnyErrors();
}

#endif
