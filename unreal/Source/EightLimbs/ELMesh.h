#pragma once

#include "CoreMinimal.h"

class UTexture2D;
class UProceduralMeshComponent;

/** A simple triangle mesh built in code, uploaded into a procedural mesh section. */
struct FELMesh
{
	TArray<FVector> V;
	TArray<FVector> N;
	TArray<FVector2D> UV;
	TArray<int32> T;

	/** Lathe around +Z from (radius, z) pairs. Normals point away from the axis (or inwards when bInvert). */
	static FELMesh Lathe(int32 Seg, bool bInvert, const TArray<double>& Pairs);
	static FELMesh Sphere(int32 Seg, int32 Rings);
	/** Ring in the XY plane around +Z. */
	static FELMesh Torus(float R, float Tube, int32 Seg, int32 TubeSeg);
	/** Unit cube centred on the origin (size 1). */
	static FELMesh Box();
	/** Plane facing +Z, centred, with UVs 0..1. */
	static FELMesh Plane(float W, float H);
	/** Flat ring facing +Z. */
	static FELMesh Annulus(float R0, float R1, int32 Seg);
	/** Tube along a path, radius R per point (0 closes an end to a point). */
	static FELMesh Tube(const TArray<FVector>& Path, const TArray<float>& R, int32 Sides);
	/** Three-strand twisted rope along a path; Lay is the length of one full twist. */
	static FELMesh Rope(const TArray<FVector>& Path, float R, float Lay);
	/** Frayed rope end: Count thin strands from Root fanning out along Dir. */
	static FELMesh Tassel(const FVector& Root, const FVector& Dir, float Len, float Spread, int32 Count, float R);

	FELMesh& Append(const FELMesh& O, const FTransform& X = FTransform::Identity);
	/** Orients every triangle so that its winding agrees with its vertex normals. */
	FELMesh& Finish();
	void Upload(UProceduralMeshComponent* PMC, int32 Section) const;
};

/** Tiny anti-aliased pixel painter for textures made at runtime. Row 0 is the top. */
struct FELPainter
{
	int32 W, H;
	TArray<FColor> Px;
	bool bWrapX = false;

	FELPainter(int32 InW, int32 InH, FColor Fill);
	void Blend(int32 X, int32 Y, FColor C, float A);
	void Rect(float X, float Y, float W, float H, FColor C);
	void Disc(float CX, float CY, float R, FColor C);
	void Ring(float CX, float CY, float R, float Th, FColor C);
	void Line(float X0, float Y0, float X1, float Y1, float Th, FColor C);
	UTexture2D* ToTexture(bool bRepeat, bool bMips, bool bSRGB = true) const;
};

namespace ELTex
{
	UTexture2D* RingMat();
	UTexture2D* Flag();
	UTexture2D* Dot();
	UTexture2D* UiDisc(int32 S);
	UTexture2D* UiRing(int32 S, float Th);
	UTexture2D* UiRound(int32 S, float R);
	UTexture2D* UiFade(uint32 Hex, float A0, float A1, bool bVertical);
	UTexture2D* White();
}
