#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HorizonBeasts.h"
#include "HorizonCompany.h"
#include "HorizonCountry.h"
#include "HorizonFolk.h"
#include "HorizonKept.h"
#include "HorizonOldPlace.h"
#include "HorizonTownSubsystem.h"
#include "HorizonWalker.h"
#include "horizon/region.h"

// Goes into an old place by its own door, walks from hall to hall, climbs down and up, saves there, and comes out again.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHorizonOldPlaceTest, "Horizon.Player.Delves",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FHorizonOldPlaceTest::RunTest(const FString& Parameters)
{
	UGameInstance* Game = NewObject<UGameInstance>(GEngine);
	Game->AddToRoot();
	Game->InitializeStandalone();
	UWorld* World = Game->GetWorld();
	World->SetGameMode(FURL());
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	auto Pass = [World](float Seconds, TFunctionRef<void()> Each) { for (float T = 0.f; T < Seconds; T += 1.f / 30.f) { Each(); ++GFrameCounter; World->Tick(LEVELTICK_All, 1.f / 30.f); } };
	UHorizonTownSubsystem* Sim = World->GetSubsystem<UHorizonTownSubsystem>();
	AHorizonOldPlace* Halls = World->SpawnActor<AHorizonOldPlace>();
	FVector Feet;
	FRotator Facing;
	AHorizonWalker* Me = Sim->GetStart(Feet, Facing) ? World->SpawnActor<AHorizonWalker>(Feet + FVector(0, 0, 95), Facing) : nullptr;
	if (TestNotNull(TEXT("The player appears"), Me) && TestNotNull(TEXT("There is somebody to build the halls"), Halls))
	{
		const FVector Up(0, 0, Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		auto Stand = [&] { return Me->GetActorLocation() - Up; };
		auto Brave = [&] { for (int32 K = 0; K < 12 && !Sim->GetThreat().IsEmpty(); ++K) { Sim->FaceThreat(K % 2 ? EHorizonStance::Hide : EHorizonStance::Run); } };
		// Chooses whatever starts with these words, from any page.
		auto Do = [&](const TCHAR* Words)
		{
			const TArray<FHorizonSheet> Sheets = Sim->GetDoings(-1, -1, Stand());
			for (int32 S = 0; S < Sheets.Num(); ++S)
			{
				const int32 Which = Sheets[S].Labels.IndexOfByPredicate([Words](const FString& Label) { return Label.StartsWith(Words); });
				if (Which != INDEX_NONE) { AddInfo(Sheets[S].Labels[Which] + TEXT(": ") + Sim->DoThis(S, Which)); return true; }
			}
			return false;
		};
		// Two people from the town come along.
		APlayerController* Mind = World->SpawnActor<APlayerController>();
		Mind->SetAsLocalPlayerController();
		Mind->Possess(Me);
		Mind->SetViewTarget(Me);  // there is no screen here, and so no camera
		// The game has brought these with it, and two of them would be in each other's way.
		TActorIterator<AHorizonFolk> Folk(World);
		TActorIterator<AHorizonCompany> Company(World);
		if (!TestTrue(TEXT("There is somebody to lead them"), static_cast<bool>(Folk) && static_cast<bool>(Company))) { return false; }
		{
			const hz::Region& Region = *Sim->GetRegion();
			const hz::Town& Home = Region.town(Region.playerTown());
			const_cast<hz::Household&>(Home.households()[static_cast<size_t>(Home.people()[static_cast<size_t>(Home.player())].household)]).coin += 100.f;
			TestEqual(TEXT("Two people say they will come"), Sim->AskAnyAlong(2), 2);
			Pass(0.2f, [] {});
			TestEqual(TEXT("But not before the player goes"), Company->GetCount(), 0);
		}
		auto Farthest = [&] { double Far = 0.0; for (int32 I = 0; I < Company->GetCount(); ++I) { FVector At; Company->GetPlace(I, At); Far = FMath::Max(Far, FVector::Dist(At, Stand())); } return Far; };
		FVector Doorstep = FVector::ZeroVector;
		const size_t Marks = Sim->GetRegion()->history().marks.size();
		for (size_t M = 0; M < Marks && !Sim->IsInside(); ++M)
		{
			if (Sim->GetRegion()->history().marks[M].kind != hz::MarkKind::Ruin) { continue; }
			const hz::Country::Landmark& L = Sim->GetCountry()->landmarks[M];
			Doorstep = FVector(L.x + L.flat * 0.5f, L.y, 0.f) * 100.0;
			Doorstep.Z = Sim->GetLandHeight(Doorstep);
			Me->SetActorLocation(Doorstep + Up);
			Sim->PlacePlayer(Doorstep);
			Brave();
			TestTrue(TEXT("There is a way into the ruin"), Do(TEXT("Go inside")));
		}
		if (TestTrue(TEXT("The player is inside"), Sim->IsInside()))
		{
			Pass(1.f, [] {});
			AddInfo(FString::Printf(TEXT("%s: %d triangles of walls, %d of things"), *Sim->GetWhereabouts(), Halls->GetWalls(), Halls->GetThings()));
			TestEqual(TEXT("They go in together"), Company->GetCount(), 2);
			TestEqual(TEXT("They are drawn"), Folk->GetGuestCount(), 2);
			TestTrue(FString::Printf(TEXT("They are beside the player (%.1f m)"), Farthest() / 100.0), Farthest() < 400.0);
			TestTrue(TEXT("One of them carries a torch"), Folk->GetTorches().Num() == 1);
			TestTrue(TEXT("The halls are drawn"), Halls->GetWalls() > 5000 && Halls->GetThings() > 20);
			FVector Middle;
			FVector2D Size;
			TestTrue(TEXT("The first hall is known"), Sim->GetHall(0, Middle, Size));
			TestTrue(FString::Printf(TEXT("The player stands on its floor (%.1f cm from it)"), Stand().Z - Middle.Z), FMath::Abs(Stand().Z - Middle.Z) < 8.0 && FVector::Dist2D(Stand(), Middle) < Size.Size());

			// To every hall that can be reached without clearing the way, on foot or by the steps.
			const hz::Depths& Deep = Sim->GetRegion()->depths();
			const hz::Delve& Delve = Deep.delves[static_cast<size_t>(Deep.inside)];
			TSet<int32> Been = { 0 };
			TMap<int32, int32> Times;
			double Strays = 0.0;
			int32 Walked = 0, Climbed = 0, Tried = 0, Stuck = 0;
			for (int32 Turn = 0; Turn < 14 && Sim->IsInside(); ++Turn)
			{
				Brave();
				Pass(0.2f, [] {});
				if (!Sim->IsInside()) { break; }
				const int32 From = Deep.at;
				const hz::Gap* Way = nullptr;
				for (const hz::Gap& G : Delve.gaps) { if (!G.shut && (G.a == From || G.b == From) && (!Way || Times.FindRef(G.a == From ? G.b : G.a) < Times.FindRef(Way->a == From ? Way->b : Way->a))) { Way = &G; } }
				if (!Way) { break; }
				const int32 To = Way->a == From ? Way->b : Way->a;
				++Times.FindOrAdd(To);
				FVector Here, There;
				Sim->GetHall(From, Here, Size);
				Sim->GetHall(To, There, Size);
				if (Way->kind == hz::GapKind::Stair)
				{
					FVector Landing;
					++Tried;
					// Find the steps by walking about the hall in thought.
					for (int32 K = 0; K < 200; ++K)
					{
						const FVector Spot = Here + FRotator(0, K * 137.5, 0).Vector() * 30.0 * FMath::Sqrt(double(K));
						if (!Sim->FindStairs(Spot, false, Landing)) { continue; }
						Me->TeleportTo(Landing + Up + FVector(0, 0, 3), FRotator::ZeroRotator, false, true);
						break;
					}
					Pass(0.5f, [] {});
					Climbed += Deep.at == To || !Sim->GetThreat().IsEmpty();
				}
				else
				{
					// The passages are straight, and half way between the middles of the two halls.
					const bool bEast = FMath::Abs(There.X - Here.X) > FMath::Abs(There.Y - Here.Y);
					const FVector Mid = (Here + There) / 2.0, Turning = bEast ? FVector(Here.X, Mid.Y, 0) : FVector(Mid.X, Here.Y, 0), Goal = bEast ? FVector(There.X, Mid.Y, 0) : FVector(Mid.X, There.Y, 0);
					auto Towards = [&](const FVector& Spot) { const FVector Left = FVector(Spot.X - Stand().X, Spot.Y - Stand().Y, 0); Me->AddMovementInput(Left.GetSafeNormal(), static_cast<float>(FMath::Min(1.0, Left.Size() / 30.0))); };
					Pass(3.f, [&] { Towards(Turning); });
					Pass(7.f, [&] { if (Sim->IsInside() && Deep.at == From) { Towards(Goal); } });
					if (Sim->IsInside() && Deep.at == To) { ++Walked; }
					else if (Sim->GetThreat().IsEmpty()) { ++Stuck; }
				}
				if (Sim->IsInside())
				{
					Been.Add(Deep.at);
					Pass(2.5f, [] {});
					TActorIterator<AHorizonBeasts> Near(World);
					const bool bBusy = Near && Near->IsFighting();
					if (!bBusy) { Strays = FMath::Max(Strays, Farthest()); }
					FString Who;
					for (int32 I = 0; I < Company->GetCount(); ++I) { FVector At; Company->GetPlace(I, At); Who += TEXT(" ") + (At - Stand()).ToCompactString(); }
					AddInfo(FString::Printf(TEXT("After %s: the others are at%s%s"), Way->kind == hz::GapKind::Stair ? TEXT("steps") : TEXT("a passage"), *Who, bBusy ? TEXT(", in a fight") : TEXT("")));
					Sim->GetHall(Deep.at, Here, Size);
					if (FMath::Abs(Stand().Z - Here.Z) > 20.0) { AddError(FString::Printf(TEXT("Not on the floor of %s, but %.0f cm from it"), *Sim->GetWhereabouts(), Stand().Z - Here.Z)); }
				}
			}
			AddInfo(FString::Printf(TEXT("Saw %d halls: walked into %d, climbed %d times of %d, turned back %d times"), Been.Num(), Walked, Climbed, Tried, Stuck));
			TestTrue(FString::Printf(TEXT("The others keep up (%.1f m behind at most)"), Strays / 100.0), Strays < 700.0);
			TestTrue(TEXT("The steps lead somewhere"), Tried > 0 && Climbed == Tried);
			TestTrue(TEXT("The player walks from hall to hall"), Walked >= 1 && Been.Num() >= 3);

			if (Sim->IsInside())
			{
				Brave();
				Pass(0.3f, [] {});
				const FString Place = Sim->GetWhereabouts();
				const FVector At = Me->GetActorLocation();
				TestTrue(TEXT("The game saves in there"), Me->SaveGame());
				TestTrue(TEXT("And loads"), Me->LoadGame());
				Pass(0.5f, [] {});
				TestEqual(TEXT("In the same hall"), Sim->GetWhereabouts(), Place);
				TestTrue(TEXT("On the same spot"), FVector::Dist(At, Me->GetActorLocation()) < 60.0);
			}
			TActorIterator<AHorizonBeasts> Beasts(World);
			if (Sim->IsInside() && TestTrue(TEXT("Something minds what lives here"), static_cast<bool>(Beasts)))
			{
				// One of each thing that lives in such places, met with a sword in hand.
				hz::Depths& Dark = const_cast<hz::Depths&>(Sim->GetRegion()->depths());  // not the one from before the game was loaded
				hz::Delve& Den = Dark.delves[static_cast<size_t>(Dark.inside)];
				hz::Craft& Made = const_cast<hz::Craft&>(Sim->GetRegion()->craft());
				hz::Thing Sword;
				Sword.id = 999999;
				Sword.form = hz::Form::Sword;
				Sword.parts.push_back({ hz::Stuff::IronOre, 1.f });
				Made.things.push_back(Sword);
				Made.wield = Sword.id;
				if (Den.haunts.empty()) { Den.haunts.push_back({}); }
				auto Heal = [&] { const hz::Town* Town = Sim->GetTown(Sim->GetRegion()->playerTown()); const_cast<hz::Person&>(Town->people()[static_cast<size_t>(Town->player())]).injury = 0.f; };
				auto Put = [&](hz::HauntKind Kind, int32 Many)
				{
					hz::Haunt& Who = Den.haunts[0];
					Who.kind = Kind;
					Who.count = static_cast<int16_t>(Many);
					Who.hall = Dark.at;
					Who.gone = false;
					Dark.haunt = 0;
					Dark.band = -1;
					Heal();
				};
				const TCHAR* const Names[] = { TEXT("Rats"), TEXT("Bats"), TEXT("Spiders"), TEXT("The restless dead"), TEXT("A keeper") };
				const int32 Counts[] = { 8, 12, 2, 2, 1 };
				for (int32 K = 0; K < 5 && Sim->IsInside(); ++K)
				{
					Put(static_cast<hz::HauntKind>(K), Counts[K]);
					Pass(0.3f, [] {});
					TestTrue(FString::Printf(TEXT("%s come for the player"), Names[K]), Beasts->IsFighting() && Beasts->GetCount() == Counts[K]);
					float Took = 0.f;
					Pass(40.f, [&]
					{
						FVector Foe;
						if (!Beasts->IsFighting() || Beasts->FindNear(Me->GetActorLocation(), Foe) < 0) { return; }
						Took = Beasts->GetAge();
						Mind->SetControlRotation((Foe + FVector(0, 0, 60) - Me->GetActorLocation() - FVector(0, 0, 75)).Rotation());
						Beasts->Guard(Beasts->GetWarning() > 0.4f || Beasts->IsAnyStriking());
						if (Beasts->GetAge() > 7.f) { Me->Throw(); }  // the others have to manage without the player for a bit
					});
					Beasts->Guard(false);
					AddInfo(FString::Printf(TEXT("%s: %.0f s, %d felt, %d kept off, hurt %.2f. %s"), Names[K], Took, Beasts->GetBlows(), Beasts->GetBlocked(), Sim->GetInjury(), *Me->GetHeard()));
					TestTrue(FString::Printf(TEXT("%s can be beaten"), Names[K]), Sim->IsInside() && Den.haunts[0].gone && Dark.haunt < 0);
				}
				AddInfo(FString::Printf(TEXT("The others struck %d times, were hit %d times, and %d are down"), Company->GetStruck(), Company->GetHits(), Company->GetDownCount()));
				TestTrue(TEXT("They fight beside the player"), Company->GetStruck() > 5);
				TestTrue(TEXT("They draw some of it on themselves"), Company->GetHits() > 0);
				// Nobody has to stay and fight.
				int32 Beside = -1;
				for (const hz::Gap& G : Den.gaps) { if (!G.shut && (G.a == Dark.at || G.b == Dark.at)) { Beside = G.a == Dark.at ? G.b : G.a; } }
				FVector Next;
				if (Sim->IsInside() && Beside >= 0 && Sim->GetHall(Beside, Next, Size))
				{
					Put(hz::HauntKind::Dead, 2);
					Pass(0.3f, [] {});
					Me->TeleportTo(Next + Up + FVector(0, 0, 3), FRotator::ZeroRotator, false, true);
					Pass(0.5f, [] {});
					TestTrue(TEXT("The player can run from them"), Dark.at == Beside && !Beasts->IsFighting() && !Den.haunts[0].gone);
				}
				Beasts->SetPeace(true);
				Heal();
			}
			for (int32 K = 0; K < 20 && Sim->IsInside(); ++K) { Brave(); Do(TEXT("Go back out")); }
			Pass(1.f, [] {});
			TestFalse(TEXT("The player comes out"), Sim->IsInside());
			TestEqual(TEXT("And whoever is left comes out too"), Company->GetCount(), Sim->GetCompanySize());
			TestTrue(FString::Printf(TEXT("Near the player (%.1f m)"), Farthest() / 100.0), Farthest() < 700.0);
			TestTrue(FString::Printf(TEXT("Under the open sky again, %.1f m from where they went in"), FVector::Dist2D(Stand(), Doorstep) / 100.0), FVector::Dist2D(Stand(), Doorstep) < 6000.0 && Stand().Z > Sim->GetLandHeight(Stand()) - 120.0 && Stand().Z < Sim->GetLandHeight(Stand()) + 5000.0);
			TestEqual(TEXT("The halls are taken down"), Halls->GetWalls(), 0);

			// A black dog, later that night.
			AHorizonKept* Herd = World->SpawnActor<AHorizonKept>();
			if (Herd && Mind && !Sim->IsInside())
			{
				if (static_cast<bool>(Beasts)) { Beasts->SetPeace(true); }
				Mind->Possess(Me);
				Sim->SkipToHour(22.2f);
				hz::Omen& Sign = const_cast<hz::Omen&>(Sim->GetRegion()->omen());
				Sign.state = hz::DogState::Near;
				Sign.soul = hz::kPlayerSoul;
				Sign.ref = 0;
				Sign.due = static_cast<int32>(Sim->GetRegion()->now() / hz::kDay) + 3;
				Mind->SetControlRotation(FRotator::ZeroRotator);
				Pass(3.f, [&] { Me->AddMovementInput(FVector::ForwardVector, 1.f); });
				FVector It = FVector::ZeroVector;
				const bool bThere = Herd->FindOmen(It);
				TestTrue(FString::Printf(TEXT("It walks behind the player (%.1f m)"), FVector::Dist2D(It, Stand()) / 100.0), bThere && FVector::Dist2D(It, Stand()) > 200.0 && FVector::Dist2D(It, Stand()) < 700.0);
				TestTrue(TEXT("On the ground"), bThere && FMath::Abs(It.Z - Sim->GetLandHeight(It)) < 60.0);
				Pass(3.f, [&] { Me->AddMovementInput((It - Stand()).GetSafeNormal2D(), 1.f); });
				TestFalse(TEXT("And is not there when they walk up to it"), Herd->FindOmen(It));
				Sign.state = hz::DogState::None;
				Sign.soul = Sign.ref = -1;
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
