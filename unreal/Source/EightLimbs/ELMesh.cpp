#include "ELMesh.h"

#include "ELTypes.h"
#include "Engine/Texture2D.h"
#include "ProceduralMeshComponent.h"
#include "TextureResource.h"

// ------------------------------------------------------------------ meshes

FELMesh FELMesh::Lathe(int32 Seg, bool bInvert, const TArray<double>& Pairs)
{
	FELMesh M;
	const int32 NP = Pairs.Num() / 2;
	TArray<float> Len;
	Len.Add(0.f);
	for (int32 I = 1; I < NP; ++I)
		Len.Add(Len.Last() + FVector2D(Pairs[I * 2] - Pairs[I * 2 - 2], Pairs[I * 2 + 1] - Pairs[I * 2 - 1]).Size());
	const float Total = FMath::Max(Len.Last(), 1e-3f);
	for (int32 I = 0; I < NP; ++I)
	{
		const int32 A = FMath::Max(0, I - 1), B = FMath::Min(NP - 1, I + 1);
		FVector2D Tan(Pairs[B * 2] - Pairs[A * 2], Pairs[B * 2 + 1] - Pairs[A * 2 + 1]);
		Tan.Normalize();
		FVector2D N2(Tan.Y, -Tan.X); // outward for a profile that rises
		if (bInvert) N2 = -N2;
		const float R = (float)Pairs[I * 2], Z = (float)Pairs[I * 2 + 1];
		for (int32 J = 0; J <= Seg; ++J)
		{
			const float A0 = (float)J / Seg * 2.f * PI;
			const float C = FMath::Cos(A0), S = FMath::Sin(A0);
			M.V.Add(FVector(C * R, S * R, Z));
			M.N.Add(FVector(C * N2.X, S * N2.X, N2.Y).GetSafeNormal());
			M.UV.Add(FVector2D((float)J / Seg, 1.f - Len[I] / Total));
		}
	}
	for (int32 I = 0; I + 1 < NP; ++I)
		for (int32 J = 0; J < Seg; ++J)
		{
			const int32 A = I * (Seg + 1) + J, B = A + Seg + 1;
			M.T.Append({ A, B, A + 1, A + 1, B, B + 1 });
		}
	return M.Finish();
}

FELMesh FELMesh::Sphere(int32 Seg, int32 Rings)
{
	TArray<double> P;
	for (int32 I = 0; I <= Rings; ++I)
	{
		const double A = -HALF_PI + PI * I / Rings;
		P.Add(FMath::Cos(A));
		P.Add(FMath::Sin(A));
	}
	P[0] = 0; P[P.Num() - 2] = 0;
	FELMesh M = Lathe(Seg, false, P);
	for (int32 I = 0; I < M.V.Num(); ++I) M.N[I] = M.V[I].GetSafeNormal(); // exact sphere normals
	return M.Finish();
}

FELMesh FELMesh::Torus(float R, float Tube, int32 Seg, int32 TubeSeg)
{
	FELMesh M;
	for (int32 I = 0; I <= Seg; ++I)
	{
		const float U = (float)I / Seg * 2.f * PI;
		const FVector C(FMath::Cos(U) * R, FMath::Sin(U) * R, 0.f);
		const FVector Out(FMath::Cos(U), FMath::Sin(U), 0.f);
		for (int32 J = 0; J <= TubeSeg; ++J)
		{
			const float V = (float)J / TubeSeg * 2.f * PI;
			const FVector N = Out * FMath::Cos(V) + FVector::UpVector * FMath::Sin(V);
			M.V.Add(C + N * Tube);
			M.N.Add(N);
			M.UV.Add(FVector2D((float)I / Seg, (float)J / TubeSeg));
		}
	}
	for (int32 I = 0; I < Seg; ++I)
		for (int32 J = 0; J < TubeSeg; ++J)
		{
			const int32 A = I * (TubeSeg + 1) + J, B = A + TubeSeg + 1;
			M.T.Append({ A, B, A + 1, A + 1, B, B + 1 });
		}
	return M.Finish();
}

namespace
{
	/** Tangents and parallel-transported normals along a path. */
	void PathFrames(const TArray<FVector>& P, TArray<FVector>& T, TArray<FVector>& N)
	{
		const int32 Num = P.Num();
		T.SetNum(Num); N.SetNum(Num);
		for (int32 I = 0; I < Num; ++I) T[I] = (P[FMath::Min(I + 1, Num - 1)] - P[FMath::Max(I - 1, 0)]).GetSafeNormal();
		FVector Ref = FMath::Abs(T[0].Z) < .9f ? FVector::UpVector : FVector::ForwardVector;
		for (int32 I = 0; I < Num; ++I)
		{
			Ref = (Ref - T[I] * FVector::DotProduct(Ref, T[I])).GetSafeNormal();
			N[I] = Ref;
		}
	}
}

