#include "SwimControllerComponent.h"
#include "FishBrainUtils.h"

#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogFishSwim, Log, All);

static TAutoConsoleVariable<int32> CVarFishSwimDebug(
	TEXT("fish.SwimDebug"),
	0,
	TEXT("Swimming controller debug drawing for every fish.\n")
	TEXT(" 0 = off (only fish with bDrawDebug)\n")
	TEXT(" 1 = draw the body wave\n")
	TEXT(" 2 = body wave + readout text"),
	ECVF_Cheat);

namespace
{
	// Exponential ease toward a target: covers ~63% of the gap every TimeConstant seconds,
	// independent of frame rate.
	float EaseTo(float Current, float Target, float TimeConstant, float DeltaTime)
	{
		const float Alpha = 1.f - FMath::Exp(-DeltaTime / FMath::Max(TimeConstant, KINDA_SMALL_NUMBER));
		return Current + (Target - Current) * Alpha;
	}
}

USwimControllerComponent::USwimControllerComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

const FFishSwimSettings& USwimControllerComponent::GetSettings() const
{
	static const FFishSwimSettings Defaults;
	return Params ? Params->Settings : Defaults;
}

void USwimControllerComponent::BeginPlay()
{
	Super::BeginPlay();

	bBodyMeasured = MeasureBody();

	// Start each fish at a random point in its tail-beat cycle so the school is not in lockstep.
	Phase = FMath::FRandRange(0.f, UE_TWO_PI);
	TailBeatHz = GetSettings().MinTailBeatHz;

	const FRotator StartRotation = GetOwner()->GetActorRotation();
	YawDeg = StartRotation.Yaw;
	PitchDeg = StartRotation.Pitch;
	DesiredPitchDeg = StartRotation.Pitch;

	CharacterMovement = GetOwner()->FindComponentByClass<UCharacterMovementComponent>();
	if (bDriveMovement)
	{
		ConfigureCharacterMovement();
	}
}

void USwimControllerComponent::ConfigureCharacterMovement()
{
	if (!CharacterMovement)
	{
		UE_LOG(LogFishSwim, Warning, TEXT("%s: no CharacterMovementComponent; bDriveMovement needs one for collisions"),
			*GetNameSafe(GetOwner()));
		bDriveMovement = false;
		return;
	}

	// CharacterMovement still handles collisions and sliding along walls, but the
	// speed is ours: no braking or friction of its own, and a speed cap above ours.
	CharacterMovement->SetMovementMode(MOVE_Flying);
	CharacterMovement->BrakingDecelerationFlying = 0.f;
	CharacterMovement->BrakingFrictionFactor = 0.f;
	CharacterMovement->bOrientRotationToMovement = false;
	CharacterMovement->bUseControllerDesiredRotation = false;
	CharacterMovement->MaxFlySpeed = FMath::Max(CharacterMovement->MaxFlySpeed,
		GetSettings().MaxSpeedBL * BodyLengthCm * 1.5f);

	// Run this component before CharacterMovement each frame, so it moves the fish
	// with the velocity set this frame.
	CharacterMovement->AddTickPrerequisiteComponent(this);
}

void USwimControllerComponent::SetIntent(float SpeedBL, float Turn, float InPitchDeg, EFishGaitMode Mode)
{
	DesiredSpeedBL = FMath::Max(0.f, SpeedBL);
	DesiredTurn = FMath::Clamp(Turn, -1.f, 1.f);
	DesiredPitchDeg = InPitchDeg;
	GaitMode = Mode;
	bUseVelocityAsIntent = false;
}

void USwimControllerComponent::SetIntentFromBrain(float Thrust, float Yaw, float Pitch)
{
	const FFishSwimSettings& S = GetSettings();
	const float ClampedThrust = FMath::Clamp(Thrust, 0.f, 1.f);
	const EFishGaitMode Mode = ClampedThrust < S.CoastThrust ? EFishGaitMode::Coast : EFishGaitMode::Swim;

	// The brain's pitch is + = dive (nose down); Unreal's pitch is + = nose up.
	SetIntent(ClampedThrust * S.MaxCruiseSpeedBL, Yaw, -FMath::Clamp(Pitch, -1.f, 1.f) * S.MaxPitchDeg, Mode);
}

