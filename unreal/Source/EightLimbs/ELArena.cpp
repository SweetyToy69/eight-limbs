#include "ELArena.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ELMesh.h"
#include "ELTypes.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

AELArena::AELArena()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

UMaterialInstanceDynamic* AELArena::Solid(uint32 Hex, float Rough, float Metal, UTexture* Tex)
{
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Assets.Solid, this);
	M->SetVectorParameterValue(TEXT("Color"), EL::Hex(Hex));
	M->SetScalarParameterValue(TEXT("Roughness"), Rough);
	M->SetScalarParameterValue(TEXT("Metallic"), Metal);
	if (Tex) M->SetTextureParameterValue(TEXT("Tex"), Tex);
	MIDs.Add(M);
	return M;
}

UProceduralMeshComponent* AELArena::Part(const FELMesh& Mesh, UMaterialInterface* Mat, const FTransform& X, bool bShadow)
{
	UProceduralMeshComponent* C = NewObject<UProceduralMeshComponent>(this);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh.Upload(C, 0);
	C->SetMaterial(0, Mat);
	C->SetupAttachment(GetRootComponent());
	C->SetRelativeTransform(X);
	C->CastShadow = bShadow;
	C->RegisterComponent();
	return C;
}

void AELArena::Build(const FELArenaAssets& A)
{
	Assets = A;
	Lights();
	Ring();
	Rig();
	Crowd();
}

void AELArena::Lights()
{
	USceneComponent* R = GetRootComponent();

	USpotLightComponent* Key = NewObject<USpotLightComponent>(this);
	Key->SetupAttachment(R);
	Key->SetMobility(EComponentMobility::Movable);
	Key->SetRelativeLocationAndRotation(FVector(-150.f, 0.f, 1050.f), (FVector(0.f, 0.f, 0.f) - FVector(-150.f, 0.f, 1050.f)).Rotation());
	Key->SetIntensityUnits(ELightUnits::Candelas);
	Key->SetIntensity(1350.f);
	Key->SetLightColor(EL::Hex(0xfff0d8));
	Key->SetAttenuationRadius(2600.f);
	Key->SetOuterConeAngle(40.f);
	Key->SetInnerConeAngle(24.f);
	Key->SetCastShadows(true);
	Key->SetSourceRadius(60.f);
	Key->SetSoftSourceRadius(120.f);
	Key->RegisterComponent();

	auto Point = [&](const FVector& P, uint32 Hex, float Cd, float Radius)
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetupAttachment(R);
		L->SetMobility(EComponentMobility::Movable);
		L->SetRelativeLocation(P);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(Cd);
		L->SetLightColor(EL::Hex(Hex));
		L->SetAttenuationRadius(Radius);
		L->SetCastShadows(false);
		L->RegisterComponent();
	};
	Point(FVector(-520.f, -600.f, 380.f), 0xff3a2a, 260.f, 2200.f);
	Point(FVector(520.f, 600.f, 380.f), 0x3a6aff, 260.f, 2200.f);
	Point(FVector(0.f, 0.f, 2600.f), 0xffd9a8, 900.f, 5200.f); // dome bounce over the crowd

	UDirectionalLightComponent* Fill = NewObject<UDirectionalLightComponent>(this);
	Fill->SetupAttachment(R);
	Fill->SetMobility(EComponentMobility::Movable);
	Fill->SetRelativeRotation(FRotator(-28.f, -60.f, 0.f));
	Fill->SetIntensity(.9f);
	Fill->SetLightColor(EL::Hex(0xffd9a8));
	Fill->SetCastShadows(false);
	Fill->RegisterComponent();

	USkyLightComponent* Sky = NewObject<USkyLightComponent>(this);
	Sky->SetupAttachment(R);
	Sky->SetMobility(EComponentMobility::Movable);
	Sky->SourceType = ESkyLightSourceType::SLS_CapturedScene;
	Sky->SetIntensity(.6f);
	Sky->SetLightColor(EL::Hex(0xffe2c4));
	Sky->bLowerHemisphereIsBlack = false;
	Sky->SetLowerHemisphereColor(EL::Hex(0x140c08));
	Sky->RegisterComponent();
}

