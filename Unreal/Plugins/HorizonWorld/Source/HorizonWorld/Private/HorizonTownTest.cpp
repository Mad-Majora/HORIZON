#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HorizonTownPreview.h"
#include "HorizonTownSubsystem.h"

// Runs the preview town in a real Unreal world with no window, the way pressing Play would.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHorizonTownRunsTest, "Horizon.Town.Runs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FHorizonTownRunsTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("HorizonTest"));
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();

	UHorizonTownSubsystem* Sim = World->GetSubsystem<UHorizonTownSubsystem>();
	AHorizonTownPreview* Preview = World->SpawnActor<AHorizonTownPreview>();
	if (TestNotNull(TEXT("The town subsystem exists"), Sim) && TestNotNull(TEXT("The preview spawns"), Preview)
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

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return !HasAnyErrors();
}

#endif