bool USwimControllerComponent::ApplyBrainReply(const TArray<uint8>& Bytes)
{
	FFishBrainReply Reply;
	if (!UFishBrainUtils::ParseBrainReply(Bytes, Reply))
	{
		return false;
	}
	if (Reply.bIsIntent)
	{
		const EFishGaitMode Mode = Reply.GaitMode == 1 ? EFishGaitMode::Coast
			: Reply.GaitMode == 2 ? EFishGaitMode::Hover : EFishGaitMode::Swim;
		SetIntent(Reply.SpeedBL, Reply.Turn, Reply.PitchDeg, Mode);
	}
	else
	{
		SetIntentFromBrain(Reply.Thrust, Reply.Yaw, Reply.Pitch);
	}
	return true;
}

bool USwimControllerComponent::MeasureBody()
{
	const FFishSwimSettings& S = GetSettings();

	Mesh = GetOwner() ? GetOwner()->FindComponentByClass<USkeletalMeshComponent>() : nullptr;
	USkeletalMesh* SkelMesh = Mesh ? Mesh->GetSkeletalMeshAsset() : nullptr;
	if (!SkelMesh)
	{
		UE_LOG(LogFishSwim, Warning, TEXT("%s: no skeletal mesh found, swimming controller disabled"),
			*GetNameSafe(GetOwner()));
		return false;
	}

	const FReferenceSkeleton& RefSkeleton = SkelMesh->GetRefSkeleton();
	auto RefPoseLocation = [&RefSkeleton](FName Bone, FVector& Out)
	{
		const int32 Index = RefSkeleton.FindBoneIndex(Bone);
		if (Index == INDEX_NONE)
		{
			return false;
		}
		Out = FAnimationRuntime::GetComponentSpaceTransformRefPose(RefSkeleton, Index).GetLocation();
		return true;
	};

	// Body axis: from the last spine bone (tail end) to the head bone (snout end).
	FVector HeadPos, TailPos;
	if (S.SpineBones.Num() == 0 || !RefPoseLocation(S.HeadBone, HeadPos) || !RefPoseLocation(S.SpineBones.Last(), TailPos))
	{
		UE_LOG(LogFishSwim, Warning, TEXT("%s: head bone '%s' or spine bones not found on %s, swimming controller disabled"),
			*GetNameSafe(GetOwner()), *S.HeadBone.ToString(), *GetNameSafe(SkelMesh));
		return false;
	}
	BodyForwardCS = (HeadPos - TailPos).GetSafeNormal();
	BodyRightCS = FVector::CrossProduct(FVector::UpVector, BodyForwardCS).GetSafeNormal();

	// Body length: the mesh's extent along that axis (snout to tail tip).
	const FBox Box = SkelMesh->GetImportedBounds().GetBox();
	float MinProj = TNumericLimits<float>::Max();
	float MaxProj = TNumericLimits<float>::Lowest();
	for (int32 Corner = 0; Corner < 8; ++Corner)
	{
		const FVector P(
			(Corner & 1) ? Box.Max.X : Box.Min.X,
			(Corner & 2) ? Box.Max.Y : Box.Min.Y,
			(Corner & 4) ? Box.Max.Z : Box.Min.Z);
		const float Proj = FVector::DotProduct(P, BodyForwardCS);
		MinProj = FMath::Min(MinProj, Proj);
		MaxProj = FMath::Max(MaxProj, Proj);
	}
	BodyLengthCS = FMath::Max(MaxProj - MinProj, 1.f);
	SnoutCS = HeadPos + BodyForwardCS * (MaxProj - FVector::DotProduct(HeadPos, BodyForwardCS));

	const float AxisScale = (BodyForwardCS * Mesh->GetComponentScale()).Size();
	BodyLengthCm = S.BodyLengthOverrideCm > 0.f ? S.BodyLengthOverrideCm : BodyLengthCS * AxisScale;

	// Where each spine joint sits along the body, 0 (snout) to 1 (tail tip).
	JointS.SetNum(S.SpineBones.Num());
	for (int32 i = 0; i < S.SpineBones.Num(); ++i)
	{
		FVector P;
		if (RefPoseLocation(S.SpineBones[i], P))
		{
			JointS[i] = FMath::Clamp((MaxProj - FVector::DotProduct(P, BodyForwardCS)) / BodyLengthCS, 0.f, 1.f);
		}
		else
		{
			UE_LOG(LogFishSwim, Warning, TEXT("Spine bone '%s' not found; spacing it evenly"), *S.SpineBones[i].ToString());
			JointS[i] = float(i + 1) / float(S.SpineBones.Num() + 1);
		}
	}
	JointYawDeg.Init(0.f, S.SpineBones.Num());

	// Pectoral fins: direction from the fin's joint to its tip (its first child bone),
	// or straight out from the body axis if the fin has no child.
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FName FinName = Side == 0 ? S.FinLeftBone : S.FinRightBone;
		const int32 FinIndex = RefSkeleton.FindBoneIndex(FinName);
		bHasFin[Side] = FinIndex != INDEX_NONE;
		if (!bHasFin[Side])
		{
			continue;
		}
		const FVector Base = FAnimationRuntime::GetComponentSpaceTransformRefPose(RefSkeleton, FinIndex).GetLocation();
		FVector Dir = FVector::ZeroVector;
		for (int32 i = FinIndex + 1; i < RefSkeleton.GetNum(); ++i)
		{
			if (RefSkeleton.GetParentIndex(i) == FinIndex)
			{
				Dir = FAnimationRuntime::GetComponentSpaceTransformRefPose(RefSkeleton, i).GetLocation() - Base;
				break;
			}
		}
		if (Dir.IsNearlyZero())
		{
			const FVector FromAxis = Base - SnoutCS;
			Dir = FromAxis - BodyForwardCS * FVector::DotProduct(FromAxis, BodyForwardCS);
		}
		FinDirCS[Side] = Dir.GetSafeNormal();
	}

	// Is the spine chain parented to the head, or to Root alongside it?
	{
		const int32 FirstSpine = RefSkeleton.FindBoneIndex(S.SpineBones[0]);
		const int32 HeadIndex = RefSkeleton.FindBoneIndex(S.HeadBone);
		bFirstSpineFollowsHead = FirstSpine != INDEX_NONE && HeadIndex != INDEX_NONE
			&& RefSkeleton.BoneIsChildOf(FirstSpine, HeadIndex);
	}

	// Report the measurement once per play session (all fish share the mesh).
	static uint64 LoggedForFrame = 0;
	if (LoggedForFrame == 0 || GFrameCounter - LoggedForFrame > 1)
	{
		LoggedForFrame = GFrameCounter;

		FString Joints;
		for (int32 i = 0; i < JointS.Num(); ++i)
		{
			Joints += FString::Printf(TEXT(" %s=%.2f"), *S.SpineBones[i].ToString(), JointS[i]);
		}
		FString Hierarchy;
		for (int32 i = 0; i < RefSkeleton.GetNum(); ++i)
		{
			const int32 Parent = RefSkeleton.GetParentIndex(i);
			Hierarchy += FString::Printf(TEXT(" %s<-%s"), *RefSkeleton.GetBoneName(i).ToString(),
				Parent == INDEX_NONE ? TEXT("none") : *RefSkeleton.GetBoneName(Parent).ToString());
		}
		UE_LOG(LogFishSwim, Log, TEXT("Body measured on %s: length %.1f cm (%.1f mesh units x scale %.3f), axis %s"),
			*GetNameSafe(SkelMesh), BodyLengthCm, BodyLengthCS, AxisScale, *BodyForwardCS.ToCompactString());
		UE_LOG(LogFishSwim, Log, TEXT("  joint positions along body (0=snout, 1=tail):%s"), *Joints);
		UE_LOG(LogFishSwim, Log, TEXT("  bone hierarchy (bone<-parent):%s"), *Hierarchy);
	}
	return true;
}

void USwimControllerComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bBodyMeasured || DeltaTime <= 0.f)
	{
		return;
	}

	if (bDriveMovement && CharacterMovement)
	{
		// Forward speed after last frame's collisions (a fish pushing into a wall slows down).
		const FVector Forward = GetOwner()->GetActorForwardVector();
		CurrentSpeedBL = FMath::Max(0.f, FVector::DotProduct(CharacterMovement->Velocity, Forward)) / BodyLengthCm;

		UpdateCPG(DeltaTime);
		UpdateMovement(DeltaTime);
	}
	else
	{
		UpdateIntentFromMovement(DeltaTime);
		UpdateCPG(DeltaTime);
	}
	UpdateJointAngles();
	UpdateFins(DeltaTime);
	DrawDebug();
}

void USwimControllerComponent::UpdateFins(float DeltaTime)
{
	const FFishSwimSettings& S = GetSettings();

	// 0 = spread (slow), 1 = folded flat (fast).
	const float Fold = FMath::SmoothStep(S.FinFoldStartBL, FMath::Max(S.FinFoldFullBL, S.FinFoldStartBL + 0.01f), CurrentSpeedBL);

	// Paddling fades out as the fins fold away.
	FinPaddleWeight = EaseTo(FinPaddleWeight, 1.f - Fold, S.FinResponseTime * 3.f, DeltaTime);
	FinPhase = FMath::Fmod(FinPhase + 2.f * PI * S.FinPaddleHz * DeltaTime, 2.f * PI);

	// Braking: both fins flare. Sharp turn: the fin on the inside of the turn flares.
	const float Brake = FMath::Clamp((CurrentSpeedBL - DesiredSpeedBL - S.FinBrakeThresholdBL) / 0.5f, 0.f, 1.f);
	const float TurnFlare[2] = {
		FMath::Clamp((-DesiredTurn - 0.3f) / 0.7f, 0.f, 1.f),	// left fin, turning left
		FMath::Clamp((DesiredTurn - 0.3f) / 0.7f, 0.f, 1.f),	// right fin, turning right
	};

	float Sweep[2], Flap[2];
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float Flare = FMath::Max(Brake, TurnFlare[Side]);
		const float Target = Fold * S.FinFoldedSweepDeg - Flare * S.FinFlareDeg;
		FinBaseSweepDeg[Side] = EaseTo(FinBaseSweepDeg[Side], Target, S.FinResponseTime, DeltaTime);

		// Rowing stroke: sweep and flap a quarter-cycle apart trace a loop; the two
		// fins are half a cycle apart, alternating like oars.
		const float Stroke = FinPhase + (Side == 0 ? 0.f : PI);
		Sweep[Side] = FinBaseSweepDeg[Side] + FinPaddleWeight * S.FinPaddleSweepDeg * FMath::Sin(Stroke);
		Flap[Side] = FinPaddleWeight * S.FinPaddleFlapDeg * FMath::Cos(Stroke);
	}
	FinSweepLeftDeg = Sweep[0];
	FinSweepRightDeg = Sweep[1];
	FinFlapLeftDeg = Flap[0];
	FinFlapRightDeg = Flap[1];
}

