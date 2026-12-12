// Swimming controller: turns the brain's intent (how fast, which way) into a tail
// beat, the way a real fish's spinal central pattern generator (CPG) does.
//
//   intent (speed BL/s, turn, mode)
//     -> tail-beat frequency f = speed / stride length    (Bainbridge 1958)
//     -> phase  phi += 2*pi*f*dt                         (the CPG "clock")
//     -> body midline  h(s) = A*env(s)*sin(phi - 2*pi*s/lambda) + kappa*s^2/2
//     -> one yaw angle per spine joint
//
// s is position along the body: 0 at the snout, 1 at the tail tip. h(s) is the
// sideways offset of the body at s, in body lengths (+ = fish's right).
//
// It also moves the fish (bDriveMovement): thrust from the tail beat against water
// drag sets the speed, and turning is limited by a minimum turn radius. Posing the
// skeleton from the joint angles comes next (step 3).

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FishSwimParams.h"
#include "SwimControllerComponent.generated.h"

class UCharacterMovementComponent;
class USkeletalMeshComponent;

UENUM(BlueprintType)
enum class EFishGaitMode : uint8
{
	Swim	UMETA(ToolTip = "Beat the tail to reach the desired speed"),
	Coast	UMETA(ToolTip = "Tail still, body straightens, fish glides"),
	Hover	UMETA(ToolTip = "Station-keeping; tail still (pectoral fins come later)"),
};

UCLASS(ClassGroup = (Fish), meta = (BlueprintSpawnableComponent))
class FISHPOND_API USwimControllerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USwimControllerComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

	// ── Settings ────────────────────────────────────────────────────────────

	// Species settings. Leave empty to use the built-in mullet defaults.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swim")
	TObjectPtr<UFishSwimParams> Params;

	// ── Intent (what the brain wants) ───────────────────────────────────────

	UFUNCTION(BlueprintCallable, Category = "Swim")
	void SetIntent(float SpeedBL, float Turn, float InPitchDeg, EFishGaitMode Mode);

	// Temporary bridge for the current brain output (until it sends intent directly):
	//   Thrust 0..1  -> speed up to MaxCruiseSpeedBL; below CoastThrust the fish coasts
	//   Yaw   -1..1  -> turn (+ = right)
	//   Pitch -1..1  -> pitch, + = dive (nose down), up to MaxPitchDeg
	UFUNCTION(BlueprintCallable, Category = "Swim")
	void SetIntentFromBrain(float Thrust, float Yaw, float Pitch);

	// Act on a raw reply from the fish brain, in either message version: version 2
	// carries intent directly (speed, turn, pitch, gait mode); version 1 carries
	// thrust/yaw/pitch and goes through SetIntentFromBrain. False if not a brain reply.
	UFUNCTION(BlueprintCallable, Category = "Swim")
	bool ApplyBrainReply(const TArray<uint8>& Bytes);

	// Desired forward speed in body lengths per second.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swim|Intent", meta = (ClampMin = "0"))
	float DesiredSpeedBL = 0.f;

	// Desired turn, -1 (hard left) to +1 (hard right). Bends the body into the turn.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swim|Intent", meta = (ClampMin = "-1", ClampMax = "1"))
	float DesiredTurn = 0.f;

	// Desired pitch in degrees, Unreal convention (+ = nose up).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swim|Intent")
	float DesiredPitchDeg = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swim|Intent")
	EFishGaitMode GaitMode = EFishGaitMode::Swim;

	// When true, this component moves and rotates the fish (speed from tail beats,
	// rate-limited turning). When false it only follows whatever else moves the fish.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swim")
	bool bDriveMovement = true;

	// Only when not driving movement: derive the intent from how the fish is moving
	// (its velocity and turn rate), so the body wave still matches.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swim|Intent")
	bool bUseVelocityAsIntent = true;

	// ── Outputs (read-only) ─────────────────────────────────────────────────

	// Measured (or overridden) body length.
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Swim|State", meta = (Units = "cm"))
	float BodyLengthCm = 0.f;

	// The fish's actual speed, in body lengths per second.
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Swim|State")
	float CurrentSpeedBL = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Swim|State", meta = (Units = "Hz"))
	float TailBeatHz = 0.f;

	// 0..1 fraction of the full body-wave amplitude. 0 while coasting or hovering.
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Swim|State")
	float Amplitude = 0.f;

	// CPG phase in radians, 0..2*pi. One full cycle is one tail beat.
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Swim|State")
	float Phase = 0.f;

	// Current turn rate, deg/s (+ = right).
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Swim|State")
	float YawRateDeg = 0.f;

	// Current pitch and roll applied to the fish, degrees.
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Swim|State")
	float PitchDeg = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Swim|State")
	float RollDeg = 0.f;

	// Body curvature in 1/BL (+ = bending to the right).
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Swim|State")
	float Curvature = 0.f;

	// Head yaw relative to the swim direction, in degrees (head recoil + turn).
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Swim|State")
	float HeadYawDeg = 0.f;

	// One yaw per entry in SpineBones, relative to the bone's parent in the skeleton, in
	// degrees. This is what a skeleton bone (or a robot joint servo) should rotate by.
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Swim|State")
	TArray<float> JointYawDeg;

	// Each spine joint's position along the body (0 = snout, 1 = tail tip).
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Swim|State")
	TArray<float> JointS;

	// Pectoral fin angles in degrees. Sweep: + = folded back toward the tail,
	// - = flared forward. Flap: + = fin tip up.
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Swim|State")
	float FinSweepLeftDeg = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Swim|State")
	float FinSweepRightDeg = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Swim|State")
	float FinFlapLeftDeg = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Swim|State")
	float FinFlapRightDeg = 0.f;

	UFUNCTION(BlueprintPure, Category = "Swim")
	const TArray<FName>& GetSpineBones() const { return GetSettings().SpineBones; }

	// Fin bone names and their base-to-tip direction in the mesh component's reference
	// pose (Side 0 = left, 1 = right). HasFin is false if the bone wasn't found.
	FName GetFinBone(int32 Side) const { return Side == 0 ? GetSettings().FinLeftBone : GetSettings().FinRightBone; }
	FVector GetFinDirCS(int32 Side) const { return FinDirCS[Side & 1]; }
	bool HasFin(int32 Side) const { return bHasFin[Side & 1]; }

	// The body frame in the skeletal mesh component's space, as measured from the
	// reference pose: forward points tail -> snout, right is the fish's right.
	FVector GetBodyForwardCS() const { return BodyForwardCS; }
	FVector GetBodyRightCS() const { return BodyRightCS; }
	bool IsBodyMeasured() const { return bBodyMeasured; }

	// Sideways offset of the body midline at s (0 = snout, 1 = tail), in body lengths.
	UFUNCTION(BlueprintPure, Category = "Swim")
	float GetLateralOffsetBL(float S) const;

	// ── Debug ───────────────────────────────────────────────────────────────

	// Draw this fish's body wave and readout. To show all fish, use the console
	// command  fish.SwimDebug 1  (lines) or  fish.SwimDebug 2  (lines + text).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swim|Debug")
	bool bDrawDebug = false;

