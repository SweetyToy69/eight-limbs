#include "ELHead.h"

namespace
{
	float Sq(float X) { return X * X; }
	float Ss(float A, float B, float X) { const float T = FMath::Clamp((X - A) / (B - A), 0.f, 1.f); return T * T * (3.f - 2.f * T); }
	float G(float X, float Z, float X0, float Z0, float SX, float SZ) { return FMath::Exp(-Sq((X - X0) / SX) - Sq((Z - Z0) / SZ)); }
	/** Flat-topped bump across X (lips). */
	float G4(float X, float Z, float SX, float Z0, float SZ) { return FMath::Exp(-Sq(Sq(X / SX)) - Sq((Z - Z0) / SZ)); }

	/** Head cross-sections by height: front and back of the centre line, and half width. */
	struct FHeadKey { float Z, Yf, Yb, W; };
	const FHeadKey GKeys[] =
	{
		{ 144.0f,  7.9f, -8.4f, 10.4f },
		{ 149.5f,  7.6f, -8.4f,  9.0f },
		{ 151.5f,  7.2f, -8.3f,  7.4f },
		{ 153.0f,  7.4f, -8.1f,  6.4f },
		{ 154.0f,  9.4f, -8.0f,  6.0f },
		{ 154.8f, 11.5f, -8.0f,  5.9f },
		{ 155.6f, 12.4f, -8.1f,  6.0f },
		{ 157.0f, 12.8f, -8.2f,  6.4f },
		{ 158.5f, 13.0f, -8.3f,  6.8f },
		{ 161.0f, 13.1f, -8.5f,  7.3f },
		{ 164.0f, 13.3f, -8.7f,  7.6f },
		{ 167.5f, 13.2f, -8.9f,  7.6f },
		{ 170.5f, 13.3f, -9.0f,  7.8f },
		{ 173.0f, 12.8f, -9.0f,  7.9f },
		{ 175.5f, 11.6f, -8.6f,  7.7f },
		{ 177.5f,  9.9f, -7.8f,  7.1f },
		{ 179.0f,  7.7f, -6.3f,  6.0f },
		{ 180.2f,  4.8f, -4.0f,  4.0f },
		{ 180.8f,  2.4f, -1.6f,  2.0f },
	};
	constexpr int32 NK = UE_ARRAY_COUNT(GKeys);

	/** Catmull-Rom through the keys (non-uniform spacing). */
	FHeadKey Key(float Z)
	{
		Z = FMath::Clamp(Z, GKeys[0].Z, GKeys[NK - 1].Z);
		int32 I = 0;
		while (I < NK - 2 && Z > GKeys[I + 1].Z) ++I;
		const FHeadKey& A = GKeys[I]; const FHeadKey& B = GKeys[I + 1];
		const FHeadKey& A0 = GKeys[FMath::Max(I - 1, 0)]; const FHeadKey& B1 = GKeys[FMath::Min(I + 2, NK - 1)];
		const float H = B.Z - A.Z, T = (Z - A.Z) / H;
		const float H00 = 2 * T * T * T - 3 * T * T + 1, H10 = T * T * T - 2 * T * T + T, H01 = -2 * T * T * T + 3 * T * T, H11 = T * T * T - T * T;
		auto C = [&](float a0, float a, float b, float b1)
		{
			const float Ma = (b - a0) / FMath::Max(.01f, B.Z - A0.Z) * H, Mb = (b1 - a) / FMath::Max(.01f, B1.Z - A.Z) * H;
			return H00 * a + H10 * Ma + H01 * b + H11 * Mb;
		};
		return { Z, C(A0.Yf, A.Yf, B.Yf, B1.Yf), C(A0.Yb, A.Yb, B.Yb, B1.Yb), C(A0.W, A.W, B.W, B1.W) };
	}

	/** The opening left in Manny's body when his head is hidden: radius and height every 30 degrees around (0, -1). */
	const float GRingR[7] = { 8.6f, 9.2f, 10.0f, 10.9f, 10.4f, 8.2f, 7.25f };
	const float GRingZ[7] = { 149.7f, 149.9f, 151.4f, 153.8f, 155.4f, 154.4f, 154.75f };
	constexpr float RingCY = -1.f;
	void Ring(float Phi, float& R, float& Z)
	{
		const float A = FMath::Clamp(FMath::Abs(Phi) / (PI / 6.f), 0.f, 6.f);
		const int32 I = FMath::Min((int32)A, 5);
		const float T = Ss(0.f, 1.f, A - I);
		R = FMath::Lerp(GRingR[I], GRingR[I + 1], T);
		Z = FMath::Lerp(GRingZ[I], GRingZ[I + 1], T);
	}

