// Projet GAIA - Partie 2 : implementation du L-system.
#include "Flora/GaiaLSystem.h"

void FGaiaMeshData::Reset()
{
	Vertices.Reset();
	Triangles.Reset();
	Normals.Reset();
	Colors.Reset();
}

void FGaiaMeshData::AddTriangle(int32 A, int32 B, int32 C, const FVector& OutwardHint)
{
	// Convention Unreal : la face visible a pour normale (C - A) x (B - A).
	const FVector Normal = FVector::CrossProduct(Vertices[C] - Vertices[A], Vertices[B] - Vertices[A]);
	if (FVector::DotProduct(Normal, OutwardHint) >= 0.f)
	{
		Triangles.Append({ A, B, C });
	}
	else
	{
		Triangles.Append({ A, C, B });
	}
}

FString FGaiaLSystem::Expand(const FGaiaPlantSpecies& Species, FRandomStream& Rng, int32 MaxLength)
{
	// Regroupe les regles par predecesseur pour un tirage pondere rapide.
	TMap<TCHAR, TArray<const FGaiaLSystemRule*>> RulesBySymbol;
	for (const FGaiaLSystemRule& R : Species.Rules)
	{
		if (R.Predecessor.Len() > 0 && R.Probability > 0.f)
		{
			RulesBySymbol.FindOrAdd(R.Predecessor[0]).Add(&R);
		}
	}

	FString Current = Species.Axiom;
	for (int32 Iter = 0; Iter < Species.Iterations; ++Iter)
	{
		FString Next;
		Next.Reserve(Current.Len() * 4);
		for (const TCHAR C : Current)
		{
			const TArray<const FGaiaLSystemRule*>* Candidates = RulesBySymbol.Find(C);
			if (!Candidates)
			{
				Next.AppendChar(C); // symbole terminal : recopie
				continue;
			}
			float Total = 0.f;
			for (const FGaiaLSystemRule* R : *Candidates) { Total += R->Probability; }
			float Pick = Rng.FRand() * Total;
			const FGaiaLSystemRule* Chosen = (*Candidates)[0];
			for (const FGaiaLSystemRule* R : *Candidates)
			{
				Pick -= R->Probability;
				if (Pick <= 0.f) { Chosen = R; break; }
			}
			Next += Chosen->Successor;
		}
		Current = MoveTemp(Next);
		if (Current.Len() > MaxLength)
		{
			// Garde-fou : la croissance exponentielle d'un L-system peut exploser la memoire.
			break;
		}
	}
	return Current;
}

namespace
{
	struct FTurtle
	{
		FVector Position = FVector::ZeroVector;
		FQuat Orientation = FQuat::Identity; // axe local Z = direction de croissance (heading)
		int32 Depth = 0;
	};

	void AddCylinder(FGaiaMeshData& Out, const FVector& Start, const FVector& End, float R0, float R1, const FLinearColor& Color, int32 Sides)
	{
		const FVector Axis = (End - Start).GetSafeNormal();
		if (Axis.IsNearlyZero()) { return; }
		FVector Tangent, Bitangent;
		Axis.FindBestAxisVectors(Tangent, Bitangent);

		const int32 Base = Out.Vertices.Num();
		for (int32 s = 0; s < Sides; ++s)
		{
			const float Angle = 2.f * PI * s / Sides;
			const FVector Dir = Tangent * FMath::Cos(Angle) + Bitangent * FMath::Sin(Angle);
			Out.Vertices.Add(Start + Dir * R0);
			Out.Vertices.Add(End + Dir * R1);
			Out.Normals.Add(Dir);
			Out.Normals.Add(Dir);
			Out.Colors.Add(Color * 0.85f);
			Out.Colors.Add(Color);
		}
		for (int32 s = 0; s < Sides; ++s)
		{
			const int32 A0 = Base + s * 2;
			const int32 A1 = A0 + 1;
			const int32 B0 = Base + ((s + 1) % Sides) * 2;
			const int32 B1 = B0 + 1;
			const FVector Outward = Out.Normals[A0] + Out.Normals[B0];
			Out.AddTriangle(A0, A1, B0, Outward);
			Out.AddTriangle(B0, A1, B1, Outward);
		}
	}