private:
	const FFishSwimSettings& GetSettings() const;

	// Reads the mesh's reference pose to find the body axis, length and joint positions.
	bool MeasureBody();
	void UpdateIntentFromMovement(float DeltaTime);
	void UpdateCPG(float DeltaTime);
	void UpdateMovement(float DeltaTime);
	void ConfigureCharacterMovement();
	void UpdateJointAngles();
	void UpdateFins(float DeltaTime);
	void DrawDebug() const;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Mesh;

	UPROPERTY(Transient)
	TObjectPtr<UCharacterMovementComponent> CharacterMovement;

	// Yaw kept here rather than read back each frame, so turning is never quantised.
	float YawDeg = 0.f;

	bool bBodyMeasured = false;

	// True when the first spine bone is a child of the head bone in the skeleton. When it
	// hangs off Root instead (as on SKM_Mullet), its angle is measured from the swim axis.
	bool bFirstSpineFollowsHead = false;

	// Body frame in the mesh component's space.
	FVector BodyForwardCS = FVector::ForwardVector;	// tail -> snout
	FVector BodyRightCS = FVector::RightVector;
	FVector SnoutCS = FVector::ZeroVector;			// front of the body on the axis
	float BodyLengthCS = 1.f;						// length in component units

	float LastYawDeg = 0.f;
	bool bHaveLastYaw = false;

	// Pectoral fins: reference-pose direction (base -> tip), and eased state.
	FVector FinDirCS[2] = { FVector::LeftVector, FVector::RightVector };
	bool bHasFin[2] = { false, false };
	float FinPhase = 0.f;
	float FinPaddleWeight = 0.f;
	float FinBaseSweepDeg[2] = { 0.f, 0.f };
};
