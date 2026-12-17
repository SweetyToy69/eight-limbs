#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "ELAnim.generated.h"

class UAnimSequence;

/**
 * A full-body fighting pose layered over motion-captured locomotion.
 * Positions are in the mesh's component space: +Y forward, +X the fighter's left, +Z up, cm.
 * Angles are degrees: yaw turns the left shoulder forward, pitch leans forward, roll bends to the fighter's left.
 */
struct FELBodyPose
{
	FVector HandL = FVector::ZeroVector, HandR = FVector::ZeroVector;    // wrist targets
	FVector ElbowL = FVector::ZeroVector, ElbowR = FVector::ZeroVector;  // elbow pole points
	FVector FootOffL = FVector::ZeroVector, FootOffR = FVector::ZeroVector; // added to the animated feet
	FVector FootL = FVector::ZeroVector, FootR = FVector::ZeroVector;    // absolute foot targets (kicks)
	FVector KneeL = FVector::ZeroVector, KneeR = FVector::ZeroVector;    // knee pole points for kicks
	FVector Pelvis = FVector::ZeroVector;
	float ArmW = 1.f, LegWL = 0.f, LegWR = 0.f;
	float ReachL = 0.f, ReachR = 0.f;                                    // shoulder drive, 0..1
	float PelvisYaw = 0.f, PelvisPitch = 0.f, PelvisRoll = 0.f;
	float SpineYaw = 0.f, SpinePitch = 0.f, SpineRoll = 0.f;
	float HeadYaw = 0.f, HeadPitch = 0.f, HeadRoll = 0.f;
	float FootYawL = 0.f, FootYawR = 0.f;

	void Blend(const FELBodyPose& B, float W);
};

struct FELAnimInput
{
	FELBodyPose Pose;
	FVector2D Move = FVector2D::ZeroVector; // velocity in the fighter's frame: X forward, Y right, cm/s
	float KOTime = -1.f;                   // seconds since the knockout, < 0 while standing
	int32 KOAnim = 0;
	float Rate = 1.f;                      // slow motion and hit stop
};

/** Native anim instance: samples idle, 8-way walk and knockout clips, then solves the fighting pose with IK. */
UCLASS(Transient, NotBlueprintable)
class UELAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	FELAnimInput Input;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Idle;

	/** Forward, forward-right, right, back-right, back, back-left, left, forward-left. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> Walk;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> Death;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;
};
