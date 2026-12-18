#include "ELFighter.h"

#include "Components/SkeletalMeshComponent.h"
#include "ELHead.h"
#include "ELMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "ReferenceSkeleton.h"

namespace
{
	float Ease(float X) { return 1.f - (1.f - X) * (1.f - X); }
	float Sm(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }

	/** Strike envelope: ease out to the impact, hold briefly, then recover. */
	float Env(float T, const FELMove& M)
	{
		const float A = M.H, H = .05f;
		if (T < A) return Ease(T / A);
		if (T < A + H) return 1.f;
		return 1.f - Sm((T - A - H) / FMath::Max(.01f, M.D - A - H));
	}

	FVector Bez(const FVector& A, const FVector& B, const FVector& C, float T)
	{
		const float U = 1.f - T;
		return A * (U * U) + B * (2.f * U * T) + C * (T * T);
	}

	const FVector ShoulderL(19.f, -2.5f, 143.6f), ShoulderR(-19.f, -2.5f, 143.6f);

	/** Wrist target that puts the glove (about 10 cm past the wrist) on the aim point. */
	FVector Punch(const FVector& Shoulder, const FVector& Aim)
	{
		const FVector D = (Aim - Shoulder).GetSafeNormal();
		return Aim - D * 10.f;
	}
}

AELFighter::AELFighter()
{
	PrimaryActorTick.bCanEverTick = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetRelativeRotation(FRotator(0.f, -90.f, 0.f)); // Manny faces +Y; the actor faces +X
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Body->bCastDynamicShadow = true;
	Body->CastShadow = true;
}

FTransform AELFighter::RefCS(FName Bone) const
{
	const FReferenceSkeleton& RS = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
	int32 I = RS.FindBoneIndex(Bone);
	FTransform T = FTransform::Identity;
	while (I != INDEX_NONE)
	{
		T = T * RS.GetRefBonePose()[I];
		I = RS.GetParentIndex(I);
	}
	return T;
}