	void AddLeaf(FGaiaMeshData& Out, const FVector& Center, const FQuat& Orientation, float Size, const FLinearColor& Color)
	{
		// Octaedre aplati oriente selon la branche : lisible et peu couteux.
		const FVector Up = Orientation.GetAxisZ() * Size * 0.6f;
		const FVector AX = Orientation.GetAxisX() * Size;
		const FVector AY = Orientation.GetAxisY() * Size;
		const FVector Points[6] = { Center + Up, Center - Up * 0.4f, Center + AX, Center - AX, Center + AY, Center - AY };
		const int32 Base = Out.Vertices.Num();
		for (const FVector& P : Points)
		{
			Out.Vertices.Add(P);
			Out.Normals.Add((P - Center).GetSafeNormal());
			Out.Colors.Add(Color);
		}
		const int32 Ring[4] = { 2, 4, 3, 5 };
		for (int32 i = 0; i < 4; ++i)
		{
			const int32 A = Base + Ring[i];
			const int32 B = Base + Ring[(i + 1) % 4];
			const FVector Mid = (Out.Vertices[A] + Out.Vertices[B]) * 0.5f;
			Out.AddTriangle(Base + 0, A, B, (Mid + Up) - Center);
			Out.AddTriangle(Base + 1, A, B, (Mid - Up) - Center);
		}
	}
}

void FGaiaLSystem::BuildMesh(const FString& Word, const FGaiaPlantSpecies& Species, FRandomStream& Rng, FGaiaMeshData& Out, int32 CylinderSides)
{
	Out.Reset();
	TArray<FTurtle> Stack;
	FTurtle T;

	auto Rotate = [&Species, &Rng](FTurtle& Turtle, const FVector& LocalAxis, float Sign)
	{
		const float Degrees = Sign * (Species.BranchAngle + Rng.FRandRange(-Species.AngleJitter, Species.AngleJitter));
		Turtle.Orientation = Turtle.Orientation * FQuat(LocalAxis, FMath::DegreesToRadians(Degrees));
	};

	for (const TCHAR C : Word)
	{
		switch (C)
		{
		case TEXT('F'):
		case TEXT('f'):
		{
			const float Length = Species.SegmentLength * FMath::Pow(Species.LengthDecay, static_cast<float>(T.Depth));
			const FVector Start = T.Position;
			T.Position += T.Orientation.GetAxisZ() * Length;
			if (C == TEXT('F'))
			{
				const float R0 = Species.BaseRadius * FMath::Pow(Species.RadiusDecay, static_cast<float>(T.Depth));
				AddCylinder(Out, Start, T.Position, R0, R0 * 0.9f, Species.TrunkColor, CylinderSides);
			}
			// Tropisme : on fait pivoter le cap vers +Z (ou -Z si negatif).
			if (!FMath::IsNearlyZero(Species.Tropism))
			{
				const FVector Heading = T.Orientation.GetAxisZ();
				const FVector Target = Species.Tropism > 0.f ? FVector::UpVector : FVector::DownVector;
				const FVector BendAxis = FVector::CrossProduct(Heading, Target);
				if (!BendAxis.IsNearlyZero())
				{
					const float Angle = FMath::Abs(Species.Tropism) * FMath::Asin(FMath::Clamp(BendAxis.Size(), 0.f, 1.f));
					T.Orientation = FQuat(BendAxis.GetSafeNormal(), Angle) * T.Orientation;
				}
			}
			break;
		}
		case TEXT('+'): Rotate(T, FVector::XAxisVector, 1.f); break;
		case TEXT('-'): Rotate(T, FVector::XAxisVector, -1.f); break;
		case TEXT('&'): Rotate(T, FVector::YAxisVector, 1.f); break;
		case TEXT('^'): Rotate(T, FVector::YAxisVector, -1.f); break;
		case TEXT('\\'): Rotate(T, FVector::ZAxisVector, 1.f); break;
		case TEXT('/'): Rotate(T, FVector::ZAxisVector, -1.f); break;
		case TEXT('|'): T.Orientation = T.Orientation * FQuat(FVector::XAxisVector, PI); break;
		case TEXT('['):
			Stack.Push(T);
			T.Depth++;
			break;
		case TEXT(']'):
			if (Stack.Num() > 0) { T = Stack.Pop(EAllowShrinking::No); }
			break;
		case TEXT('L'):
			AddLeaf(Out, T.Position, T.Orientation, Species.LeafSize * Rng.FRandRange(0.8f, 1.2f), Species.LeafColor);
			break;
		default:
			break; // symboles de reecriture uniquement
		}
	}
}
