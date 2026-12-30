#include "HorizonCloth.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(HorizonCloth)

UHorizonCloth::UHorizonCloth(const FObjectInitializer& Init) : Super(Init)
{
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void UHorizonCloth::Hang(float Width, float Height, UMaterialInterface* Material)
{
	const int32 Across = FMath::Clamp(FMath::RoundToInt32(Width / 11.f), 4, 16), Down = FMath::Clamp(FMath::RoundToInt32(Height / 12.f), 4, 18);
	Sheet.hang(Across, Down, Width, Height);
	TArray<int32> Triangles;
	for (int32 R = 0; R < Down; ++R)
	{
		for (int32 C = 0; C < Across; ++C)
		{
			Marks.Add(FVector2D(C / double(Across - 1), R / double(Down - 1)));
			if (R + 1 == Down || C + 1 == Across) { continue; }
			const int32 I = R * Across + C;
			Triangles.Append({ I, I + 1, I + Across, I + 1, I + Across + 1, I + Across });
		}
	}
	Copy();
	CreateMeshSection(0, Points, Triangles, Normals, Marks, NoColors, NoTangents, false);
	SetMaterial(0, Material);
}

void UHorizonCloth::Copy()
{
	Points.SetNum(static_cast<int32>(Sheet.at.size()));
	Normals.SetNum(Points.Num());
	for (int32 I = 0; I < Points.Num(); ++I)
	{
		const hz::Vec3& P = Sheet.at[static_cast<size_t>(I)];
		const hz::Vec3 N = Sheet.normal(I % Sheet.cols, I / Sheet.cols);
		Points[I] = FVector(P.x, P.y, P.z);
		Normals[I] = FVector(N.x, N.y, N.z);
	}
}

void UHorizonCloth::Blow(float DeltaTime, const FVector& Wind, float Wet, const TArray<FVector>& Feet)
{
	if (Points.IsEmpty()) { return; }
	const FTransform& Here = GetComponentTransform();
	const FVector W = Here.InverseTransformVector(Wind);
	std::vector<hz::Sheet::Body> Bodies;
	for (const FVector& F : Feet)
	{
		const FVector L = Here.InverseTransformPosition(F);
		if (L.Size2D() < 350.0 && L.Z > -400.0 && L.Z < 0.0) { Bodies.push_back({ { float(L.X), float(L.Y), float(L.Z) }, 175.f, 32.f }); }
	}
	Sheet.wet = Wet;
	Sheet.step(DeltaTime, { float(W.X), float(W.Y), float(W.Z) }, Bodies.data(), static_cast<int>(Bodies.size()));
	Copy();
	UpdateMeshSection(0, Points, Normals, Marks, NoColors, NoTangents);
}

float UHorizonCloth::GetSwing() const
{
	float Total = 0.f;
	for (int32 C = 0; C < Sheet.cols; ++C) { Total += FMath::Abs(Sheet.at[static_cast<size_t>((Sheet.rows - 1) * Sheet.cols + C)].y); }
	return Sheet.cols > 0 ? Total / Sheet.cols : 0.f;
}
