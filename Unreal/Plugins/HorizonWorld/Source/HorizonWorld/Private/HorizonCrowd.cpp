#include "HorizonCrowd.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "HorizonShapes.h"

void FHorizonCrowd::Make(AActor* Owner, const hz::figure::Mesh& Shape, UMaterialInterface* Skin, bool bShadow)
{
	if (Shape.faces.empty()) { return; }
	UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(Owner);
	C->SetupAttachment(Owner->GetRootComponent());
	C->SetStaticMesh(HorizonShapes::Sculpted(Owner, Shape));
	C->SetNumCustomDataFloats(3);
	C->SetMaterial(0, Skin);
	C->SetCollisionProfileName(TEXT("NoCollision"));
	C->SetCastShadow(bShadow);
	// People are made of parts that lie inside each other. Light bounced between those without end, and lit faces and walls yellow.
	C->SetAffectDynamicIndirectLighting(false);
	C->SetAffectDistanceFieldLighting(false);
	C->RegisterComponent();
	Part = C;
}

void FHorizonCrowd::Add(const FTransform& Where, const FLinearColor& Color)
{
	At.Add(Where);
	Colors.Append({ Color.R, Color.G, Color.B });
}

void FHorizonCrowd::Flush()
{
	if (UInstancedStaticMeshComponent* C = Part.Get())
	{
		const bool bRecount = C->GetInstanceCount() != At.Num();
		if (bRecount)
		{
			C->ClearInstances();
			if (!At.IsEmpty()) { C->AddInstances(At, false, true); }
		}
		else if (!At.IsEmpty()) { C->BatchUpdateInstancesTransforms(0, At, true, true, false); }
		if (bRecount || Colors != ShownColors)
		{
			for (int32 I = 0; I < At.Num(); ++I) { C->SetCustomData(I, MakeArrayView(&Colors[I * 3], 3), I + 1 == At.Num()); }
			ShownColors = Colors;
		}
	}
	Shown = At.Num();
	At.Reset();
	Colors.Reset();
}

FTransform FHorizonCrowd::Place(const hz::figure::Joint& J, const FTransform& Whole)
{
	auto V = [](const hz::figure::V3& P) { return FVector(P.x, P.y, P.z); };
	return FTransform(FMatrix(V(J.x), V(J.y), V(J.z), V(J.at))) * Whole;
}
