// "Fish Spine" animation node: poses the fish's head and spine from the angles the
// SwimController computes each frame, so the visible body is exactly the body wave
// that drives the fish's movement.
//
// Each spine segment is rotated about the fish's bend axis (its up axis) by the
// controller's joint angle, chained head to tail like forward kinematics: rotating a
// joint swings every segment behind it. The same angles are what a segmented robot
// fish's servos would be driven to.

#pragma once

#include "CoreMinimal.h"
#include "BoneContainer.h"
#include "BonePose.h"
#include "BoneControllers/AnimNode_SkeletalControlBase.h"
#include "AnimNode_FishSpine.generated.h"

class USwimControllerComponent;

USTRUCT(BlueprintInternalUseOnly)
struct FISHPOND_API FAnimNode_FishSpine : public FAnimNode_SkeletalControlBase
{
	GENERATED_BODY()

	// Rotated by the controller's head yaw (head recoil and turn).
	UPROPERTY(EditAnywhere, Category = "Bones")
	FBoneReference HeadBone;

	// The bending joints, head to tail. Must match the order of the SwimController's
	// SpineBones setting (the defaults match SKM_Mullet).
	UPROPERTY(EditAnywhere, Category = "Bones")
	TArray<FBoneReference> SpineBones;

	// Pectoral fins, rotated by the controller's fin sweep and flap angles.
	UPROPERTY(EditAnywhere, Category = "Bones")
	FBoneReference FinLeftBone;

	UPROPERTY(EditAnywhere, Category = "Bones")
	FBoneReference FinRightBone;

	// Build the head and spine from the reference pose, ignoring any incoming animation
	// on those bones (the old swim clips). Turn off to add the wave on top instead.
	UPROPERTY(EditAnywhere, Category = "Settings")
	bool bReplaceIncomingPose = true;

	// Scales every angle (1 = as computed). Useful for comparing or exaggerating.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Settings", meta = (PinHiddenByDefault, ClampMin = "0"))
	float AngleScale = 1.f;

	FAnimNode_FishSpine();

	// FAnimNode_Base
	virtual bool HasPreUpdate() const override { return true; }
	virtual void PreUpdate(const UAnimInstance* InAnimInstance) override;

	// FAnimNode_SkeletalControlBase
	virtual void EvaluateSkeletalControl_AnyThread(FComponentSpacePoseContext& Output,
		TArray<FBoneTransform>& OutBoneTransforms) override;
	virtual bool IsValidToEvaluate(const USkeleton* Skeleton, const FBoneContainer& RequiredBones) override;

private:
	// FAnimNode_SkeletalControlBase
	virtual void InitializeBoneReferences(const FBoneContainer& RequiredBones) override;

	// Copied from the controller on the game thread in PreUpdate, read during evaluation.
	TWeakObjectPtr<USwimControllerComponent> Controller;
	float HeadYawDeg = 0.f;
	TArray<float> JointYawDeg;
	FVector BendAxisCS = FVector::UpVector;	// positive rotation swings the tail to the fish's right
	bool bHaveControllerData = false;

	// Fins (0 = left, 1 = right): angles and rotation axes in component space.
	float FinSweepDeg[2] = { 0.f, 0.f };
	float FinFlapDeg[2] = { 0.f, 0.f };
	FVector FinSweepAxisCS[2];
	FVector FinFlapAxisCS[2];
	bool bFinValid[2] = { false, false };
};
