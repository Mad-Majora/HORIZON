#include "HorizonShapes.h"

#include "HorizonHeavens.h"
#include "Engine/StaticMesh.h"
#include "MeshDescription.h"
#include "PhysicsEngine/BodySetup.h"
#include "ProceduralMeshComponent.h"
#include "StaticMeshAttributes.h"

namespace
{
struct FShape
{
	TArray<FVector> At, Out;
	TArray<FIntVector> Faces;
	TArray<int32> Paint;
	TArray<FVector4f> Tints;  // empty for plain white

	int32 Point(const FVector& P, const FVector& N) { Out.Add(N.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector)); return At.Add(P); }
	/** Turned so that its front looks the way its corners' normals point. */
	void Face(int32 A, int32 B, int32 C, int32 Material)
	{
		const FVector Front = FVector::CrossProduct(At[C] - At[A], At[B] - At[A]);
		if ((Front | (Out[A] + Out[B] + Out[C])) < 0) { Swap(B, C); }
		Faces.Add(FIntVector(A, B, C));
		Paint.Add(Material);
	}

	/** A lumpy ball. Rough is how far bumps stick out, as a part of its size. */
	void Ball(const FVector& Middle, const FVector& Size, int32 Detail, float Rough, int32 Material, int32 Dice, const FRotator& Turn = FRotator::ZeroRotator)
	{
		const int32 Rings = 3 + Detail * 2, Around = 5 + Detail * 3, First = At.Num();
		auto Add = [&](const FVector& Way)
		{
			const FVector Spot = Way * 1.7 + FVector(Dice * 3.7, Dice * 1.3, Dice * 2.9);
			const double Swell = 1.0 + Rough * (FMath::PerlinNoise3D(Spot) + 0.5 * FMath::PerlinNoise3D(Spot * 2.3));
			Point(Middle + Turn.RotateVector(Way * Size * Swell), Turn.RotateVector(Way / Size));
		};
		Add(FVector::UpVector);
		for (int32 R = 1; R < Rings; ++R)
		{
			const double Down = UE_DOUBLE_PI * R / Rings;
			for (int32 A = 0; A < Around; ++A)
			{
				const double Turned = 2.0 * UE_DOUBLE_PI * (A + 0.5 * (R % 2)) / Around;
				Add(FVector(FMath::Sin(Down) * FMath::Cos(Turned), FMath::Sin(Down) * FMath::Sin(Turned), FMath::Cos(Down)));
			}
		}
		Add(-FVector::UpVector);
		const int32 Last = At.Num() - 1;
		auto Index = [&](int32 R, int32 A) { return First + 1 + (R - 1) * Around + A % Around; };
		for (int32 A = 0; A < Around; ++A)
		{
			Face(First, Index(1, A), Index(1, A + 1), Material);
			Face(Last, Index(Rings - 1, A), Index(Rings - 1, A + 1), Material);
			for (int32 R = 1; R + 1 < Rings; ++R)
			{
				const int32 Lean = R % 2;  // every other ring is turned by half a step
				Face(Index(R, A), Index(R, A + 1), Index(R + 1, A + Lean), Material);
				Face(Index(R + 1, A), Index(R + 1, A + 1), Index(R, A + 1 - Lean), Material);
			}
		}
	}

	UStaticMesh* Build(UObject* Owner, int32 Materials) const
	{
		FMeshDescription Mesh;
		FStaticMeshAttributes Has(Mesh);
		Has.Register();
		TVertexAttributesRef<FVector3f> Spots = Has.GetVertexPositions();
		TVertexInstanceAttributesRef<FVector3f> Normals = Has.GetVertexInstanceNormals(), Tangents = Has.GetVertexInstanceTangents();
		TVertexInstanceAttributesRef<float> Signs = Has.GetVertexInstanceBinormalSigns();
		TVertexInstanceAttributesRef<FVector2f> Marks = Has.GetVertexInstanceUVs();
		TVertexInstanceAttributesRef<FVector4f> Colours = Has.GetVertexInstanceColors();
		TPolygonGroupAttributesRef<FName> Slots = Has.GetPolygonGroupMaterialSlotNames();
		TArray<FName> Names;
		TArray<FPolygonGroupID> Groups;
		for (int32 M = 0; M < Materials; ++M)
		{
			Names.Add(FName(TEXT("Paint"), M));
			Groups.Add(Mesh.CreatePolygonGroup());
			Slots[Groups[M]] = Names[M];
		}
		TArray<FVertexInstanceID> Corners;
		for (int32 I = 0; I < At.Num(); ++I)
		{
			const FVertexID Vertex = Mesh.CreateVertex();
			Spots[Vertex] = FVector3f(At[I]);
			const FVertexInstanceID Corner = Mesh.CreateVertexInstance(Vertex);
			FVector Along, Across;
			Out[I].FindBestAxisVectors(Along, Across);
			Normals[Corner] = FVector3f(Out[I]);
			Tangents[Corner] = FVector3f(Along);
			Signs[Corner] = 1.f;
			Marks.Set(Corner, 0, FVector2f(static_cast<float>(At[I].X), static_cast<float>(At[I].Z)) / 100.f);
			if (Tints.IsValidIndex(I)) { Colours[Corner] = Tints[I]; }
			Corners.Add(Corner);
		}
		for (int32 I = 0; I < Faces.Num(); ++I)
		{
			const FIntVector& F = Faces[I];
			if (F.X == F.Y || F.Y == F.Z || F.X == F.Z) { continue; }
			const FVertexInstanceID Three[] = { Corners[F.X], Corners[F.Y], Corners[F.Z] };
			Mesh.CreateTriangle(Groups[Paint[I]], Three);
		}
		UStaticMesh* Made = NewObject<UStaticMesh>(Owner);
		for (const FName& Name : Names) { Made->GetStaticMaterials().Add(FStaticMaterial(nullptr, Name, Name)); }
		UStaticMesh::FBuildMeshDescriptionsParams How;
		How.bBuildSimpleCollision = false;
		How.bFastBuild = true;
		Made->BuildFromMeshDescriptions({ &Mesh }, How);
		return Made;
	}
};

