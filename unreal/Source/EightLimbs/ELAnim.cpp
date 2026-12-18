#include "ELAnim.h"

#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "BonePose.h"
#include "TwoBoneIK.h"

void FELBodyPose::Blend(const FELBodyPose& B, float W)
{
	if (W <= 0.f) return;
	auto V = [W](FVector& A, const FVector& T) { A += (T - A) * W; };
	auto F = [W](float& A, float T) { A += (T - A) * W; };
	V(HandL, B.HandL); V(HandR, B.HandR); V(ElbowL, B.ElbowL); V(ElbowR, B.ElbowR);
	V(FootOffL, B.FootOffL); V(FootOffR, B.FootOffR); V(FootL, B.FootL); V(FootR, B.FootR);
	V(KneeL, B.KneeL); V(KneeR, B.KneeR); V(Pelvis, B.Pelvis);
	F(ArmW, B.ArmW); F(LegWL, B.LegWL); F(LegWR, B.LegWR); F(ReachL, B.ReachL); F(ReachR, B.ReachR);
	F(PelvisYaw, B.PelvisYaw); F(PelvisPitch, B.PelvisPitch); F(PelvisRoll, B.PelvisRoll);
	F(SpineYaw, B.SpineYaw); F(SpinePitch, B.SpinePitch); F(SpineRoll, B.SpineRoll);
	F(HeadYaw, B.HeadYaw); F(HeadPitch, B.HeadPitch); F(HeadRoll, B.HeadRoll);
	F(FootYawL, B.FootYawL); F(FootYawR, B.FootYawR);
}

namespace
{
	// Root travel per clip, used to keep the feet in sync with how fast the fighter really moves.
	const float GStride[8] = { 449.5f, 449.3f, 459.7f, 641.4f, 642.1f, 641.4f, 460.7f, 449.3f };

	FQuat Turn(float Yaw, float Pitch, float Roll)
	{
		const FQuat Y(FVector::UpVector, FMath::DegreesToRadians(Yaw));
		const FQuat P(FVector::ForwardVector, -FMath::DegreesToRadians(Pitch)); // +Z towards +Y
		const FQuat R(FVector::RightVector, FMath::DegreesToRadians(Roll));     // +Z towards +X
		return Y * P * R;
	}

	void BlendPose(FCompactPose& A, const FCompactPose& B, float W)
	{
		if (W <= 0.f) return;
		W = FMath::Min(W, 1.f);
		for (const FCompactPoseBoneIndex I : A.ForEachBoneIndex())
		{
			FTransform& T = A[I];
			const FTransform& U = B[I];
			T.SetTranslation(FMath::Lerp(T.GetTranslation(), U.GetTranslation(), (double)W));
			T.SetRotation(FQuat::Slerp(T.GetRotation(), U.GetRotation(), W));
			T.SetScale3D(FMath::Lerp(T.GetScale3D(), U.GetScale3D(), (double)W));
		}
	}

	void Sample(const UAnimSequence* Seq, double Time, FCompactPose& Pose, FBlendedCurve& Curve, UE::Anim::FStackAttributeContainer& Attr)
	{
		FAnimationPoseData Data(Pose, Curve, Attr);
		const FAnimExtractContext Ctx(Time, false, {}, true);
		Seq->GetAnimationPose(Data, Ctx);
	}

	struct FBones
	{
#define EL_NB FCompactPoseBoneIndex(INDEX_NONE)
		FCompactPoseBoneIndex Root{ EL_NB }, Pelvis{ EL_NB }, Spine[5]{ EL_NB, EL_NB, EL_NB, EL_NB, EL_NB };
		FCompactPoseBoneIndex Neck{ EL_NB }, Neck2{ EL_NB }, Head{ EL_NB };
		FCompactPoseBoneIndex Clav[2]{ EL_NB, EL_NB }, Upper[2]{ EL_NB, EL_NB }, Lower[2]{ EL_NB, EL_NB }, Hand[2]{ EL_NB, EL_NB };
		FCompactPoseBoneIndex Thigh[2]{ EL_NB, EL_NB }, Calf[2]{ EL_NB, EL_NB }, Foot[2]{ EL_NB, EL_NB };
#undef EL_NB

