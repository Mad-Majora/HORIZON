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
#include "HorizonMages.h"
#include "HorizonSpell.h"
#include "HorizonTownSubsystem.h"
#include "HorizonWalker.h"
#include "HorizonBeasts.h"
#include "HorizonCountryside.h"
#include "HorizonEvidence.h"
#include "HorizonKept.h"
#include "HorizonReactor.h"
#include "HorizonClimb.h"
#include "HorizonHosts.h"
#include "HorizonSound.h"
#include "HorizonWork.h"
#include "horizon/justice.h"
#include "horizon/region.h"
#include "horizon/strife.h"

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
	TActorIterator<AHorizonBeasts> Beasts(World);
	if (TestTrue(TEXT("Something minds the wild animals"), static_cast<bool>(Beasts))) { Beasts->SetPeace(true); }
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
			TestTrue(FString::Printf(TEXT("The player walks in through the tavern door (3.0 m away, went %.1f m)"), Went / 100.0), Went > 380.0);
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

			// Look through everything that can be done with them, and do one thing from each page.
			const int32 Friend = Me->GetFacing();
			Me->TurnPage();
			const int32 Lists = Me->GetPages().Num();
			TestTrue(FString::Printf(TEXT("There are lists of things to do with someone (%d)"), Lists), Friend >= 0 && Me->GetPage() == 0 && Lists >= 4);
			for (int32 I = 0; I < Lists && Me->GetPage() >= 0; ++I)
			{
				const FHorizonSheet Sheet = Me->GetPages()[Me->GetPage()];
				Me->Choose(0);
				AddInfo(FString::Printf(TEXT("%s, %s: %s"), *Sheet.Title, *Sheet.Labels[0], *Me->GetHeard()));
				TestFalse(FString::Printf(TEXT("Something comes of \"%s\""), *Sheet.Labels[0]), Me->GetHeard().IsEmpty());
				Wait(0.1f);
				Me->TurnPage();
			}
			while (Me->GetPage() >= 0) { Me->TurnPage(); }

			// With nobody there, the list is about the place and the player.
			Mind->SetControlRotation(FRotator(-80, 0, 0));
			Wait(0.2f);
			if (Me->GetFacing() < 0)
			{
				Me->TurnPage();
				TestTrue(TEXT("There are things to do alone"), Me->GetPages().Num() >= 1);
				for (const FHorizonSheet& Sheet : Me->GetPages()) { AddInfo(FString::Printf(TEXT("%s: %s [%s]"), *Sheet.Title, *Sheet.Note, *FString::Join(Sheet.Labels, TEXT(", ")))); }
			}

			// Give the player a gift for magic, and watch what it looks like.
			while (Me->GetPage() >= 0) { Me->TurnPage(); }
			TActorIterator<AHorizonSpell> Magic(World);
			if (TestTrue(TEXT("Something draws magic"), static_cast<bool>(Magic)) && Me->GetFacing() < 0)
			{
				const_cast<hz::Magic&>(Sim->GetRegion()->magic()).known[static_cast<int>(hz::School::Glamour)] = 80.f;
				const int32 Before = Sim->GetSpell().Serial;
				bool bCast = false;
				Me->TurnPage();
				for (int32 Turn = 0; Turn < 20 && !bCast && Me->GetPage() >= 0; ++Turn)
				{
					const int32 Which = Me->GetPages()[Me->GetPage()].Labels.Find(TEXT("Put on a glamour"));
					if (Which != INDEX_NONE) { Me->Choose(Which); bCast = true; AddInfo(TEXT("Magic: ") + Me->GetHeard()); }
					else { Me->TurnPage(); }
				}
				TestTrue(TEXT("The player can cast"), bCast && Sim->GetSpell().Serial == Before + 1);
				TestEqual(TEXT("The list is put away to watch it"), Me->GetPage(), -1);
				Wait(1.2f);
				TestTrue(FString::Printf(TEXT("Threads of Mana gather (%d corners)"), Magic->GetThreadCount()), Magic->GetThreadCount() > 500);
				Wait(5.f);
				TestEqual(TEXT("And are gone afterwards"), Magic->GetThreadCount(), 0);
			}

			// Somebody else with a gift, known for it, who uses it without being asked.
			TActorIterator<AHorizonMages> Mages(World);
			if (TestTrue(TEXT("Something shows other people's magic"), static_cast<bool>(Mages)))
			{
				const hz::Town& Here = *Sim->GetTown();
				hz::Magic& Gifts = const_cast<hz::Magic&>(Sim->GetRegion()->magic());
				const hz::Magic Were = Gifts;
				Gifts.mages.clear();
				for (float& Liking : Gifts.temper) { Liking = 20.f; }
				int32 Near = 0;
				for (const FHorizonStanding& P : Sim->GetStanding())
				{
					const hz::Person& Who = Here.people()[static_cast<size_t>(P.Id)];
					if (Who.player || P.bWalking || FVector::Dist(P.Location, Me->GetActorLocation()) > 4000.0) { continue; }
					hz::Mage Gift;
					Gift.soul = Who.soul;
					Gift.school = hz::School::Grow;
					Gift.renown = hz::Renown::Known;
					Gifts.mages.push_back(Gift);
					++Near;
				}
				const int32 Since = Mages->GetCastCount();
				int32 Busiest = 0;
				Pass(30.f, [&] { Busiest = FMath::Max(Busiest, Mages->GetCasting()); });
				AddInfo(FString::Printf(TEXT("%d people near with a gift: %d cast in half a minute, %d at once"), Near, Mages->GetCastCount() - Since, Busiest));
				TestTrue(TEXT("Other people cast"), Near == 0 || Mages->GetCastCount() > Since);
				Gifts = Were;
				Wait(5.f);
				TestEqual(TEXT("And stop"), Mages->GetCasting(), 0);
			}

			// Save, live a little, and come back.
			const FVector Kept = Me->GetActorLocation();
			const double Then = Sim->GetMinutes();
			if (TestTrue(TEXT("The game can be saved"), Me->SaveGame()))
			{
				Sim->SkipDays(1);
				Me->TeleportTo(Kept + FVector(0, 0, 500), FRotator::ZeroRotator, false, true);
				TestTrue(TEXT("The saved game opens"), Me->LoadGame());
				TestTrue(FString::Printf(TEXT("It is the same moment (%.1f minutes away)"), Sim->GetMinutes() - Then), FMath::Abs(Sim->GetMinutes() - Then) < 1.01);
				TestTrue(TEXT("The player is back in the same spot"), FVector::Dist(Me->GetActorLocation(), Kept) < 5.0);
				Wait(1.f);
				TestTrue(TEXT("The ground still holds after opening a saved game"), FMath::Abs(Me->GetActorLocation().Z - Kept.Z) < 60.0);
			}

			// Take the player on at the smithy, and do one whole piece of work there by hand.
			TActorIterator<AHorizonWork> Work(World);
			const hz::Town* Town = Sim->GetTown();
			const hz::Business* Smithy = nullptr;
			for (const hz::Business& B : Town->businesses()) { if (B.kind == hz::BizKind::Smithy && B.open && !Smithy) { Smithy = &B; } }
			if (TestTrue(TEXT("There is a smithy, and something that minds the work"), static_cast<bool>(Work) && Smithy))
			{
				hz::Person& Self = const_cast<hz::Person&>(Town->people()[static_cast<size_t>(Town->player())]);
				Self.business = Smithy->id;
				const_cast<hz::Business*>(Smithy)->staff.push_back(Self.id);
				Sim->SkipToHour(9.f);
				const hz::Room& Shop = Town->places()[static_cast<size_t>(Smithy->place)].rooms[0];
				const FVector Origin = Sim->GetTownOrigin(Sim->GetTownIndex());
				Me->TeleportTo(Origin + FVector((Shop.x + Shop.w / 2) * 100.0, (Shop.y + Shop.h / 2) * 100.0, Half + 5.f), FRotator::ZeroRotator, false, true);
				Wait(1.f);
				const float Coins = Town->households()[static_cast<size_t>(Self.household)].coin;
				const double Began = Sim->GetMinutes();
				FString Did;
				int32 Most = 0;
				const int32 Steps = AHorizonWork::GetStepCount(static_cast<int32>(hz::BizKind::Smithy));
				for (int32 I = 0; I < Steps; ++I)
				{
					FVector Spot;
					if (!Work->GetSpot(Spot)) { AddInfo(FString::Printf(TEXT("There is nowhere to do step %d"), I)); break; }
					for (int32 Turn = 0; Turn < 360 && (Work->GetPrompt().IsEmpty() || Me->GetFacing() >= 0); Turn += 30)
					{
						FVector Stand = Spot - FRotator(0, Turn, 0).Vector() * (Turn % 60 ? 150.0 : 110.0);
						Stand.Z = Origin.Z + FMath::FloorToDouble((Spot.Z - Origin.Z) / 300.0) * 300.0 + Half + 3.f;
						if (!Me->TeleportTo(Stand, FRotator(0, Turn, 0), true)) { continue; }
						Me->TeleportTo(Stand, FRotator(0, Turn, 0));
						Mind->SetControlRotation(FRotator(-25, Turn, 0));
						Wait(0.15f);
					}
					if (Work->GetPrompt().IsEmpty()) { AddInfo(FString::Printf(TEXT("Step %d cannot be reached"), I)); break; }
					Did += Work->GetPrompt() + TEXT("; ");
					Me->Use();
					for (int32 Frame = 0; Frame < 1200 && Work->IsBusy(); ++Frame)
					{
						float Low = 0.f, High = 0.f;
						Work->GetAim(Low, High);
						const hz::labour::Bout& Bout = Work->GetBout();
						const bool bRight = Work->GetMark() > Low && Work->GetMark() < High;
						if (Bout.step.move == hz::labour::Move::Hold) { if (!Bout.held) { Me->Use(); } else if (bRight) { Me->StopUsing(); } }
						else if (bRight && Bout.clock > 0.2f) { Me->Use(); }
						Most = FMath::Max(Most, Work->GetDustCount());
						Wait(0.03f);
					}
					Wait(0.5f);
				}
				AddInfo(TEXT("At the smithy: ") + Did + Me->GetHeard());
				TestEqual(TEXT("One piece of work is finished"), Work->GetPieces(), 1);
				TestTrue(FString::Printf(TEXT("Sparks fly (%d)"), Most), Most > 10);
				TestTrue(FString::Printf(TEXT("It takes a while (%.0f minutes)"), Sim->GetMinutes() - Began), Sim->GetMinutes() - Began >= 10.0);
				TestTrue(FString::Printf(TEXT("It is paid (%.1f coins before, %.1f after)"), Coins, Town->households()[static_cast<size_t>(Self.household)].coin), Town->households()[static_cast<size_t>(Self.household)].coin > Coins);
			}

			// Somebody has been through a house in the night. What they left is there to be found by whoever looks.
			const hz::Place* Robbed = nullptr;
			for (const hz::Place& Pl : Town->places()) { if (Pl.kind == hz::PlaceKind::House && Pl.usable() && Pl.occupants.size() < 2 && !Pl.doors.empty() && !Robbed) { Robbed = &Pl; } }
			if (TestNotNull(TEXT("There is a quiet house"), Robbed))
			{
				hz::Justice& Court = const_cast<hz::Justice&>(Sim->GetRegion()->justice());
				hz::Case Theft;
				Theft.id = 90001;
				Theft.town = static_cast<int16_t>(Sim->GetTownIndex());
				Theft.place = Robbed->id;
				Theft.culprit = Robbed->id == 0 ? 1 : 0;
				Theft.when = static_cast<hz::Minute>(Sim->GetMinutes());
				Theft.opened = static_cast<int32_t>(Theft.when / hz::kDay);
				Theft.clues = { { hz::ClueKind::Hair, 4 }, { hz::ClueKind::Tread, 2 }, { hz::ClueKind::Habit, 0 }, { hz::ClueKind::Trade, 11 } };
				Court.list.push_back(Theft);
				Wait(0.7f);
				const TActorIterator<AHorizonEvidence> Shown(World);
				TestTrue(TEXT("What was left behind is drawn"), Shown && Shown->GetCount() >= 4);
				auto Left = [&](int32 Index) { for (const FHorizonLeft& L : Sim->GetLeft()) { if (L.Case == 90001 && L.Index == Index) { return L; } } return FHorizonLeft(); };
				for (int32 I = 0; I < 4; ++I)
				{
					const FHorizonLeft L = Left(I);
					const bool bPost = L.Kind == static_cast<int32>(hz::ClueKind::Hair);
					const double Floor = Sim->GetTownOrigin(Sim->GetTownIndex()).Z - (bPost ? UHorizonTownSubsystem::StreetDrop : 0.0);
					FString Told;
					for (int32 Turn = 0; Turn < 360 && Told.IsEmpty(); Turn += 30)
					{
						FVector Stand = L.At + FRotator(0, L.Yaw + Turn, 0).Vector() * 95.0;
						Stand.Z = Floor + Half + 3.f;
						if (!Me->TeleportTo(Stand, FRotator::ZeroRotator, true)) { continue; }
						Me->TeleportTo(Stand, FRotator::ZeroRotator);
						Mind->SetControlRotation((L.At - (Stand + FVector(0, 0, 70))).Rotation());
						Wait(0.2f);
						if (Me->GetFacing() >= 0 || !Me->GetAtHand().StartsWith(bPost || L.Index == 1 ? TEXT("look at") : TEXT("look closer"))) { continue; }
						Me->Use();
						Told = Me->GetHeard();
					}
					AddInfo(FString::Printf(TEXT("Clue %d: %s"), I, *Told));
					TestTrue(FString::Printf(TEXT("Clue %d can be found by looking"), I), !Told.IsEmpty() && Left(I).bFound);
				}
				Wait(0.1f);
				TestTrue(TEXT("There is nothing more to find"), !Me->GetAtHand().StartsWith(TEXT("look")));
				for (size_t I = 0; I < Court.list.size(); ++I) { if (Court.list[I].id == 90001) { Court.list.erase(Court.list.begin() + static_cast<std::ptrdiff_t>(I)); break; } }
			}

			// Give the player a horse and a dog, and then a gryphon, and go out on them.
			TActorIterator<AHorizonKept> Herd(World);
			if (TestTrue(TEXT("Something minds the animals"), static_cast<bool>(Herd)))
			{
				hz::Animals& All = const_cast<hz::Animals&>(Sim->GetRegion()->kept());
				const int32 Today = static_cast<int32>(Sim->GetRegion()->now() / hz::kDay);
				auto Give = [&](hz::Kin Kind, const char* Name)
				{
					hz::Animal A;
					A.id = All.next++;
					A.kind = Kind;
					A.name = Name;
					A.owner = hz::kPlayerSoul;
					A.born = Today - 1000;
					A.trust = A.skill = 90.f;
					A.with = true;
					All.list.push_back(A);
					return A.id;
				};
				auto Out = [&](double Away)
				{
					// Somewhere dry and open, away from town.
					FVector Spot = Feet;
					for (int32 I = 40; I < 900; ++I)
					{
						Spot = FVector(Feet.X, Feet.Y, 0) + FRotator(0, I * 137.5, 0).Vector() * 3000.0 * FMath::Sqrt(double(I));
						if (Sim->GetDistanceToTown(Spot) > Away && Sim->GetLandHeight(Spot) > Sim->GetWaterHeight(Spot) + 100.f && Sim->GetTreeChance(Spot) < 0.05f) { break; }
					}
					Spot.Z = Sim->GetLandHeight(Spot) + Half + 10.f;
					Me->TeleportTo(Spot, FRotator::ZeroRotator, false, true);
					Mind->SetControlRotation(FRotator::ZeroRotator);
					for (TActorIterator<AHorizonCountryside> Land(World); Land; ++Land) { Land->Settle(Spot); }
					Wait(0.5f);
				};
				TestTrue(FString::Printf(TEXT("People keep animals (%d near the player)"), Herd->GetCount()), Herd->GetCount() > 0);
				const int32 Dog = Give(hz::Kin::Dog, "Biscuit"), Horse = Give(hz::Kin::Horse, "Clover");
				Out(9000.0);
				FVector There;
				TestTrue(TEXT("The dog comes along"), Herd->FindPet(Dog, There) && FVector::Dist2D(There, Me->GetActorLocation()) < 600.0);
				TestTrue(TEXT("The horse comes along"), Herd->FindPet(Horse, There) && FVector::Dist2D(There, Me->GetActorLocation()) < 800.0);
				auto Stride = [&](float Seconds) { const FVector From = Me->GetActorLocation(); Pass(Seconds, [&] { Me->AddMovementInput(FVector::ForwardVector, 1.f); }); return FVector::Dist2D(From, Me->GetActorLocation()); };
				const double Walked = Stride(1.5f);
				AddInfo(Sim->Ride(Horse));
				int32 Under = -1;
				if (TestTrue(TEXT("The player gets on the horse"), Sim->GetMount(Under) && Under == Horse))
				{
					const double Rode = Stride(1.5f);
					TestTrue(FString::Printf(TEXT("Riding is faster (%.1f m on foot, %.1f m on the horse)"), Walked / 100.0, Rode / 100.0), Rode > Walked * 1.4);
					TestTrue(TEXT("The horse is under the player"), Herd->FindPet(Horse, There) && FVector::Dist2D(There, Me->GetActorLocation()) < 60.0);
					TestTrue(FString::Printf(TEXT("The dog keeps up (%.1f m behind)"), Herd->FindPet(Dog, There) ? FVector::Dist2D(There, Me->GetActorLocation()) / 100.0 : -1.0), Herd->FindPet(Dog, There) && FVector::Dist2D(There, Me->GetActorLocation()) < 900.0);
				}
				Sim->Ride(-1);
				Wait(0.2f);
				TestFalse(TEXT("The player gets down again"), Sim->GetMount(Under));
				const int32 Gryphon = Give(hz::Kin::Gryphon, "Storm");
				AddInfo(Sim->Ride(Gryphon));
				Wait(0.3f);
				Me->Leap();
				Wait(3.f);
				const double High = Me->GetActorLocation().Z - Sim->GetLandHeight(Me->GetActorLocation());
				TestTrue(FString::Printf(TEXT("The gryphon takes the player up (%.0f m)"), High / 100.0), Me->IsAloft() && High > 1200.0);
				Me->EndLeap();
				Mind->SetControlRotation(FRotator(-60, 0, 0));
				Pass(8.f, [&] { if (Me->IsAloft()) { Me->AddMovementInput(Me->GetViewRotation().Vector(), 1.f); } });
				const double Low = Me->GetActorLocation().Z - Half - FMath::Max(Sim->GetLandHeight(Me->GetActorLocation()), Sim->GetWaterHeight(Me->GetActorLocation()));
				TestTrue(FString::Printf(TEXT("It comes down again (%.1f m over the ground)"), Low / 100.0), !Me->IsAloft() && Low < 300.0);
				Sim->Ride(-1);
			}

			// Nobody listens here, but every sound says how loud it means to be.
			TActorIterator<AHorizonSound> Ears(World);
			if (TestTrue(TEXT("There is sound"), static_cast<bool>(Ears) && Ears->IsReady()))
			{
				using hz::noise::Bed;
				using hz::noise::Hit;
				TestTrue(FString::Printf(TEXT("Hooves are heard (%d)"), Ears->GetHeard(Hit::Hoof)), Ears->GetHeard(Hit::Hoof) > 3);
				TestTrue(FString::Printf(TEXT("The anvil rings (%d)"), Ears->GetHeard(Hit::Anvil)), Ears->GetHeard(Hit::Anvil) > 2);
				FHorizonWeather Storm;
				Storm.Rain = Storm.Wind = 0.9f;
				Sim->ForceWeather(Storm);
				Wait(0.5f);
				const float Loud = Ears->GetBed(Bed::Rain);
				TestTrue(FString::Printf(TEXT("A storm is loud outside (rain %.2f, wind %.2f)"), Loud, Ears->GetBed(Bed::Wind)), Loud > 0.6f && Ears->GetBed(Bed::Wind) > 0.5f);
				Me->TeleportTo(Feet + Ahead * 450.0 + FVector(0, 0, Half + 20.f), Facing, false, true);
				Wait(0.6f);
				TestTrue(FString::Printf(TEXT("It is quieter under a roof (%.2f)"), Ears->GetBed(Bed::Rain)), Ears->GetBed(Bed::Rain) < Loud * 0.7f);
				Pass(1.f, [&] { Me->AddMovementInput(Ahead, 1.f); });
				TestTrue(FString::Printf(TEXT("The player's feet are heard (%d on stone, %d on wood, %d on grass)"), Ears->GetHeard(Hit::StepStone), Ears->GetHeard(Hit::StepWood), Ears->GetHeard(Hit::Step)), Ears->GetHeard(Hit::StepWood) > 0 && Ears->GetHeard(Hit::Step) > 1);
				Sim->StopForcingWeather();
			}

			// Up the front of the tavern, and onto its roof.
			{
				const FVector Aside(-Ahead.Y, Ahead.X, 0);
				double Best = 0.0;
				bool bUpThere = false;
				for (const double Off : { 260.0, -260.0, 380.0, -380.0 })
				{
					if (bUpThere) { break; }
					Me->TeleportTo(Feet + Aside * Off + FVector(0, 0, Half + 10.f), Facing, false, true);
					Wait(0.4f);
					Me->AddMovementInput(Ahead, 1.f);
					Me->Leap();
					FString Trail;
					int32 Count = 0;
					Pass(12.f, [&]
					{
						if (Count++ % 12 == 0)
						{
							const FVector Gone = Me->GetActorLocation() - FVector(0, 0, Half) - Feet;
							Trail += FString::Printf(TEXT("%.0f up, %.0f in, %.0f aside, %s%s. "), Gone.Z, Gone | Ahead, Gone | Aside, *Me->GetCharacterMovement()->GetMovementName(), Me->GetClimb()->IsHolding() ? TEXT(", holding") : Me->GetClimb()->IsBusy() ? TEXT(", pulling up") : TEXT(""));
						}
						Best = FMath::Max(Best, Me->GetActorLocation().Z - Half - Feet.Z);
						bUpThere |= Me->GetActorLocation().Z - Half - Feet.Z > 290.0 && Me->GetCharacterMovement()->IsMovingOnGround();
						if (!bUpThere) { Me->AddMovementInput(Ahead, 1.f); }
					});
					Me->EndLeap();
					AddInfo(Trail);
				}
				TestTrue(FString::Printf(TEXT("The player climbs onto a roof (%.0f cm up)"), Best), bUpThere);
				Me->TeleportTo(Feet + FVector(0, 0, Half + 5.f), Facing, false, true);
				Wait(0.5f);
			}

			// Set light to a crate with a broken lamp, put it out with a pail, and then let a fire take the house.
			TActorIterator<AHorizonReact> React(World);
			FHorizonWeather Calm;
			Calm.Wind = 0.1f;
			Sim->ForceWeather(Calm);
			Me->TeleportTo(Feet + FVector(0, 0, Half + 5.f), Facing, false, true);
			Wait(1.f);
			if (TestTrue(TEXT("Something minds what burns and spills"), static_cast<bool>(React) && React->GetWatchedCount() > 0))
			{
				using hz::react::Ware;
				AActor* Crate = React->Find(Ware::Crate);
				AActor* Lamp = React->Find(Ware::Lamp);
				AActor* Pail = React->Find(Ware::Pail);
				AActor* Jug = React->Find(Ware::Jug);
				AddInfo(FString::Printf(TEXT("%d loose things are watched: crate %d, lamp %d, pail %d, jug %d"), React->GetWatchedCount(), Crate != nullptr, Lamp != nullptr, Pail != nullptr, Jug != nullptr));
				if (TestTrue(TEXT("There is a crate, a lamp and a pail near the tavern"), Crate && Lamp && Pail))
				{
					// In the open street, away from any wall.
					const FVector Street = Feet - Ahead * 150.0;
					auto Move = [&](AActor* Thing, const FVector& To) { Thing->SetActorLocation(To, false, nullptr, ETeleportType::TeleportPhysics); };
					Move(Crate, Street + FVector(0, 0, 40));
					Wait(0.6f);
					Move(Lamp, Street + FVector(30, 30, 260));
					CastChecked<AStaticMeshActor>(Lamp)->GetStaticMeshComponent()->SetPhysicsLinearVelocity(FVector(0, 0, -600));
					Wait(1.f);
					TestEqual(TEXT("The lamp breaks and its oil is spilt"), React->GetPoolCount(), 1);
					TestTrue(TEXT("The glass is heard"), static_cast<bool>(Ears) && Ears->GetHeard(hz::noise::Hit::Smash) > 0);
					Wait(12.f);
					TestTrue(TEXT("The crate catches fire"), React->IsBurning(Crate));
					React->Hold(Pail);
					TestTrue(TEXT("The pail is full"), React->GetHint().Contains(TEXT("pail of water")));
					TestTrue(TEXT("The pail pours"), React->Pour(Street + FVector(0, 0, 120) - Ahead * 200.0, (Ahead * 200.0 + FVector(0, 0, -100)).GetSafeNormal()));
					Wait(0.5f);
					TestFalse(TEXT("The water puts the crate out"), React->IsBurning(Crate));
					React->Hold(nullptr);

					const hz::Town* Burns = Sim->GetTown();
					auto Alight = [&] { int32 Count = 0; for (const hz::Place& Pl : Burns->places()) { Count += Pl.fire > 0.f ? 1 : 0; } return Count; };
					const int32 Before = Alight();
					const FVector Bar = Feet + Ahead * 450.0 + FVector(0, 0, 60);
					React->Spill(Bar, hz::react::Fill::Oil, 6.f, true);
					for (int32 I = 0; I < 30 && Alight() == Before; ++I) { Wait(1.f); if (I % 8 == 7) { React->Spill(Bar, hz::react::Fill::Oil, 4.f, true); } }
					TestTrue(TEXT("A fire on the floor takes the house"), Alight() > Before);
				}
			}
			Sim->StopForcingWeather();

			// A war that is not happening: an army in camp, a battle, and a gate that is shut.
			TActorIterator<AHorizonHosts> Hosts(World);
			if (TestTrue(TEXT("Something draws the war"), static_cast<bool>(Hosts)))
			{
				const int32 Here = Sim->GetTownIndex();
				float Turn = 0.f;
				const FVector Field = Hosts->GetField(Here, Turn);
				hz::Campaign War;
				War.holds.resize(static_cast<size_t>(Sim->GetTownCount()));
				for (int32 Side = 0; Side < 2; ++Side) { hz::Host Host; Host.side = static_cast<int8_t>(Side); Host.men = 120.f; Host.guns = 2; Host.at = static_cast<int16_t>(Here); War.hosts.push_back(Host); }
				Me->TeleportTo(Field + FVector(0, 0, Half + 10.f), Facing, false, true);
				Hosts->Pretend(War);
				Wait(0.3f);
				AddInfo(FString::Printf(TEXT("Two camps: %d soldiers and %d tents, carts and fires"), Hosts->GetCount(), Hosts->GetGearCount()));
				TestTrue(TEXT("Both armies are in camp"), Hosts->GetCount() > 50 && Hosts->GetGearCount() > 40);
				{
					// Anybody in the camp has something to say.
					const FVector Eye = Hosts->GetCamp(Here, 0) + FVector(0, 0, 165);
					Me->TeleportTo(Eye, Facing, false, true);
					Wait(0.3f);
					int32 Who = -1;
					for (int32 K = 0; K < 24 && Who < 0; ++K) { Who = Hosts->FindSoldier(Eye, FRotator(-10, K * 15.0, 0).Vector(), 2500.f); }
					FString Name, Deed;
					if (TestTrue(TEXT("A soldier can be spoken to"), Who >= 0 && Hosts->GetSoldier(Who, Name, Deed)))
					{
						const FString Said = Hosts->Use(Who);
						AddInfo(Name + TEXT(": ") + Said);
						TestTrue(TEXT("They answer"), Said.Len() > 10);
					}
				}
				hz::Clash Clash;
				Clash.town = static_cast<int16_t>(Here);
				Clash.at = static_cast<hz::Minute>(Sim->GetMinutes());
				War.clashes.push_back(Clash);
				Hosts->StopPretending();
				Hosts->Pretend(War, 14.f);
				Wait(0.3f);
				AddInfo(FString::Printf(TEXT("A battle: %d soldiers, %d fighting, %d down"), Hosts->GetCount(), Hosts->GetFightingCount(), Hosts->GetFallenCount()));
				TestTrue(TEXT("They fight"), Hosts->GetFightingCount() > 40);
				TestTrue(TEXT("Some fall"), Hosts->GetFallenCount() > 3 && Hosts->GetFallenCount() < 90);
				TestTrue(TEXT("The battle is heard"), static_cast<bool>(Ears) && Ears->GetHeard(hz::noise::Hit::Clash) > 0);

				// The player takes a place in the front line.
				War.sworn = 0;
				War.part = static_cast<int8_t>(hz::WarDeed::Line);
				War.partSide = 0;
				Hosts->StopPretending();
				Hosts->Pretend(War, 9.f);
				Wait(0.1f);
				FVector Enemy = Field;
				Me->TeleportTo(Field + FVector(0, 0, Half + 10.f), Facing, false, true);
				Wait(0.1f);
				const FVector Ours = -FRotator(0, Turn, 0).Vector();
				if (TestTrue(TEXT("The player is armed"), Hosts->IsArmed()) && TestTrue(TEXT("There are enemies"), Hosts->FindNear(Field, false, Enemy) >= 0))
				{
					auto Stand = [&](const FVector& At) { Me->TeleportTo(FVector(At.X, At.Y, FMath::Max<double>(At.Z, Sim->GetLandHeight(At)) + Half + 5.f), Facing, false, true); };
					Stand(Enemy + Ours * 170.0);
					Hosts->Guard(true);
					Mind->SetControlRotation((-Ours).Rotation());
					for (int32 I = 0; I < 40 && Hosts->GetBlocked() == 0 && Hosts->GetBlows() < 3; ++I) { Wait(0.25f); }
					AddInfo(FString::Printf(TEXT("Behind a shield: %d blows stopped, %d landed"), Hosts->GetBlocked(), Hosts->GetBlows()));
					TestTrue(TEXT("Somebody comes for the player"), Hosts->GetBlocked() + Hosts->GetBlows() > 0);
					TestTrue(TEXT("A shield stops some of it"), Hosts->GetBlocked() > 0);
					Hosts->Guard(false);
					for (int32 I = 0; I < 12 && Hosts->GetFelled() == 0; ++I)
					{
						const FVector Eye = Me->GetActorLocation() + FVector(0, 0, 75);
						if (Hosts->FindNear(Eye, false, Enemy) < 0) { break; }
						Stand(Enemy + Ours * 150.0);
						const FVector From = Me->GetActorLocation() + FVector(0, 0, 75);
						Hosts->Strike(From, (Enemy + FVector(0, 0, 110) - From).GetSafeNormal());
						Wait(0.7f);
					}
					TestTrue(TEXT("A spear brings somebody down"), Hosts->GetFelled() > 0);
					FVector Lies;
					if (const int32 Fallen = Hosts->FindNear(Me->GetActorLocation(), true, Lies); TestTrue(TEXT("Somebody is down"), Fallen >= 0))
					{
						Stand(Lies - Ours * 80.0);
						Wait(0.1f);
						Hosts->Use(Fallen);
						Wait(2.6f);
						AddInfo(FString::Printf(TEXT("Helping: %d up again, %.0f cm from them, %d blows"), Hosts->GetSaved(), FVector::Dist2D(Me->GetActorLocation(), Lies), Hosts->GetBlows()));
						TestTrue(TEXT("Somebody who is down can be helped"), Hosts->GetSaved() > 0);
					}
					// The other side's horses come for whoever is in the line.
					Hosts->StopPretending();
					Sim->MinutesPerSecond = 0.2f;
					Hosts->Pretend(War, 12.3f);
					Wait(0.1f);
					Stand(Field + Ours * 150.0 + FRotator(0, Turn, 0).RotateVector(FVector(0, 1200, 0)));
					int32 Most = 0;
					for (int32 I = 0; I < 70 && Hosts->GetRidden() == 0; ++I) { Wait(0.2f); Most = FMath::Max(Most, Hosts->GetCharging()); }
					Sim->MinutesPerSecond = 0.f;
					AddInfo(FString::Printf(TEXT("A charge: %d at a gallop, %d through the player, %d still fighting"), Most, Hosts->GetRidden(), Hosts->GetFightingCount()));
					TestTrue(TEXT("Horsemen charge"), Most > 5);
					TestTrue(TEXT("They ride at the player"), Hosts->GetRidden() > 0);

					War.part = static_cast<int8_t>(hz::WarDeed::Bow);
					Hosts->StopPretending();
					Hosts->Pretend(War, 9.f);
					Wait(0.1f);
					Stand(Field + Ours * 2000.0);
					for (int32 I = 0; I < 10 && Hosts->GetFelled() == 0; ++I)
					{
						Wait(1.7f);
						const FVector From = Me->GetActorLocation() + FVector(0, 0, 75);
						if (Hosts->FindNear(From, false, Enemy) >= 0) { Hosts->Strike(From, (Enemy + FVector(0, 0, 115) - From).GetSafeNormal()); }
					}
					TestTrue(TEXT("An arrow finds somebody"), Hosts->GetFelled() > 0);
				}
				War.part = War.partSide = War.sworn = -1;
				War.clashes[0].storm = true;
				Hosts->StopPretending();
				Hosts->Pretend(War, 14.f);
				Wait(0.3f);
				FVector Ladder, Out;
				TestTrue(TEXT("Ladders go up against the wall"), Hosts->GetLadder(Ladder, Out));

				// Up there, with the town, while they come.
				War.part = static_cast<int8_t>(hz::WarDeed::Line);
				War.partSide = static_cast<int8_t>(1 - War.clashes[0].side);
				Sim->MinutesPerSecond = 0.2f;
				Hosts->StopPretending();
				Hosts->Pretend(War, 8.f);
				Wait(0.3f);
				if (FVector Post; TestTrue(TEXT("There is a place on the wall"), Hosts->GetPost(Post)))
				{
					Me->TeleportTo(Post + FVector(0, 0, Half + 6.f), Facing, false, true);
					Wait(0.4f);
					AddInfo(FString::Printf(TEXT("On the wall, %.0f cm from the spot, %.1f m up: %s"), FVector::Dist(Me->GetActorLocation() - FVector(0, 0, Half), Post), (Post.Z - Sim->GetLandHeight(Post)) / 100.0, *Hosts->GetOrders()));
					TestTrue(TEXT("The wall can be stood on"), FMath::Abs(Me->GetActorLocation().Z - Half - Post.Z) < 40.0 && Hosts->IsArmed());
					int32 Over = 0;
					Pass(30.f, [&]
					{
						Over = FMath::Max(Over, Hosts->GetOverCount());
						const FVector From = Me->GetActorLocation() + FVector(0, 0, 75);
						if (Hosts->FindNear(From, false, Enemy) < 0) { return; }
						Mind->SetControlRotation((Enemy + FVector(0, 0, 110) - From).Rotation());
						if (Over > 0) { Hosts->Strike(From, (Enemy + FVector(0, 0, 110) - From).GetSafeNormal()); }
					});
					AddInfo(FString::Printf(TEXT("On the wall: %d came over, %d down, %d blows landed"), Over, Hosts->GetFelled(), Hosts->GetBlows()));
					TestTrue(TEXT("They come over the wall"), Over > 0);
					TestTrue(TEXT("They can be thrown back"), Hosts->GetFelled() > 0);
					FString What, Deed;
					if (TestTrue(TEXT("A ladder can be reached"), Hosts->GetSoldier(9000, What, Deed)))
					{
						Me->TeleportTo(Post + FVector(0, 0, Half + 6.f), Facing, false, true);
						AddInfo(What + TEXT(": ") + Deed);
						Hosts->Use(9000);
						Wait(2.7f);
						TestEqual(TEXT("And pushed away"), Hosts->GetPushed(), 1);
					}
				}

				// And over it from outside, by hand, with whoever is storming it.
				War.part = static_cast<int8_t>(hz::WarDeed::Line);
				War.sworn = War.partSide = War.clashes[0].side;
				Hosts->StopPretending();
				Hosts->Pretend(War, 7.f);
				Wait(0.3f);
				if (FVector Base; TestTrue(TEXT("There is a ladder to run to"), Hosts->GetLadder(Base, Out)))
				{
					const FVector Under = Base + Out * 130.0;
					Me->TeleportTo(FVector(Under.X, Under.Y, Sim->GetLandHeight(Under) + Half + 5.f), (-Out).Rotation(), false, true);
					Mind->SetControlRotation((-Out).Rotation());
					Wait(0.2f);
					AddInfo(Hosts->GetOrders());
					TestTrue(TEXT("Armed, at the foot of the wall"), Hosts->IsArmed() && !Hosts->IsOver());
					const float Begun = Hosts->GetBlows();
					FString Trail;
					Me->AddMovementInput(-Out, 1.f);
					Me->Leap();
					for (int32 Count = 0; Count < 14 && !Hosts->IsOver(); ++Count)
					{
						Pass(1.f, [&] { if (!Hosts->IsOver()) { Me->AddMovementInput(-Out, 1.f); } });
						const FVector Gone = Me->GetActorLocation() - FVector(0, 0, Half) - Base;
						Trail += FString::Printf(TEXT("%.0f up, %.0f in, %s. "), Gone.Z, Gone | -Out, Me->GetClimb()->IsBusy() ? TEXT("climbing") : *Me->GetCharacterMovement()->GetMovementName());
					}
					Me->EndLeap();
					Wait(0.5f);
					AddInfo(FString::Printf(TEXT("Up the wall: %s%s, %.0f blows on the way"), *Trail, Hosts->IsOver() ? TEXT("over") : TEXT("not over"), Hosts->GetBlows() - Begun));
					TestTrue(TEXT("The wall can be climbed"), Hosts->IsOver());
					const int32 Were = Hosts->GetFelled();
					Hosts->Guard(true);
					Pass(6.f, [&] { if (Hosts->FindNear(Me->GetActorLocation(), false, Enemy) >= 0) { Mind->SetControlRotation((Enemy + FVector(0, 0, 110) - Me->GetActorLocation() - FVector(0, 0, 75)).Rotation()); } });
					Hosts->Guard(false);
					Pass(10.f, [&]
					{
						const FVector From = Me->GetActorLocation() + FVector(0, 0, 75);
						if (Hosts->FindNear(From, false, Enemy) < 0) { return; }
						Mind->SetControlRotation((Enemy + FVector(0, 0, 110) - From).Rotation());
						Hosts->Strike(From, (Enemy + FVector(0, 0, 110) - From).GetSafeNormal());
					});
					AddInfo(FString::Printf(TEXT("On their wall: %d blows kept off, %d felt, %d of them down"), Hosts->GetBlocked(), Hosts->GetBlows(), Hosts->GetFelled() - Were));
					TestTrue(TEXT("Whoever holds the wall fights back"), Hosts->GetBlocked() + Hosts->GetBlows() > 0);
					TestTrue(TEXT("And can be beaten"), Hosts->GetFelled() > Were);
				}
				Sim->MinutesPerSecond = 0.f;
				War.part = War.partSide = War.sworn = -1;

				War.clashes.clear();
				War.hosts.clear();
				War.holds[static_cast<size_t>(Here)].shut = true;
				Hosts->StopPretending();
				Hosts->Pretend(War);
				Wait(0.1f);
				if (TestTrue(TEXT("The town has gates"), Hosts->GetGateCount() > 0))
				{
					FVector Gate;
					Hosts->GetGate(0, Gate, Out);
					const FVector Aside = FVector(-Out.Y, Out.X, 0);
					auto Blocked = [&](double Off) { FHitResult In; return World->LineTraceSingleByObjectType(In, Gate + Out * 300.0 + Aside * Off + FVector(0, 0, 120), Gate - Out * 300.0 + Aside * Off + FVector(0, 0, 120), FCollisionObjectQueryParams(ECC_WorldStatic)); };
					TestTrue(TEXT("The gate is shut"), Hosts->AreGatesShut() && Blocked(-60.0));
					TestFalse(TEXT("The little door in it is open"), Blocked(55.0));
					Hosts->StopPretending();
					Wait(0.1f);
					TestFalse(TEXT("The gate opens again"), Hosts->AreGatesShut() || Blocked(-60.0));
				}
				Hosts->StopPretending();

				// And one that is: both armies outside the town, and the player gives their word and keeps it.
				hz::Campaign& Real = const_cast<hz::Campaign&>(Sim->GetRegion()->campaign());
				hz::Strife& Quarrel = const_cast<hz::Strife&>(Sim->GetRegion()->strife());
				const hz::Campaign Before = Real;
				const hz::Reign Reign = Quarrel.reign;
				const float Evening = Sim->GetHour();
				Sim->SkipToHour(9.7f);
				Quarrel.reign = hz::Reign::War;
				Real.hosts.clear();
				Real.clashes.clear();
				for (int32 Side = 0; Side < 2; ++Side) { hz::Host Host; Host.side = static_cast<int8_t>(Side); Host.men = 150.f; Host.captain = "Joss Fenwick"; Host.at = Host.to = static_cast<int16_t>(Here); Real.hosts.push_back(Host); }
				const hz::Minute Today = static_cast<hz::Minute>(Sim->GetMinutes());
				Clash.storm = false;
				Clash.at = Today - Today % hz::kDay + 600;
				Real.clashes.push_back(Clash);
				Real.sworn = 0;
				const FVector Place = Field - FRotator(0, Turn, 0).Vector() * 3400.0;
				Me->TeleportTo(FVector(Place.X, Place.Y, Sim->GetLandHeight(Place) + Half + 5.f), Facing, false, true);
				Wait(0.3f);
				TestTrue(TEXT("The player has come to the army"), Sim->GetRegion()->playerOutside() && Sim->GetRegion()->playerTown() == Here);
				const TArray<FHorizonSheet> Sheets = Sim->GetDoings(-1, -1, Me->GetActorLocation());
				const int32 Sheet = Sheets.IndexOfByPredicate([](const FHorizonSheet& S) { return S.Title == TEXT("The war"); });
				const int32 Deed = Sheets.IsValidIndex(Sheet) ? Sheets[Sheet].Labels.Find(TEXT("Stand in the front line")) : INDEX_NONE;
				if (TestTrue(TEXT("The player can promise to stand in the line"), Deed != INDEX_NONE))
				{
					AddInfo(Sim->DoThis(Sheet, Deed));
					TestEqual(TEXT("They are expected"), static_cast<int32>(Real.part), static_cast<int32>(hz::WarDeed::Line));
					const int32 Fought = Real.battles;
					Wait(0.1f);
					AddInfo(Hosts->GetOrders());
					TestTrue(TEXT("They are told where to be"), !Hosts->GetOrders().IsEmpty());
					Sim->MinutesPerSecond = 1.f;
					FString Told;
					Pass(52.f, [&] { if (const FString& Now = Me->GetHeard(); !Now.IsEmpty() && Now != Told) { Told = Now; AddInfo(Now); } });
					Sim->MinutesPerSecond = 0.f;
					TestTrue(TEXT("The battle was fought, and the player was in it"), Real.battles == Fought + 1 && Real.part < 0);
				}
				Real = Before;
				Quarrel.reign = Reign;

				// Five wolves, a stick, and nobody else.
				Me->TeleportTo(FVector(Field.X, Field.Y, Sim->GetLandHeight(Field) + Half + 5.f), Facing, false, true);
				Wait(0.2f);
				Beasts->Stage(static_cast<int32>(hz::Beast::Wolf), 5, Field + FVector(1500, 0, 0));
				FVector Wolf = Field;
				auto Aim = [&] { if (Beasts->FindNear(Me->GetActorLocation(), Wolf) >= 0) { Mind->SetControlRotation((Wolf + FVector(0, 0, 45) - Me->GetActorLocation() - FVector(0, 0, 75)).Rotation()); } };
				Me->FindComponentByClass<UHorizonClimb>()->LetGo();
				Beasts->Guard(true);
				Pass(14.f, [&] { if (Beasts->GetBlocked() < 2) { Aim(); } });
				Beasts->Guard(false);
				AddInfo(FString::Printf(TEXT("Wolves: %d drawn, %d bites kept off, %d felt, %s"), Beasts->GetCount(), Beasts->GetBlocked(), Beasts->GetBlows(), *Beasts->GetOrders()));
				TestTrue(TEXT("They are seen, and come for the player"), Beasts->IsFighting() && Beasts->GetCount() == 5 && Beasts->GetBlocked() + Beasts->GetBlows() > 0);
				TestTrue(TEXT("They can be kept off"), Beasts->GetBlocked() > 0);
				Pass(45.f, [&] { if (Beasts->IsFighting()) { Aim(); Me->Throw(); } });
				AddInfo(FString::Printf(TEXT("%d of them are down after %.0f s, and %d bites were felt"), Beasts->GetFelled(), Beasts->GetAge(), Beasts->GetBlows()));
				TestTrue(TEXT("The pack is beaten"), !Beasts->IsFighting() && Beasts->GetFelled() >= 2);
				if (static_cast<bool>(Ears)) { TestTrue(TEXT("They are heard"), Ears->GetHeard(hz::noise::Hit::Howl) > 0 && Ears->GetHeard(hz::noise::Hit::Yelp) > 1); }

				// And something that is best met with both feet moving.
				Beasts->Stage(static_cast<int32>(hz::Beast::Boar), 1, Field + FVector(1400, 0, 0));
				int32 Charges = 0;
				bool bWarned = false;
				Pass(20.f, [&] { Aim(); const bool bWarns = Beasts->GetWarning() >= 0.f; Charges += bWarns && !bWarned; bWarned = bWarns; if (Beasts->GetWarning() > 0.9f || Beasts->IsAnyStriking()) { Me->AddMovementInput(Me->GetActorRightVector(), 1.f); } });
				AddInfo(FString::Printf(TEXT("A boar, sidestepped: %d charges in 20 seconds, and %d hit"), Charges, Beasts->GetBlows()));
				TestTrue(TEXT("A charge can be stepped out of"), Charges > 1 && Beasts->GetBlows() * 2 <= Charges);
				Beasts->Forget();

				// Robbers, who would rather be paid.
				hz::Region& Lands = const_cast<hz::Region&>(*Sim->GetRegion());
				using EWhy = hz::Region::Quarrel;
				auto Purse = [&]() -> float& { const hz::Town* Town = Sim->GetTown(Sim->GetRegion()->playerTown()); return const_cast<hz::Household&>(Town->households()[static_cast<size_t>(Town->people()[static_cast<size_t>(Town->player())].household)]).coin; };
				auto Heal = [&] { const hz::Town* Town = Sim->GetTown(Sim->GetRegion()->playerTown()); const_cast<hz::Person&>(Town->people()[static_cast<size_t>(Town->player())]).injury = 0.f; };
				auto Meet = [&](EWhy Why, int32 Who, int32 Many) { hz::Region::Foes Them; Them.why = Why; Them.who = Who; Them.power = Who >= 0 ? -1 : 0; Them.count = static_cast<int16_t>(Many); Them.until = MAX_int32; Them.asks = 20.f; Lands.quarrel(Them); };
				auto Fists = [&] { if (Beasts->IsFighting()) { Aim(); Beasts->Guard(Beasts->GetWarning() > 0.5f || Beasts->IsAnyStriking()); Me->Throw(); } };
				Me->TeleportTo(FVector(Field.X, Field.Y, Sim->GetLandHeight(Field) + Half + 5.f), Facing, false, true);
				Beasts->SetPeace(false);
				Purse() = 100.f;
				Meet(EWhy::Robbers, -1, 3);
				Wait(6.f);
				AddInfo(Beasts->GetDare() + TEXT(" ") + Beasts->GetOrders());
				TestTrue(TEXT("Robbers come up and ask for money first"), Beasts->IsFighting() && Beasts->IsPeople() && Beasts->GetCount() == 3 && Beasts->GetBlows() == 0 && !Beasts->GetDare().IsEmpty());
				Me->Choose(3);
				AddInfo(Me->GetHeard());
				TestTrue(TEXT("They take it, and go"), !Beasts->IsFighting() && FMath::IsNearlyEqual(Purse(), 80.f) && Lands.foes().why == EWhy::None);
				Beasts->Forget();
				Meet(EWhy::Robbers, -1, 2);
				Wait(1.f);
				Pass(50.f, Fists);
				Beasts->Guard(false);
				AddInfo(FString::Printf(TEXT("Two robbers: %d down after %.0f s, %d blows felt, %d kept off. %s"), Beasts->GetFelled(), Beasts->GetAge(), Beasts->GetBlows(), Beasts->GetBlocked(), *Me->GetHeard()));
				TestTrue(TEXT("Or they are driven off"), !Beasts->IsFighting() && Lands.foes().why == EWhy::None && Beasts->GetFelled() >= 1);
				Beasts->Forget();
				Heal();

				// In the town: some people who were sent, and then a fight that the player picks.
				Me->TeleportTo(Feet + FVector(0, 0, Half + 5.f), Facing, false, true);
				Wait(0.3f);
				Meet(EWhy::Sent, -1, 2);
				Wait(5.f);
				AddInfo(Beasts->GetDare());
				TestTrue(TEXT("Whoever a power has sent finds the player in the street"), Beasts->IsFighting() && Beasts->IsPeople() && Beasts->GetCount() == 2);
				Pass(50.f, Fists);
				Beasts->Guard(false);
				AddInfo(FString::Printf(TEXT("Two toughs in the street: %d down after %.0f s. %s"), Beasts->GetFelled(), Beasts->GetAge(), *Me->GetHeard()));
				TestTrue(TEXT("That can be fought out in the street"), !Beasts->IsFighting() && Lands.foes().why == EWhy::None);
				Beasts->Forget();
				Heal();
				Me->TeleportTo(Feet + FVector(0, 0, Half + 5.f), Facing, false, true);
				bool bSquared = false;
				for (int32 K = 0, Asked = 0; K < Sim->GetStanding().Num() && Asked < 12 && !bSquared; ++K)
				{
					const FHorizonStanding Other = Sim->GetStanding()[K];
					const hz::Person& P = Sim->GetTown()->people()[static_cast<size_t>(Other.Id)];
					if (P.business < 0 || Other.bWalking || P.trait[hz::Courage] < 0.f) { continue; }
					const FHorizonStanding* There = &Other;
					bool bRoom = false;
					for (int32 Round = 0; Round < 360 && !bRoom; Round += 45) { bRoom = Me->TeleportTo(There->Location + FRotator(0, Round, 0).Vector() * 130.0 + FVector(0, 0, Half + 5.f), Facing); }
					if (!bRoom) { continue; }
					++Asked;
					Wait(0.1f);
					const TArray<FHorizonSheet> Ways = Sim->GetDoings(Other.Id, -1, Me->GetActorLocation());
					const int32 Cruel = Ways.IndexOfByPredicate([](const FHorizonSheet& S) { return S.Labels.Contains(TEXT("Start a fight")); });
					if (Cruel == INDEX_NONE) { continue; }
					AddInfo(Sim->DoThis(Cruel, Ways[Cruel].Labels.Find(TEXT("Start a fight"))));
					bSquared = Lands.foes().why == EWhy::Brawl;
				}
				if (TestTrue(TEXT("Somebody will fight"), bSquared))
				{
					const int32 Whom = Lands.foes().who;
					Wait(0.3f);
					TestTrue(TEXT("They square up"), Beasts->IsFighting() && Beasts->IsPeople() && Beasts->GetCount() == 1);
					Pass(40.f, Fists);
					Beasts->Guard(false);
					const float Hurt = Sim->GetTown()->people()[static_cast<size_t>(Whom)].injury;
					AddInfo(FString::Printf(TEXT("A fistfight: %d felt, %d kept off, and they are hurt %.2f. %s"), Beasts->GetBlows(), Beasts->GetBlocked(), Hurt, *Me->GetHeard()));
					TestTrue(TEXT("It is over, and they will feel it tomorrow"), !Beasts->IsFighting() && Lands.foes().why == EWhy::None && Hurt > 0.1f);
				}
				Heal();
				Beasts->SetPeace(true);
				Beasts->Forget();
				Sim->SkipToHour(Evening);
				Me->TeleportTo(Feet + FVector(0, 0, Half + 5.f), Facing, false, true);
				Wait(0.3f);
			}
		}

		TActorIterator<AHorizonSky> Sky(World);
		if (TestTrue(TEXT("There is a sky"), static_cast<bool>(Sky)) && TestNotNull(TEXT("There is a sun"), Sky->GetSun()))
		{
			TestTrue(TEXT("There are stars"), Sky->HasStars());
			TestEqual(TEXT("Both moons and the ring are in the sky"), Sky->GetMoonCount(), 3);
			TestTrue(TEXT("The sun is high at noon"), AHorizonSky::SunDirection(12.f).Z > 0.7);
			TestTrue(TEXT("The sun is down at midnight"), AHorizonSky::SunDirection(0.f).Z < -0.7);
			Sky->Tick(0.f);  // the conversation took a minute or two
			const FVector Light = Sky->GetSun()->GetActorForwardVector(), Wanted = -AHorizonSky::SunDirection(Sim->GetHour());
			TestTrue(TEXT("Sunlight follows the town clock"), (Light | Wanted) > 0.999);
			// Some nights are bright enough to travel by, and some are not.
			const float Evening = Sim->GetHour();
			Sim->SkipToHour(23.9f);
			Sky->ForceStage(0.5f);
			Sky->Tick(0.f);
			const float Full = Sky->GetMoonlight();
			Sky->ForceStage(0.f);
			Sky->Tick(0.f);
			TestTrue(FString::Printf(TEXT("Full moons are bright (%.2f) and new ones dark (%.2f)"), Full, Sky->GetMoonlight()), Full > 2.f && Sky->GetMoonlight() < 0.05f);
			Sky->ForceStage(-1.f);
			TestTrue(TEXT("The great moon is nearly full on the first nights"), FMath::Abs(AHorizonSky::GetStage(1440.0, false) - 0.5f) < 0.06f);
			Sim->SkipToHour(Evening);
			Sky->Tick(0.f);
			Sim->ForceMana(-0.9f);
			Sky->Tick(0.f);
			const double Crooked = Sky->GetSun()->GetActorForwardVector() | Light;
			TestTrue(FString::Printf(TEXT("Shadows fall slightly wrong when the Mana is Dark (%.3f)"), Crooked), Crooked < 0.99 && Crooked > 0.85);
			Sim->ForceMana({});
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
