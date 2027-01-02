#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HorizonClimb.h"
#include "HorizonCountry.h"
#include "HorizonBeasts.h"
#include "HorizonCountryside.h"
#include "HorizonEvidence.h"
#include "HorizonTownPreview.h"
#include "HorizonTownSubsystem.h"
#include "HorizonWalker.h"

// Walks out of the starting town, looks at the land, swims, and arrives in another settlement on foot.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHorizonCountryTest, "Horizon.Country.Walks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FHorizonCountryTest::RunTest(const FString& Parameters)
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
	TActorIterator<AHorizonCountryside> Land(World);
	TActorIterator<AHorizonBeasts> Wild(World);
	if (TestTrue(TEXT("Something minds the wild animals"), static_cast<bool>(Wild))) { Wild->SetPeace(true); }
	if (TestTrue(TEXT("There is a country"), Sim && Sim->HasTown()) && TestTrue(TEXT("Something draws it"), static_cast<bool>(Land)))
	{
		TestTrue(FString::Printf(TEXT("There are several settlements (%d)"), Sim->GetTownCount()), Sim->GetTownCount() >= 5);
		TestTrue(FString::Printf(TEXT("Land (%d squares), trees (%d) and grass (%d) are drawn"), Land->GetPatchCount(), Land->GetTreeCount(), Land->GetGrassCount()), Land->GetPatchCount() > 50 && Land->GetTreeCount() > 100 && Land->GetGrassCount() > 1000);

		APlayerController* Mind = World->SpawnActor<APlayerController>();
		Mind->SetAsLocalPlayerController();
		// Just inside the western gate, on the road. Everywhere else a fence stands in the way.
		const FVector Home = Sim->GetTownOrigin(Sim->GetHomeIndex());
		FVector Start = Home + FVector(300, 17100, 0);
		AHorizonWalker* Me = World->SpawnActor<AHorizonWalker>(Start + FVector(0, 0, 120), FRotator(0, 180, 0));
		if (TestNotNull(TEXT("The player appears"), Me))
		{
			Mind->Possess(Me);
			Mind->SetControlRotation(FRotator(0, 180, 0));
			const float Half = Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			auto Feet = [&] { return Me->GetActorLocation() - FVector(0, 0, Half); };
			Wait(1.f);
			// Over the fence, by hand, well away from the gate.
			Me->TeleportTo(Home + FVector(300, 17700, Half + 20.f), FRotator(0, 180, 0), false, true);
			Wait(0.5f);
			const double Floor = Feet().Z;
			double Top = Floor;
			bool bHeld = false;
			Me->AddMovementInput(FVector(-1, 0, 0), 1.f);
			Me->Leap();
			Pass(8.f, [&]
			{
				if (Sim->GetDistanceToTown(Feet()) < 300.f) { Me->AddMovementInput(FVector(-1, 0, 0), 1.f); }
				bHeld |= Me->GetClimb()->IsBusy();  // the edge of the planks behind it will do as well
				Top = FMath::Max(Top, Feet().Z);
			});
			Me->EndLeap();
			TestTrue(TEXT("The player gets a hand on the fence"), bHeld);
			TestTrue(FString::Printf(TEXT("The player gets to the top of it (%.0f cm up)"), Top - Floor), Top - Floor > 300.0);
			TestTrue(FString::Printf(TEXT("The player comes down outside (%.0f cm beyond it)"), Sim->GetDistanceToTown(Feet())), Sim->GetDistanceToTown(Feet()) > 100.f);
			TestFalse(TEXT("The player's hands are free again"), Me->GetClimb()->IsBusy());
			Me->TeleportTo(Start + FVector(0, 0, 120), FRotator(0, 180, 0), false, true);
			Wait(1.f);
			// Straight west for ten seconds: over the edge of the town and into the open.
			double Lowest = 1e9, Highest = -1e9;
			Pass(10.f, [&]
			{
				Me->AddMovementInput(FVector(-1, 0, 0), 1.f);
				const float Out = Sim->GetDistanceToTown(Feet());
				if (Out > 50.f) { const double Gap = Feet().Z - Sim->GetLandHeight(Feet()); Lowest = FMath::Min(Lowest, Gap); Highest = FMath::Max(Highest, Gap); }
			});
			const float Out = Sim->GetDistanceToTown(Feet());
			TestTrue(FString::Printf(TEXT("The player walks out of town (%.0f m beyond the edge)"), Out / 100.f), Out > 1200.f);
			TestTrue(FString::Printf(TEXT("Feet stay on the ground (%.0f to %.0f cm above it)"), Lowest, Highest), Lowest > -25.0 && Highest < 40.0);

			auto Goto = [&](const FVector& Spot, const TCHAR* What)
			{
				Me->TeleportTo(FVector(Spot.X, Spot.Y, FMath::Max(Sim->GetLandHeight(Spot), Sim->GetWaterHeight(Spot)) + Half + 20.f), Me->GetActorRotation(), false, true);
				Me->GetCharacterMovement()->StopMovementImmediately();
				Wait(1.5f);
				AddInfo(FString::Printf(TEXT("%s: feet %.0f cm above the land, %s, %s"), What, Feet().Z - Sim->GetLandHeight(Feet()), *Me->GetCharacterMovement()->GetMovementName(), *Sim->GetWhereabouts()));
			};

			// Every other settlement in turn: stand at its edge, then see that it is there.
			int32 Reached = 0;
			for (int32 I = 0; I < Sim->GetTownCount(); ++I)
			{
				if (I == Sim->GetHomeIndex()) { continue; }
				const FVector Corner = Sim->GetTownOrigin(I);
				const FVector Outside = Corner + FVector(-2500, 4000, 0);
				Goto(Outside, TEXT("Outside a settlement"));
				const bool bStands = Me->IsAfloat() || FMath::Abs(Feet().Z - Sim->GetLandHeight(Feet())) < 40.0;
				TestTrue(FString::Printf(TEXT("The ground holds outside settlement %d"), I), bStands);
				TestTrue(FString::Printf(TEXT("Settlement %d is standing"), I), Land->GetTowns().Contains(I));
				TestEqual(TEXT("The game knows which settlement is near"), Sim->GetTownIndex(), I);
				// Into the middle, wherever there is a street under the sky.
				FHitResult Hit;
				const FVector Middle = Corner + FVector(500, 4000, 0);
				if (World->LineTraceSingleByChannel(Hit, Middle + FVector(0, 0, 3000), Middle - FVector(0, 0, 500), ECC_Visibility)) { AddInfo(FString::Printf(TEXT("Inside: %s at %.0f cm"), *GetNameSafe(Hit.GetComponent()), Hit.Location.Z - Corner.Z)); ++Reached; }
				Me->TeleportTo(Middle + FVector(0, 0, Half + 700.f), Me->GetActorRotation(), false, true);
				Wait(2.f);
				TestFalse(FString::Printf(TEXT("The player has arrived in settlement %d (%s)"), I, *Sim->GetTownName()), Sim->GetPlayerPlace().IsEmpty());
				TArray<int32> Ids;
				TArray<FVector> Where;
				Sim->GetResidentLocations(Ids, Where);
				TestTrue(FString::Printf(TEXT("People live there (%d)"), Ids.Num()), Ids.Num() > 20);
				if (Ids.Num() > 0) { TestFalse(TEXT("They answer"), Sim->Talk(Ids[0], EHorizonTopic::Greeting).IsEmpty()); }
			}
			TestEqual(TEXT("Every settlement has solid ground"), Reached, Sim->GetTownCount() - 1);
			TestTrue(FString::Printf(TEXT("Settlements left behind are taken down (%d standing)"), Land->GetTowns().Num()), Land->GetTowns().Num() < Sim->GetTownCount() - 1);

			// Landmarks stand all about, and near ones can be touched.
			int32 Near = 0;
			for (const hz::Country::Landmark& L : Sim->GetCountry()->landmarks) { if (FVector::Dist2D(FVector(L.x, L.y, 0) * 100.0, Feet()) < 150000.0) { ++Near; } }
			TestTrue(FString::Printf(TEXT("Every landmark nearby is standing (%d of at least %d)"), Land->GetSightCount(), Near), Land->GetSightCount() >= FMath::Max(1, Near));
			for (const hz::Country::Landmark& L : Sim->GetCountry()->landmarks)
			{
				if (L.kind != static_cast<int>(hz::LandmarkKind::Tomb) && L.kind != static_cast<int>(hz::LandmarkKind::Beacon)) { continue; }  // solid in the middle
				const FVector Spot = FVector(L.x, L.y, 0) * 100.0;
				Goto(Spot + FVector(2600, 0, 0), TEXT("At a landmark"));
				FHitResult Hit;
				const double Ground = Sim->GetLandHeight(Spot);
				const bool bHit = World->LineTraceSingleByChannel(Hit, FVector(Spot.X, Spot.Y, Ground + 9000.0), FVector(Spot.X, Spot.Y, Ground - 500.0), ECC_Visibility);
				TestTrue(FString::Printf(TEXT("A landmark is solid (%.0f m tall)"), (Hit.Location.Z - Ground) / 100.0), bHit && Hit.Location.Z > Ground + 800.0);
				break;
			}

			// Up the Lantern Spire on a night when it is dark, and a hand in the hollow.
			FTransform Spire;
			if (TestTrue(TEXT("There is a Spire"), Sim->GetSpire(Spire)))
			{
				hz::Vigil& Watch = const_cast<hz::Vigil&>(Sim->GetRegion()->vigil());
				const hz::Vigil Before = Watch;
				Watch.stage = hz::SpireStage::Dark;
				Watch.shown = true;
				Goto(Spire.TransformPosition(FVector(12.5, 0, 0)), TEXT("At the Spire"));
				Mind->SetControlRotation((Spire.GetLocation() - Me->GetActorLocation()).GetSafeNormal2D().Rotation());
				Wait(0.3f);
				TestEqual(TEXT("There is a stair"), Me->GetAtHand(), FString(TEXT("climb the stair")));
				Me->Use();
				Wait(1.f);
				const double Up = Spire.InverseTransformPosition(Feet()).Z;
				TestTrue(FString::Printf(TEXT("The player stands at the top (%.1f m up)"), Up), FMath::Abs(Up - 64.3) < 0.5);
				Mind->SetControlRotation((Spire.GetLocation() - Me->GetActorLocation()).GetSafeNormal2D().Rotation());
				Wait(0.3f);
				TestEqual(TEXT("There is a hollow in the floor"), Me->GetAtHand(), FString(TEXT("put your hand in the hollow")));
				Me->Use();
				Wait(0.4f);
				AddInfo(Me->GetHeard());
				TestTrue(TEXT("It burns for one breath"), Watch.climbed && Sim->GetBreath() > 0.5f);
				Wait(3.f);
				TestEqual(TEXT("And goes out"), Sim->GetBreath(), 0.f);
				Mind->SetControlRotation(Spire.TransformVectorNoScale(FVector(1, 0, 0)).Rotation());
				Wait(0.3f);
				TestEqual(TEXT("There is a way down"), Me->GetAtHand(), FString(TEXT("go down")));
				Me->Use();
				Wait(1.f);
				TestTrue(TEXT("The player is on the ground again"), FMath::Abs(Feet().Z - Sim->GetLandHeight(Feet())) < 60.0);
				Watch = Before;
			}

			// Look for wild animals and deep water across the country.
			int32 Beasts = 0;
			bool bSwam = false;
			const FVector Low = Sim->KeepInside(FVector(-1e9, -1e9, 0)), High = Sim->KeepInside(FVector(1e9, 1e9, 0));
			for (int32 K = 0; K < 2000 && (Beasts == 0 || !bSwam); ++K)
			{
				const FVector Spot = Low + FVector(FMath::Frac(0.5 + K * 0.7548776662) * (High.X - Low.X), FMath::Frac(0.5 + K * 0.5698402910) * (High.Y - Low.Y), 0);
				if (Sim->GetDistanceToTown(Spot) < 5000.f) { continue; }
				const bool bDeep = Sim->GetWaterHeight(Spot) - Sim->GetLandHeight(Spot) > 200.f;
				if (bDeep && !bSwam)
				{
					Goto(Spot, TEXT("In deep water"));
					TestTrue(TEXT("The player floats in deep water"), Me->IsAfloat() && FMath::Abs(Feet().Z + 130.0 - Sim->GetWaterHeight(Feet())) < 40.0);
					const FVector From = Me->GetActorLocation();
					Pass(2.f, [&] { Me->AddMovementInput(FVector(1, 0, 0), 1.f); });
					TestTrue(TEXT("The player can swim"), FVector::Dist2D(From, Me->GetActorLocation()) > 100.0);
					bSwam = true;
				}
				else if (!bDeep && Beasts == 0 && K % 4 == 0)
				{
					Goto(Spot, TEXT("In the wild"));
					Beasts = Land->GetBeastCount();
				}
			}
			TestTrue(FString::Printf(TEXT("Wild animals are about (%d)"), Beasts), Beasts > 0);
			TestTrue(TEXT("There is deep water somewhere"), bSwam);

			// Shoot at a deer, and then walk in on something that bites.
			const hz::Region& Region = *Sim->GetRegion();
			hz::Craft& Made = const_cast<hz::Craft&>(Region.craft());
			hz::Thing Bow;
			Bow.id = 999999;
			Bow.form = hz::Form::Bow;
			Bow.parts.push_back({ hz::Stuff::Yew, 1.f });
			Bow.strung = true;
			Made.things.push_back(Bow);
			auto Count = [&](int32 Band) { const hz::Band* B = Region.wilds().find(Band); return B ? B->count : 0; };
			auto Meet = [&](auto Likes, double Off, TArray<FHorizonSeen>& Herd)
			{
				// The herds are where the simulation has them. Some of those places are in a wood or a river, so try several.
				for (const hz::Band& B : Region.wilds().bands)
				{
					if (!Likes(B)) { continue; }
					const FVector Spot = Sim->GetBandSpot(B.id);
					if (Sim->GetDistanceToTown(Spot) < 12000.f || Sim->GetWaterHeight(Spot) > Sim->GetLandHeight(Spot)) { continue; }
					const int32 Band = B.id;
					Goto(Spot + FVector(Off, 0, 0), TEXT("Near animals"));
					Herd = Land->Lend(Band);
					Land->GiveBack(Band, 0.f);
					Wait(0.2f);
					if (Herd.Num() > 0 && !Me->IsAfloat()) { return Band; }
				}
				return -1;
			};
			TArray<FHorizonSeen> Herd;
			Made.wield = Bow.id;
			if (const int32 Deer = Meet([](const hz::Band& B) { return B.kind == hz::Beast::Deer && B.count > 2; }, 3500.0, Herd); TestTrue(TEXT("There are deer"), Deer >= 0))
			{
				const int32 Had = Count(Deer);
				for (int32 Try = 0; Try < 12 && Count(Deer) == Had; ++Try)
				{
					Herd = Land->Lend(Deer);
					Land->GiveBack(Deer, 0.f);
					FVector Aim;
					if (Wild->FindNear(Me->GetActorLocation(), Aim) < 0) { if (Herd.IsEmpty()) { Wait(1.f); continue; } Aim = Herd[0].At; }
					const FVector From = Me->GetActorLocation() + FVector(0, 0, 75);
					Wild->Strike(From, (Aim + FVector(0, 0, 80) - From).GetSafeNormal());
					Wait(1.7f);
				}
				AddInfo(FString::Printf(TEXT("Deer: %d before, %d after. %s"), Had, Count(Deer), *Me->GetHeard()));
				TestTrue(TEXT("An arrow brings down a deer"), Count(Deer) < Had);
				Wild->Forget();
			}
			// Find another by its tracks, from wherever this is.
			for (const hz::Band& B : Region.wilds().bands)
			{
				const FVector Spot = Sim->GetBandSpot(B.id);
				if (B.kind != hz::Beast::Deer || FVector::Dist2D(Spot, Feet()) < 20000.0 || FVector::Dist2D(Spot, Feet()) > 200000.0) { continue; }
				const int32 Quarry = B.id;
				Sim->Track(Quarry);
				Wait(0.7f);
				const TActorIterator<AHorizonEvidence> Shown(World);
				AddInfo(FString::Printf(TEXT("%s %d prints are drawn."), *Sim->GetTrailText(), Shown ? Shown->GetTrackCount() : -1));
				TestTrue(TEXT("There are tracks to follow"), Shown && Shown->GetTrackCount() > 15 && !Sim->GetTrailText().IsEmpty());
				FVector Next;
				int32 Legs = 0;
				for (; Legs < 400 && Sim->GetTrailAhead(Next) && FVector::Dist2D(Next, Sim->GetBandSpot(Quarry)) > 2500.0; ++Legs)
				{
					Me->TeleportTo(Next + FVector(0, 0, 120), FRotator::ZeroRotator, false, true);
					Wait(0.05f);
				}
				AddInfo(FString::Printf(TEXT("After %d legs: %s"), Legs, *Sim->GetTrailText()));
				TestTrue(TEXT("The tracks lead to the animals"), Sim->GetTrailAhead(Next) && FVector::Dist2D(Next, Sim->GetBandSpot(Quarry)) <= 2500.0);
				Sim->Track(-1);
				TestTrue(TEXT("A trail can be given up"), Sim->GetTrailText().IsEmpty());
				break;
			}
			Made.wield = -1;
			if (const int32 Pack = Meet([](const hz::Band& B) { return B.kind == hz::Beast::Boar || B.kind == hz::Beast::Wolf; }, 2500.0, Herd); TestTrue(TEXT("There are boar or wolves"), Pack >= 0))
			{
				const int32 Had = Count(Pack);
				Wild->SetPeace(false);
				for (int32 Try = 0; Try < 8 && !Wild->IsFighting(); ++Try)
				{
					// They move about, so go to where they are now.
					if (TArray<FHorizonSeen> Now = Land->Lend(Pack); Now.Num() > 0) { Herd = Now; }
					Land->GiveBack(Pack, 0.f);
					Goto(Herd[0].At + FVector(Try % 2 ? -400 : 400, 0, 0), TEXT("Too near"));
				}
				AddInfo(FString::Printf(TEXT("%s The nearest was %.0f m away. %s"), Wild->IsFighting() ? TEXT("They came.") : TEXT("They did not come."), FVector::Dist2D(Herd[0].At, Feet()) / 100.0, *Sim->GetThreat()));
				TestTrue(TEXT("They turn on the player"), Wild->IsFighting() && !Sim->GetThreat().IsEmpty());
				Pass(70.f, [&]
				{
					FVector Foe;
					if (!Wild->IsFighting() || Wild->FindNear(Me->GetActorLocation(), Foe) < 0) { return; }
					Mind->SetControlRotation((Foe + FVector(0, 0, 45) - Me->GetActorLocation() - FVector(0, 0, 75)).Rotation());
					Wild->Guard(Wild->GetWarning() > 0.3f);
					Me->Throw();
				});
				Wild->Guard(false);
				AddInfo(FString::Printf(TEXT("%d before, %d after, hurt %.2f. %s"), Had, Count(Pack), Sim->GetInjury(), *Me->GetHeard()));
				TestTrue(TEXT("The fight comes to an end, and the country knows of it"), !Wild->IsFighting() && Region.wilds().facing != Pack && (Count(Pack) < Had || Sim->GetInjury() > 0.3f));
				Wild->SetPeace(true);
			}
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
