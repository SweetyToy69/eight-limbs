#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ELAnim.h"
#include "ELTypes.h"
#include "ELFighter.generated.h"

class USkeletalMeshComponent;
class UProceduralMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USkeletalMesh;

enum class EAct : uint8 { None, Punch, Kick, Teep, Knee, Elbow, KickL };

struct FELAssets
{
	USkeletalMesh* Mesh = nullptr;
	USkeletalMesh* Warrior = nullptr; // the player's sculpted fighter (FELLook::Model 1)
	USkeletalMesh* Rival = nullptr;   // the opponent's sculpted fighter (FELLook::Model 2)
	UMaterialInterface* FighterMat = nullptr;
	UMaterialInterface* SolidMat = nullptr;
	UAnimSequence* Idle = nullptr;
	TArray<UAnimSequence*> Walk;
	TArray<UAnimSequence*> Death;
};

/** One Muay Thai fighter: Manny's body re-skinned with shorts, gloves, mongkhon and prajioud, plus the fight state. */
UCLASS()
class AELFighter : public AActor
{
	GENERATED_BODY()

public:
	AELFighter();

	void Init(const FELLook& Look, bool bInPlayer, const FELAssets& Assets);

	/** Builds the target body pose for this frame and hands it to the anim instance. */
	void UpdatePose(float Clock, float Dt, float AnimRate, const AELFighter* Opp);
	/** Places the actor from the 2D fight state. */
	void Place();
	void ResetState();
	void SetWet(float W);

	FVector TipLocation(FName Tip) const;
	FVector HeadLocation() const;
	/** How far (XY, cm) the body's extremities stick out past +-Lim; subtract it from P to pull the body back in. */
	FVector2D Overhang(float Lim) const;
	FVector ChestLocation() const;
	FVector2D Forward() const { return FVector2D(FMath::Cos(Face), FMath::Sin(Face)); }

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USkeletalMeshComponent> Body;

	/** The sculpted fighter model, when the look uses one. Body is hidden and keeps animating; each frame the
	 *  model's bones take the same rotations as Body's bones of the same name (SyncModel). */
	UPROPERTY()
	TObjectPtr<class UPoseableMeshComponent> Model;

	UPROPERTY()
	TArray<TObjectPtr<UProceduralMeshComponent>> Gear;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> GloveL;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> GloveR;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> SkinMID;

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> GearMIDs;

	// ---- fight state ----
	bool bPlayer = false;
	FVector2D P = FVector2D::ZeroVector;     // position on the ring floor, cm
	FVector2D Knock = FVector2D::ZeroVector; // knockback velocity, cm/s
	FVector2D Vel = FVector2D::ZeroVector;   // last frame's velocity, cm/s
	float Face = 0.f;                        // facing angle, radians
	float Hp = 100.f, Lag = 100.f, St = 100.f;
	float MT = 0.f, Stun = 0.f, HitT = 0.f, KOT = 0.f, Spd = 0.f;
	float LastHit = -9.f, LastPunch = -9.f, BufT = 0.f, Dmg = 0.f, HitSide = 1.f;
	EMove Mv = EMove::None;
	EAct Buf = EAct::None;
	bool bDone = false, bBlock = false, bKO = false, bWin = false;
	int32 HitKind = 0; // 0 head, 1 body, 2 guard
	int32 Combo = 0, PunchN = 0, Landed = 0, Thrown = 0, Best = 0, KOAnim = 0;
	bool bMenuPose = false;

private:
	FTransform RefCS(FName Bone) const;
	void SyncModel();
	TArray<int32> ModelLead, ModelParent; // per model bone: Body's bone of the same name, and the model's parent bone
	TArray<FTransform> ModelRef;          // the model's reference pose in component space
	TArray<FTransform> LeadRef;           // Body's reference pose in component space
	TArray<FQuat> ModelAlign;             // per model bone: turns it to point the way Body's bone points at rest
	/** Nose, brow ridge, eyes, eyelids, ears and lips on Manny's smooth head. */
	void BuildFace(const FELLook& L, const FELAssets& A);
	FELBodyPose Guard() const;
	FELBodyPose Strike(EMove M, float Progress, const FVector& AimHead, const FVector& AimChest) const;

	FELBodyPose Cur;
	bool bPoseInit = false;
	float Phase = 0.f;
};