		void Find(const FBoneContainer& BC)
		{
			auto B = [&BC](const TCHAR* N)
			{
				const int32 I = BC.GetPoseBoneIndexForBoneName(FName(N));
				return I == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : BC.MakeCompactPoseIndex(FMeshPoseBoneIndex(I));
			};
			Root = B(TEXT("root")); Pelvis = B(TEXT("pelvis"));
			Spine[0] = B(TEXT("spine_01")); Spine[1] = B(TEXT("spine_02")); Spine[2] = B(TEXT("spine_03"));
			Spine[3] = B(TEXT("spine_04")); Spine[4] = B(TEXT("spine_05"));
			Neck = B(TEXT("neck_01")); Neck2 = B(TEXT("neck_02")); Head = B(TEXT("head"));
			Clav[0] = B(TEXT("clavicle_l")); Clav[1] = B(TEXT("clavicle_r"));
			Upper[0] = B(TEXT("upperarm_l")); Upper[1] = B(TEXT("upperarm_r"));
			Lower[0] = B(TEXT("lowerarm_l")); Lower[1] = B(TEXT("lowerarm_r"));
			Hand[0] = B(TEXT("hand_l")); Hand[1] = B(TEXT("hand_r"));
			Thigh[0] = B(TEXT("thigh_l")); Thigh[1] = B(TEXT("thigh_r"));
			Calf[0] = B(TEXT("calf_l")); Calf[1] = B(TEXT("calf_r"));
			Foot[0] = B(TEXT("foot_l")); Foot[1] = B(TEXT("foot_r"));
		}

		bool Valid() const
		{
			for (int32 S = 0; S < 2; ++S)
				if (Upper[S] == INDEX_NONE || Lower[S] == INDEX_NONE || Hand[S] == INDEX_NONE || Thigh[S] == INDEX_NONE || Calf[S] == INDEX_NONE || Foot[S] == INDEX_NONE || Clav[S] == INDEX_NONE)
					return false;
			return Pelvis != INDEX_NONE && Head != INDEX_NONE && Neck != INDEX_NONE && Neck2 != INDEX_NONE;
		}
	};
}

struct FELAnimProxy : public FAnimInstanceProxy
{
	explicit FELAnimProxy(UAnimInstance* In) : FAnimInstanceProxy(In) {}

	FELAnimInput In;
	const UAnimSequence* Idle = nullptr;
	const UAnimSequence* Walk[8] = {};
	const UAnimSequence* Death[2] = {};
	double IdleT = 0.0, Phase = 0.0;
	float WalkW = 0.f, Dir = 0.f, KOW = 0.f;

	virtual void PreUpdate(UAnimInstance* Inst, float Dt) override
	{
		FAnimInstanceProxy::PreUpdate(Inst, Dt);
		const UELAnimInstance* A = CastChecked<UELAnimInstance>(Inst);
		In = A->Input;
		Idle = A->Idle;
		for (int32 I = 0; I < 8; ++I) Walk[I] = A->Walk.IsValidIndex(I) ? A->Walk[I].Get() : nullptr;
		for (int32 I = 0; I < 2; ++I) Death[I] = A->Death.IsValidIndex(I) ? A->Death[I].Get() : nullptr;

		const float T = Dt * In.Rate;
		IdleT += T;
		const float Speed = In.Move.Size();
		WalkW = FMath::FInterpTo(WalkW, FMath::Clamp((Speed - 15.f) / 70.f, 0.f, 1.f), T, 9.f);
		if (Speed > 8.f)
		{
			const float Want = FMath::RadiansToDegrees(FMath::Atan2(In.Move.Y, In.Move.X));
			const float D = FMath::UnwindDegrees(Want - Dir);
			Dir = FMath::UnwindDegrees(Dir + D * FMath::Min(1.f, T * 10.f));
		}
		const float A8 = FMath::Fmod(Dir + 360.f, 360.f) / 45.f;
		const int32 K0 = FMath::FloorToInt(A8) % 8;
		const float Stride = FMath::Lerp(GStride[K0], GStride[(K0 + 1) % 8], A8 - FMath::FloorToFloat(A8));
		Phase += T * Speed / Stride;
		Phase -= FMath::FloorToDouble(Phase);

		KOW = In.KOTime >= 0.f ? FMath::Min(1.f, KOW + Dt / .16f) : 0.f;
	}