void USwimControllerComponent::UpdateIntentFromMovement(float DeltaTime)
{
	const AActor* Owner = GetOwner();
	CurrentSpeedBL = BodyLengthCm > 0.f ? Owner->GetVelocity().Size() / BodyLengthCm : 0.f;

	const float Yaw = Owner->GetActorRotation().Yaw;
	const float YawRateDegPerSec = bHaveLastYaw ? FMath::FindDeltaAngleDegrees(LastYawDeg, Yaw) / DeltaTime : 0.f;
	LastYawDeg = Yaw;
	bHaveLastYaw = true;

	if (bUseVelocityAsIntent)
	{
		DesiredSpeedBL = CurrentSpeedBL;
		DesiredTurn = FMath::Clamp(YawRateDegPerSec / 90.f, -1.f, 1.f);	// 90 deg/s counts as a full turn
		GaitMode = EFishGaitMode::Swim;
	}
}

void USwimControllerComponent::UpdateCPG(float DeltaTime)
{
	const FFishSwimSettings& S = GetSettings();

	float TargetHz = S.MinTailBeatHz;
	float TargetAmplitude = 0.f;

	if (GaitMode == EFishGaitMode::Swim && DesiredSpeedBL >= S.MinSwimSpeedBL)
	{
		// Slow swimming uses a smaller tail swing; above FullAmplitudeSpeedBL only frequency rises.
		const float Range = S.FullAmplitudeSpeedBL - S.MinSwimSpeedBL;
		const float T = Range > 0.f ? FMath::Clamp((DesiredSpeedBL - S.MinSwimSpeedBL) / Range, 0.f, 1.f) : 1.f;
		TargetAmplitude = FMath::Lerp(S.SlowAmplitudeFraction, 1.f, T);

		// Speed = stride length x amplitude x frequency, so pick the frequency that gives
		// the desired speed. While driving movement, beat faster when below that speed
		// (and slower when above), as fish do when accelerating.
		float SpeedToReach = DesiredSpeedBL;
		if (bDriveMovement)
		{
			SpeedToReach += S.SpeedFeedbackGain * (DesiredSpeedBL - CurrentSpeedBL);
		}
		TargetHz = FMath::Clamp(SpeedToReach / (S.StrideLengthBL * TargetAmplitude), S.MinTailBeatHz, S.MaxTailBeatHz);
	}
	// Coast / hover / too slow: the tail stops (amplitude -> 0). The clock keeps running
	// slowly so that when swimming resumes the wave starts smoothly, not with a jump.

	TailBeatHz = EaseTo(TailBeatHz, TargetHz, S.FrequencyResponseTime, DeltaTime);
	Amplitude = EaseTo(Amplitude, TargetAmplitude, S.AmplitudeResponseTime, DeltaTime);
	// Body bend. When moving the fish, it is the curvature of the path actually swum:
	// turn rate / speed = 1 / turn radius. Near standstill (a pivot turn) the speed
	// floor keeps it finite. Otherwise it follows the turn command.
	float TargetCurvature = DesiredTurn * S.MaxBodyCurvature;
	if (bDriveMovement)
	{
		const float YawRateRad = FMath::DegreesToRadians(YawRateDeg);
		TargetCurvature = YawRateRad / FMath::Max(CurrentSpeedBL, 0.3f);
	}
	TargetCurvature = FMath::Clamp(TargetCurvature, -S.MaxBodyCurvature, S.MaxBodyCurvature);
	Curvature = EaseTo(Curvature, TargetCurvature, S.CurvatureResponseTime, DeltaTime);

	Phase = FMath::Fmod(Phase + UE_TWO_PI * TailBeatHz * DeltaTime, UE_TWO_PI);
}