void AELFighter::Init(const FELLook& L, bool bInPlayer, const FELAssets& A)
{
	bPlayer = bInPlayer;
	Body->SetSkeletalMeshAsset(A.Mesh);
	Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	Body->SetAnimInstanceClass(UELAnimInstance::StaticClass());
	if (UELAnimInstance* AI = Cast<UELAnimInstance>(Body->GetAnimInstance()))
	{
		AI->Idle = A.Idle;
		AI->Walk.Reset();
		for (UAnimSequence* S : A.Walk) AI->Walk.Add(S);
		AI->Death.Reset();
		for (UAnimSequence* S : A.Death) AI->Death.Add(S);
	}

	SkinMID = UMaterialInstanceDynamic::Create(A.FighterMat, this);
	SkinMID->SetVectorParameterValue(TEXT("SkinColor"), EL::Hex(L.Skin));
	SkinMID->SetVectorParameterValue(TEXT("ShortsColor"), EL::Hex(L.Shorts));
	SkinMID->SetVectorParameterValue(TEXT("TrimColor"), EL::Hex(L.Trim));
	SkinMID->SetVectorParameterValue(TEXT("GloveColor"), EL::Hex(L.Glove));
	SkinMID->SetVectorParameterValue(TEXT("HairColor"), EL::Hex(L.Hair));
	SkinMID->SetVectorParameterValue(TEXT("AnkleColor"), EL::Hex(L.Ankle));
	SkinMID->SetScalarParameterValue(TEXT("Tattoo"), L.bTattoo ? 1.f : 0.f);
	SkinMID->SetScalarParameterValue(TEXT("Wet"), .15f);
	for (int32 I = 0; I < Body->GetNumMaterials(); ++I) Body->SetMaterial(I, SkinMID);

	auto Solid = [&](uint32 Hex, float Rough)
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(A.SolidMat, this);
		M->SetVectorParameterValue(TEXT("Color"), EL::Hex(Hex));
		M->SetScalarParameterValue(TEXT("Roughness"), Rough);
		GearMIDs.Add(M);
		return M;
	};
	auto Make = [&](const FELMesh& Mesh, FName Bone, const FTransform& DesiredCS, uint32 Hex, float Rough)
	{
		UProceduralMeshComponent* C = NewObject<UProceduralMeshComponent>(this);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh.Upload(C, 0);
		C->SetMaterial(0, Solid(Hex, Rough));
		C->SetupAttachment(Body, Bone);
		C->RegisterComponent();
		C->SetRelativeTransform(DesiredCS * RefCS(Bone).Inverse());
		Gear.Add(C);
		return C;
	};

	// Boxing gloves: a padded fist over the hand, with a cuff over the wrist.
	for (int32 S = 0; S < 2; ++S)
	{
		const FName Hand = S == 0 ? TEXT("hand_l") : TEXT("hand_r");
		const FName Mid = S == 0 ? TEXT("middle_01_l") : TEXT("middle_01_r");
		const FVector H = RefCS(Hand).GetLocation(), M = RefCS(Mid).GetLocation();
		const FVector Dir = (M - H).GetSafeNormal();
		const FVector Out = FVector(S == 0 ? 1.f : -1.f, 0.f, 0.f);
		const FTransform Frame(FRotationMatrix::MakeFromXZ(Dir, Out).ToQuat(), H);
		FELMesh G;
		G.Append(FELMesh::Sphere(20, 14), FTransform(FQuat::Identity, FVector(8.5f, 0.f, -.5f), FVector(10.5f, 7.2f, 7.8f)));
		G.Append(FELMesh::Sphere(12, 8), FTransform(FQuat::Identity, FVector(5.5f, S == 0 ? -1.f : 1.f, -6.f), FVector(4.5f, 3.2f, 3.2f))); // thumb
		FELMesh Cuff = FELMesh::Lathe(18, false, { 5.4, -7.0, 5.9, -4.0, 6.0, 1.0, 5.6, 2.5 });
		FELMesh CuffX;
		CuffX.Append(Cuff, FTransform(FRotator(-90.f, 0.f, 0.f)));
		UProceduralMeshComponent* C = Make(G, Hand, Frame, L.Glove, .38f);
		CuffX.Upload(C, 1);
		C->SetMaterial(1, Solid(L.Trim == 0xffffff ? 0xf2f2f2 : L.Glove, .45f));
		(S == 0 ? GloveL : GloveR) = C;
	}

	// Mongkhon: the sacred headband, worn around the crown with a short tail at the back.
	{
		const FVector Axis = FVector(0.f, -FMath::Sin(FMath::DegreesToRadians(16.f)), FMath::Cos(FMath::DegreesToRadians(16.f)));
		const FTransform Frame(FRotationMatrix::MakeFromZX(Axis, FVector(1.f, 0.f, 0.f)).ToQuat(), FVector(0.f, 1.5f, 172.5f));
		FELMesh Band;
		Band.Append(FELMesh::Torus(10.2f, 1.45f, 28, 10), FTransform(FQuat::Identity, FVector::ZeroVector, FVector(.86f, 1.f, 1.f)));
		FELMesh Tail = FELMesh::Lathe(8, false, { 1.2, 0.0, .9, 6.0, .35, 11.0, 0.0, 11.5 });
		Band.Append(Tail, FTransform(FRotationMatrix::MakeFromZ(FVector(0.f, -.85f, .5f)).ToQuat(), FVector(0.f, -10.f, .5f)));
		Make(Band, TEXT("neck_02"), Frame, L.Mong, .5f); // the head bone is hidden (see BuildFace)
	}

	// Prajioud: armbands tied around the upper arms.
	for (int32 S = 0; S < 2; ++S)
	{
		const FName Upper = S == 0 ? TEXT("upperarm_l") : TEXT("upperarm_r");
		const FName Lower = S == 0 ? TEXT("lowerarm_l") : TEXT("lowerarm_r");
		const FVector U = RefCS(Upper).GetLocation(), Lw = RefCS(Lower).GetLocation();
		const FVector Dir = (Lw - U).GetSafeNormal();
		const FTransform Frame(FRotationMatrix::MakeFromZX(Dir, FVector(0.f, 1.f, 0.f)).ToQuat(), FMath::Lerp(U, Lw, .38));
		FELMesh Band = FELMesh::Torus(5.0f, 1.0f, 20, 8);
		Band.Append(FELMesh::Sphere(8, 6), FTransform(FQuat::Identity, FVector(5.4f, 0.f, 0.f), FVector(1.7f)));
		Make(Band, Upper, Frame, L.Band, .55f);
	}

	BuildFace(L, A);

	ResetState();
}