	virtual bool Evaluate(FPoseContext& Output) override
	{
		if (!Idle)
		{
			Output.ResetToRefPose();
			return true;
		}
		FMemMark Mark(FMemStack::Get());
		const FBoneContainer& BC = Output.Pose.GetBoneContainer();

		Sample(Idle, FMath::Fmod(IdleT, (double)Idle->GetPlayLength()), Output.Pose, Output.Curve, Output.CustomAttributes);

		if (WalkW > .01f && Walk[0])
		{
			const float A8 = FMath::Fmod(Dir + 360.f, 360.f) / 45.f;
			const int32 K0 = FMath::FloorToInt(A8) % 8, K1 = (K0 + 1) % 8;
			const float F = A8 - FMath::FloorToFloat(A8);
			FCompactPose P0, P1;
			P0.SetBoneContainer(&BC);
			P1.SetBoneContainer(&BC);
			FBlendedCurve C0, C1;
			C0.InitFrom(Output.Curve);
			C1.InitFrom(Output.Curve);
			UE::Anim::FStackAttributeContainer A0, A1;
			if (Walk[K0]) Sample(Walk[K0], Phase * Walk[K0]->GetPlayLength(), P0, C0, A0); else P0.ResetToRefPose();
			if (Walk[K1] && F > .01f)
			{
				Sample(Walk[K1], Phase * Walk[K1]->GetPlayLength(), P1, C1, A1);
				BlendPose(P0, P1, F);
			}
			BlendPose(Output.Pose, P0, WalkW);
		}

		// The walk clips carry their travel in the root bone: the game moves the actor instead.
		if (Output.Pose.IsValidIndex(FCompactPoseBoneIndex(0)))
			Output.Pose[FCompactPoseBoneIndex(0)] = FTransform::Identity;

		if (KOW < 1.f) ApplyBody(Output.Pose);

		const UAnimSequence* D = Death[FMath::Clamp(In.KOAnim, 0, 1)];
		if (KOW > 0.f && D)
		{
			FCompactPose PD;
			PD.SetBoneContainer(&BC);
			FBlendedCurve CD;
			CD.InitFrom(Output.Curve);
			UE::Anim::FStackAttributeContainer AD;
			FAnimationPoseData Data(PD, CD, AD);
			const FAnimExtractContext Ctx((double)FMath::Min(In.KOTime, D->GetPlayLength() - .001f), false, {}, false);
			D->GetAnimationPose(Data, Ctx);
			BlendPose(Output.Pose, PD, KOW);
		}
		return true;
	}

