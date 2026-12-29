#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HorizonTownPreview.h"
#include "HorizonTownSubsystem.h"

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
		const float Before = Sim->GetHour();
		for (int32 Frame = 0; Frame < 300; ++Frame) { World->Tick(LEVELTICK_All, 0.1f); }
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
			TestTrue(FString::Printf(TEXT("%s are drawn (%d)"), *Part->GetName(), Part->GetInstanceCount()), Part->GetInstanceCount() > 0);
			if (Part->GetName() == TEXT("Residents")) { TestEqual(TEXT("Everyone in town has a marker"), Part->GetInstanceCount(), Ids.Num()); }
		}

		if (Ids.Num() > 0)
		{
			const FHorizonResident Someone = Sim->GetResident(Ids[0]);
			TestFalse(TEXT("People have names"), Someone.Name.IsEmpty());
			TestFalse(TEXT("People answer a greeting"), Sim->Talk(Ids[0], EHorizonTopic::Greeting).IsEmpty());
			AddInfo(FString::Printf(TEXT("%s, %d people. %s is %d: %s"), *Sim->GetTownName(), Ids.Num(), *Someone.Name, Someone.Age, *Someone.Doing));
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