void USwimControllerComponent::UpdateMovement(float DeltaTime)
{
	const FFishSwimSettings& S = GetSettings();
	AActor* Owner = GetOwner();

	// ── Turning ─────────────────────────────────────────────────────────────
	// A swimming fish can turn no tighter than MinTurnRadiusBL, so its turn rate is
	// limited by speed (rate = speed / radius). Near standstill it can still pivot
	// slowly with its fins.
	const float SpeedLimitedRate = FMath::RadiansToDegrees(CurrentSpeedBL / S.MinTurnRadiusBL);
	const float MaxRate = FMath::Min(FMath::Max(SpeedLimitedRate, S.FinTurnRateDeg), S.MaxYawRateDeg);
	YawRateDeg = EaseTo(YawRateDeg, DesiredTurn * MaxRate, S.TurnResponseTime, DeltaTime);
	YawDeg = FRotator::NormalizeAxis(YawDeg + YawRateDeg * DeltaTime);

	const float TurnFraction = S.MaxYawRateDeg > 0.f ? FMath::Abs(YawRateDeg) / S.MaxYawRateDeg : 0.f;
	RollDeg = EaseTo(RollDeg, FMath::Sign(YawRateDeg) * TurnFraction * S.MaxRollDeg, S.RollResponseTime, DeltaTime);

	// ── Pitch ───────────────────────────────────────────────────────────────
	const float PitchTarget = FMath::Clamp(DesiredPitchDeg, -S.MaxPitchDeg, S.MaxPitchDeg);
	const float EasedPitch = EaseTo(PitchDeg, PitchTarget, S.PitchResponseTime, DeltaTime);
	const float MaxPitchStep = S.MaxPitchRateDeg * DeltaTime;
	PitchDeg += FMath::Clamp(EasedPitch - PitchDeg, -MaxPitchStep, MaxPitchStep);

	Owner->SetActorRotation(FRotator(PitchDeg, YawDeg, RollDeg));

	// ── Speed: tail thrust against water drag ───────────────────────────────
	// thrust = K_t * (A*f)^2, pulsing twice per beat;  drag = K_d * U^2.
	// K_t = K_d * stride^2 makes them balance at U = stride * A * f (Bainbridge).
	const float Kd = S.GlideDragPerBL;
	const float Kt = Kd * FMath::Square(S.StrideLengthBL);
	const float AF = Amplitude * TailBeatHz;
	const float Surge = 1.f + S.SurgeFraction * FMath::Cos(2.f * Phase);
	const float Thrust = Kt * AF * AF * Surge;
	const float Drag = Kd * (1.f + S.TurnDragFactor * TurnFraction) * CurrentSpeedBL * CurrentSpeedBL;

	const float NewSpeedBL = FMath::Clamp(CurrentSpeedBL + (Thrust - Drag) * DeltaTime, 0.f, S.MaxSpeedBL);
	CurrentSpeedBL = NewSpeedBL;

	// CharacterMovement moves the fish along its heading (pitch included) this frame,
	// resolving collisions. Discard any other movement input so only one thing steers.
	if (APawn* Pawn = Cast<APawn>(Owner))
	{
		Pawn->ConsumeMovementInputVector();
	}
	CharacterMovement->Velocity = Owner->GetActorForwardVector() * (NewSpeedBL * BodyLengthCm);
}