void AELFighter::ResetState()
{
	Mv = EMove::None; Stun = 0; HitT = 0; Knock = FVector2D::ZeroVector; Vel = FVector2D::ZeroVector;
	bBlock = false; bKO = false; KOT = 0; bWin = false; Buf = EAct::None; St = 100; Spd = 0;
	bPoseInit = false;
}

void AELFighter::Place()
{
	SetActorLocationAndRotation(FVector(P.X, P.Y, 0.f), FRotator(0.f, FMath::RadiansToDegrees(Face), 0.f));
}

void AELFighter::SetWet(float W)
{
	if (SkinMID) SkinMID->SetScalarParameterValue(TEXT("Wet"), W);
}

FVector AELFighter::HeadLocation() const { return Body->GetSocketLocation(TEXT("head")) + FVector(0.f, 0.f, 3.f); }
FVector2D AELFighter::Overhang(float Lim) const
{
	static const FName Bones[] = { TEXT("head"), TEXT("spine_03"), TEXT("pelvis"), TEXT("hand_l"), TEXT("hand_r"), TEXT("foot_l"), TEXT("foot_r") };
	FVector2D Hi(0.f, 0.f), Lo(0.f, 0.f);
	for (const FName& B : Bones)
	{
		const FVector W = Body->GetSocketLocation(B);
		Hi.X = FMath::Max(Hi.X, (float)W.X - Lim); Lo.X = FMath::Min(Lo.X, (float)W.X + Lim);
		Hi.Y = FMath::Max(Hi.Y, (float)W.Y - Lim); Lo.Y = FMath::Min(Lo.Y, (float)W.Y + Lim);
	}
	return Hi + Lo; // positive: sticking out on +side, negative: on -side
}

FVector AELFighter::ChestLocation() const { return Body->GetSocketLocation(TEXT("spine_03")); }

FVector AELFighter::TipLocation(FName Tip) const
{
	if (Tip == TEXT("lg")) return GloveL ? GloveL->GetComponentTransform().TransformPosition(FVector(9.f, 0.f, 0.f)) : Body->GetSocketLocation(TEXT("hand_l"));
	if (Tip == TEXT("rg")) return GloveR ? GloveR->GetComponentTransform().TransformPosition(FVector(9.f, 0.f, 0.f)) : Body->GetSocketLocation(TEXT("hand_r"));
	if (Tip == TEXT("rs")) return (Body->GetSocketLocation(TEXT("calf_r")) + Body->GetSocketLocation(TEXT("foot_r"))) * .5f;
	if (Tip == TEXT("ls")) return (Body->GetSocketLocation(TEXT("calf_l")) + Body->GetSocketLocation(TEXT("foot_l"))) * .5f;
	if (Tip == TEXT("lf")) return Body->GetSocketLocation(TEXT("ball_l"));
	if (Tip == TEXT("rk")) return Body->GetSocketLocation(TEXT("calf_r"));
	if (Tip == TEXT("re")) return Body->GetSocketLocation(TEXT("lowerarm_r"));
	return GetActorLocation() + FVector(0.f, 0.f, 120.f);
}

// ------------------------------------------------------------------ face