FELMesh FELMesh::Tube(const TArray<FVector>& Path, const TArray<float>& R, int32 Sides)
{
	FELMesh M;
	TArray<FVector> T, N;
	PathFrames(Path, T, N);
	for (int32 I = 0; I < Path.Num(); ++I)
	{
		const FVector B = FVector::CrossProduct(T[I], N[I]);
		for (int32 J = 0; J <= Sides; ++J)
		{
			const float A = (float)J / Sides * 2.f * PI;
			const FVector D = N[I] * FMath::Cos(A) + B * FMath::Sin(A);
			M.V.Add(Path[I] + D * R[I]);
			M.N.Add(D);
			M.UV.Add(FVector2D((float)J / Sides, (float)I / FMath::Max(1, Path.Num() - 1)));
		}
	}
	for (int32 I = 0; I + 1 < Path.Num(); ++I)
		for (int32 J = 0; J < Sides; ++J)
		{
			const int32 A = I * (Sides + 1) + J, B = A + Sides + 1;
			M.T.Append({ A, B, A + 1, A + 1, B, B + 1 });
		}
	return M.Finish();
}

FELMesh FELMesh::Rope(const TArray<FVector>& Path, float R, float Lay)
{
	TArray<FVector> T, N;
	PathFrames(Path, T, N);
	FELMesh M;
	float S = 0.f;
	TArray<float> Len;
	for (int32 I = 0; I < Path.Num(); ++I)
	{
		if (I > 0) S += (Path[I] - Path[I - 1]).Size();
		Len.Add(S);
	}
	for (int32 K = 0; K < 3; ++K)
	{
		TArray<FVector> P;
		TArray<float> Rad;
		for (int32 I = 0; I < Path.Num(); ++I)
		{
			const float A = K * 2.f * PI / 3.f + Len[I] / Lay * 2.f * PI;
			const FVector B = FVector::CrossProduct(T[I], N[I]);
			P.Add(Path[I] + (N[I] * FMath::Cos(A) + B * FMath::Sin(A)) * R * .48f);
			Rad.Add(R * .56f);
		}
		M.Append(Tube(P, Rad, 7));
	}
	return M;
}

FELMesh FELMesh::Tassel(const FVector& Root, const FVector& Dir, float Len, float Spread, int32 Count, float R)
{
	FELMesh M;
	const FVector D = Dir.GetSafeNormal();
	const FVector A = FVector::CrossProduct(D, FMath::Abs(D.Z) < .9f ? FVector::UpVector : FVector::ForwardVector).GetSafeNormal();
	const FVector B = FVector::CrossProduct(D, A);
	for (int32 K = 0; K < Count; ++K)
	{
		const float Ang = K * 2.39996f; // golden angle, so the strands spread evenly
		const float Rr = Spread * FMath::Sqrt((K + .5f) / Count);
		const FVector Off = (A * FMath::Cos(Ang) + B * FMath::Sin(Ang)) * Rr;
		const float L = Len * (.8f + .2f * FMath::Frac(K * .618f));
		TArray<FVector> P;
		TArray<float> Rad;
		for (int32 I = 0; I <= 5; ++I)
		{
			const float T = I / 5.f;
			P.Add(Root + Off * (.3f + .7f * T) + D * L * T);
			Rad.Add(I == 5 ? 0.f : R * (1.f - .5f * T));
		}
		M.Append(Tube(P, Rad, 5));
	}
	return M;
}

FELMesh FELMesh::Box()
{
	FELMesh M;
	const FVector Ns[6] = { {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1}, {0,0,-1} };
	for (const FVector& N : Ns)
	{
		const FVector A = FMath::Abs(N.Z) > .5f ? FVector(1, 0, 0) : FVector(0, 0, 1);
		const FVector U = FVector::CrossProduct(N, A), W = FVector::CrossProduct(N, U);
		const int32 B = M.V.Num();
		const FVector2D Q[4] = { {-1,-1}, {1,-1}, {1,1}, {-1,1} };
		for (const FVector2D& P : Q)
		{
			M.V.Add((N + U * P.X + W * P.Y) * .5f);
			M.N.Add(N);
			M.UV.Add(FVector2D(P.X * .5f + .5f, P.Y * .5f + .5f));
		}
		M.T.Append({ B, B + 1, B + 2, B, B + 2, B + 3 });
	}
	return M.Finish();
}

