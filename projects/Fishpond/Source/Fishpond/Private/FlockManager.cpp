// Fill out your copyright notice in the Description page of Project Settings.


#include "FlockManager.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "SwimControllerComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogFlock, Log, All);

namespace
{
	float BodyLengthCmOf(const ACharacter* Fish)
	{
		const USwimControllerComponent* Swim = Fish->FindComponentByClass<USwimControllerComponent>();
		return (Swim && Swim->BodyLengthCm > 1.f) ? Swim->BodyLengthCm : 100.f;
	}

	float SpeedBLOf(const ACharacter* Fish)
	{
		const USwimControllerComponent* Swim = Fish->FindComponentByClass<USwimControllerComponent>();
		if (Swim)
		{
			return Swim->CurrentSpeedBL;
		}
		return Fish->GetVelocity().Size() / BodyLengthCmOf(Fish);
	}
}

// Sets default values
AFlockManager::AFlockManager()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

}


// Called when the game starts or when spawned
void AFlockManager::BeginPlay()
{
	Super::BeginPlay();
	
}

void AFlockManager::RegisterFish(ACharacter* Fish)
{
	if (Fish)
		FlockMembers.AddUnique(Fish);
}

void AFlockManager::UnregisterFish(ACharacter* Fish)
{
	FlockMembers.Remove(Fish);
}

FVector AFlockManager::GetFlockForce(ACharacter* RequestingFish)
{
    FVector SeparationForce = FVector::ZeroVector;
    FVector AlignmentForce = FVector::ZeroVector;
    FVector CohesionForce = FVector::ZeroVector;

    int32 AlignmentCount = 0;
    int32 CohesionCount = 0;

    FVector MyLocation = RequestingFish->GetActorLocation();

    for (ACharacter* Member : FlockMembers)
    {
        if (!Member || Member == RequestingFish)
            continue;

        FVector ToMember = Member->GetActorLocation() - MyLocation;
        float Distance = ToMember.Size();

        // Separation — push away from nearby fish
        if (Distance < SeparationRadius && Distance > 0.f)
        {
            SeparationForce += (-ToMember.GetSafeNormal() / Distance);
        }

        // Alignment — match velocity of nearby fish
        if (Distance < AlignmentRadius)
        {
            AlignmentForce += Member->GetCharacterMovement()->Velocity;
            AlignmentCount++;
        }

        // Cohesion — move toward center of nearby fish
        if (Distance < CohesionRadius)
        {
            CohesionForce += Member->GetActorLocation();
            CohesionCount++;
        }
    }

    // Average and normalize alignment
    if (AlignmentCount > 0)
        AlignmentForce = (AlignmentForce / AlignmentCount).GetSafeNormal();

    // Steer toward average cohesion position
    if (CohesionCount > 0)
    {
        FVector AveragePosition = CohesionForce / CohesionCount;
        CohesionForce = (AveragePosition - MyLocation).GetSafeNormal();
    }

    return (SeparationForce * SeparationWeight)
        + (AlignmentForce * AlignmentWeight)
        + (CohesionForce * CohesionWeight);
}