void AELFighter::BuildFace(const FELLook& L, const FELAssets& A)
{
	// Manny's head is a smooth mannequin mask, so it is hidden and replaced by a sculpted human head
	// (ELHead). Hiding a bone scales it to zero, so the new head hangs off the neck instead; the
	// animation turns the neck for the head (ELAnim). The head is built in Manny's reference space and
	// shares the body's skin material, which paints brows, stubble and lips by that position.
	Body->HideBoneByName(TEXT("head"), EPhysBodyOp::PBO_None);
	const FName NeckBone = TEXT("neck_02");
	const FTransform ToBone = RefCS(NeckBone).Inverse();
	auto Attach = [&](const FELMesh& M, UMaterialInterface* Mat)
	{
		UProceduralMeshComponent* C = NewObject<UProceduralMeshComponent>(this);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M.Upload(C, 0);
		C->SetMaterial(0, Mat);
		C->SetupAttachment(Body, NeckBone);
		C->RegisterComponent();
		C->SetRelativeTransform(ToBone);
		Gear.Add(C);
		return C;
	};
	const FELHead Head = FELHead::Build();
	Attach(Head.Skin, SkinMID);

	// eyes: white of the eye, a dark brown iris and a black pupil, looking straight ahead
	auto Solid = [&](uint32 Hex, float Rough)
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(A.SolidMat, this);
		M->SetVectorParameterValue(TEXT("Color"), EL::Hex(Hex));
		M->SetScalarParameterValue(TEXT("Roughness"), Rough);
		GearMIDs.Add(M);
		return M;
	};
	FELMesh Whites, Irises, Pupils;
	const float R = Head.EyeRadius;
	for (int32 S = 0; S < 2; ++S)
	{
		const FVector C = Head.EyeCentre[S];
		Whites.Append(FELMesh::Sphere(20, 14), FTransform(FQuat::Identity, C, FVector(R)));
		Irises.Append(FELMesh::Sphere(16, 10), FTransform(FQuat::Identity, C + FVector(0.f, R - .2f, 0.f), FVector(.6f, .26f, .6f)));
		Pupils.Append(FELMesh::Sphere(10, 6), FTransform(FQuat::Identity, C + FVector(0.f, R - .06f, 0.f), FVector(.24f, .1f, .24f)));
	}
	UProceduralMeshComponent* Eyes = Attach(Whites, Solid(0xc4b8aa, .12f));
	Irises.Upload(Eyes, 1);
	Eyes->SetMaterial(1, Solid(0x3a2414, .1f));
	Pupils.Upload(Eyes, 2);
	Eyes->SetMaterial(2, Solid(0x050404, .05f));
}

// ------------------------------------------------------------------ poses

FELBodyPose AELFighter::Guard() const
{
	// Muay Thai stance: tall, gloves at the brow, elbows tucked, lead (left) side forward, knees soft.
	FELBodyPose B;
	B.HandL = FVector(11.f, 27.f, 148.f);
	B.HandR = FVector(-12.f, 20.f, 145.f);
	B.ElbowL = FVector(36.f, 6.f, 95.f);
	B.ElbowR = FVector(-36.f, 0.f, 95.f);
	B.Pelvis = FVector(0.f, 0.f, -5.f);
	B.PelvisYaw = 8.f; B.SpineYaw = 6.f; B.SpinePitch = 7.f; B.HeadPitch = 9.f;
	B.FootOffL = FVector(0.f, 5.f, 0.f);
	B.FootOffR = FVector(0.f, -3.f, 0.f);
	return B;
}