void AELArena::Ring()
{
	const float S = EL::RingHalf, W = 2.f * S + 80.f;
	RopeS = S;
	UTexture2D* MatTex = ELTex::RingMat();
	Textures.Add(MatTex);
	Part(FELMesh::Plane(W, W), Solid(0xffffff, .78f, 0.f, MatTex), FTransform(FVector(0.f, 0.f, .3f)), false);
	Part(FELMesh::Box(), Solid(0x7d0f1a, .6f), FTransform(FQuat::Identity, FVector(0.f, 0.f, -55.f), FVector(W, W, 110.f)), false);
	// apron skirt
	Part(FELMesh::Box(), Solid(0x1a1a1a, .7f), FTransform(FQuat::Identity, FVector(0.f, 0.f, -102.f), FVector(W + 14.f, W + 14.f, 16.f)), false);

	UMaterialInstanceDynamic* Steel = Solid(0xa0a0a0, .3f, .9f);
	const FELMesh Post = FELMesh::Lathe(16, false, { 0.0, -.1, 6.0, 0.0, 6.0, 175.0, 0.0, 175.1 });
	struct FC { float X, Y; uint32 C; };
	const FC Corners[4] = { { -S, -S, 0xd7192f }, { S, S, 0x2a63d8 }, { S, -S, 0xf0f0f0 }, { -S, S, 0xf0f0f0 } };
	for (const FC& K : Corners)
	{
		Part(Post, Steel, FTransform(FVector(K.X, K.Y, 0.f)));
		Part(FELMesh::Box(), Solid(K.C, .55f), FTransform(FQuat::Identity, FVector(K.X, K.Y, 95.f), FVector(24.f, 24.f, 128.f)));
	}
	const uint32 RopeCol[4] = { 0x2a63d8, 0xf5f5f5, 0xf5f5f5, 0xd7192f };
	const float Zs[4] = { 42.f, 78.f, 114.f, 150.f };
	FELMesh Rope = FELMesh::Lathe(10, false, { 2.8, -S, 2.8, S });
	for (int32 I = 0; I < 4; ++I)
	{
		UMaterialInstanceDynamic* M = Solid(RopeCol[I], .5f);
		for (int32 K = 0; K < 4; ++K)
		{
			FTransform X;
			if (K < 2) X = FTransform(FRotator(90.f, 0.f, 0.f), FVector(0.f, K == 1 ? S : -S, Zs[I]));   // along X
			else X = FTransform(FRotator(0.f, 0.f, 90.f), FVector(K == 2 ? S : -S, 0.f, Zs[I]));       // along Y
			RopeSide[K].Add(Part(Rope, M, X));
		}
	}
	// arena floor
	Part(FELMesh::Plane(9000.f, 9000.f), Solid(0x150e0a, .9f), FTransform(FVector(0.f, 0.f, -110.f)), false);
}

void AELArena::UpdateRopes(const FVector& CamPos)
{
	const float Edge = RopeS - 15.f;
	const bool bHide[4] = { CamPos.Y < -Edge, CamPos.Y > Edge, CamPos.X > Edge, CamPos.X < -Edge };
	for (int32 K = 0; K < 4; ++K)
		for (UProceduralMeshComponent* C : RopeSide[K])
			if (C && C->bHiddenInGame != bHide[K]) C->SetHiddenInGame(bHide[K]);
}