void AFlockManager::GetVisibleNeighbours(ACharacter* Fish, TArray<FFishNeighbour>& Out, int32 MaxCount) const
{
	Out.Reset();
	if (!Fish || MaxCount <= 0)
	{
		return;
	}

	const FVector MyLoc = Fish->GetActorLocation();
	const FVector Fwd = Fish->GetActorForwardVector();
	const FVector Right = Fish->GetActorRightVector();
	const FVector Up = Fish->GetActorUpVector();
	const float BL = BodyLengthCmOf(Fish);
	const float RangeCm = SightRangeBL * BL;
	// Directions closer than this to straight behind are in the blind spot.
	const float BlindCos = FMath::Cos(FMath::DegreesToRadians(180.f - BlindSpotDeg * 0.5f));

	struct FCandidate
	{
		ACharacter* Fish;
		FVector Dir;
		float Dist;
	};
	TArray<FCandidate> Candidates;
	for (ACharacter* Member : FlockMembers)
	{
		if (!IsValid(Member) || Member == Fish)
		{
			continue;
		}
		const FVector To = Member->GetActorLocation() - MyLoc;
		const float Dist = To.Size();
		if (Dist < KINDA_SMALL_NUMBER || Dist > RangeCm)
		{
			continue;
		}
		const FVector Dir = To / Dist;
		if (FVector::DotProduct(Dir, Fwd) < BlindCos)
		{
			continue;	// behind the fish, in the blind spot
		}
		Candidates.Add({ Member, Dir, Dist });
	}
	Candidates.Sort([](const FCandidate& A, const FCandidate& B) { return A.Dist < B.Dist; });

	// Walk outward from the nearest; a fish is hidden if a nearer one covers its direction.
	TArray<const FCandidate*, TInlineAllocator<16>> Seen;
	for (const FCandidate& C : Candidates)
	{
		bool bOccluded = false;
		for (const FCandidate* Near : Seen)
		{
			const float CoverRad = FMath::Atan2(OccluderRadiusBL * BL, Near->Dist);
			if (FVector::DotProduct(C.Dir, Near->Dir) > FMath::Cos(CoverRad))
			{
				bOccluded = true;
				break;
			}
		}
		if (bOccluded)
		{
			continue;
		}
		Seen.Add(&C);

		const FVector NFwd = C.Fish->GetActorForwardVector();
		FFishNeighbour N;
		N.BearingDeg = FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(C.Dir, Right), FVector::DotProduct(C.Dir, Fwd)));
		N.ElevationDeg = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(FVector::DotProduct(C.Dir, Up), -1.f, 1.f)));
		N.DistanceBL = C.Dist / BL;
		N.RelHeadingDeg = FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(NFwd, Right), FVector::DotProduct(NFwd, Fwd)));
		N.SpeedBL = SpeedBLOf(C.Fish);
		Out.Add(N);
		if (Out.Num() >= MaxCount)
		{
			break;
		}
	}
}

void AFlockManager::UpdateMetrics()
{
	int32 Count = 0;
	float NNSum = 0.f;
	float VisibleSum = 0.f;
	FVector HeadingSum = FVector::ZeroVector;
	TArray<FFishNeighbour> Visible;
	// Local polarisation: for each fish, how aligned it and the fish within
	// LocalRadiusBL are. High local with low global polarisation means several
	// aligned groups, or a school circling the tank; low local means disorder.
	float LocalPolSum = 0.f;
	int32 LocalCount = 0;
	int32 LoneCount = 0;

	for (ACharacter* Fish : FlockMembers)
	{
		if (!IsValid(Fish))
		{
			continue;
		}
		const FVector Loc = Fish->GetActorLocation();
		const float LocalCm = LocalRadiusBL * BodyLengthCmOf(Fish);
		float Nearest = TNumericLimits<float>::Max();
		FVector LocalHeading = Fish->GetActorForwardVector();
		int32 LocalN = 1;
		for (ACharacter* Other : FlockMembers)
		{
			if (IsValid(Other) && Other != Fish)
			{
				const float D = (float)FVector::Dist(Loc, Other->GetActorLocation());
				Nearest = FMath::Min(Nearest, D);
				if (D <= LocalCm)
				{
					LocalHeading += Other->GetActorForwardVector();
					++LocalN;
				}
			}
		}
		if (LocalN > 1)
		{
			LocalPolSum += LocalHeading.Size() / LocalN;
			++LocalCount;
		}
		else
		{
			++LoneCount;
		}
		if (Nearest == TNumericLimits<float>::Max())
		{
			continue;
		}
		NNSum += Nearest / BodyLengthCmOf(Fish);
		HeadingSum += Fish->GetActorForwardVector();
		GetVisibleNeighbours(Fish, Visible, 3);
		VisibleSum += Visible.Num();
		++Count;
	}

	if (Count == 0)
	{
		return;
	}
	MeanNearestNeighbourBL = NNSum / Count;
	Polarisation = HeadingSum.Size() / Count;
	MeanVisibleNeighbours = VisibleSum / Count;
	LocalPolarisation = LocalCount > 0 ? LocalPolSum / LocalCount : 0.f;
	FishWithCompany = LocalCount;
	FishAlone = LoneCount;
	if (bLogMetrics)
	{
		UE_LOG(LogFlock, Log, TEXT("School: %d fish, nearest neighbour %.2f BL, polarisation %.2f, local polarisation %.2f (%d fish with company, %d alone), visible neighbours %.1f"),
			Count, MeanNearestNeighbourBL, Polarisation, LocalPolarisation, LocalCount, LoneCount, MeanVisibleNeighbours);
	}
}

// Called every frame
void AFlockManager::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	MetricsTimer += DeltaTime;
	if (MetricsTimer >= MetricsInterval)
	{
		MetricsTimer = 0.f;
		UpdateMetrics();
	}
}

