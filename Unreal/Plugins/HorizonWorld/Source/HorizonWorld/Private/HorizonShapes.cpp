#include "HorizonShapes.h"

#include "Engine/StaticMesh.h"
#include "MeshDescription.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshAttributes.h"

namespace
{
struct FShape
{
	TArray<FVector> At, Out;
	TArray<FIntVector> Faces;
	TArray<int32> Paint;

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

	/** A tapering tube without ends. */
	void Tube(const FVector& From, const FVector& To, double Wide, double Narrow, int32 Around, int32 Material, float Ragged = 0.f, int32 Dice = 0)
	{
		const FVector Way = (To - From).GetSafeNormal();
		const FQuat Turn = FRotationMatrix::MakeFromZ(Way).ToQuat();
		const double Slope = (Wide - Narrow) / FMath::Max(1.0, FVector::Dist(From, To));
		FRandomStream Random(Dice);
		const int32 First = At.Num();
		for (int32 A = 0; A < Around; ++A)
		{
			const double Angle = 2.0 * UE_DOUBLE_PI * A / Around;
			const FVector Side = Turn.RotateVector(FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0));
			const double Reach = Wide * (1.0 + Ragged * Random.FRandRange(-1.f, 1.f));
			Point(From + Side * Reach - Way * (Ragged * Random.FRandRange(0.f, 1.f) * Wide * 0.8), Side + Way * Slope);
			Point(To + Side * Narrow, Side + Way * Slope);
		}
		for (int32 A = 0; A < Around; ++A)
		{
			const int32 I = First + A * 2, J = First + (A + 1) % Around * 2;
			Face(I, J, I + 1, Material);
			Face(J, J + 1, I + 1, Material);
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

UStaticMesh* HorizonShapes::Tree(UObject* Owner, bool bConifer, bool bDetailed)
{
	FShape S;
	const int32 Around = bDetailed ? 7 : 4;
	if (bConifer)
	{
		S.Tube(FVector(0, 0, -40), FVector(0, 0, 700), 22, 6, Around, 0);
		const int32 Skirts = bDetailed ? 6 : 3;
		for (int32 I = 0; I < Skirts; ++I)
		{
			const double Low = 130.0 + 800.0 * I / Skirts, Wide = 230.0 * (1.0 - 0.86 * I / Skirts);
			S.Tube(FVector(0, 0, Low), FVector(0, 0, FMath::Min(1000.0, Low + (bDetailed ? 270.0 : 420.0))), Wide, 4, bDetailed ? 13 : 7, 1, bDetailed ? 0.2f : 0.1f, I + 3);
			// Something dark to see from below.
			S.Tube(FVector(0, 0, Low + 6), FVector(0, 0, Low - 4), Wide * 0.8, 8, bDetailed ? 9 : 5, 1);
		}
	}
	else
	{
		S.Tube(FVector(0, 0, -40), FVector(12, 6, 560), 27, 14, Around, 0);
		if (bDetailed)
		{
			S.Tube(FVector(6, 4, 330), FVector(170, 60, 600), 11, 5, 5, 0);
			S.Tube(FVector(6, 4, 390), FVector(-130, -110, 640), 10, 5, 5, 0);
			S.Ball(FVector(10, 0, 760), FVector(235, 235, 225), 3, 0.5f, 1, 1);
			S.Ball(FVector(170, 70, 640), FVector(165, 160, 135), 2, 0.5f, 1, 2);
			S.Ball(FVector(-150, -120, 660), FVector(170, 165, 140), 2, 0.5f, 1, 3);
			S.Ball(FVector(-70, 170, 620), FVector(165, 155, 130), 2, 0.5f, 1, 4);
			S.Ball(FVector(80, -165, 600), FVector(155, 160, 125), 2, 0.5f, 1, 5);
		}
		else { S.Ball(FVector(0, 0, 690), FVector(300, 290, 270), 1, 0.5f, 1, 1); }
	}
	UStaticMesh* Mesh = S.Build(Owner, 2);
	if (bDetailed) { Solid(Mesh, FVector(0, 0, 150), FVector(44, 44, 300)); }
	return Mesh;
}

UStaticMesh* HorizonShapes::Grass(UObject* Owner)
{
	FShape S;
	FRandomStream Dice(11);
	for (int32 I = 0; I < 16; ++I)
	{
		const FVector Root(Dice.FRandRange(-48.f, 48.f), Dice.FRandRange(-48.f, 48.f), -4);
		const double Tall = Dice.FRandRange(16.f, 40.f);
		const FVector Side = FRotator(0, Dice.FRandRange(0.f, 360.f), 0).Vector(), Lean = FVector(-Side.Y, Side.X, 0) * Dice.FRandRange(-0.45f, 0.45f);
		const FVector Mid = Root + (FVector(0, 0, 0.6) + Lean * 0.35) * Tall, Tip = Root + (FVector(0, 0, 1) + Lean) * Tall;
		// Blades take their light from the sky, like the ground they stand on. Each is there twice, to be seen from both sides.
		for (int32 Back = 0; Back < 2; ++Back)
		{
			const int32 A = S.Point(Root - Side * 1.6, FVector::UpVector), B = S.Point(Root + Side * 1.6, FVector::UpVector);
			const int32 C = S.Point(Mid - Side * 1.1, FVector::UpVector), D = S.Point(Mid + Side * 1.1, FVector::UpVector), E = S.Point(Tip, FVector::UpVector);
			auto Both = [&](int32 X, int32 Y, int32 Z) { if (Back) { Swap(Y, Z); } S.Faces.Add(FIntVector(X, Y, Z)); S.Paint.Add(0); };
			Both(A, B, C);
			Both(B, D, C);
			Both(C, D, E);
		}
	}
	return S.Build(Owner, 1);
}

UStaticMesh* HorizonShapes::Boulder(UObject* Owner)
{
	FShape S;
	S.Ball(FVector(0, 0, 8), FVector(52, 44, 36), 2, 0.7f, 0, 8);
	UStaticMesh* Mesh = S.Build(Owner, 1);
	Solid(Mesh, FVector(0, 0, 8), FVector(76, 62, 54));
	return Mesh;
}

UStaticMesh* HorizonShapes::Leg(UObject* Owner)
{
	FShape S;
	S.Tube(FVector(0, 0, -100), FVector(0, 0, 8), 5, 10, 6, 0);
	return S.Build(Owner, 1);
}

UStaticMesh* HorizonShapes::Beast(UObject* Owner, const FBeastPlan& P)
{
	FShape S;
	const double Half = P.Long / 2;
	if (P.bUpright)
	{
		const double Hip = P.Legs, Chest = (P.Tall - P.Head * 2 + Hip) / 2;
		S.Ball(FVector(0, 0, Chest), FVector(P.Thick * 0.75, P.Thick, (P.Tall - P.Head * 2 - Hip) / 2 + P.Thick * 0.2), 2, 0.25f, 0, 1);
		S.Ball(FVector(P.Head * 0.4, 0, P.Tall - P.Head), FVector(P.Head, P.Head * 0.85, P.Head), 1, 0.2f, 0, 2);
		for (int32 I = -1; I <= 1; I += 2) { S.Tube(FVector(0, I * P.Thick * 0.95, P.Tall - P.Head * 2.4), FVector(P.Thick * 0.5, I * P.Thick * 1.25, Hip * 0.85), P.Thick * 0.28, P.Thick * 0.2, 6, 0); }
		return S.Build(Owner, 1);
	}
	const double Back = P.Tall - P.Thick;  // height of the middle of the body
	S.Ball(FVector(-Half * 0.1, 0, Back), FVector(Half, P.Thick * 0.8, P.Thick), 2, 0.12f, 0, 1);
	S.Ball(FVector(Half * 0.5, 0, Back + P.Thick * 0.12), FVector(Half * 0.45, P.Thick * 0.85, P.Thick * 1.05), 1, 0.1f, 0, 2);
	const FVector Face(Half + P.Neck * 0.7, 0, Back + P.Thick * 0.5 + P.Neck);
	S.Tube(FVector(Half * 0.6, 0, Back + P.Thick * 0.2), Face, P.Thick * 0.6, P.Head * 0.6, 7, 0);
	S.Ball(Face + FVector(P.Head * 0.6, 0, 0), FVector(P.Head * 1.35, P.Head * 0.62, P.Head * 0.72), 1, 0.05f, 0, 3, FRotator(-18, 0, 0));
	S.Tube(FVector(-Half * 0.95, 0, Back + P.Thick * 0.4), FVector(-Half * 1.35, 0, Back - P.Thick * 0.5), P.Thick * 0.16, P.Thick * 0.05, 5, 0);
	for (int32 I = -1; I <= 1; I += 2)
	{
		const FVector Ear = Face + FVector(0, I * P.Head * 0.4, P.Head * 0.5);
		S.Tube(Ear, Ear + FVector(-P.Head * 0.2, I * P.Head * 0.35, P.Head * 0.6), P.Head * 0.2, 1, 4, 0);
		if (P.Horns > 0.f)
		{
			S.Tube(Ear, Ear + FVector(-P.Horns * 0.3, I * P.Horns * 0.5, P.Horns * 0.7), 3, 2, 5, 0);
			S.Tube(Ear + FVector(-P.Horns * 0.3, I * P.Horns * 0.5, P.Horns * 0.7), Ear + FVector(P.Horns * 0.1, I * P.Horns * 0.6, P.Horns * 1.15), 2.4, 0.5, 5, 0);
		}
		if (P.bWings)
		{
			// Folded along the back.
			S.Ball(FVector(-Half * 0.35, I * P.Thick * 0.85, Back + P.Thick * 0.5), FVector(Half * 1.1, P.Thick * 0.16, P.Thick * 0.75), 1, 0.1f, 0, 5, FRotator(12, 0, 0));
		}
	}
	return S.Build(Owner, 1);
}