void AELArena::Rig()
{
	UMaterialInstanceDynamic* Truss = Solid(0x2a2522, .4f, .7f);
	for (int32 K = 0; K < 4; ++K)
	{
		const bool bX = K < 2;
		const float O = (K % 2 == 0) ? -320.f : 320.f;
		Part(FELMesh::Box(), Truss, FTransform(FQuat::Identity, bX ? FVector(0.f, O, 700.f) : FVector(O, 0.f, 700.f), bX ? FVector(640.f, 18.f, 18.f) : FVector(18.f, 640.f, 18.f)), false);
	}
	UMaterialInstanceDynamic* Lamp = UMaterialInstanceDynamic::Create(Assets.Unlit, this);
	Lamp->SetVectorParameterValue(TEXT("Color"), EL::Hex(0xfff3d0) * 6.f);
	MIDs.Add(Lamp);
	for (int32 I = 0; I < 12; ++I)
	{
		const float A = I / 12.f * 2.f * PI;
		Part(FELMesh::Box(), Lamp, FTransform(FQuat::Identity, FVector(FMath::Cos(A) * 310.f, FMath::Sin(A) * 310.f, 685.f), FVector(32.f, 32.f, 16.f)), false);
	}
	UMaterialInstanceDynamic* Cone = UMaterialInstanceDynamic::Create(Assets.Add, this);
	Cone->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, .9f, .75f, .09f));
	Cone->SetScalarParameterValue(TEXT("Soft"), 1.5f);
	MIDs.Add(Cone);
	Part(FELMesh::Lathe(48, false, { 330.0, 0.0, 2.0, 950.0 }), Cone, FTransform(FVector(0.f, 0.f, 85.f)), false);

	UTexture2D* FlagTex = ELTex::Flag();
	Textures.Add(FlagTex);
	UMaterialInstanceDynamic* FlagM = Solid(0xffffff, .9f, 0.f, FlagTex);
	for (int32 I = 0; I < 12; ++I)
	{
		const float A = I / 12.f * 2.f * PI + .13f;
		const FVector P(FMath::Cos(A) * 1700.f, FMath::Sin(A) * 1700.f, 780.f);
		// the plane faces +Z with its height along Y: turn it to face the ring, height up
		Part(FELMesh::Plane(130.f, 420.f), FlagM, FTransform(FRotationMatrix::MakeFromZY(-P.GetSafeNormal2D(), FVector::UpVector).ToQuat(), P), false);
	}
}

void AELArena::Crowd()
{
	UMaterialInstanceDynamic* TierM = Solid(0x1d1410, .9f);
	UMaterialInstanceDynamic* RiseM = Solid(0x120c09, .9f);
	FRandomStream Rnd(3);
	for (int32 R = 0; R < 8; ++R)
	{
		const float Rad = 760.f + R * 105.f, Z = -110.f + R * 55.f;
		Part(FELMesh::Annulus(Rad - 52.f, Rad + 53.f, 96), TierM, FTransform(FVector(0.f, 0.f, Z)), false);
		Part(FELMesh::Lathe(96, true, { Rad - 52.0, Z - 55.0, Rad - 52.0, (double)Z }), RiseM, FTransform::Identity, false);
		const int32 N = FMath::FloorToInt(2.f * PI * Rad / 60.f);
		for (int32 I = 0; I < N; ++I)
		{
			if (Rnd.FRand() < .14f) continue;
			const float A = (I + Rnd.FRand() * .3f) / N * 2.f * PI;
			FSpot S;
			S.P = FVector(FMath::Cos(A) * Rad, FMath::Sin(A) * Rad, Z);
			S.Yaw = FMath::RadiansToDegrees(FMath::Atan2(-S.P.Y, -S.P.X));
			S.Ph = Rnd.FRand() * 6.3f;
			S.S = .85f + Rnd.FRand() * .27f;
			S.Amp = .4f + Rnd.FRand() * .6f;
			Spots.Add(S);
		}
	}
	const uint32 Shirts[10] = { 0xc23b3b, 0xe8e2d0, 0x2f5fb3, 0xd9a13b, 0x3a3a3a, 0x6b8f3a, 0x8a4f9a, 0xe07a2e, 0x2a8a8a, 0xf2f2f2 };
	const uint32 Skins[5] = { 0xc68a5e, 0x9b6a44, 0xe2b48c, 0x7a5236, 0xd8a073 };
	auto MakeISM = [&](UStaticMesh* Mesh, const FLinearColor& C, float Rough)
	{
		UInstancedStaticMeshComponent* I = NewObject<UInstancedStaticMeshComponent>(this);
		I->SetStaticMesh(Mesh);
		I->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		I->SetCastShadow(false);
		I->SetupAttachment(GetRootComponent());
		I->SetMobility(EComponentMobility::Movable);
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Assets.Solid, this);
		M->SetVectorParameterValue(TEXT("Color"), C);
		M->SetScalarParameterValue(TEXT("Roughness"), Rough);
		MIDs.Add(M);
		I->SetMaterial(0, M);
		I->RegisterComponent();
		return I;
	};
	for (int32 I = 0; I < 10; ++I)
		for (int32 K = 0; K < 2; ++K)
			Bodies.Add(MakeISM(Assets.Cube, EL::Hex(Shirts[I]) * (K == 0 ? .55f : .85f), .9f));
	for (int32 I = 0; I < 5; ++I) Heads.Add(MakeISM(Assets.Sphere, EL::Hex(Skins[I]) * .85f, .7f));
	for (int32 I = 0; I < Spots.Num(); ++I)
	{
		FSpot& S = Spots[I];
		S.Body = (I % 10) * 2 + Rnd.RandRange(0, 1);
		S.Head = Rnd.RandRange(0, 4);
		S.BodyIdx = Bodies[S.Body]->AddInstance(FTransform::Identity);
		S.HeadIdx = Heads[S.Head]->AddInstance(FTransform::Identity);
	}
	bStill = false;
	UpdateCrowd(0.f, 0.f);
}

