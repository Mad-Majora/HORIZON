#pragma once

#include "CoreMinimal.h"
#include "HorizonSheet.h"
#include "ProceduralMeshComponent.h"
#include "HorizonCloth.generated.h"

/** A piece of cloth hanging from its top edge, which runs along local X. The wind and passing people move it. */
UCLASS()
class HORIZONWORLD_API UHorizonCloth : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	UHorizonCloth(const FObjectInitializer& Init);

	void Hang(float Width, float Height, UMaterialInterface* Material);
	/** Feet are where nearby people stand, in world space. */
	void Blow(float DeltaTime, const FVector& Wind, float Wet, const TArray<FVector>& Feet);
	/** How far the bottom edge is from hanging straight down, in centimetres. */
	float GetSwing() const;

	bool bLaundry = false;

private:
	hz::Sheet Sheet;
	TArray<FVector> Points, Normals;
	TArray<FVector2D> Marks;
	TArray<FColor> NoColors;
	TArray<FProcMeshTangent> NoTangents;

	void Copy();
};
