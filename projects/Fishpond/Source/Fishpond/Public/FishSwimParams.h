// Biology constants for the swimming controller (USwimControllerComponent).
//
// Everything is expressed in body lengths (BL) so one set of numbers works for a
// fish of any size. The controller measures the fish's real length from its mesh.
//
// References:
//   Bainbridge 1958, J Exp Biol 35: speed rises linearly with tail-beat frequency,
//     ~0.6-0.8 BL travelled per beat; peak-to-peak tail amplitude ~0.2 BL.
//   Videler 1993, "Fish Swimming": subcarangiform kinematics, body wavelength
//     ~0.9-1.1 BL, amplitude envelope rising roughly quadratically toward the tail.
//   Videler & Hess 1984, J Exp Biol 109: lateral displacement fits a quadratic
//     amplitude envelope with a small head amplitude (~0.02 BL, "head recoil").

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "FishSwimParams.generated.h"

USTRUCT(BlueprintType)
struct FISHPOND_API FFishSwimSettings
{
	GENERATED_BODY()

	// ── Body ────────────────────────────────────────────────────────────────

	// Bone at the front of the body (snout end). Used to find the body axis.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Body")
	FName HeadBone = TEXT("head1");

	// The bending joints, ordered head to tail. One angle is produced per bone.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Body")
	TArray<FName> SpineBones = {
		TEXT("spine"), TEXT("spine1"), TEXT("spine2"),
		TEXT("spine3"), TEXT("spine4"), TEXT("spine5") };

	// 0 = measure the body length from the mesh. Set a value (cm) to override.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Body", meta = (ClampMin = "0", Units = "cm"))
	float BodyLengthOverrideCm = 0.f;

	// ── Tail beat (central pattern generator) ───────────────────────────────

	// Distance travelled per tail beat, in BL. Speed = StrideLengthBL * frequency (Bainbridge 1958).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tail Beat", meta = (ClampMin = "0.1"))
	float StrideLengthBL = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tail Beat", meta = (ClampMin = "0.1", Units = "Hz"))
	float MinTailBeatHz = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tail Beat", meta = (ClampMin = "0.1", Units = "Hz"))
	float MaxTailBeatHz = 8.f;

	// Below this speed (BL/s) the fish stops beating its tail (hovers or glides).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tail Beat", meta = (ClampMin = "0"))
	float MinSwimSpeedBL = 0.15f;

	// Speed (BL/s) at which the tail reaches full amplitude. Below it amplitude is reduced,
	// above it speed comes from frequency alone, as in real fish.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tail Beat", meta = (ClampMin = "0"))
	float FullAmplitudeSpeedBL = 1.0f;

	// Amplitude fraction used at MinSwimSpeedBL (slow, gentle swimming).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tail Beat", meta = (ClampMin = "0", ClampMax = "1"))
	float SlowAmplitudeFraction = 0.4f;

	// ── Body wave shape ─────────────────────────────────────────────────────

	// Lateral swing of the tail tip, in BL (half of peak-to-peak; ~0.1 BL, Bainbridge 1958).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Body Wave", meta = (ClampMin = "0"))
	float TailAmplitudeBL = 0.10f;

	// Lateral swing of the snout, in BL (head recoil; ~0.02 BL, Videler & Hess 1984).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Body Wave", meta = (ClampMin = "0"))
	float HeadAmplitudeBL = 0.02f;

	// How sharply amplitude grows toward the tail: 1 = linear, 2 = quadratic (subcarangiform).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Body Wave", meta = (ClampMin = "0.5"))
	float EnvelopeExponent = 2.f;

	// Length of the travelling body wave, in BL (~1 BL for subcarangiform swimmers).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Body Wave", meta = (ClampMin = "0.2"))
	float BodyWavelengthBL = 1.0f;

	// Body curvature (1/BL) at a full turn, which bends the whole body into the turn.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Body Wave", meta = (ClampMin = "0"))
	float MaxBodyCurvature = 1.5f;

	// ── Movement: thrust and drag ───────────────────────────────────────────
	// The tail pushes with  thrust = K_t * (A*f)^2  and the water resists with
	// drag = K_d * U^2  (both in BL/s^2). They balance at U = StrideLengthBL * A * f,
	// so K_t is derived from GlideDragPerBL and StrideLengthBL; only drag is set here.

	// Water drag coefficient K_d, in 1/BL. Sets how quickly a gliding fish slows:
	// from speed U0 it halves in 1/(K_d*U0) seconds (1.2 -> ~0.8 s from 1 BL/s).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement", meta = (ClampMin = "0.01"))
	float GlideDragPerBL = 1.2f;

	// How much harder the tail beats while the fish is below its desired speed
	// (fish beat faster when accelerating). 0 = no catch-up.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement", meta = (ClampMin = "0"))
	float SpeedFeedbackGain = 0.5f;

	// Thrust peaks twice per tail beat (once per side stroke). Fraction of thrust that pulses.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement", meta = (ClampMin = "0", ClampMax = "1"))
	float SurgeFraction = 0.25f;