	/** Base (unsculpted) cross-section point for angle Th (0 = front) at height Z. */
	FVector2D Section(float Th, float Z)
	{
		const FHeadKey K = Key(Z);
		const float S = FMath::Sin(Th), C = FMath::Cos(Th);
		const float Pf = 2.f + .2f * Ss(154.f, 160.f, Z) * (1.f - Ss(173.f, 178.f, Z)), Pb = 2.1f;
		const float Yc = K.Yb + .45f * (K.Yf - K.Yb);
		const float P = C >= 0.f ? Pf : Pb;
		const float D = C >= 0.f ? K.Yf - Yc : Yc - K.Yb;
		return FVector2D(K.W * FMath::Sign(S) * FMath::Pow(FMath::Abs(S), 2.f / P), Yc + D * FMath::Sign(C) * FMath::Pow(FMath::Abs(C), 2.f / P));
	}

	/** Sculpted features, as an offset along the surface normal, for a front point at (X, Z). */
	float Features(float X, float Z, bool bEyeCut)
	{
		const float AX = FMath::Abs(X);
		float D = 0.f;
		// nose: bridge growing into the tip, tip bulb, and the wings around the nostrils
		if (Z > 160.8f && Z < 169.8f)
		{
			const float T = FMath::Clamp((169.4f - Z) / 6.5f, 0.f, 1.f);
			const float H = .3f + 1.95f * FMath::Pow(T, 1.6f), Wd = .6f + .45f * T;
			D += H * FMath::Exp(-Sq(X / Wd)) * Ss(161.3f, 162.5f, Z);
		}
		D += .45f * G(X, Z, 0.f, 162.85f, .9f, .75f);
		D += .7f * G(AX, Z, 1.15f, 162.15f, .55f, .5f);
		// muzzle, lips (upper with a cupid's bow, fuller lower), a shallow mouth line, the groove from nose to lip
		D += .3f * G(X, Z, 0.f, 159.7f, 2.f, .9f);
		D += .32f * G(X, Z, 0.f, 159.05f, 1.7f, .42f) + .08f * G(AX, Z, .55f, 159.35f, .45f, .25f);
		D -= .14f * G4(X, Z, 2.f, 158.58f, .12f);
		D += .42f * G(X, Z, 0.f, 158.05f, 1.45f, .45f);
		D -= .1f * G(X, Z, 0.f, 160.6f, .3f, .8f);
		// smile lines from the nose wings down past the mouth corners, with the cheek fuller above them
		{
			const FVector2D A(1.9f, 162.2f), B(3.f, 157.9f), Q(AX, Z);
			const float T = FMath::Clamp(FVector2D::DotProduct(Q - A, B - A) / (B - A).SizeSquared(), 0.f, 1.f);
			const float Dist = (Q - (A + (B - A) * T)).Size();
			D -= .16f * FMath::Exp(-Sq(Dist / .3f)) * FMath::Sin(T * PI);
			D += .25f * G(AX, Z, 3.6f, 161.3f, 1.2f, 1.3f);
		}
		D -= .3f * G(X, Z, 0.f, 157.15f, 2.f, .35f);
		D += .55f * G(X, Z, 0.f, 155.9f, 1.8f, .9f);
		// brow ridge, eye sockets, cheekbones and the hollow under them
		D += .5f * G(AX, Z, 2.9f, 170.5f, 2.3f, .8f) + .3f * G(X, Z, 0.f, 169.9f, 1.2f, .8f);
		D -= .8f * G(AX, Z, 3.3f, 167.7f, 2.f, 1.3f);
		D += .45f * G(AX, Z, 5.2f, 164.8f, 1.7f, 1.1f);
		D -= .12f * G(AX, Z, 5.f, 161.5f, 1.8f, 1.4f);
		if (bEyeCut)
		{
			// almond-shaped opening between the lids (outer corner slightly higher), a soft lid rim, and the lid crease
			const float U = (AX - 3.3f) / 1.35f;
			const float ZZ = Z - 167.55f - .1f * U;
			const float V = ZZ > 0.f ? ZZ / .62f : ZZ / .46f;
			const float A = U * U + V * V;
			const float Cut = 1.f - Ss(.78f, 1.f, A);
			D -= 2.3f * Cut;
			D += .14f * FMath::Exp(-Sq((FMath::Sqrt(A) - 1.1f) / .12f)) * (1.f - Cut);
			if (V > 0.f) D -= .14f * FMath::Exp(-Sq((V - 2.f) / .35f)) * FMath::Exp(-U * U / 1.6f);
		}
		return D;
	}

	/** Surface point and horizontal outward normal of the base section. */
	void BasePoint(float Th, float Z, FVector& P, FVector& N)
	{
		const FVector2D A = Section(Th, Z), B = Section(Th - .002f, Z), C = Section(Th + .002f, Z);
		const FVector2D T = C - B;
		P = FVector(A.X, A.Y, Z);
		N = FVector(-T.Y, T.X, 0.f).GetSafeNormal();
		if (FVector::DotProduct(N, FVector(A.X, A.Y - 2.f, 0.f)) < 0.f) N = -N;
	}