void Solid(UStaticMesh* Mesh, const FVector& Middle, const FVector& Size)
{
	Mesh->CreateBodySetup();
	UBodySetup* Body = Mesh->GetBodySetup();
	FKBoxElem Box(static_cast<float>(Size.X), static_cast<float>(Size.Y), static_cast<float>(Size.Z));
	Box.Center = Middle;
	Body->AggGeom.BoxElems.Add(Box);
	Body->CollisionTraceFlag = CTF_UseSimpleAsComplex;
	Body->CreatePhysicsMeshes();
}
}

UStaticMesh* HorizonShapes::Planted(UObject* Owner, const hz::plants::Plant& Plant, bool bSolid)
{
	FShape S;
	for (const hz::figure::Mesh* Part : { &Plant.wood, &Plant.leaf })
	{
		const int32 First = S.At.Num();
		for (size_t I = 0; I < Part->at.size(); ++I)
		{
			S.At.Add(FVector(Part->at[I].x, Part->at[I].y, Part->at[I].z) * 100.0);
			S.Out.Add(FVector(Part->out[I].x, Part->out[I].y, Part->out[I].z));
			S.Tints.Add(FVector4f(Part->colour[I].x / 8.f, Part->colour[I].y / 8.f, Part->colour[I].z / 8.f, Part == &Plant.leaf ? 1.f : 0.f));
		}
		for (size_t I = 0; I + 2 < Part->faces.size(); I += 3)
		{
			S.Faces.Add(FIntVector(First + Part->faces[I], First + Part->faces[I + 1], First + Part->faces[I + 2]));
			S.Paint.Add(0);
		}
	}
	UStaticMesh* Mesh = S.Build(Owner, 1);
	if (bSolid) { Solid(Mesh, FVector(0, 0, 150), FVector(50, 50, 300)); }
	return Mesh;
}

UStaticMesh* HorizonShapes::Boulder(UObject* Owner)
{
	FShape S;
	S.Ball(FVector(0, 0, 8), FVector(52, 44, 36), 2, 0.7f, 0, 8);
	UStaticMesh* Mesh = S.Build(Owner, 1);
	Solid(Mesh, FVector(0, 0, 8), FVector(76, 62, 54));
	return Mesh;
}

UStaticMesh* HorizonShapes::Sculpted(UObject* Owner, const hz::figure::Mesh& Shape)
{
	FShape S;
	for (size_t I = 0; I < Shape.at.size(); ++I)
	{
		S.At.Add(FVector(Shape.at[I].x, Shape.at[I].y, Shape.at[I].z));
		S.Out.Add(FVector(Shape.out[I].x, Shape.out[I].y, Shape.out[I].z));
		S.Tints.Add(FVector4f(Shape.colour[I].x, Shape.colour[I].y, Shape.colour[I].z, 8.f) / 8.f);
	}
	for (size_t I = 0; I + 2 < Shape.faces.size(); I += 3)
	{
		S.Faces.Add(FIntVector(Shape.faces[I], Shape.faces[I + 1], Shape.faces[I + 2]));
		S.Paint.Add(0);
	}
	return S.Build(Owner, 1);
}

UStaticMesh* HorizonShapes::Moon(UObject* Owner, int32 Which) { return Sculpted(Owner, Which == 2 ? hz::heavens::ring() : hz::heavens::moon(Which == 0)); }

UStaticMesh* HorizonShapes::Stars(UObject* Owner) { return Sculpted(Owner, hz::heavens::stars()); }

void HorizonShapes::Lay(UProceduralMeshComponent* To, const hz::figure::Mesh& Shape, UMaterialInterface* Dress, bool bSolid, const FLinearColor& Dye)
{
	TArray<FVector> At, Up;
	TArray<FColor> Colours;
	At.Reserve(static_cast<int32>(Shape.at.size()));
	Up.Reserve(At.Max());
	Colours.Reserve(At.Max());
	for (size_t I = 0; I < Shape.at.size(); ++I)
	{
		const hz::figure::V3 &P = Shape.at[I], &N = Shape.out[I], &C = Shape.colour[I];
		At.Add(FVector(P.x, P.y, P.z) * 100.0);
		Up.Add(FVector(N.x, N.y, N.z));
		Colours.Add(FLinearColor(C.x * Dye.R / 8.f, C.y * Dye.G / 8.f, C.z * Dye.B / 8.f, 0.f).ToFColor(true));
	}
	const TArray<int32> Order(Shape.faces.data(), static_cast<int32>(Shape.faces.size()));
	const int32 Section = To->GetNumSections();
	To->CreateMeshSection(Section, At, Order, Up, TArray<FVector2D>(), Colours, TArray<FProcMeshTangent>(), bSolid);
	To->SetMaterial(Section, Dress);
}
