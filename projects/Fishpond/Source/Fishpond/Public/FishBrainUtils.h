// UDP message formats between Fishpond and the fish brain (fish-brain/fish_protocol.py).
//
// Version 2 messages start with an 8-byte header so the senses can grow without
// breaking either side:
//   uint16 magic 0x4246 ('F','B') | uint8 version 2 | uint8 type | uint32 fish_id
//   SENSES (type 1): header + 9 floats                                    44 bytes
//                    optionally + 3 neighbours x 6 floats                 116 bytes
//                    (bearing, elevation, distance, rel heading, speed, present)
//                    optionally + front position in the local group (BL)  120 bytes
//   INTENT (type 2): header + speed_bl, turn, pitch_deg (f32), gait u8, 3 pad  24 bytes
// Version 1 replies (no header, fish_id + thrust, yaw, pitch; 16 bytes) are still
// understood while both sides switch over.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "FishBrainUtils.generated.h"

namespace FishBrainProtocol
{
	constexpr uint16 Magic = 0x4246;
	constexpr uint8 Version = 2;
	constexpr uint8 MsgSenses = 1;
	constexpr uint8 MsgIntent = 2;
	constexpr int32 HeaderSize = 8;
	constexpr int32 SensesSize = HeaderSize + 9 * 4;		// 44
	constexpr int32 IntentSize = HeaderSize + 3 * 4 + 4;	// 24
	constexpr int32 MoveV1Size = 16;
	constexpr int32 MaxNeighbours = 3;
	constexpr int32 NeighbourFloats = 6;
	constexpr int32 SensesWithNeighboursSize = SensesSize + MaxNeighbours * NeighbourFloats * 4;	// 116
}

struct FFishNeighbour;

// A decoded brain reply, either format.
struct FFishBrainReply
{
	int32 FishId = 0;
	bool bIsIntent = false;

	// Version 2 intent.
	float SpeedBL = 0.f;
	float Turn = 0.f;
	float PitchDeg = 0.f;	// + = nose up
	uint8 GaitMode = 0;		// EFishGaitMode order: Swim, Coast, Hover

	// Version 1 movement.
	float Thrust = 0.f;
	float Yaw = 0.f;
	float Pitch = 0.f;		// + = dive
};

UCLASS()
class FISHPOND_API UFishBrainUtils : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// Pack fish ID + 6 obstacle senses + 3 school senses into a version 2 SENSES message.
	//
	// School inputs (send 0, 0, 0.5 when schooling is not active):
	//   SchoolYaw:   -1=group hard left,  0=group straight ahead, +1=group hard right
	//   SchoolPitch: -1=group below,      0=same depth,           +1=group above
	//   SchoolCrowd:  0=isolated/alone,   0.4=comfortable,         1=too crowded
	UFUNCTION(BlueprintCallable, Category = "Fish Brain")
	static TArray<uint8> PackSenses(
		int32 FishId,
		float Pressure,
		float ObsLeft,
		float ObsRight,
		float ObsFront,
		float ObsAbove,
		float ObsBelow,
		float SchoolYaw,
		float SchoolPitch,
		float SchoolCrowd
	);

	// The fish a brain reply is for (either format), or -1 if it isn't a brain reply.
	UFUNCTION(BlueprintPure, Category = "Fish Brain")
	static int32 GetBrainReplyFishId(const TArray<uint8>& Bytes);

	// Version 1 only: unpack a 16-byte reply into fish ID, thrust, yaw, pitch.
	UFUNCTION(BlueprintCallable, Category = "Fish Brain")
	static void UnpackMovement(
		const TArray<uint8>& Bytes,
		int32& FishId,
		float& Thrust,
		float& Yaw,
		float& Pitch
	);

	// Add up to MaxNeighbours neighbours to a SENSES message from PackSenses.
	// Each is bearing/180, elevation/90, distance (BL), relative heading/180,
	// speed (BL/s), present (1, or 0 for an empty slot).
	static void AppendNeighbours(TArray<uint8>& Bytes, const TArray<FFishNeighbour>& Neighbours);

	// Decode a reply in either format. False if the bytes aren't a brain reply.
	static bool ParseBrainReply(const TArray<uint8>& Bytes, FFishBrainReply& Out);
};
