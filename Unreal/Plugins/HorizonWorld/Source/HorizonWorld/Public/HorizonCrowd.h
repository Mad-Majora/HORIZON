#pragma once

#include "CoreMinimal.h"
#include "HorizonFigure.h"
#include "UObject/WeakObjectPtr.h"

class AActor;
class UInstancedStaticMeshComponent;
class UMaterialInterface;

/** Many copies of one part of a body, each in its own place and colour, laid out afresh every frame. */
struct FHorizonCrowd
{
	TWeakObjectPtr<UInstancedStaticMeshComponent> Part;

	void Make(AActor* Owner, const hz::figure::Mesh& Shape, UMaterialInterface* Skin, bool bShadow = true);
	void Add(const FTransform& Where, const FLinearColor& Color);
	/** Shows what was added since the last time. */
	void Flush();
	int32 Num() const { return Shown; }

	/** A joint of a figure that stands at Whole. */
	static FTransform Place(const hz::figure::Joint& J, const FTransform& Whole);

private:
	TArray<FTransform> At;
	TArray<float> Colors, ShownColors;
	int32 Shown = 0;
};
