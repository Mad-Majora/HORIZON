#pragma once

#include "CoreMinimal.h"
#include "HorizonPlants.h"

class UMaterialInterface;
class UProceduralMeshComponent;
class UStaticMesh;

/** Simple solid shapes, made when play starts, that look less like toys than the engine's own cones and balls. */
namespace HorizonShapes
{
/** A tree, a herb or anything else that grows, in metres. M_Leaf dyes its leaves for each copy and leaves its wood alone. Solid ones have a trunk to bump into. */
UStaticMesh* Planted(UObject* Owner, const hz::plants::Plant& Plant, bool bSolid = false);
/** A boulder about a metre across, half sunk at its origin. */
UStaticMesh* Boulder(UObject* Owner);

/** Any sculpted shape with its colours, which are stored at an eighth of their strength. */
UStaticMesh* Sculpted(UObject* Owner, const hz::figure::Mesh& Shape);
/** Adds a shape in metres to a mesh that is built in place, as its next section. */
void Lay(UProceduralMeshComponent* To, const hz::figure::Mesh& Shape, UMaterialInterface* Dress, bool bSolid, const FLinearColor& Dye = FLinearColor::White);
/** 0 is the great cracked moon, 1 the small whole one and 2 the ring, all ten metres in radius before scaling. */
HORIZONWORLD_API UStaticMesh* Moon(UObject* Owner, int32 Which);
/** Every star, as specks ten metres away. */
HORIZONWORLD_API UStaticMesh* Stars(UObject* Owner);
}
