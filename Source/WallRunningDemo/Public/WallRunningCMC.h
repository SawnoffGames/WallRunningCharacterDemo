// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "WallRunningCMC.generated.h"

class AWallRunningCharacter;

/*
* This enum will house all of our extra movement modes.
* There can be a wide range of movement modes, depending on your game.
* Examples: Wall-running, grappling, sliding, parkouring, etc.
*/
UENUM(BlueprintType)
enum ECustomMovementMode : int
{
	MOVE_CustomNone			UMETA(Hidden),
	MOVE_WallRunning		UMETA(DisplayName = "Wall Running")
};

UCLASS()
class WALLRUNNINGDEMO_API UWallRunningCMC : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;

	//BEGIN UMovementComponent Interface
	virtual float GetMaxSpeed() const override;

	/** Update the character state in PerformMovement right before doing the actual position change */
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;

	/** Update the character state in PerformMovement after the position change. Some rotation updates happen after this. */
	virtual void UpdateCharacterStateAfterMovement(float DeltaSeconds) override;

	/** Consider this to be the final chance to change logic before the next tick. It can be useful to defer certain actions to the next tick. */
	virtual void OnMovementUpdated(float DeltaSeconds, const FVector& OldLocation, const FVector& OldVelocity) override;

	/** Override jump behaviour to help us create custom logic. */
	virtual bool CanAttemptJump() const override;
	
	virtual bool DoJump(bool bReplayingMoves, float DeltaTime) override;

	/** We override the landing function to reset some stateful variables upon landing on a suitable surface. */
	virtual void ProcessLanded(const FHitResult& Hit, float remainingTime, int32 Iterations) override;
	//END UMovementComponent Interface

	// Returns true if the movement mode is custom and matches the provided custom movement mode
	bool IsCustomMovementMode(uint8 TestCustomMovementMode) const;

	/*
	* We override the custom phys function to enable us to execute our various new movement modes.
	*/
	virtual void PhysCustom(float deltaTime, int32 Iterations) override;

protected:
	/*
	* The actual processing and execution of the wall running movement mode.
	* Similar to PhysFlying, etc.
	*/
	virtual void PhysWallRun(float deltaTime, int32 Iterations);

	/*
	* Attempt to initiate wall running.
	*/
	virtual bool TryWallRun();

	/* 
	* Called after MovementMode has changed. Base implementation performs special handling for starting certain modes, then notifies the CharacterOwner.
	* We update it to become our central movement mode switching function. All enter/exit functions should be stored here or in SetMovementMode.
	*/
	virtual void OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode) override;

	/*
	* Here we have our ENTER/EXIT functions for the wall running movement mode.
	*/
	UFUNCTION(BlueprintNativeEvent, Category = "Wall Running")
	void EnterWallRun();
	virtual void EnterWallRun_Implementation();

	UFUNCTION(BlueprintNativeEvent, Category = "Wall Running")
	void ExitWallRun();
	virtual void ExitWallRun_Implementation();

private:
	//Helper functions
	float OwnerCapsuleRadius() const;
	float OwnerCapsuleHalfHeight() const;

public:
	// Checks to see if the wall is on the right or left side of the character
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wall Running")
	bool bWallRunIsRight;

	UPROPERTY(EditDefaultsOnly)
	float MinWallRunSpeed = 200.f;

	UPROPERTY(EditDefaultsOnly)
	float MaxWallRunSpeed = 800.f;

	UPROPERTY(EditDefaultsOnly)
	float MaxVerticalWallRunSpeed = 200.f;

	UPROPERTY(EditDefaultsOnly)
	float WallRunPullAwayAngle = 75;

	UPROPERTY(EditDefaultsOnly)
	float WallAttractionForce = 200.f;

	UPROPERTY(EditDefaultsOnly)
	float MinWallRunHeight = 50.f;

	UPROPERTY(EditDefaultsOnly)
	UCurveFloat* WallRunGravityScaleCurve;

	UPROPERTY(EditDefaultsOnly)
	float WallJumpForce = 300.f;

	UFUNCTION(BlueprintPure)
	bool IsWallRunning() const { return IsCustomMovementMode(MOVE_WallRunning); }

protected:
	UPROPERTY(Transient, DuplicateTransient)
	TObjectPtr<AWallRunningCharacter> WallRunningCharacter;
};
