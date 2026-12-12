#include "AnimNode_FishSpine.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "GameFramework/Actor.h"
#include "SwimControllerComponent.h"

FAnimNode_FishSpine::FAnimNode_FishSpine()
{
	HeadBone.BoneName = TEXT("head1");
	for (const TCHAR* Name : { TEXT("spine"), TEXT("spine1"), TEXT("spine2"), TEXT("spine3"), TEXT("spine4"), TEXT("spine5") })
	{
		FBoneReference Bone;
		Bone.BoneName = Name;
		SpineBones.Add(Bone);
	}
	FinLeftBone.BoneName = TEXT("finLeft");
	FinRightBone.BoneName = TEXT("finRight");
}

namespace
{
	// The axis that rotates From toward To for a positive angle, whatever the
	// coordinate handedness (checked with a small test rotation).
	FVector AxisRotatingToward(const FVector& From, const FVector& To)
	{
		FVector Axis = FVector::CrossProduct(From, To).GetSafeNormal();
		if (Axis.IsNearlyZero())
		{
			return FVector::ZeroVector;
		}
		const FVector Probe = FQuat(Axis, 0.1f).RotateVector(From);
		return FVector::DotProduct(Probe - From, To) < 0.f ? -Axis : Axis;
	}
}

void FAnimNode_FishSpine::PreUpdate(const UAnimInstance* InAnimInstance)
{
	// Game thread: find the fish's swimming controller once, then copy its angles.
	if (!Controller.IsValid())
	{
		if (const AActor* Owner = InAnimInstance ? InAnimInstance->GetOwningActor() : nullptr)
		{
			Controller = Owner->FindComponentByClass<USwimControllerComponent>();
		}
	}

	const USwimControllerComponent* SwimController = Controller.Get();
	bHaveControllerData = SwimController && SwimController->IsBodyMeasured() && SwimController->JointYawDeg.Num() > 0;
	if (!bHaveControllerData)
	{
		return;	// e.g. the animation editor preview, which has no controller: pass the pose through
	}

	HeadYawDeg = SwimController->HeadYawDeg;
	JointYawDeg = SwimController->JointYawDeg;

	// The controller's angles are measured from the tail direction toward the fish's
	// right. Find the rotation axis that does the same in component space, whichever
	// way the mesh happens to face.
	const FVector TailDir = -SwimController->GetBodyForwardCS();
	const FVector Right = SwimController->GetBodyRightCS();
	FVector Axis = FVector::CrossProduct(TailDir, Right).GetSafeNormal();
	if (FVector::DotProduct(FQuat(Axis, 0.1f).RotateVector(TailDir), Right) < 0.f)
	{
		Axis = -Axis;
	}
	BendAxisCS = Axis;

	// Fins: sweep swings the tip toward the tail; flap lifts it toward the back.
	const FVector Forward = SwimController->GetBodyForwardCS();
	const FVector Up = FVector::CrossProduct(Forward, Right).GetSafeNormal();
	const FVector UpChecked = FVector::DotProduct(Up, FVector::UpVector) < 0.f ? -Up : Up;
	FinSweepDeg[0] = SwimController->FinSweepLeftDeg;
	FinSweepDeg[1] = SwimController->FinSweepRightDeg;
	FinFlapDeg[0] = SwimController->FinFlapLeftDeg;
	FinFlapDeg[1] = SwimController->FinFlapRightDeg;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FVector Dir = SwimController->GetFinDirCS(Side);
		FinSweepAxisCS[Side] = AxisRotatingToward(Dir, TailDir);
		FinFlapAxisCS[Side] = AxisRotatingToward(Dir, UpChecked);
		bFinValid[Side] = SwimController->HasFin(Side)
			&& !FinSweepAxisCS[Side].IsNearlyZero() && !FinFlapAxisCS[Side].IsNearlyZero();
	}
}

void FAnimNode_FishSpine::InitializeBoneReferences(const FBoneContainer& RequiredBones)
{
	HeadBone.Initialize(RequiredBones);
	FinLeftBone.Initialize(RequiredBones);
	FinRightBone.Initialize(RequiredBones);
	for (FBoneReference& Bone : SpineBones)
	{
		Bone.Initialize(RequiredBones);
	}
}

bool FAnimNode_FishSpine::IsValidToEvaluate(const USkeleton* Skeleton, const FBoneContainer& RequiredBones)
{
	return bHaveControllerData && SpineBones.Num() > 0 && SpineBones[0].IsValidToEvaluate(RequiredBones);
}