FVector AELArena::RandomSeat() const
{
	if (Spots.Num() == 0) return FVector(0.f, 0.f, 300.f);
	const FSpot& S = Spots[FMath::RandRange(0, Spots.Num() - 1)];
	return S.P + FVector(0.f, 0.f, 90.f);
}

void AELArena::UpdateCrowd(float Cheer, float T)
{
	const bool bMove = Cheer > .03f;
	if (!bMove && bStill) return;
	bStill = !bMove;
	TArray<TArray<FTransform>> BT, HT;
	BT.SetNum(Bodies.Num());
	HT.SetNum(Heads.Num());
	for (int32 I = 0; I < Bodies.Num(); ++I) BT[I].SetNum(Bodies[I]->GetInstanceCount());
	for (int32 I = 0; I < Heads.Num(); ++I) HT[I].SetNum(Heads[I]->GetInstanceCount());
	for (const FSpot& S : Spots)
	{
		const float B = bMove ? FMath::Max(0.f, FMath::Sin(T * 9.f + S.Ph)) * 20.f * FMath::Min(1.f, Cheer) * S.Amp : 0.f;
		const FQuat Q(FVector::UpVector, FMath::DegreesToRadians(S.Yaw));
		// basic shapes are 100 cm across
		BT[S.Body][S.BodyIdx] = FTransform(Q, S.P + FVector(0.f, 0.f, 31.f * S.S + B), FVector(.28f, .42f, .62f) * S.S);
		HT[S.Head][S.HeadIdx] = FTransform(Q, S.P + FVector(0.f, 0.f, 74.f * S.S + B), FVector(.24f) * S.S);
	}
	for (int32 I = 0; I < Bodies.Num(); ++I)
		if (BT[I].Num()) Bodies[I]->BatchUpdateInstancesTransforms(0, BT[I], false, true, true);
	for (int32 I = 0; I < Heads.Num(); ++I)
		if (HT[I].Num()) Heads[I]->BatchUpdateInstancesTransforms(0, HT[I], false, true, true);
}

// ------------------------------------------------------------------ FX

