// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "FlockManager.h"
#include "SwimControllerComponent.h"
#include "FishCharacter.generated.h"

UCLASS()
class FISHPOND_API AFishCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	AFishCharacter();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	UPROPERTY()
	AFlockManager* FlockManager;

	// PackSenses plus the nearest neighbours this fish can see (AFlockManager::
	// GetVisibleNeighbours), for the brain's schooling. Same inputs as PackSenses.
	UFUNCTION(BlueprintCallable, Category = "Fish Brain")
	TArray<uint8> PackSensesWithNeighbours(
		int32 FishId,
		float Pressure,
		float ObsLeft,
		float ObsRight,
		float ObsFront,
		float ObsAbove,
		float ObsBelow,
		float SchoolYaw,
		float SchoolPitch,
		float SchoolCrowd);

	// Turns the brain's intent into tail beats and body-wave joint angles.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Swim")
	TObjectPtr<USwimControllerComponent> SwimController;

};
