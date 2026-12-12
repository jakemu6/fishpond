#include "FishBrainUtils.h"
#include "FlockManager.h"

namespace
{
	template <typename T>
	T ReadAt(const TArray<uint8>& Bytes, int32 Offset)
	{
		T Value;
		FMemory::Memcpy(&Value, Bytes.GetData() + Offset, sizeof(T));
		return Value;
	}

	bool HasV2Header(const TArray<uint8>& Bytes, uint8 Type, int32 MinSize)
	{
		return Bytes.Num() >= MinSize
			&& ReadAt<uint16>(Bytes, 0) == FishBrainProtocol::Magic
			&& Bytes[2] == FishBrainProtocol::Version
			&& Bytes[3] == Type;
	}
}

TArray<uint8> UFishBrainUtils::PackSenses(
	int32 FishId,
	float Pressure, float ObsLeft, float ObsRight,
	float ObsFront, float ObsAbove, float ObsBelow,
	float SchoolYaw, float SchoolPitch, float SchoolCrowd)
{
	using namespace FishBrainProtocol;

	TArray<uint8> Bytes;
	Bytes.SetNumZeroed(SensesSize);
	const uint16 M = Magic;
	const uint32 Id = (uint32)FishId;
	FMemory::Memcpy(Bytes.GetData() + 0, &M, 2);
	Bytes[2] = Version;
	Bytes[3] = MsgSenses;
	FMemory::Memcpy(Bytes.GetData() + 4, &Id, 4);
	const float Values[9] = {
		Pressure, ObsLeft, ObsRight, ObsFront, ObsAbove, ObsBelow,
		SchoolYaw, SchoolPitch, SchoolCrowd
	};
	FMemory::Memcpy(Bytes.GetData() + HeaderSize, Values, sizeof(Values));
	return Bytes;
}

void UFishBrainUtils::AppendNeighbours(TArray<uint8>& Bytes, const TArray<FFishNeighbour>& Neighbours)
{
	using namespace FishBrainProtocol;

	float Values[MaxNeighbours * NeighbourFloats] = {};
	for (int32 i = 0; i < FMath::Min(Neighbours.Num(), MaxNeighbours); ++i)
	{
		const FFishNeighbour& N = Neighbours[i];
		float* V = Values + i * NeighbourFloats;
		V[0] = N.BearingDeg / 180.f;
		V[1] = N.ElevationDeg / 90.f;
		V[2] = N.DistanceBL;
		V[3] = N.RelHeadingDeg / 180.f;
		V[4] = N.SpeedBL;
		V[5] = 1.f;
	}
	const int32 Start = Bytes.Num();
	Bytes.AddZeroed(sizeof(Values));
	FMemory::Memcpy(Bytes.GetData() + Start, Values, sizeof(Values));
}

bool UFishBrainUtils::ParseBrainReply(const TArray<uint8>& Bytes, FFishBrainReply& Out)
{
	using namespace FishBrainProtocol;

	if (HasV2Header(Bytes, MsgIntent, IntentSize))
	{
		Out.bIsIntent = true;
		Out.FishId = (int32)ReadAt<uint32>(Bytes, 4);
		Out.SpeedBL = ReadAt<float>(Bytes, 8);
		Out.Turn = ReadAt<float>(Bytes, 12);
		Out.PitchDeg = ReadAt<float>(Bytes, 16);
		Out.GaitMode = Bytes[20];
		return true;
	}
	if (Bytes.Num() == MoveV1Size)
	{
		Out.bIsIntent = false;
		Out.FishId = (int32)ReadAt<uint32>(Bytes, 0);
		Out.Thrust = ReadAt<float>(Bytes, 4);
		Out.Yaw = ReadAt<float>(Bytes, 8);
		Out.Pitch = ReadAt<float>(Bytes, 12);
		return true;
	}
	return false;
}

int32 UFishBrainUtils::GetBrainReplyFishId(const TArray<uint8>& Bytes)
{
	FFishBrainReply Reply;
	return ParseBrainReply(Bytes, Reply) ? Reply.FishId : -1;
}

void UFishBrainUtils::UnpackMovement(
	const TArray<uint8>& Bytes, int32& FishId, float& Thrust, float& Yaw, float& Pitch)
{
	FFishBrainReply Reply;
	if (ParseBrainReply(Bytes, Reply) && !Reply.bIsIntent)
	{
		FishId = Reply.FishId;
		Thrust = Reply.Thrust;
		Yaw = Reply.Yaw;
		Pitch = Reply.Pitch;
	}
}