	/** How much a point at angle Th faces forward, for fading the face features out towards the sides. */
	float FrontWeight(float Th) { return Ss(.05f, .45f, FMath::Cos(Th)); }
}

FELHead FELHead::Build()
{
	FELHead H;

	// Columns: about 1.7 mm apart across the face, 5 mm at the back of the head.
	TArray<float> Th;
	{
		const int32 NS = 4000;
		TArray<float> Cum;
		Cum.Add(0.f);
		float Prev = 0.f;
		for (int32 I = 1; I <= NS; ++I)
		{
			const float A = -PI + 2.f * PI * (I - .5f) / NS, Da = 2.f * PI / NS;
			const float Len = (Section(A + Da * .5f, 165.f) - Section(A - Da * .5f, 165.f)).Size();
			const float Sp = FMath::Lerp(.17f, .5f, Ss(1.1f, 1.5f, FMath::Abs(A)));
			Prev += Len / Sp;
			Cum.Add(Prev);
		}
		const int32 N = FMath::CeilToInt(Prev);
		int32 J = 0;
		for (int32 K = 0; K < N; ++K)
		{
			const float Target = Prev * K / N;
			while (J < NS && Cum[J + 1] < Target) ++J;
			const float F = (Target - Cum[J]) / FMath::Max(1e-6f, Cum[J + 1] - Cum[J]);
			Th.Add(-PI + 2.f * PI * (J + F) / NS);
		}
	}
	const int32 NC = Th.Num();

	// Rows: 24 from the body opening up to the jaw (per column), then fine across the face, coarser on top.
	const int32 NB = 24;
	TArray<float> Zs;
	for (float Z = 156.f; Z < 172.f; Z += .17f) Zs.Add(Z);
	for (float Z = 172.f; Z < 180.6f; Z += .3f) Zs.Add(Z);
	Zs.Add(180.8f);
	const int32 NR = NB + Zs.Num();

	TArray<FVector>& V = H.Skin.V;
	V.SetNum(NR * NC);
	for (int32 C = 0; C < NC; ++C)
	{
		// where this column meets the opening in the body (pushed a little out and down so it tucks under)
		const FVector2D S156 = Section(Th[C], 156.f);
		const float Phi = FMath::Atan2(S156.X, S156.Y - RingCY);
		float RR, RZ;
		Ring(Phi, RR, RZ);
		RR += .4f; RZ -= .6f;
		const FVector2D RingXY(RR * FMath::Sin(Phi), RingCY + RR * FMath::Cos(Phi));
		const float Fw = FrontWeight(Th[C]);
		for (int32 R = 0; R < NR; ++R)
		{
			const float Z = R < NB ? FMath::Lerp(RZ, 156.f, (float)R / NB) : Zs[R - NB];
			FVector P, N;
			BasePoint(Th[C], Z, P, N);
			if (R < NB)
			{
				// flare out to the opening near the bottom
				const float Span = FMath::Max(.1f, FMath::Min(3.f, 156.f - RZ));
				const float B = 1.f - Ss(0.f, 1.f, (Z - RZ) / Span);
				P = FVector(FMath::Lerp((float)P.X, (float)RingXY.X, B), FMath::Lerp((float)P.Y, (float)RingXY.Y, B), Z);
			}
			if (Fw > 0.f) P += N * Features(P.X, Z, true) * Fw;
			V[R * NC + C] = P;
		}
	}
	const int32 Pole = V.Add(FVector(0.f, .4f, 181.f));

	// smooth normals from the grid
	TArray<FVector>& Nm = H.Skin.N;
	Nm.SetNum(V.Num());
	const FVector Ctr(0.f, 1.f, 166.f);
	for (int32 R = 0; R < NR; ++R)
		for (int32 C = 0; C < NC; ++C)
		{
			const FVector Du = V[R * NC + (C + 1) % NC] - V[R * NC + (C + NC - 1) % NC];
			const FVector Up = R + 1 < NR ? V[(R + 1) * NC + C] : V[Pole];
			const FVector Dn = V[FMath::Max(R - 1, 0) * NC + C];
			FVector N = FVector::CrossProduct(Du, Up - Dn).GetSafeNormal();
			const FVector& P = V[R * NC + C];
			const FVector Out = R < NB + 10 ? FVector(P.X, P.Y - 1.f, 0.f) : P - Ctr;
			if (FVector::DotProduct(N, Out) < 0.f) N = -N;
			Nm[R * NC + C] = N;
		}
	Nm[Pole] = FVector::UpVector;
	H.Skin.UV.Init(FVector2D::ZeroVector, V.Num());

	TArray<int32>& T = H.Skin.T;
	for (int32 R = 0; R + 1 < NR; ++R)
		for (int32 C = 0; C < NC; ++C)
		{
			const int32 A = R * NC + C, B = R * NC + (C + 1) % NC, Cc = (R + 1) * NC + C, D = (R + 1) * NC + (C + 1) % NC;
			T.Append({ A, B, D, A, D, Cc });
		}
	for (int32 C = 0; C < NC; ++C)
		T.Append({ (NR - 1) * NC + C, (NR - 1) * NC + (C + 1) % NC, Pole });
	H.Skin.Finish();

	// eyeballs sit just behind the skin at the centre of each opening
	for (int32 S = 0; S < 2; ++S)
	{
		const float X = S == 0 ? 3.3f : -3.3f, Z = 167.55f;
		float Lo = 0.f, Hi = HALF_PI;
		for (int32 I = 0; I < 40; ++I)
		{
			const float M = (Lo + Hi) * .5f;
			((float)Section(M, Z).X < FMath::Abs(X) ? Lo : Hi) = M;
		}
		const float A = (Lo + Hi) * .5f * (S == 0 ? 1.f : -1.f);
		FVector P, N;
		BasePoint(A, Z, P, N);
		const FVector Skin = P + N * Features(P.X, Z, false) * FrontWeight(A);
		H.EyeCentre[S] = Skin - N * (.15f + H.EyeRadius);
	}

	// ears: flat shells on the sides of the head, behind the cheek
	{
		const float Z = 164.8f;
		const FHeadKey K = Key(Z);
		const float Yc = K.Yb + .45f * (K.Yf - K.Yb);
		for (int32 S = -1; S <= 1; S += 2)
		{
			H.Skin.Append(FELMesh::Sphere(18, 12), FTransform(FRotator(0.f, 0.f, -10.f).Quaternion(), FVector((K.W + .2f) * S, Yc - .6f, Z), FVector(.55f, 2.f, 3.f)));
			H.Skin.Append(FELMesh::Sphere(12, 8), FTransform(FQuat::Identity, FVector((K.W + .1f) * S, Yc - .1f, Z - 2.4f), FVector(.5f, .9f, .85f)));
		}
	}

	// short spiky hair on top: tufts standing up from the crown and swept slightly back, longer towards the top
	{
		auto Hash = [](int32 A, int32 B) { uint32 X = (uint32)A * 73856093u ^ (uint32)B * 19349663u; X ^= X >> 13; X *= 0x5bd1e995u; X ^= X >> 15; return (X & 0xffff) / 65535.f; };
		const FVector Centre(0.f, 1.5f, 171.f);
		int32 Row = 0;
		for (float Z = 175.f; Z < 180.7f; Z += .85f, ++Row)
		{
			const FHeadKey K = Key(Z);
			const int32 Num = FMath::Max(4, FMath::RoundToInt(PI * (K.W + (K.Yf - K.Yb) * .5f) / 1.15f));
			for (int32 I = 0; I < Num; ++I)
			{
				const float Ta = (I + .5f * (Row & 1) + .4f * (Hash(Row, I) - .5f)) / Num * 2.f * PI - PI;
				const float Zj = Z + .5f * (Hash(I, Row + 7) - .5f);
				FVector P, N;
				BasePoint(Ta, Zj, P, N);
				// keep to the hairline painted by the skin material, so the front edge stays clean
				if (Zj < 174.5f - (8.f - P.Y) * .95f + .9f) continue;
				const FVector Up = (P - Centre).GetSafeNormal();
				const float Top = Ss(175.f, 180.5f, Zj);
				FVector D = (Up * .7f + FVector(0.f, -.25f, .9f) + FVector(Hash(I, Row + 3) - .5f, Hash(I, Row + 5) - .5f, 0.f) * .35f).GetSafeNormal();
				const float L = (1.5f + 1.6f * Top) * (.8f + .4f * Hash(Row + 11, I));
				const FVector B = P - Up * .3f;
				const FVector Bend = FVector(0.f, -.12f, 0.f) * L;
				H.Hair.Append(FELMesh::Tube({ B, B + D * L * .5f, B + D * L + Bend }, { .5f, .26f, 0.f }, 5));
			}
		}
		// the very top of the crown
		for (int32 I = 0; I < 6; ++I)
		{
			const float A = I / 6.f * 2.f * PI;
			const FVector B(FMath::Cos(A) * 1.2f, 1.f + FMath::Sin(A) * 1.4f, 180.4f);
			const FVector D = FVector(FMath::Cos(A) * .3f, -.35f + FMath::Sin(A) * .3f, 1.f).GetSafeNormal();
			H.Hair.Append(FELMesh::Tube({ B, B + D * 1.4f, B + D * 2.6f + FVector(0.f, -.6f, -.2f) }, { .6f, .35f, 0.f }, 5));
		}
	}
	return H;
}