	void ApplyBody(FCompactPose& Pose)
	{
		FBones B;
		B.Find(Pose.GetBoneContainer());
		if (!B.Valid()) return;
		const FELBodyPose& P = In.Pose;

		FCSPose<FCompactPose> CS;
		CS.InitPose(Pose);
		auto Get = [&CS](FCompactPoseBoneIndex I) { return CS.GetComponentSpaceTransform(I); };
		auto Set = [&CS](FCompactPoseBoneIndex I, const FTransform& T)
		{
			const FBoneTransform BT(I, T);
			CS.SafeSetCSBoneTransforms(TConstArrayView<FBoneTransform>(&BT, 1));
		};
		auto Rotate = [&](FCompactPoseBoneIndex I, const FQuat& Q)
		{
			if (I == INDEX_NONE) return;
			FTransform T = Get(I);
			T.SetRotation((Q * T.GetRotation()).GetNormalized());
			Set(I, T);
		};

		const FTransform Foot0[2] = { Get(B.Foot[0]), Get(B.Foot[1]) };

		// Hips: bounce, shift and turn.
		{
			FTransform T = Get(B.Pelvis);
			T.AddToTranslation(P.Pelvis);
			T.SetRotation((Turn(P.PelvisYaw, P.PelvisPitch, P.PelvisRoll) * T.GetRotation()).GetNormalized());
			Set(B.Pelvis, T);
		}
		// Spine twist and lean spread over five vertebrae.
		static const float SW[5] = { .12f, .18f, .2f, .22f, .28f };
		for (int32 I = 0; I < 5; ++I)
			Rotate(B.Spine[I], Turn(P.SpineYaw * SW[I], P.SpinePitch * SW[I], P.SpineRoll * SW[I]));
		// the visible head hangs off neck_02 (Manny's own head is hidden), so the upper neck carries the head turn
		Rotate(B.Neck, Turn(P.HeadYaw * .4f, P.HeadPitch * .4f, P.HeadRoll * .4f));
		Rotate(B.Neck2, Turn(P.HeadYaw * .6f, P.HeadPitch * .6f, P.HeadRoll * .6f));
		// Shoulders drive forward into punches.
		Rotate(B.Clav[0], Turn(16.f * P.ReachL, 0.f, 0.f));
		Rotate(B.Clav[1], Turn(-16.f * P.ReachR, 0.f, 0.f));

		// Legs: keep the animated footwork planted (plus stance offsets) or reach the kick target.
		const FQuat HipTurn(FVector::UpVector, FMath::DegreesToRadians(P.PelvisYaw));
		for (int32 S = 0; S < 2; ++S)
		{
			const float W = FMath::Clamp(S == 0 ? P.LegWL : P.LegWR, 0.f, 1.f);
			const FVector Off = S == 0 ? P.FootOffL : P.FootOffR;
			const FVector Abs = S == 0 ? P.FootL : P.FootR;
			const FVector Knee = S == 0 ? P.KneeL : P.KneeR;
			const float FootYaw = S == 0 ? P.FootYawL : P.FootYawR;

			const FTransform T = Get(B.Thigh[S]), K = Get(B.Calf[S]), F = Get(B.Foot[S]);
			const FVector Target = FMath::Lerp(Foot0[S].GetLocation() + Off, Abs, (double)W);
			const FVector Side(S == 0 ? 12.f : -12.f, 0.f, 0.f);
			const FVector DefPole = (T.GetLocation() + Target) * .5 + HipTurn.RotateVector(FVector(0.f, 70.f, 0.f) + Side);
			const FVector Pole = FMath::Lerp(DefPole, Knee, (double)W);

			FTransform T2 = T, K2 = K, F2 = F;
			AnimationCore::SolveTwoBoneIK(T2, K2, F2, Pole, Target, false, 1.0, 1.0);
			const FQuat FollowCalf = K2.GetRotation() * (K.GetRotation().Inverse() * F.GetRotation());
			const FQuat Planted = FQuat(FVector::UpVector, FMath::DegreesToRadians(FootYaw)) * Foot0[S].GetRotation();
			F2.SetRotation(FQuat::Slerp(Planted, FollowCalf, W).GetNormalized());
			const FBoneTransform Leg[3] = { FBoneTransform(B.Thigh[S], T2), FBoneTransform(B.Calf[S], K2), FBoneTransform(B.Foot[S], F2) };
			CS.SafeSetCSBoneTransforms(TConstArrayView<FBoneTransform>(Leg, 3));
		}

		// Arms: wrists to the guard or strike targets, elbows towards their pole points.
		const float AW = FMath::Clamp(P.ArmW, 0.f, 1.f);
		if (AW > 0.f)
		{
			for (int32 S = 0; S < 2; ++S)
			{
				const FTransform U = Get(B.Upper[S]), L = Get(B.Lower[S]), H = Get(B.Hand[S]);
				const FVector Target = FMath::Lerp(H.GetLocation(), S == 0 ? P.HandL : P.HandR, (double)AW);
				const FVector DefPole = L.GetLocation() + FVector(S == 0 ? 20.f : -20.f, -10.f, -20.f);
				const FVector Pole = FMath::Lerp(DefPole, S == 0 ? P.ElbowL : P.ElbowR, (double)AW);
				FTransform U2 = U, L2 = L, H2 = H;
				AnimationCore::SolveTwoBoneIK(U2, L2, H2, Pole, Target, false, 1.0, 1.0);
				H2.SetRotation((L2.GetRotation() * (L.GetRotation().Inverse() * H.GetRotation())).GetNormalized());
				const FBoneTransform Arm[3] = { FBoneTransform(B.Upper[S], U2), FBoneTransform(B.Lower[S], L2), FBoneTransform(B.Hand[S], H2) };
				CS.SafeSetCSBoneTransforms(TConstArrayView<FBoneTransform>(Arm, 3));
			}
		}

		FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(CS, Pose);
	}
};

FAnimInstanceProxy* UELAnimInstance::CreateAnimInstanceProxy()
{
	return new FELAnimProxy(this);
}

void UELAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete InProxy;
}