FELMesh FELMesh::Plane(float W, float H)
{
	FELMesh M;
	const FVector2D Q[4] = { {-1,-1}, {1,-1}, {1,1}, {-1,1} };
	for (const FVector2D& P : Q)
	{
		M.V.Add(FVector(P.X * W * .5f, P.Y * H * .5f, 0.f));
		M.N.Add(FVector::UpVector);
		M.UV.Add(FVector2D(P.X * .5f + .5f, .5f - P.Y * .5f));
	}
	M.T.Append({ 0, 1, 2, 0, 2, 3 });
	return M.Finish();
}

FELMesh FELMesh::Annulus(float R0, float R1, int32 Seg)
{
	FELMesh M;
	for (int32 J = 0; J <= Seg; ++J)
	{
		const float A = (float)J / Seg * 2.f * PI;
		const FVector D(FMath::Cos(A), FMath::Sin(A), 0.f);
		M.V.Add(D * R0); M.V.Add(D * R1);
		M.N.Add(FVector::UpVector); M.N.Add(FVector::UpVector);
		M.UV.Add(FVector2D((float)J / Seg, 0.f)); M.UV.Add(FVector2D((float)J / Seg, 1.f));
	}
	for (int32 J = 0; J < Seg; ++J)
	{
		const int32 A = J * 2;
		M.T.Append({ A, A + 1, A + 2, A + 2, A + 1, A + 3 });
	}
	return M.Finish();
}

FELMesh& FELMesh::Append(const FELMesh& O, const FTransform& X)
{
	const int32 B = V.Num();
	for (int32 I = 0; I < O.V.Num(); ++I)
	{
		V.Add(X.TransformPosition(O.V[I]));
		N.Add(X.TransformVectorNoScale(O.N[I]).GetSafeNormal());
		UV.Add(O.UV[I]);
	}
	// non-uniform scale bends normals: recompute them in the inverse-transpose sense
	const FVector S = X.GetScale3D();
	if (!S.Equals(FVector(S.X)))
		for (int32 I = 0; I < O.N.Num(); ++I)
			N[B + I] = X.GetRotation().RotateVector(O.N[I] / S).GetSafeNormal();
	for (int32 Idx : O.T) T.Add(B + Idx);
	if (X.GetDeterminant() < 0)
		for (int32 I = T.Num() - O.T.Num(); I < T.Num(); I += 3) Swap(T[I + 1], T[I + 2]);
	return Finish();
}

FELMesh& FELMesh::Finish()
{
	for (int32 I = 0; I + 2 < T.Num(); I += 3)
	{
		const FVector& A = V[T[I]];
		const FVector& B = V[T[I + 1]];
		const FVector& C = V[T[I + 2]];
		const FVector Face = FVector::CrossProduct(B - A, C - A);
		const FVector Avg = N[T[I]] + N[T[I + 1]] + N[T[I + 2]];
		// Unreal's front faces wind so that (C - A) x (B - A) points out of the surface.
		if (FVector::DotProduct(Face, Avg) > 0.f) Swap(T[I + 1], T[I + 2]);
	}
	return *this;
}

