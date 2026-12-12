// Fill out your copyright notice in the Description page of Project Settings.


#include "FishCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "FishBrainUtils.h"
#include "EngineUtils.h"

namespace
{
	// How far ahead of its local group a fish is, in body lengths, measured along
	// the group's mean heading: + = in front, - = behind. The group is every fish
	// within LocalRadiusBL, seen or not; this is a readout (who leads), not a sense.
	float LocalFrontPositionBL(const AFishCharacter* Me, float BodyLengthCm)
	{
		constexpr float LocalRadiusBL = 4.f;
		const FVector MyLoc = Me->GetActorLocation();
		const float RadiusCm = LocalRadiusBL * BodyLengthCm;
		FVector HeadingSum = Me->GetActorForwardVector();
		FVector OffsetSum = FVector::ZeroVector;
		int32 Count = 0;
		for (TActorIterator<AFishCharacter> It(Me->GetWorld()); It; ++It)
		{
			const AFishCharacter* Other = *It;
			if (Other == Me)
			{
				continue;
			}
			const FVector Offset = MyLoc - Other->GetActorLocation();
			if (Offset.SizeSquared() > RadiusCm * RadiusCm)
			{
				continue;
			}
			HeadingSum += Other->GetActorForwardVector();
			OffsetSum += Offset;
			++Count;
		}
		if (Count == 0)
		{
			return 0.f;
		}
		const FVector Heading = HeadingSum.GetSafeNormal();
		return FVector::DotProduct(OffsetSum / Count, Heading) / BodyLengthCm;
	}
}

// Sets default values
AFishCharacter::AFishCharacter()
{
 	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

	SwimController = CreateDefaultSubobject<USwimControllerComponent>(TEXT("SwimController"));
}

// Called when the game starts or when spawned
void AFishCharacter::BeginPlay()
{
	Super::BeginPlay();

	// Find and register with the flock manager
	AActor* Found = UGameplayStatics::GetActorOfClass(GetWorld(), AFlockManager::StaticClass());
	FlockManager = Cast<AFlockManager>(Found);

	if (FlockManager)
		FlockManager->RegisterFish(this);
}

void AFishCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (FlockManager)
		FlockManager->UnregisterFish(this);

	Super::EndPlay(EndPlayReason);
}

TArray<uint8> AFishCharacter::PackSensesWithNeighbours(
	int32 FishId,
	float Pressure, float ObsLeft, float ObsRight,
	float ObsFront, float ObsAbove, float ObsBelow,
	float SchoolYaw, float SchoolPitch, float SchoolCrowd)
{
	TArray<uint8> Bytes = UFishBrainUtils::PackSenses(FishId, Pressure, ObsLeft, ObsRight,
		ObsFront, ObsAbove, ObsBelow, SchoolYaw, SchoolPitch, SchoolCrowd);
	TArray<FFishNeighbour> Neighbours;
	if (FlockManager)
	{
		FlockManager->GetVisibleNeighbours(this, Neighbours, FishBrainProtocol::MaxNeighbours);
	}
	UFishBrainUtils::AppendNeighbours(Bytes, Neighbours);

	// Readout for the brain's leadership check: one float after the neighbours.
	const float BodyLengthCm = (SwimController && SwimController->BodyLengthCm > 1.f) ? SwimController->BodyLengthCm : 100.f;
	const float Front = LocalFrontPositionBL(this, BodyLengthCm);
	const int32 Start = Bytes.Num();
	Bytes.AddZeroed(sizeof(float));
	FMemory::Memcpy(Bytes.GetData() + Start, &Front, sizeof(float));
	return Bytes;
}

// Called every frame
void AFishCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

}

// Called to bind functionality to input
void AFishCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

}