float USwimControllerComponent::GetLateralOffsetBL(float S) const
{
	const FFishSwimSettings& Settings = GetSettings();
	S = FMath::Clamp(S, 0.f, 1.f);

	// Amplitude envelope: small at the snout (head recoil), growing toward the tail.
	const float Envelope = Settings.HeadAmplitudeBL
		+ (Settings.TailAmplitudeBL - Settings.HeadAmplitudeBL) * FMath::Pow(S, Settings.EnvelopeExponent);

	// Travelling wave: as Phase increases, each crest moves from head toward tail.
	const float Wave = Amplitude * Envelope * FMath::Sin(Phase - UE_TWO_PI * S / Settings.BodyWavelengthBL);

	// Turn bend: constant curvature, so the body forms an arc into the turn.
	const float Bend = 0.5f * Curvature * S * S;

	return Wave + Bend;
}

void USwimControllerComponent::UpdateJointAngles()
{
	// Sample the midline at the snout, at each joint, and at the tail tip. The angle of
	// each segment comes from its slope; a joint's angle is the change from the segment
	// before it, which is exactly what a bone (or a servo) has to rotate by.
	const int32 NumJoints = JointS.Num();
	TArray<float, TInlineAllocator<16>> Points;
	Points.Add(0.f);
	Points.Append(JointS);
	Points.Add(1.f);

	TArray<float, TInlineAllocator<16>> SegmentAngles;
	for (int32 i = 0; i + 1 < Points.Num(); ++i)
	{
		const float DS = FMath::Max(Points[i + 1] - Points[i], 1e-3f);
		const float DH = GetLateralOffsetBL(Points[i + 1]) - GetLateralOffsetBL(Points[i]);
		SegmentAngles.Add(FMath::RadiansToDegrees(FMath::Atan2(DH, DS)));
	}

	HeadYawDeg = SegmentAngles[0];
	JointYawDeg.SetNum(NumJoints);
	for (int32 k = 0; k < NumJoints; ++k)
	{
		// Spine bone k drives the segment from joint k to the next point, relative to its
		// parent's segment. The first spine bone's parent is either the head or Root (the
		// swim axis, angle 0).
		const float ParentAngle = (k > 0 || bFirstSpineFollowsHead) ? SegmentAngles[k] : 0.f;
		JointYawDeg[k] = SegmentAngles[k + 1] - ParentAngle;
	}
}