AELFX::AELFX()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AELFX::Build(UMaterialInterface* AddMat, UStaticMesh* Sphere)
{
	const FLinearColor Cols[3] = { FLinearColor(1.f, .85f, .5f), FLinearColor(1.f, .6f, .2f), FLinearColor(.7f, .85f, 1.f) };
	for (int32 I = 0; I < 3; ++I)
	{
		UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this);
		C->SetStaticMesh(Sphere);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetMobility(EComponentMobility::Movable);
		C->SetupAttachment(GetRootComponent());
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(AddMat, this);
		M->SetVectorParameterValue(TEXT("Color"), Cols[I] * 6.f);
		MIDs.Add(M);
		C->SetMaterial(0, M);
		C->RegisterComponent();
		Sparks.Add(C);
	}
	for (int32 I = 0; I < 12; ++I)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(Sphere);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetMobility(EComponentMobility::Movable);
		C->SetupAttachment(GetRootComponent());
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(AddMat, this);
		M->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.f, 0.f, 0.f, 0.f));
		M->SetScalarParameterValue(TEXT("Soft"), 2.5f);
		MIDs.Add(M);
		C->SetMaterial(0, M);
		C->SetVisibility(false);
		C->RegisterComponent();
		Flashes.Add(C);
		FlashState.Add(FFlash());
	}
}

void AELFX::Burst(const FVector& P, int32 N, const FLinearColor& C, float Speed)
{
	int32 G = 0;
	if (C.B > .8f) G = 2;
	else if (C.G < .7f) G = 1;
	for (int32 I = 0; I < N; ++I)
	{
		FPart Q;
		Q.P = P;
		Q.V = FMath::VRand() * Speed * 100.f * FMath::FRandRange(.3f, 1.f) + FVector(0.f, 0.f, 120.f);
		Q.Max = Q.Life = FMath::FRandRange(.18f, .42f);
		Q.Size = FMath::FRandRange(1.2f, 2.6f);
		if (Parts[G].Num() < 200) Parts[G].Add(Q);
	}
}

void AELFX::Flash(const FVector& P, float Size, float Life)
{
	const int32 I = NextFlash;
	NextFlash = (NextFlash + 1) % Flashes.Num();
	FlashState[I] = { 0.f, Life, Size };
	Flashes[I]->SetWorldLocation(P);
	Flashes[I]->SetVisibility(true);
}

void AELFX::Tick(float Dt)
{
	Super::Tick(Dt);
	for (int32 G = 0; G < 3; ++G)
	{
		TArray<FPart>& A = Parts[G];
		for (int32 I = A.Num() - 1; I >= 0; --I)
		{
			FPart& Q = A[I];
			Q.Life -= Dt;
			if (Q.Life <= 0.f) { A.RemoveAtSwap(I); continue; }
			Q.V.Z -= 900.f * Dt;
			Q.V *= FMath::Exp(-Dt * 2.f);
			Q.P += Q.V * Dt;
		}
		UInstancedStaticMeshComponent* C = Sparks[G];
		if (C->GetInstanceCount() != A.Num())
		{
			C->ClearInstances();
			TArray<FTransform> X;
			for (int32 I = 0; I < A.Num(); ++I) X.Add(FTransform::Identity);
			if (X.Num()) C->AddInstances(X, false);
		}
		if (A.Num())
		{
			TArray<FTransform> X;
			X.Reserve(A.Num());
			for (const FPart& Q : A)
			{
				const float K = Q.Life / Q.Max;
				const FVector Dir = Q.V.GetSafeNormal();
				const float Stretch = FMath::Clamp((float)Q.V.Size() / 300.f, 1.f, 4.f);
				X.Add(FTransform(FRotationMatrix::MakeFromX(Dir).ToQuat(), Q.P, FVector(Stretch, 1.f, 1.f) * Q.Size * K * .01f));
			}
			C->BatchUpdateInstancesTransforms(0, X, true, true, true);
		}
	}
	for (int32 I = 0; I < Flashes.Num(); ++I)
	{
		FFlash& F = FlashState[I];
		if (F.Life <= 0.f) continue;
		F.T += Dt;
		const float U = F.T / F.Life;
		if (U >= 1.f) { F.Life = 0.f; Flashes[I]->SetVisibility(false); continue; }
		const float A = (1.f - U) * (1.f - U);
		Flashes[I]->SetWorldScale3D(FVector(F.Size * (.5f + U * .8f) * .36f));
		MIDs[3 + I]->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, .86f, .62f, A * .85f));
	}
}
