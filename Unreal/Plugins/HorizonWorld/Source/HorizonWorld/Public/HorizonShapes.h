#pragma once

#include "CoreMinimal.h"

class UStaticMesh;

/** Simple solid shapes, made when play starts, that look less like toys than the engine's own cones and balls. */
namespace HorizonShapes
{
/** A tree 10 metres tall that stands on its origin. Material 0 is bark and 1 is leaves. Solid ones have a trunk to bump into. */
UStaticMesh* Tree(UObject* Owner, bool bConifer, bool bDetailed);
/** A tuft of grass about a metre across and up to 40 cm tall. */
UStaticMesh* Grass(UObject* Owner);
/** A boulder about a metre across, half sunk at its origin. */
UStaticMesh* Boulder(UObject* Owner);

/** How a kind of beast is built, in centimetres. */
struct FBeastPlan
{
	float Long, Tall, Thick, Legs, Head, Neck, Horns;
	bool bUpright = false, bWings = false;
	FLinearColor Color;
};
/** The body without its legs, facing along X with its feet at the origin. */
UStaticMesh* Beast(UObject* Owner, const FBeastPlan& Plan);
/** One leg, a metre long, hanging down from its origin. */
UStaticMesh* Leg(UObject* Owner);
}