void FELMesh::Upload(UProceduralMeshComponent* PMC, int32 Section) const
{
	PMC->CreateMeshSection_LinearColor(Section, V, T, N, UV, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
}

// ------------------------------------------------------------------ painter

FELPainter::FELPainter(int32 InW, int32 InH, FColor Fill) : W(InW), H(InH)
{
	Px.Init(Fill, W * H);
}

void FELPainter::Blend(int32 X, int32 Y, FColor C, float A)
{
	if (bWrapX) X = ((X % W) + W) % W;
	if ((uint32)X >= (uint32)W || (uint32)Y >= (uint32)H || A <= 0.f) return;
	A = FMath::Min(1.f, A * C.A / 255.f);
	FColor& O = Px[Y * W + X];
	O.R = (uint8)(O.R + (C.R - O.R) * A);
	O.G = (uint8)(O.G + (C.G - O.G) * A);
	O.B = (uint8)(O.B + (C.B - O.B) * A);
	O.A = (uint8)FMath::Max<int32>(O.A, (int32)(O.A + (C.A - O.A) * A));
}

void FELPainter::Rect(float X, float Y, float RW, float RH, FColor C)
{
	for (int32 YY = FMath::FloorToInt(Y); YY < FMath::CeilToInt(Y + RH); ++YY)
		for (int32 XX = FMath::FloorToInt(X); XX < FMath::CeilToInt(X + RW); ++XX) Blend(XX, YY, C, 1.f);
}

void FELPainter::Disc(float CX, float CY, float R, FColor C)
{
	for (int32 Y = FMath::FloorToInt(CY - R - 1); Y <= FMath::CeilToInt(CY + R + 1); ++Y)
		for (int32 X = FMath::FloorToInt(CX - R - 1); X <= FMath::CeilToInt(CX + R + 1); ++X)
		{
			const float D = FMath::Sqrt(FMath::Square(X + .5f - CX) + FMath::Square(Y + .5f - CY));
			Blend(X, Y, C, FMath::Clamp(R - D + .5f, 0.f, 1.f));
		}
}

void FELPainter::Ring(float CX, float CY, float R, float Th, FColor C)
{
	const float RO = R + Th * .5f + 1;
	for (int32 Y = FMath::FloorToInt(CY - RO); Y <= FMath::CeilToInt(CY + RO); ++Y)
		for (int32 X = FMath::FloorToInt(CX - RO); X <= FMath::CeilToInt(CX + RO); ++X)
		{
			const float D = FMath::Sqrt(FMath::Square(X + .5f - CX) + FMath::Square(Y + .5f - CY));
			Blend(X, Y, C, FMath::Clamp(Th * .5f - FMath::Abs(D - R) + .5f, 0.f, 1.f));
		}
}

void FELPainter::Line(float X0, float Y0, float X1, float Y1, float Th, FColor C)
{
	const FVector2D A(X0, Y0), B(X1, Y1), AB = B - A;
	const float L2 = FMath::Max((float)AB.SizeSquared(), 1e-5f);
	for (int32 Y = FMath::FloorToInt(FMath::Min(Y0, Y1) - Th); Y <= FMath::CeilToInt(FMath::Max(Y0, Y1) + Th); ++Y)
		for (int32 X = FMath::FloorToInt(FMath::Min(X0, X1) - Th); X <= FMath::CeilToInt(FMath::Max(X0, X1) + Th); ++X)
		{
			const FVector2D P(X + .5f, Y + .5f);
			const float K = FMath::Clamp((float)FVector2D::DotProduct(P - A, AB) / L2, 0.f, 1.f);
			const float D = (float)FVector2D::Distance(P, A + AB * K);
			Blend(X, Y, C, FMath::Clamp(Th * .5f - D + .5f, 0.f, 1.f));
		}
}

UTexture2D* FELPainter::ToTexture(bool bRepeat, bool bMips, bool bSRGB) const
{
	UTexture2D* Tex = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8);
	if (!Tex) return nullptr;
	FTexturePlatformData* PD = Tex->GetPlatformData();
	{
		void* Data = PD->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
		FMemory::Memcpy(Data, Px.GetData(), Px.Num() * sizeof(FColor));
		PD->Mips[0].BulkData.Unlock();
	}
	if (bMips)
	{
		TArray<FColor> Src = Px;
		int32 SW = W, SH = H;
		while (SW > 1 || SH > 1)
		{
			const int32 DW = FMath::Max(1, SW / 2), DH = FMath::Max(1, SH / 2);
			TArray<FColor> Dst;
			Dst.SetNumUninitialized(DW * DH);
			for (int32 Y = 0; Y < DH; ++Y)
				for (int32 X = 0; X < DW; ++X)
				{
					int32 R = 0, G = 0, B = 0, A = 0;
					for (int32 K = 0; K < 4; ++K)
					{
						const int32 SX = FMath::Min(X * 2 + (K & 1), SW - 1), SY = FMath::Min(Y * 2 + (K >> 1), SH - 1);
						const FColor& C = Src[SY * SW + SX];
						R += C.R; G += C.G; B += C.B; A += C.A;
					}
					Dst[Y * DW + X] = FColor(R / 4, G / 4, B / 4, A / 4);
				}
			FTexture2DMipMap* Mip = new FTexture2DMipMap(DW, DH, 1);
			PD->Mips.Add(Mip);
			Mip->BulkData.Lock(LOCK_READ_WRITE);
			void* Data = Mip->BulkData.Realloc((int64)Dst.Num() * sizeof(FColor));
			FMemory::Memcpy(Data, Dst.GetData(), Dst.Num() * sizeof(FColor));
			Mip->BulkData.Unlock();
			Src = MoveTemp(Dst);
			SW = DW; SH = DH;
		}
	}
	Tex->SRGB = bSRGB;
	Tex->Filter = bMips ? TF_Trilinear : TF_Bilinear;
	Tex->AddressX = bRepeat ? TA_Wrap : TA_Clamp;
	Tex->AddressY = bRepeat ? TA_Wrap : TA_Clamp;
	Tex->LODGroup = bMips ? TEXTUREGROUP_World : TEXTUREGROUP_UI;
	Tex->NeverStream = true;
	Tex->UpdateResource();
	return Tex;
}