void FAnimNode_FishSpine::EvaluateSkeletalControl_AnyThread(FComponentSpacePoseContext& Output,
	TArray<FBoneTransform>& OutBoneTransforms)
{
	const FBoneContainer& Bones = Output.Pose.GetPose().GetBoneContainer();

	auto BendRotation = [this](float Degrees)
	{
		return FQuat(BendAxisCS, FMath::DegreesToRadians(Degrees * AngleScale));
	};

	// A bone's transform before bending: from the reference pose (placed under its
	// parent's current transform), or from the incoming animation.
	auto UnbentTransform = [&](FCompactPoseBoneIndex Index, const FTransform* ParentOverride)
	{
		if (!bReplaceIncomingPose)
		{
			return Output.Pose.GetComponentSpaceTransform(Index);
		}
		const FCompactPoseBoneIndex Parent = Bones.GetParentBoneIndex(Index);
		const FTransform ParentCS = ParentOverride ? *ParentOverride
			: (Parent.IsValid() ? Output.Pose.GetComponentSpaceTransform(Parent) : FTransform::Identity);
		return Bones.GetRefPoseTransform(Index) * ParentCS;
	};

	// ── Head: rotate in place about its joint ───────────────────────────────
	if (HeadBone.IsValidToEvaluate(Bones))
	{
		const FCompactPoseBoneIndex Index = HeadBone.GetCompactPoseIndex(Bones);
		FTransform Head = UnbentTransform(Index, nullptr);
		Head.SetRotation(BendRotation(HeadYawDeg) * Head.GetRotation());
		OutBoneTransforms.Add(FBoneTransform(Index, Head));
	}

	// ── Spine: forward kinematics, head to tail ─────────────────────────────
	// Each joint's angle is relative to its parent segment, so the absolute angle of
	// segment k is the sum of the angles up to k. A joint's new position is the previous
	// joint's new position plus the previous segment, rotated by that segment's angle.
	const int32 NumJoints = FMath::Min(SpineBones.Num(), JointYawDeg.Num());
	float AbsoluteAngle = 0.f;
	FQuat SegmentRotation = FQuat::Identity;
	FTransform PrevUnbent;
	FCompactPoseBoneIndex PrevIndex(INDEX_NONE);
	FVector PrevNewLocation = FVector::ZeroVector;

	for (int32 k = 0; k < NumJoints; ++k)
	{
		if (!SpineBones[k].IsValidToEvaluate(Bones))
		{
			break;
		}
		const FCompactPoseBoneIndex Index = SpineBones[k].GetCompactPoseIndex(Bones);

		// Chain the unbent transforms when this bone hangs directly off the previous one.
		const bool bChildOfPrevious = PrevIndex.IsValid() && Bones.GetParentBoneIndex(Index) == PrevIndex;
		const FTransform Unbent = UnbentTransform(Index, bChildOfPrevious ? &PrevUnbent : nullptr);

		const FVector NewLocation = (k == 0)
			? Unbent.GetLocation()
			: PrevNewLocation + SegmentRotation.RotateVector(Unbent.GetLocation() - PrevUnbent.GetLocation());

		AbsoluteAngle += JointYawDeg[k];
		SegmentRotation = BendRotation(AbsoluteAngle);

		FTransform Bent = Unbent;
		Bent.SetLocation(NewLocation);
		Bent.SetRotation(SegmentRotation * Unbent.GetRotation());
		OutBoneTransforms.Add(FBoneTransform(Index, Bent));

		PrevUnbent = Unbent;
		PrevIndex = Index;
		PrevNewLocation = NewLocation;
	}

	// ── Pectoral fins: rotate in place about their joints ───────────────────
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FBoneReference& Fin = Side == 0 ? FinLeftBone : FinRightBone;
		if (!bFinValid[Side] || !Fin.IsValidToEvaluate(Bones))
		{
			continue;
		}
		const FCompactPoseBoneIndex Index = Fin.GetCompactPoseIndex(Bones);
		FTransform FinXform = UnbentTransform(Index, nullptr);
		const FQuat Sweep(FinSweepAxisCS[Side], FMath::DegreesToRadians(FinSweepDeg[Side] * AngleScale));
		const FQuat Flap(FinFlapAxisCS[Side], FMath::DegreesToRadians(FinFlapDeg[Side] * AngleScale));
		FinXform.SetRotation(Flap * Sweep * FinXform.GetRotation());
		OutBoneTransforms.Add(FBoneTransform(Index, FinXform));
	}

	// The pose code requires transforms in bone order.
	OutBoneTransforms.Sort([](const FBoneTransform& A, const FBoneTransform& B) { return A.BoneIndex < B.BoneIndex; });
}