void USwimControllerComponent::DrawDebug() const
{
#if ENABLE_DRAW_DEBUG
	const int32 Mode = CVarFishSwimDebug.GetValueOnGameThread();
	const bool bLines = bDrawDebug || Mode >= 1;
	const bool bText = bDrawDebug || Mode >= 2;
	if (!bLines || !Mesh)
	{
		return;
	}

	UWorld* World = GetWorld();
	const FTransform& MeshXform = Mesh->GetComponentTransform();
	const FVector Lift(0.f, 0.f, 0.3f * BodyLengthCm);	// draw above the fish so the mesh doesn't hide it

	auto MidlineWorld = [&](float S)
	{
		const FVector P = SnoutCS
			- BodyForwardCS * (S * BodyLengthCS)
			+ BodyRightCS * (GetLateralOffsetBL(S) * BodyLengthCS);
		return MeshXform.TransformPosition(P) + Lift;
	};

	// Straight reference axis (grey) and the bending midline (cyan).
	DrawDebugLine(World,
		MeshXform.TransformPosition(SnoutCS) + Lift,
		MeshXform.TransformPosition(SnoutCS - BodyForwardCS * BodyLengthCS) + Lift,
		FColor(90, 90, 90), false, -1.f, 0, 0.f);
	constexpr int32 Samples = 24;
	FVector Prev = MidlineWorld(0.f);
	for (int32 i = 1; i <= Samples; ++i)
	{
		const FVector Next = MidlineWorld(float(i) / Samples);
		DrawDebugLine(World, Prev, Next, FColor::Cyan, false, -1.f, 0, 1.5f);
		Prev = Next;
	}
	// Joints (yellow) and snout (green).
	DrawDebugPoint(World, MidlineWorld(0.f), 8.f, FColor::Green, false, -1.f);
	for (float S : JointS)
	{
		DrawDebugPoint(World, MidlineWorld(S), 6.f, FColor::Yellow, false, -1.f);
	}

	if (bText)
	{
		FString Angles;
		for (float A : JointYawDeg)
		{
			Angles += FString::Printf(TEXT(" %+.0f"), A);
		}
		const TCHAR* ModeName = GaitMode == EFishGaitMode::Swim ? TEXT("swim")
			: GaitMode == EFishGaitMode::Coast ? TEXT("coast") : TEXT("hover");
		const FString Text = FString::Printf(
			TEXT("%s  %.2f/%.2f BL/s  f=%.2f Hz  A=%.2f\nturn %+.0f deg/s  k=%+.2f  pitch %+.0f\nhead %+.0f  joints%s\nfins L %+.0f/%+.0f  R %+.0f/%+.0f"),
			ModeName, CurrentSpeedBL, DesiredSpeedBL, TailBeatHz, Amplitude,
			YawRateDeg, Curvature, PitchDeg, HeadYawDeg, *Angles,
			FinSweepLeftDeg, FinFlapLeftDeg, FinSweepRightDeg, FinFlapRightDeg);
		DrawDebugString(World, MidlineWorld(0.f) + FVector(0.f, 0.f, 0.15f * BodyLengthCm), Text,
			nullptr, FColor::White, 0.f, true, 1.f);
	}
#endif
}
