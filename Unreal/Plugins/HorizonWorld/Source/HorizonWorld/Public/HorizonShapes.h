#pragma once

#include "CoreMinimal.h"
#include "HorizonPlants.h"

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
}