// ------------------------------------------------------------------ textures

namespace ELTex
{
	UTexture2D* RingMat()
	{
		FELPainter P(512, 512, EL::HexS(0x1c3f93));
		for (int32 I = 0; I < 512; I += 4)
		{
			const FColor C = (I % 8 == 0) ? FColor::White : FColor::Black;
			for (int32 K = 0; K < 512; ++K) { P.Blend(I, K, C, .06f); P.Blend(K, I, C, .06f); }
		}
		P.Rect(18, 18, 476, 5, FColor::White); P.Rect(18, 489, 476, 5, FColor::White);
		P.Rect(18, 18, 5, 476, FColor::White); P.Rect(489, 18, 5, 476, FColor::White);
		P.Disc(256, 256, 125, FColor(0, 0, 0, 56));
		P.Ring(256, 256, 116, 9, EL::HexS(0xf4b52a));
		P.Ring(256, 256, 100, 3, EL::HexS(0xd7192f));
		P.Ring(256, 226, 26, 8, EL::HexS(0xf4b52a)); // "8" emblem
		P.Ring(256, 286, 30, 8, EL::HexS(0xf4b52a));
		return P.ToTexture(false, true);
	}

	UTexture2D* Flag()
	{
		FELPainter P(64, 256, EL::HexS(0xd7192f));
		P.Rect(0, 42, 64, 42, EL::HexS(0xf4efe4));
		P.Rect(0, 84, 64, 88, EL::HexS(0x23408f));
		P.Rect(0, 172, 64, 42, EL::HexS(0xf4efe4));
		return P.ToTexture(false, true);
	}

	UTexture2D* Dot()
	{
		const int32 S = 64;
		FELPainter P(S, S, FColor(255, 255, 255, 0));
		for (int32 Y = 0; Y < S; ++Y)
			for (int32 X = 0; X < S; ++X)
			{
				const float D = FVector2D::Distance(FVector2D(X + .5f, Y + .5f), FVector2D(S * .5f, S * .5f)) / (S * .5f);
				const float A = D < .35f ? FMath::Lerp(1.f, .6f, D / .35f) : FMath::Lerp(.6f, 0.f, (D - .35f) / .65f);
				const uint8 V = (uint8)(FMath::Clamp(A, 0.f, 1.f) * 255);
				P.Px[Y * S + X] = FColor(V, V, V, V);
			}
		return P.ToTexture(false, true);
	}

	UTexture2D* UiDisc(int32 S)
	{
		FELPainter P(S, S, FColor(255, 255, 255, 0));
		P.Disc(S * .5f, S * .5f, S * .5f - 1, FColor::White);
		return P.ToTexture(false, false);
	}

	UTexture2D* UiRing(int32 S, float Th)
	{
		FELPainter P(S, S, FColor(255, 255, 255, 0));
		P.Ring(S * .5f, S * .5f, S * .5f - Th, Th, FColor::White);
		return P.ToTexture(false, false);
	}

	UTexture2D* UiRound(int32 S, float R)
	{
		FELPainter P(S, S, FColor(255, 255, 255, 0));
		for (int32 Y = 0; Y < S; ++Y)
			for (int32 X = 0; X < S; ++X)
			{
				const float QX = FMath::Max(FMath::Abs(X + .5f - S * .5f) - (S * .5f - R), 0.f);
				const float QY = FMath::Max(FMath::Abs(Y + .5f - S * .5f) - (S * .5f - R), 0.f);
				const float D = FMath::Sqrt(QX * QX + QY * QY);
				P.Px[Y * S + X] = FColor(255, 255, 255, (uint8)(FMath::Clamp(R - D + .5f, 0.f, 1.f) * 255));
			}
		return P.ToTexture(false, false);
	}

	UTexture2D* UiFade(uint32 Hex, float A0, float A1, bool bVertical)
	{
		const int32 N = 128;
		FELPainter P(bVertical ? 1 : N, bVertical ? N : 1, EL::HexS(Hex));
		for (int32 I = 0; I < N; ++I)
			P.Px[I] = EL::HexS(Hex, (uint8)(FMath::Lerp(A0, A1, (float)I / (N - 1)) * 255));
		return P.ToTexture(false, false);
	}

	UTexture2D* White()
	{
		FELPainter P(4, 4, FColor::White);
		return P.ToTexture(false, false);
	}
}