FELBodyPose AELFighter::Strike(EMove M, float Pr, const FVector& Head, const FVector& Chest) const
{
	FELBodyPose B = Guard();
	switch (M)
	{
	case EMove::Jab:
		B.HandL = Punch(ShoulderL, Head);
		B.ElbowL = FVector(42.f, 30.f, 118.f);
		B.HandR = FVector(-10.f, 18.f, 151.f);
		B.ReachL = 1.f;
		B.SpineYaw = 24.f; B.PelvisYaw = 16.f; B.SpinePitch = 11.f; B.HeadPitch = 12.f;
		B.Pelvis = FVector(0.f, 8.f, -6.f);
		B.FootOffL = FVector(0.f, 12.f, 0.f);
		break;
	case EMove::Cross:
		B.HandR = Punch(ShoulderR, Head);
		B.ElbowR = FVector(-42.f, 30.f, 118.f);
		B.HandL = FVector(9.f, 19.f, 153.f);
		B.ReachR = 1.f;
		B.SpineYaw = -32.f; B.PelvisYaw = -24.f; B.SpinePitch = 13.f; B.HeadPitch = 12.f;
		B.Pelvis = FVector(0.f, 11.f, -7.f);
		B.FootYawR = -30.f;
		break;
	case EMove::Elbow:
		// Horizontal right elbow: forearm folded across the face, point of the elbow driven through the target.
		B.HandR = FVector(7.f, 21.f, 158.f);
		B.ElbowR = Head + FVector(-8.f, 0.f, 2.f);
		B.HandL = FVector(11.f, 22.f, 158.f);
		B.ReachR = .7f;
		B.SpineYaw = -46.f; B.PelvisYaw = -26.f; B.SpinePitch = 13.f; B.HeadPitch = 13.f;
		B.Pelvis = FVector(0.f, 12.f, -6.f);
		B.FootYawR = -35.f;
		break;
	case EMove::Knee:
	{
		// Clinch: both hands behind the opponent's head, pull down, drive the right knee up into the body.
		B.HandL = Head + FVector(7.f, -6.f, -8.f);
		B.HandR = Head + FVector(-7.f, -6.f, -8.f);
		B.ElbowL = FVector(16.f, 45.f, 118.f);
		B.ElbowR = FVector(-16.f, 45.f, 118.f);
		B.LegWR = 1.f;
		const float Y = FMath::Clamp((float)Chest.Y - 32.f, 8.f, 30.f);
		B.FootR = FVector(-9.f, Y, 54.f);
		B.KneeR = FVector(-9.f, 160.f, 125.f);
		B.Pelvis = FVector(0.f, 15.f, 2.f);
		B.PelvisPitch = -12.f; B.SpinePitch = -4.f; B.HeadPitch = 16.f;
		B.FootYawL = -12.f;
		break;
	}
	case EMove::Teep:
	{
		// Push kick with the lead leg: knee chambers high, the ball of the foot drives into the stomach.
		B.LegWL = 1.f;
		const float Y = FMath::Clamp((float)Chest.Y - 18.f, 40.f, 92.f);
		B.FootL = FVector(12.f, Y, 94.f);
		B.KneeL = FVector(12.f, 110.f, 170.f);
		B.Pelvis = FVector(0.f, -6.f, 1.f);
		B.PelvisPitch = -10.f; B.SpinePitch = -16.f; B.HeadPitch = 15.f;
		B.HandL = FVector(10.f, 24.f, 154.f);
		B.HandR = FVector(-11.f, 19.f, 151.f);
		break;
	}
	case EMove::Kick:
	{
		// Rear roundhouse: pivot on the lead foot, turn the hips over and swing the shin through the ribs.
		const float Y = FMath::Clamp((float)Chest.Y * .88f, 50.f, 110.f);
		const FVector Start(-12.f, -18.f, 9.f), Ctrl(-85.f, 5.f, 55.f), End(22.f, Y, 112.f);
		B.LegWR = FMath::Min(1.f, Pr * 3.f);
		B.FootR = Bez(Start, Ctrl, End, FMath::Clamp(Pr, 0.f, 1.f));
		B.KneeR = FVector(-15.f, 55.f, 200.f);
		B.PelvisYaw = -78.f; B.PelvisRoll = 10.f;
		B.SpineYaw = -10.f; B.SpineRoll = 20.f; B.SpinePitch = -8.f; B.HeadPitch = 12.f; B.HeadRoll = -12.f;
		B.Pelvis = FVector(4.f, 0.f, 3.f);
		B.FootYawL = -80.f;
		B.HandR = FVector(-34.f, -32.f, 96.f);
		B.ElbowR = FVector(-60.f, 0.f, 125.f);
		B.HandL = FVector(13.f, 24.f, 156.f);
		break;
	}
	case EMove::KickL:
	{
		// Lead roundhouse: quick, no step; pivot on the rear foot and whip the left shin round into the body.
		const float Y = FMath::Clamp((float)Chest.Y * .88f, 50.f, 104.f);
		const FVector Start(12.f, 14.f, 9.f), Ctrl(80.f, 40.f, 55.f), End(-20.f, Y, 108.f);
		B.LegWL = FMath::Min(1.f, Pr * 3.f);
		B.FootL = Bez(Start, Ctrl, End, FMath::Clamp(Pr, 0.f, 1.f));
		B.KneeL = FVector(15.f, 60.f, 195.f);
		B.PelvisYaw = 70.f; B.PelvisRoll = -10.f;
		B.SpineYaw = 8.f; B.SpineRoll = -18.f; B.SpinePitch = -8.f; B.HeadPitch = 12.f; B.HeadRoll = 12.f;
		B.Pelvis = FVector(-4.f, -4.f, 3.f);
		B.FootYawR = 70.f;
		B.HandL = FVector(34.f, -30.f, 98.f);
		B.ElbowL = FVector(60.f, 0.f, 125.f);
		B.HandR = FVector(-12.f, 22.f, 156.f);
		break;
	}
	default:
		break;
	}
	return B;
}