	// Hard speed limit, BL/s.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement", meta = (ClampMin = "0.1"))
	float MaxSpeedBL = 6.f;

	// ── Movement: turning ───────────────────────────────────────────────────

	// Tightest turn radius while swimming, in BL. Max turn rate = speed / radius.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turning", meta = (ClampMin = "0.05"))
	float MinTurnRadiusBL = 0.3f;

	// Slow pivot rate available when nearly stopped (pectoral fin turning), deg/s.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turning", meta = (ClampMin = "0", Units = "DegreesPerSecond"))
	float FinTurnRateDeg = 30.f;

	// Absolute cap on turn rate, deg/s.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turning", meta = (ClampMin = "1", Units = "DegreesPerSecond"))
	float MaxYawRateDeg = 180.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turning", meta = (ClampMin = "0.01", Units = "s"))
	float TurnResponseTime = 0.15f;

	// Extra drag at the maximum turn rate (fish lose speed in turns). 0.5 = +50% drag.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turning", meta = (ClampMin = "0"))
	float TurnDragFactor = 0.5f;

	// Roll (bank) into a turn at the maximum turn rate, degrees.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turning", meta = (ClampMin = "0", Units = "Degrees"))
	float MaxRollDeg = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turning", meta = (ClampMin = "0.01", Units = "s"))
	float RollResponseTime = 0.3f;

	// ── Movement: pitch ─────────────────────────────────────────────────────

	// Pitch reached at a full up/down command, degrees.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pitch", meta = (ClampMin = "0", ClampMax = "80", Units = "Degrees"))
	float MaxPitchDeg = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pitch", meta = (ClampMin = "1", Units = "DegreesPerSecond"))
	float MaxPitchRateDeg = 45.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pitch", meta = (ClampMin = "0.01", Units = "s"))
	float PitchResponseTime = 0.5f;

	// ── Pectoral fins ───────────────────────────────────────────────────────
	// Subcarangiform fish like mullet swim with the body and tail; the pectoral fins
	// are for slow manoeuvring, hovering and braking. Spread and paddling when slow,
	// folded flat against the body when cruising fast (Drucker & Lauder 2003, Webb 1975).

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fins")
	FName FinLeftBone = TEXT("finLeft");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fins")
	FName FinRightBone = TEXT("finRight");

	// Speed at which the fins start to fold back, and are fully folded, BL/s.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fins", meta = (ClampMin = "0"))
	float FinFoldStartBL = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fins", meta = (ClampMin = "0"))
	float FinFoldFullBL = 1.5f;

	// How far the fins sweep back toward the tail when folded.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fins", meta = (Units = "Degrees"))
	float FinFoldedSweepDeg = 50.f;

	// How far a fin swings forward and out to brake, or on the inside of a sharp turn.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fins", meta = (Units = "Degrees"))
	float FinFlareDeg = 30.f;

	// Slowing down by more than this (current minus desired speed, BL/s) flares both fins.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fins", meta = (ClampMin = "0"))
	float FinBrakeThresholdBL = 0.3f;

	// Slow paddling (rowing) while hovering or creeping: the two fins alternate.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fins", meta = (ClampMin = "0", Units = "Hz"))
	float FinPaddleHz = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fins", meta = (ClampMin = "0", Units = "Degrees"))
	float FinPaddleSweepDeg = 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fins", meta = (ClampMin = "0", Units = "Degrees"))
	float FinPaddleFlapDeg = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fins", meta = (ClampMin = "0.01", Units = "s"))
	float FinResponseTime = 0.15f;

	// ── Brain mapping (temporary, until the brain sends intent directly) ────

	// Speed at brain thrust = 1, BL/s.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brain Mapping", meta = (ClampMin = "0"))
	float MaxCruiseSpeedBL = 2.f;

	// Brain thrust below this means "coast" (tail still, glide).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brain Mapping", meta = (ClampMin = "0", ClampMax = "1"))
	float CoastThrust = 0.05f;

	// ── Smoothing (seconds to cover ~63% of a change) ───────────────────────

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Smoothing", meta = (ClampMin = "0.01", Units = "s"))
	float FrequencyResponseTime = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Smoothing", meta = (ClampMin = "0.01", Units = "s"))
	float AmplitudeResponseTime = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Smoothing", meta = (ClampMin = "0.01", Units = "s"))
	float CurvatureResponseTime = 0.15f;

	// ── Notes ───────────────────────────────────────────────────────────────

	// Real-world body length this fish represents, for reference only (the scene is
	// built larger than life; all swimming maths is in body lengths). Used later when
	// exporting motion for the mechanical fish.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Notes", meta = (ClampMin = "0", Units = "cm"))
	float RealWorldBodyLengthCm = 45.f;
};

// A per-species set of swimming settings. Create one in the Content Browser
// (Miscellaneous > Data Asset > FishSwimParams) and assign it to the SwimController.
UCLASS(BlueprintType)
class FISHPOND_API UFishSwimParams : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swimming", meta = (ShowOnlyInnerProperties))
	FFishSwimSettings Settings;
};
