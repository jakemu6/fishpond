// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FlockManager.generated.h"

// One neighbour as a fish sees it, in its own frame. Sent to the brain with the
// senses (FishBrainUtils.h, fish-brain/fish_protocol.py).
USTRUCT(BlueprintType)
struct FFishNeighbour
{
	GENERATED_BODY()

	// Direction to the neighbour: 0 = dead ahead, + = to the right, +-180 = behind.
	UPROPERTY(BlueprintReadOnly, Category = "Flocking")
	float BearingDeg = 0.f;

	// Height of the neighbour: + = above, - = below.
	UPROPERTY(BlueprintReadOnly, Category = "Flocking")
	float ElevationDeg = 0.f;

	// Centre-to-centre distance in the observer's body lengths.
	UPROPERTY(BlueprintReadOnly, Category = "Flocking")
	float DistanceBL = 0.f;

	// The neighbour's heading relative to the observer's: + = pointing further right.
	UPROPERTY(BlueprintReadOnly, Category = "Flocking")
	float RelHeadingDeg = 0.f;

	// The neighbour's own speed, in its body lengths per second.
	UPROPERTY(BlueprintReadOnly, Category = "Flocking")
	float SpeedBL = 0.f;
};

UCLASS()
class FISHPOND_API AFlockManager : public AActor
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	AFlockManager();

	void RegisterFish(ACharacter* Fish);
	void UnregisterFish(ACharacter* Fish);

    FVector GetFlockForce(ACharacter* RequestingFish);

    // The nearest neighbours this fish can see, nearest first: not in the blind
    // spot behind it, within sight range, and not hidden behind a nearer fish.
    // Fish attend to only a few visible neighbours (Strandburg-Peshkin et al.
    // 2013, Curr Biol; Lecheval et al. 2018, Proc R Soc B).
    UFUNCTION(BlueprintCallable, Category = "Flocking|Vision")
    void GetVisibleNeighbours(ACharacter* Fish, TArray<FFishNeighbour>& Out, int32 MaxCount = 3) const;

    // Total width of the blind spot directly behind a fish. Fish with eyes on the
    // sides of the head see almost all round; mullet have a narrow blind spot.
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Flocking|Vision", meta = (ClampMin = "0", ClampMax = "180", Units = "Degrees"))
    float BlindSpotDeg = 40.f;

    // How far a fish can see a neighbour, in body lengths (water clarity).
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Flocking|Vision", meta = (ClampMin = "0.5"))
    float SightRangeBL = 8.f;

    // Half the body depth, in body lengths: a nearer fish hides any neighbour whose
    // direction falls within this radius of it.
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Flocking|Vision", meta = (ClampMin = "0"))
    float OccluderRadiusBL = 0.14f;

    // ── School measurements, updated every MetricsInterval seconds ──────────

    // Mean distance from each fish to its nearest neighbour, in body lengths.
    // Real schools hold roughly 0.5-1.5 BL.
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Flocking|Metrics")
    float MeanNearestNeighbourBL = 0.f;

    // How aligned the school is: 1 = every fish points the same way, ~0 = random.
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Flocking|Metrics")
    float Polarisation = 0.f;

    // How aligned each fish is with the fish within LocalRadiusBL, averaged over
    // fish that have company. High local with low global Polarisation means
    // several aligned groups or a school circling the tank; low local means disorder.
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Flocking|Metrics")
    float LocalPolarisation = 0.f;

    // Fish with at least one other fish within LocalRadiusBL, and fish without.
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Flocking|Metrics")
    int32 FishWithCompany = 0;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Flocking|Metrics")
    int32 FishAlone = 0;

    // Radius of a fish's local group for LocalPolarisation, in body lengths.
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Flocking|Metrics", meta = (ClampMin = "0.5"))
    float LocalRadiusBL = 4.f;

    // Mean number of neighbours each fish can see (up to the 3 that are sent).
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Flocking|Metrics")
    float MeanVisibleNeighbours = 0.f;

    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Flocking|Metrics", meta = (ClampMin = "0.1", Units = "s"))
    float MetricsInterval = 2.f;

    // Print the measurements to the output log (LogFlock).
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Flocking|Metrics")
    bool bLogMetrics = true;

    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Flocking")
    float SeparationRadius = 150.f;

    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Flocking")
    float AlignmentRadius = 300.f;

    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Flocking")
    float CohesionRadius = 300.f;

    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Flocking")
    float SeparationWeight = 1.5f;

    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Flocking")
    float AlignmentWeight = 1.0f;

    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Flocking")
    float CohesionWeight = 1.0f;

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;

private:
    void UpdateMetrics();

    UPROPERTY()
    TArray<ACharacter*> FlockMembers;

    float MetricsTimer = 0.f;

};
