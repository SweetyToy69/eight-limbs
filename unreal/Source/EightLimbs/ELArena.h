#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ELArena.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;
struct FELMesh;

struct FELArenaAssets
{
	UMaterialInterface* Solid = nullptr;
	UMaterialInterface* Add = nullptr;
	UMaterialInterface* Unlit = nullptr;
	UStaticMesh* Cube = nullptr;
	UStaticMesh* Sphere = nullptr;
};

/** The stadium: ring, ropes, lights, light rig, flags and an instanced, cheering crowd. */
UCLASS()
class AELArena : public AActor
{
	GENERATED_BODY()

public:
	AELArena();
	void Build(const FELArenaAssets& A);
	void UpdateCrowd(float Cheer, float T);
	FVector RandomSeat() const;
	/** Hide the rope side(s) the camera is standing behind, so they never cut across the fight. */
	void UpdateRopes(const FVector& CamPos);

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> MIDs;

	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Bodies;

	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Heads;

	UPROPERTY()
	TArray<TObjectPtr<UTexture2D>> Textures;

private:
	UProceduralMeshComponent* Part(const FELMesh& Mesh, UMaterialInterface* Mat, const FTransform& X, bool bShadow = true);
	UMaterialInstanceDynamic* Solid(uint32 Hex, float Rough, float Metal = 0.f, UTexture* Tex = nullptr);
	void Lights();
	void Ring();
	void Rig();
	void Crowd();

	struct FSpot { FVector P; float Yaw, Ph, S, Amp; int32 Body, BodyIdx, Head, HeadIdx; };
	TArray<FSpot> Spots;
	FELArenaAssets Assets;
	bool bStill = false;
	TArray<UProceduralMeshComponent*> RopeSide[4]; // 0: -Y, 1: +Y, 2: +X, 3: -X (owned by this actor)
	float RopeS = 0.f;
};

/** Hit sparks and flashes, drawn with instanced spheres and a small pool of glowing billboards. */
UCLASS()
class AELFX : public AActor
{
	GENERATED_BODY()

public:
	AELFX();
	void Build(UMaterialInterface* AddMat, UStaticMesh* Sphere);
	void Burst(const FVector& P, int32 N, const FLinearColor& C, float Speed);
	void Flash(const FVector& P, float Size, float Life = .16f);
	virtual void Tick(float Dt) override;

	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Sparks;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Flashes;

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> MIDs;

private:
	struct FPart { FVector P, V; float Life, Max, Size; };
	TArray<FPart> Parts[3];
	struct FFlash { float T = 0.f, Life = 0.f, Size = 0.f; };
	TArray<FFlash> FlashState;
	int32 NextFlash = 0;
};
