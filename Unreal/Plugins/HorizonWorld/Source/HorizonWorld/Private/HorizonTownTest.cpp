#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HorizonCloth.h"
#include "HorizonFeast.h"
#include "HorizonFire.h"
#include "HorizonCountry.h"
#include "HorizonCourt.h"
#include "HorizonFolk.h"
#include "HorizonRainfall.h"
#include "HorizonTownPreview.h"
#include "HorizonTownSubsystem.h"
#include "Materials/MaterialInterface.h"
#include "horizon/region.h"
#include "horizon/town.h"

// Starts the project's own game mode in an empty Unreal world with no window, the way pressing Play does.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHorizonTownRunsTest, "Horizon.Town.Runs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FHorizonTownRunsTest::RunTest(const FString& Parameters)
{
	UGameInstance* Game = NewObject<UGameInstance>(GEngine);
	Game->AddToRoot();
	Game->InitializeStandalone();
	UWorld* World = Game->GetWorld();
	// Actors only begin play when the world has a game mode. An empty URL picks the project's default one.
	TestTrue(TEXT("The game mode starts"), World->SetGameMode(FURL()));
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();

	UHorizonTownSubsystem* Sim = World->GetSubsystem<UHorizonTownSubsystem>();
	TActorIterator<AHorizonTownPreview> Found(World);
	AHorizonTownPreview* Preview = Found ? *Found : nullptr;
	if (TestNotNull(TEXT("The town subsystem exists"), Sim) && TestNotNull(TEXT("The game mode adds the town"), Preview)
		&& TestTrue(TEXT("The preview grew a town"), Sim->HasTown()))
	{
		// Follow everyone for a second of real time at the normal clock, some time in the morning when people are about.
		double Fastest = 0.0;
		TArray<double> Paces;
		for (const float Hour : { 8.f, 9.f, 12.f })
		{
			Sim->SkipToHour(Hour);
			TMap<int32, FVector> Were;
			TArray<int32> Who;
			TArray<FVector> At;
			Sim->GetResidentLocations(Who, At);
			for (int32 I = 0; I < Who.Num(); ++I) { if (Sim->GetResident(Who[I]).bWalking) { Were.Add(Who[I], At[I]); } }
			Sim->Tick(1.f);
			Sim->GetResidentLocations(Who, At);
			for (int32 I = 0; I < Who.Num(); ++I)
			{
				const FVector* Was = Were.Find(Who[I]);
				if (Was && Sim->GetResident(Who[I]).bWalking) { Paces.Add(FVector::Dist2D(*Was, At[I])); Fastest = FMath::Max(Fastest, Paces.Last()); }
			}
		}
		Paces.Sort();
		const double Usual = Paces.IsEmpty() ? 0.0 : Paces[Paces.Num() / 2];
		TestTrue(FString::Printf(TEXT("People walk at a natural speed (%d walkers, usually %.0f cm/s, at most %.0f)"), Paces.Num(), Usual, Fastest), Usual > 80.0 && Usual < 200.0);

		Sim->MinutesPerSecond = 1.f;
		const float Before = Sim->GetHour();
		for (int32 Frame = 0; Frame < 300; ++Frame) { ++GFrameCounter; World->Tick(LEVELTICK_All, 0.1f); }  // actors tick once per counted frame
		const float Minutes = (Sim->GetHour() - Before) * 60.f;
		TestTrue(FString::Printf(TEXT("30 seconds of play moves the clock 30 minutes (moved %.2f)"), Minutes), FMath::IsNearlyEqual(Minutes, 30.f, 0.5f));

		TArray<int32> Ids;
		TArray<FVector> Where;
		Sim->GetResidentLocations(Ids, Where);
		TestTrue(TEXT("At least 200 people are in town"), Ids.Num() >= 200);

		Preview->Tick(0.f);  // the clock may have moved after the preview last drew
		TInlineComponentArray<UInstancedStaticMeshComponent*> Parts(Preview);
		for (const UInstancedStaticMeshComponent* Part : Parts)
		{
			TestNotNull(FString::Printf(TEXT("%s has a mesh"), *Part->GetName()), Part->GetStaticMesh().Get());
			if (Part->GetName() == TEXT("Rocks") || Part->GetName() == TEXT("Firs")) { continue; }  // not every town has any
			TestTrue(FString::Printf(TEXT("%s are drawn (%d)"), *Part->GetName(), Part->GetInstanceCount()), Part->GetInstanceCount() > 0);
		}

		TestTrue(FString::Printf(TEXT("There are loose things to pick up (%d)"), Preview->GetPropCount()), Preview->GetPropCount() > 50);
		TestTrue(FString::Printf(TEXT("Fires are lit (%d)"), Preview->GetLitCount()), Preview->GetLitCount() > 0);
		TestTrue(FString::Printf(TEXT("Buildings have their painted roofs on (%d)"), Preview->GetDressedCount()), Preview->GetDressedCount() > 40);

		// People: by day some are up and doing things, by night they lie in bed.
		TActorIterator<AHorizonFolk> Folk(World);
		if (TestTrue(TEXT("There is something to draw people"), static_cast<bool>(Folk)))
		{
			using hz::figure::Doing;
			FVector Street;
			FRotator Way;
			Sim->GetStart(Street, Way);
			Folk->SetActorLocation(Street);  // it follows the player's eyes, and there is no player here
			Sim->MinutesPerSecond = 0.2f;
			Sim->SkipToHour(12.f);
			for (int32 Frame = 0; Frame < 30; ++Frame) { ++GFrameCounter; World->Tick(LEVELTICK_All, 1.f / 30.f); }
			const int32 Up = Folk->GetNearCount() - Folk->GetDoingCount(Doing::Lie), Walkers = Folk->GetDoingCount(Doing::Walk);
			TestTrue(FString::Printf(TEXT("People are drawn close by (%d, %d of them walking) and far off (%d)"), Folk->GetNearCount(), Walkers, Folk->GetFarCount()), Folk->GetNearCount() > 10 && Folk->GetFarCount() > 10);
			TestTrue(FString::Printf(TEXT("Some of the people close by are of other peoples (%d)"), Folk->GetOtherCount()), Folk->GetOtherCount() > 0);
			Sim->SkipToHour(3.f);
			for (int32 Frame = 0; Frame < 5; ++Frame) { ++GFrameCounter; World->Tick(LEVELTICK_All, 1.f / 30.f); }
			TestTrue(FString::Printf(TEXT("At noon %d are up. At three in the morning %d of %d are in bed"), Up, Folk->GetDoingCount(Doing::Lie), Folk->GetNearCount()), Up > 5 && Folk->GetDoingCount(Doing::Lie) * 3 > Folk->GetNearCount() * 2);
		}

		// Push a person-sized capsule through every doorway in town.
		int32 Doors = 0, Walled = 0, Cluttered = 0;
		for (const hz::Place& Pl : Sim->GetTown()->places())
		{
			for (const hz::Door& D : Pl.doors)
			{
				const hz::Room& R = Pl.rooms[static_cast<size_t>(D.a)];
				const bool bAcrossX = FMath::Min(FMath::Abs(D.x - R.x), FMath::Abs(D.x - R.x - R.w)) < FMath::Min(FMath::Abs(D.y - R.y), FMath::Abs(D.y - R.y - R.h));
				const FVector Through = bAcrossX ? FVector(50, 0, 0) : FVector(0, 50, 0);
				const FVector Middle(D.x * 100.0, D.y * 100.0, D.floor * 300.0 + 93.0);
				FHitResult Hit;
				++Doors;
				if (!World->SweepSingleByProfile(Hit, Middle - Through, Middle + Through, FQuat::Identity, TEXT("Pawn"), FCollisionShape::MakeCapsule(30.f, 90.f))) { continue; }
				const FString Blocker = Hit.GetComponent() ? Hit.GetComponent()->GetName() : FString();
				if (Blocker == TEXT("Walls") || Blocker == TEXT("Floors")) { ++Walled; } else { ++Cluttered; AddInfo(FString::Printf(TEXT("%s blocks a doorway of %s"), *Blocker, UTF8_TO_TCHAR(Pl.name.c_str()))); }
			}
		}
		TestEqual(FString::Printf(TEXT("No doorway of %d is walled up"), Doors), Walled, 0);
		TestEqual(FString::Printf(TEXT("No doorway of %d is blocked by furniture"), Doors), Cluttered, 0);

		// Beds are long enough to lie in, and there are as many as the plans say.
		int32 Beds = 0, Planned = 0, Odd = 0;
		for (const hz::Place& Pl : Sim->GetTown()->places()) { if (!Pl.outdoor && Pl.built) { for (const hz::Furn& F : Pl.furniture) { Planned += F.kind == hz::FurnKind::Bed; } } }
		for (TActorIterator<AHorizonTownPreview> It(World); It; ++It)
		{
			if (It->TownIndex != Sim->GetTownIndex()) { continue; }
			TInlineComponentArray<UInstancedStaticMeshComponent*> Drawn(*It);
			for (const UInstancedStaticMeshComponent* C : Drawn)
			{
				if (!C->GetName().StartsWith(FString::Printf(TEXT("Piece%d_"), static_cast<int32>(hz::FurnKind::Bed))) || !C->GetName().EndsWith(TEXT("Body"))) { continue; }
				FTransform One;
				if (!C->GetInstanceTransform(0, One)) { continue; }
				const double Long = C->GetStaticMesh()->GetBoundingBox().TransformBy(FTransform(FQuat::Identity, FVector::ZeroVector, One.GetScale3D())).GetSize().GetMax();
				Beds += C->GetInstanceCount();
				Odd += Long < 150.0 || Long > 260.0 ? 1 : 0;
			}
		}
		TestTrue(FString::Printf(TEXT("All %d beds are drawn (%d)"), Planned, Beds), Beds == Planned && Beds > 0);
		TestEqual(TEXT("Every bed is the length of a bed"), Odd, 0);

		// Weather. Stand in the middle of the tavern, where a leak would show.
		for (const TCHAR* Path : { TEXT("/Game/Horizon/M_Paint.M_Paint"), TEXT("/Game/Horizon/M_Cloth.M_Cloth"), TEXT("/Game/Horizon/M_Drop.M_Drop"), TEXT("/Game/Horizon/M_Flame.M_Flame"), TEXT("/Game/Horizon/M_Smoke.M_Smoke") })
		{
			TestNotNull(FString::Printf(TEXT("%s loads"), Path), LoadObject<UMaterialInterface>(nullptr, Path));
		}
		FVector Feet;
		FRotator Facing;
		Sim->GetStart(Feet, Facing);
		const FVector Inside = Feet + Facing.Vector() * 500.0 + FVector(0, 0, 170);
		AHorizonRainfall* Sky = World->SpawnActor<AHorizonRainfall>();
		auto Pass = [World](int32 Count) { for (int32 I = 0; I < Count; ++I) { ++GFrameCounter; World->Tick(LEVELTICK_All, 1.f / 30.f); } };
		auto Leaks = [&](int32& OutFalling)
		{
			TArray<FVector> Falling;
			Sky->GetFalling(Falling);
			OutFalling = Falling.Num();
			int32 Count = 0;
			for (const FVector& P : Falling)
			{
				for (const hz::Place& Pl : Sim->GetTown()->places())
				{
					if (Pl.outdoor || !Pl.built) { continue; }
					for (const hz::Room& R : Pl.rooms)
					{
						if (R.floor == Pl.floors - 1 && P.X > (R.x + 0.8) * 100 && P.X < (R.x + R.w - 0.8) * 100 && P.Y > (R.y + 0.8) * 100 && P.Y < (R.y + R.h - 0.8) * 100 && P.Z < Pl.floors * 300.0 - 30.0) { ++Count; }
					}
				}
			}
			return Count;
		};
		FHorizonWeather Storm;
		Storm.Rain = 0.9f;
		Storm.Cloud = 1.f;
		Storm.Wind = 0.8f;
		Sim->MinutesPerSecond = 0.f;
		Sim->ForceWeather(Storm);
		// The view decides where it rains, and there is no player here.
		Sky->SetActorLocation(Inside);
		int32 Falling = 0;
		Pass(60);
		int32 Leaking = Leaks(Falling);
		TestTrue(FString::Printf(TEXT("Rain falls (%d drops, %d splashes)"), Falling, Sky->GetSplashCount()), Falling > 200 && Sky->GetSplashCount() > 0);
		TestTrue(FString::Printf(TEXT("Roofs keep the rain out, but for what blows in at the windows (%d drops)"), Leaking), Leaking * 50 <= Falling);
		TestTrue(TEXT("Rain soaks the ground"), Sim->GetGroundWet() > 0.9f && Sim->GetSnowCover() == 0.f);
		Storm.bSnow = true;
		Storm.Wind = 0.2f;
		Storm.Temperature = -4.f;
		Sim->ForceWeather(Storm);
		Pass(60);
		Leaking = Leaks(Falling);
		TestTrue(FString::Printf(TEXT("Snow falls (%d flakes)"), Falling), Falling > 200);
		TestTrue(FString::Printf(TEXT("Roofs keep the snow out (%d flakes)"), Leaking), Leaking * 50 <= Falling);
		TestTrue(TEXT("Snow settles"), Sim->GetSnowCover() > 0.9f && Sim->GetGroundWet() == 0.f);
		FHorizonWeather Mild;
		Mild.Temperature = 14.f;
		Sim->ForceWeather(Mild);
		Pass(2);
		TestTrue(TEXT("Rain and snow stop"), (Leaks(Falling), Falling) == 0);

		// Fire: nothing burns until something does, and then it can be seen.
		TActorIterator<AHorizonFire> Fires(World);
		if (TestTrue(TEXT("There is something to draw fires"), static_cast<bool>(Fires)))
		{
			Pass(1);
			TestEqual(TEXT("Nothing burns at first"), Fires->GetFlameCount(), 0);
			Sim->Ignite(Inside);
			Sim->MinutesPerSecond = 6.f;
			Pass(30);
			TestTrue(FString::Printf(TEXT("A burning house shows flames (%d), smoke (%d) and light (%d)"), Fires->GetFlameCount(), Fires->GetSmokeCount(), Fires->GetLitCount()), Fires->GetFlameCount() > 30 && Fires->GetSmokeCount() > 5 && Fires->GetLitCount() > 0);
		}

		// Cloth: count it, then blow one piece on its own.
		int32 Banners = 0, Laundry = 0;
		for (const UHorizonCloth* Cloth : Preview->GetCloths()) { ++(Cloth->bLaundry ? Laundry : Banners); }
		TestTrue(FString::Printf(TEXT("Banners (%d) and washing (%d) hang in town"), Banners, Laundry), Banners > 5 && Laundry > 5);
		if (Preview->GetCloths().Num() > 0)
		{
			UHorizonCloth* Cloth = Preview->GetCloths()[0];
			const FVector Across = Cloth->GetRightVector();
			const TArray<FVector> Nobody;
			auto Blow = [&](const FVector& Wind, const TArray<FVector>& People) { for (int32 I = 0; I < 180; ++I) { Cloth->Blow(1.f / 30.f, Wind, 0.f, People); } return Cloth->GetSwing(); };
			const float Still = Blow(FVector::ZeroVector, Nobody), Blown = Blow(Across * 600.0, Nobody), Settled = Blow(FVector::ZeroVector, Nobody);
			const FVector Under = Cloth->GetComponentLocation() + Cloth->GetForwardVector() * 40.0 + Across * 8.0 - FVector(0, 0, 200);
			const float Pushed = Blow(FVector::ZeroVector, { Under });
			AddInfo(FString::Printf(TEXT("Cloth swings %.1f cm in still air, %.1f in wind, %.1f after it, %.1f against a person"), Still, Blown, Settled, Pushed));
			TestTrue(TEXT("Wind moves cloth and it settles again"), Blown > Still + 20.f && Settled < Blown * 0.4f);
			TestTrue(TEXT("People push cloth aside"), Pushed > Settled + 5.f);
		}

		if (Ids.Num() > 0)
		{
			const FHorizonResident Someone = Sim->GetResident(Ids[0]);
			TestFalse(TEXT("People have names"), Someone.Name.IsEmpty());
			TestFalse(TEXT("People answer a greeting"), Sim->Talk(Ids[0], EHorizonTopic::Greeting).IsEmpty());
			AddInfo(FString::Printf(TEXT("%s, %d people. %s is %d: %s"), *Sim->GetTownName(), Ids.Num(), *Someone.Name, Someone.Age, *Someone.Doing));
		}

		// Start a settlement out in the country, and see a camp there.
		const int32 Towns = Sim->GetTownCount(), Lay = Sim->GetLay();
		FString Founded;
		for (int32 I = 0; I < 400 && Founded.IsEmpty(); ++I)
		{
			const double Turn = I * 2.4, Reach = 60000.0 + I * 500.0;
			const FVector Spot = Sim->KeepInside(FVector(FMath::Cos(Turn) * Reach, FMath::Sin(Turn) * Reach, 0));
			if (Sim->GetDistanceToTown(Spot) < 2000.f) { continue; }
			Sim->PlacePlayer(Spot);
			const TArray<FHorizonSheet> Sheets = Sim->GetDoings(-1, -1, Spot);
			const int32 Start = Sheets.IndexOfByPredicate([](const FHorizonSheet& S) { return S.Title.StartsWith(TEXT("Start a settlement")); });
			if (Start != INDEX_NONE) { Founded = Sheets[Start].Labels[0] + TEXT(": ") + Sim->DoThis(Start, 0); }
		}
		AddInfo(Founded);
		if (TestEqual(TEXT("A settlement can be started"), Sim->GetTownCount(), Towns + 1))
		{
			TestTrue(TEXT("The map is drawn again with it"), Sim->GetLay() > Lay && Sim->GetCountry()->settlements.size() == static_cast<size_t>(Towns + 1));
			auto Camp = [&]
			{
				AHorizonTownPreview* New = World->SpawnActorDeferred<AHorizonTownPreview>(AHorizonTownPreview::StaticClass(), FTransform::Identity);
				New->TownIndex = Towns;
				New->FinishSpawning(FTransform::Identity);
				return New;
			}();
			TestTrue(FString::Printf(TEXT("There are tents (%d) and something going up (%d)"), Camp->GetTentCount(), Camp->GetSiteCount()), Camp->GetTentCount() > 0 && Camp->GetSiteCount() > 0);
			TestEqual(TEXT("Nothing has a roof yet"), Camp->GetDressedCount(), 0);
			const int32 Roofs = Preview->GetDressedCount(), Things = Preview->GetPropCount();
			int32 Days = 0;
			auto Built = [&] { int32 N = 0; for (const hz::Place& Pl : Sim->GetTown(Towns)->places()) { N += Pl.built && !Pl.outdoor; } return N; };
			for (; Days < 60 && Built() == 0; Days += 5) { Sim->SkipDays(5); }
			Pass(30);
			TestTrue(FString::Printf(TEXT("After %d days %d buildings stand, and are drawn (%d)"), Days, Built(), Camp->GetDressedCount()), Built() > 0 && Camp->GetDressedCount() == Built());
			AddInfo(FString::Printf(TEXT("The first town had %d roofs and %d loose things, and now has %d and %d"), Roofs, Things, Preview->GetDressedCount(), Preview->GetPropCount()));
			Camp->Destroy();
		}

		// The next festival that is held out in the square: dressed for the day, and danced in the evening.
		Sim->PlacePlayer(Feet);  // back from the new settlement, where there are too few for a dance
		TestEqual(TEXT("The player is back in the first town"), Sim->GetTownIndex(), Preview->TownIndex);
		hz::feast::Ground Square;
		TestEqual(TEXT("There are no tables in the square on an ordinary day"), Preview->GetFeastCount(), 0);
		for (int32 Try = 0; Try < 3 && !Sim->GetFeast(Square); ++Try)
		{
			Sim->SkipToHour(6.f);
			Sim->SkipDays(FMath::Max(Sim->GetDaysToFestival(), Try > 0 ? 1 : 0));
		}
		if (TestTrue(TEXT("There is a festival to go to"), Sim->GetFeast(Square)))
		{
			const FVector Middle = Sim->GetTownOrigin(Sim->GetTownIndex()) + FVector(Square.x, Square.y, 0) * 100.0;
			if (Folk) { Folk->SetActorLocation(Middle); }
			Sim->MinutesPerSecond = 0.2f;
			Sim->SkipToHour(18.f);
			Pass(60);
			TestTrue(FString::Printf(TEXT("The square is dressed for the festival (%d tables and such)"), Preview->GetFeastCount()), Preview->GetFeastCount() > 3);
			int32 Part[3] = {}, Away = 0;
			for (const FHorizonStanding& S : Sim->GetStanding())
			{
				if (S.Feasting < 0 || S.Feasting > 2) { continue; }
				++Part[S.Feasting];
				Away += FMath::Abs(S.Location.X - Middle.X) > Square.w * 50.0 || FMath::Abs(S.Location.Y - Middle.Y) > Square.h * 50.0;
			}
			TestTrue(FString::Printf(TEXT("People dance (%d), sit down to eat (%d) and look on (%d)"), Part[0], Part[1], Part[2]), Part[0] > 5 && Part[1] > 5 && Part[2] > 0);
			TestEqual(TEXT("All of them are in the square"), Away, 0);
			if (Folk) { TestTrue(FString::Printf(TEXT("The dancers are drawn (%d)"), Folk->GetDoingCount(hz::figure::Doing::Dance)), Folk->GetDoingCount(hz::figure::Doing::Dance) > 5); }
			Sim->SkipToHour(9.f);
			Pass(30);
			TestEqual(TEXT("The tables are gone in the morning"), Preview->GetFeastCount(), 0);
		}

		// The next trial in town: everybody has a place in the hall, and somebody speaks.
		int32 Court = -1, Waited = 0;
		for (; Waited < 60 && Court < 0; ++Waited) { Sim->SkipToHour(10.25f); Court = Sim->GetCourt(); }
		if (TestTrue(FString::Printf(TEXT("There is a trial to go to, after %d days"), Waited), Court >= 0))
		{
			const hz::Place& Hall = Sim->GetTown()->places()[static_cast<size_t>(Court)];
			const FVector Corner = Sim->GetTownOrigin(Sim->GetTownIndex()) + FVector(Hall.tx, Hall.ty, 0) * hz::kTile * 100.0, Size = FVector(Hall.tw, Hall.th, 0) * hz::kTile * 100.0;
			if (Folk) { Folk->SetActorLocation(Corner + Size / 2.0); }
			Sim->MinutesPerSecond = 0.2f;
			Pass(60);
			int32 Ways[4] = {}, Outside = 0, Close = 0;
			TArray<FVector> Stood;
			for (const FHorizonStanding& S : Sim->GetStanding())
			{
				if (S.Trying < 0 || S.Trying > 3) { continue; }
				++Ways[S.Trying];
				Outside += S.Location.X < Corner.X || S.Location.Y < Corner.Y || S.Location.X > Corner.X + Size.X || S.Location.Y > Corner.Y + Size.Y;
				for (const FVector& Other : Stood) { Close += FVector::Dist2D(Other, S.Location) < 40.0; }
				Stood.Add(S.Location);
			}
			TestTrue(FString::Printf(TEXT("People are in court (%d seated, %d speaking, %d listening, %d looking at the floor)"), Ways[0], Ways[1], Ways[2], Ways[3]), Ways[0] + Ways[1] > 0 && Ways[2] > 3);
			TestEqual(TEXT("All of them are in the hall"), Outside, 0);
			TestTrue(FString::Printf(TEXT("Hardly anybody stands on anybody's feet (%d)"), Close), Close <= Stood.Num() / 10);
		}

		TArray<uint8> Saved, Again;
		Sim->SaveTown(Saved);
		TestTrue(TEXT("The town saves"), Saved.Num() > 0);
		TestTrue(TEXT("The town loads"), Sim->LoadTown(Saved));
		Sim->SaveTown(Again);
		TestTrue(TEXT("Loading brings back the same town"), Saved == Again);
	}

	World->EndPlay(EEndPlayReason::Quit);
	Game->Shutdown();
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	Game->RemoveFromRoot();
	return !HasAnyErrors();
}

#endif