void AELFighter::UpdatePose(float Clock, float Dt, float AnimRate, const AELFighter* Opp)
{
	UELAnimInstance* AI = Cast<UELAnimInstance>(Body->GetAnimInstance());
	if (!AI) return;

	const FTransform CT = Body->GetComponentTransform();
	FVector Head(0.f, 120.f, 160.f), Chest(0.f, 120.f, 118.f);
	if (Opp)
	{
		Head = CT.InverseTransformPosition(Opp->HeadLocation());
		Chest = CT.InverseTransformPosition(Opp->ChestLocation());
	}

	FELBodyPose T = Guard();
	const float Ph = bPlayer ? 0.f : 1.3f;
	if (bWin)
	{
		FELBodyPose W;
		W.HandL = FVector(24.f, 8.f, 207.f); W.HandR = FVector(-24.f, 8.f, 207.f);
		W.ElbowL = FVector(60.f, 0.f, 165.f); W.ElbowR = FVector(-60.f, 0.f, 165.f);
		W.SpinePitch = -6.f; W.HeadPitch = -16.f;
		W.Pelvis = FVector(0.f, 0.f, FMath::Abs(FMath::Sin(Clock * 5.f)) * 5.f);
		T = W;
	}
	else if (!bKO)
	{
		// rhythmic Muay Thai bounce
		T.Pelvis.Z += FMath::Sin(Clock * 5.5f + Ph) * 1.4f;
		T.SpinePitch += FMath::Sin(Clock * 5.5f + Ph + .5f) * 1.f;
		if (bMenuPose) { T.HeadPitch = 2.f; }
		if (bBlock)
		{
			FELBodyPose B = Guard();
			B.HandL = FVector(8.f, 17.f, 162.f); B.HandR = FVector(-8.f, 15.f, 161.f);
			B.ElbowL = FVector(14.f, 42.f, 112.f); B.ElbowR = FVector(-14.f, 42.f, 112.f);
			B.SpinePitch = 15.f; B.HeadPitch = 17.f; B.Pelvis = FVector(0.f, -3.f, -9.f);
			T.Blend(B, 1.f);
		}
		if (Mv != EMove::None)
		{
			const FELMove& M = EL::Move(Mv);
			const float E = Env(MT, M);
			const float Pr = FMath::Clamp(MT / M.H, 0.f, 1.f);
			T.Blend(Strike(Mv, Pr, Head, Chest), E);
		}
		if (HitT > 0.f)
		{
			FELBodyPose H = T;
			if (HitKind == 0)
			{
				H.HeadPitch = -24.f; H.HeadYaw = 14.f * HitSide; H.SpinePitch = -9.f; H.SpineYaw = T.SpineYaw + 9.f * HitSide;
				H.Pelvis = FVector(0.f, -7.f, -4.f);
				H.HandL = FVector(15.f, 25.f, 138.f); H.HandR = FVector(-15.f, 21.f, 136.f);
			}
			else if (HitKind == 1)
			{
				H.SpinePitch = 24.f; H.HeadPitch = 12.f; H.Pelvis = FVector(0.f, -9.f, -9.f);
				H.HandL = FVector(12.f, 20.f, 127.f); H.HandR = FVector(-12.f, 18.f, 124.f);
				H.ElbowL = FVector(14.f, 10.f, 95.f); H.ElbowR = FVector(-14.f, 10.f, 95.f);
			}
			else
			{
				H.Pelvis = FVector(0.f, -7.f, -9.f); H.SpinePitch = 7.f; H.HeadPitch = 14.f;
			}
			H.LegWL = H.LegWR = 0.f;
			T.Blend(H, FMath::Min(1.f, HitT / .18f));
		}
	}

	if (!bPoseInit) { Cur = T; bPoseInit = true; }
	const float K = 1.f - FMath::Exp(-Dt * (Mv != EMove::None ? 30.f : 15.f));
	Cur.Blend(T, K);

	// sweat
	const FVector2D F = Forward(), R(-F.Y, F.X);
	AI->Input.Pose = Cur;
	AI->Input.Move = FVector2D(FVector2D::DotProduct(Vel, F), FVector2D::DotProduct(Vel, R));
	AI->Input.KOTime = bKO ? KOT : -1.f;
	AI->Input.KOAnim = KOAnim;
	AI->Input.Rate = AnimRate;
}
