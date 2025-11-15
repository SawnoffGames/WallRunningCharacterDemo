// Fill out your copyright notice in the Description page of Project Settings.


#include "WallRunningCMC.h"

#include "WallRunningCharacter.h"
#include "Components/CapsuleComponent.h"

void UWallRunningCMC::BeginPlay()
{
	Super::BeginPlay();

	WallRunningCharacter = Cast<AWallRunningCharacter>(PawnOwner);
}

float UWallRunningCMC::GetMaxSpeed() const
{
	if (MovementMode == EMovementMode::MOVE_Custom)
	{
		if (CustomMovementMode == ECustomMovementMode::MOVE_WallRunning)
		{
			return MaxWallRunSpeed;
		}
	}

	return Super::GetMaxSpeed();
}

/*
* This function is called prior to the movement update, making it a great place to initiate certain logic.
* We can start sprinting or begin wall running, for instance. Observe the Super (parent) function to see how it's currently used for crouch logic.
*/
void UWallRunningCMC::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

	if (IsFalling())
	{
		TryWallRun();
	}
}

/*
* Called at the end of a movement update. Good place to add code or checks to clean up certain functionality.
* In the parent function, this performs one last check to see if the character should uncrouch.
*/
void UWallRunningCMC::UpdateCharacterStateAfterMovement(float DeltaSeconds)
{
	Super::UpdateCharacterStateAfterMovement(DeltaSeconds);
}

/* Called on tick, can be used for setting values and movement modes for next tick. */
void UWallRunningCMC::OnMovementUpdated(float DeltaSeconds, const FVector& OldLocation, const FVector& OldVelocity)
{
	Super::OnMovementUpdated(DeltaSeconds, OldLocation, OldVelocity);
}

/* Allow jumping while wall running */
bool UWallRunningCMC::CanAttemptJump() const
{
	return Super::CanAttemptJump() || IsWallRunning();
}

/* This method handles jump functionality, including special wall jump behavior */
bool UWallRunningCMC::DoJump(bool bReplayingMoves, float DeltaTime)
{
	// Store whether the character was wall running before attempting to jump
	bool bWasWallRunning = IsWallRunning();

	// Call the parent class DoJump method first
	if (Super::DoJump(bReplayingMoves, DeltaTime))
	{
		// If the jump was successful and the character was wall running
		if (bWasWallRunning && WallRunningCharacter)
		{
			// Get the current position of the character
			FVector Start = UpdatedComponent->GetComponentLocation();

			// Calculate a vector perpendicular to the character for wall detection
			// The distance is twice the capsule radius
			FVector CastDelta = UpdatedComponent->GetRightVector() * OwnerCapsuleRadius() * 2;

			// Determine the end point of the line trace based on which side the wall is on
			FVector End = bWallRunIsRight ? Start + CastDelta : Start - CastDelta;
			
			// Get parameters to ignore the character in the trace
			auto Params = WallRunningCharacter->GetIgnoredCharacterParams();

			// Create a variable to store the wall hit result
			FHitResult WallHit;

			// Perform a line trace to detect the wall
			GetWorld()->LineTraceSingleByProfile(WallHit, Start, End, "BlockAll", Params);

			// Add force in the direction away from the wall (using the wall's normal vector)
			// This creates the wall jump boost effect
			Velocity += WallHit.Normal * WallJumpForce;
		}
		
		// Return true since the jump was successful
		return true;
	}
	
	// Return false if the parent jump failed
	return false;
}

void UWallRunningCMC::ProcessLanded(const FHitResult& Hit, float remainingTime, int32 Iterations)
{
	Super::ProcessLanded(Hit, remainingTime, Iterations);

	// A useful place to reset some logic upon landing.
}

bool UWallRunningCMC::IsCustomMovementMode(uint8 TestCustomMovementMode) const
{
	return MovementMode == EMovementMode::MOVE_Custom && CustomMovementMode == TestCustomMovementMode;
}

/* This function is called to execute the custom movement mode logic. */
void UWallRunningCMC::PhysCustom(float deltaTime, int32 Iterations)
{
	switch (CustomMovementMode)
	{
	case MOVE_WallRunning:
		PhysWallRun(deltaTime, Iterations);
		break;
	default:
		UE_LOG(LogTemp, Fatal, TEXT("Unknown Custom Movement Mode %d"), CustomMovementMode)
		break;
	}

	Super::PhysCustom(deltaTime, Iterations);
}

/*
* This code shows how a C++ custom movement mode should be written in respect to an existing pattern within the parent CMC.
* Be sure to take a look at the structure of each of the Phys functions for physwalking, physflying, etc to see this pattern.
* Don't be intimidated by the weird-looking variables like remainingtime, Iterations, and so on.
* This design pattern effectively allows the CMC to SUBTICK.
* Subticking involves running the simulation a few more times during that frame (tick) to get a higher-fidelity result.
* Computers are FAST, which is what allows us to do this. That is what the remainingtime and iterations variables track.
* You can see the examples below (and in the parent phys functions) how you can switch movement modes during a tick, preserving the current remainingtime and iterations.
* You can enter Falling from Walking during a subtick because you fell off a cliff, for example. But you still have some of that subticking bandwidth available.
*/

/* This method handles the physics simulation for wall running movement */
void UWallRunningCMC::PhysWallRun(float deltaTime, int32 Iterations)
{
	// Skip execution if deltaTime is too small
	if (deltaTime < MIN_TICK_TIME)
	{
		return;
	}

	if (!WallRunningCharacter || (!CharacterOwner->Controller 
									&& !bRunPhysicsWithNoController
									&& !HasAnimRootMotion()
									&& !CurrentRootMotion.HasOverrideVelocity()))
	{
		Acceleration = FVector::ZeroVector;
		Velocity = FVector::ZeroVector;
		return;
	}

	bJustTeleported = false;
	float remainingTime = deltaTime;

	// Main simulation loop - continues while there's time remaining, iteration limit not reached, and character is valid
	// Subticking involves running the simulation a few more times during that frame (tick) to get a higher-fidelity result.
	// Computers are FAST, which is what allows us to do this.That is what the remainingtime and Iterations variables track.
	while ((remainingTime >= MIN_TICK_TIME) && (Iterations < MaxSimulationIterations)
		&& CharacterOwner && (CharacterOwner->Controller || bRunPhysicsWithNoController))
	{
		Iterations++;
		bJustTeleported = false;
		const float timeTick = GetSimulationTimeStep(remainingTime, Iterations);
		remainingTime -= timeTick;
		const FVector OldLocation = UpdatedComponent->GetComponentLocation();

		// Wall detection trace
		FVector Start = UpdatedComponent->GetComponentLocation();
		FVector CastDelta = UpdatedComponent->GetRightVector() * OwnerCapsuleRadius() * 2;
		FVector End = bWallRunIsRight ? Start + CastDelta : Start - CastDelta;
		auto Params = WallRunningCharacter->GetIgnoredCharacterParams();
		float SinPullAwayAngle = FMath::Sin(FMath::DegreesToRadians(WallRunPullAwayAngle));
		FHitResult WallHit;
		GetWorld()->LineTraceSingleByProfile(WallHit, Start, End, "BlockAll", Params);

		// Check if player wants to move away from wall
		bool bWantsToPullAway = WallHit.IsValidBlockingHit() && !Acceleration.IsNearlyZero() && (Acceleration.GetSafeNormal() | WallHit.Normal) > SinPullAwayAngle;

		// End wall run if no wall hit or pulling away from wall
		if (!WallHit.IsValidBlockingHit() || bWantsToPullAway)
		{
			SetMovementMode(EMovementMode::MOVE_Falling);
			StartNewPhysics(remainingTime, Iterations);
			return;
		}

		// Project acceleration along wall surface
		Acceleration = FVector::VectorPlaneProject(Acceleration, WallHit.Normal);
		Acceleration.Z = 0.f;

		// Calculate velocity
		CalcVelocity(timeTick, 0.f, false, GetMaxBrakingDeceleration());
		Velocity = FVector::VectorPlaneProject(Velocity, WallHit.Normal);

		// Apply modified gravity based on direction and tangent acceleration
		float TangentAccel = Acceleration.GetSafeNormal() | Velocity.GetSafeNormal2D();
		bool bVelUp = Velocity.Z > 0.f;
		Velocity.Z += GetGravityZ() * (WallRunGravityScaleCurve ? WallRunGravityScaleCurve->GetFloatValue(bVelUp ? 0.f : TangentAccel) * timeTick : 0.f);

		// End wall run if below minimum speed or falling too fast
		if (Velocity.SizeSquared2D() < pow(MinWallRunSpeed, 2) || Velocity.Z < -MaxVerticalWallRunSpeed)
		{
			SetMovementMode(MOVE_Falling);
			StartNewPhysics(remainingTime, Iterations);
			return;
		}

		// Compute and apply movement
		const FVector Delta = timeTick * Velocity;

		if (Delta.IsNearlyZero())
		{
			remainingTime = 0.f;
		}
		else
		{
			// Move character along velocity vector
			FHitResult Hit;
			SafeMoveUpdatedComponent(Delta, UpdatedComponent->GetComponentQuat(), true, Hit);

			// Apply wall attraction force to keep character against wall
			FVector WallAttractionDelta = -WallHit.Normal * WallAttractionForce * timeTick;
			SafeMoveUpdatedComponent(WallAttractionDelta, UpdatedComponent->GetComponentQuat(), true, Hit);
		}

		// If no movement occurred, break out of loop
		if (UpdatedComponent->GetComponentLocation() == OldLocation)
		{
			remainingTime = 0.f;
			break;
		}

		// Update velocity based on actual movement
		Velocity = (UpdatedComponent->GetComponentLocation() - OldLocation) / timeTick;
	}

	FVector Start = UpdatedComponent->GetComponentLocation();
	FVector CastDelta = UpdatedComponent->GetRightVector() * OwnerCapsuleRadius() * 2;
	FVector End = bWallRunIsRight ? Start + CastDelta : Start - CastDelta;
	auto Params = WallRunningCharacter->GetIgnoredCharacterParams();

	FHitResult FloorHit, WallHit;

	// Check if still on wall and not near ground
	GetWorld()->LineTraceSingleByProfile(WallHit, Start, End, "BlockAll", Params);
	GetWorld()->LineTraceSingleByProfile(FloorHit, Start, Start + FVector::DownVector * (OwnerCapsuleHalfHeight() + MinWallRunHeight * .5f), "BlockAll", Params);

	// End wall run if too close to ground, wall lost, or below minimum speed
	if (FloorHit.IsValidBlockingHit() || !WallHit.IsValidBlockingHit() || Velocity.SizeSquared2D() < pow(MinWallRunSpeed, 2))
	{
		SetMovementMode(MOVE_Falling);
	}
}

bool UWallRunningCMC::TryWallRun()
{
	// Early exit conditions - reject wall run attempts if:

	// Character is not already falling
	if (!IsFalling()) return false;

	// Horizontal speed is below minimum threshold
	if (Velocity.SizeSquared2D() < pow(MinWallRunSpeed, 2)) return false;

	// Falling too fast downward
	if (Velocity.Z < -MaxVerticalWallRunSpeed) return false;

	// No valid character reference
	if (!WallRunningCharacter) return false;

	// Setup for wall detection traces
	FVector Start = UpdatedComponent->GetComponentLocation();
	FVector LeftEnd = Start - UpdatedComponent->GetRightVector() * OwnerCapsuleRadius() * 2;
	FVector RightEnd = Start + UpdatedComponent->GetRightVector() * OwnerCapsuleRadius() * 2;
	auto Params = WallRunningCharacter->GetIgnoredCharacterParams();
	
	FHitResult FloorHit, WallHit;

	// Check if character is high enough off the ground
	if (GetWorld()->LineTraceSingleByProfile(FloorHit, Start, Start + FVector::DownVector * (OwnerCapsuleHalfHeight() + MinWallRunHeight), "BlockAll", Params))
	{
		return false; // Too close to the ground
	}

	// Check for wall on the left side first
	GetWorld()->LineTraceSingleByProfile(WallHit, Start, LeftEnd, "BlockAll", Params);

	if (WallHit.IsValidBlockingHit() && (Velocity | WallHit.Normal) < 0) // Dot product check ensures character is moving toward the wall
	{
		bWallRunIsRight = false; // Wall is on the left
	}
	else
	{
		// If no valid left wall, check right side
		GetWorld()->LineTraceSingleByProfile(WallHit, Start, RightEnd, "BlockAll", Params);

		if (WallHit.IsValidBlockingHit() && (Velocity | WallHit.Normal) > 0)
		{
			bWallRunIsRight = true; // Wall is on the right
		}
		else
		{
			return false; // No suitable wall found on either side
		}
	}

	// Project velocity onto the wall plane to ensure character moves along the wall
	FVector ProjectedVelocity = FVector::VectorPlaneProject(Velocity, WallHit.Normal);

	// Ensure projected velocity meets minimum speed requirement
	if (ProjectedVelocity.SizeSquared2D() < pow(MinWallRunSpeed, 2)) return false;

	// All conditions passed, begin wall running

	// Set velocity to move along wall
	Velocity = ProjectedVelocity;

	// Clamp upward velocity to prevent excessive climbing
	Velocity.Z = FMath::Clamp(Velocity.Z, 0.f, MaxVerticalWallRunSpeed);

	// Change movement mode to wall running
	SetMovementMode(MOVE_Custom, MOVE_WallRunning);

	return true; // Successfully entered wall run state
}

void UWallRunningCMC::OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode)
{
	if (!HasValidData())
	{
		return;
	}

	//First, call exit code for the PREVIOUS movement mode.
	if (PreviousCustomMode == MOVE_Custom)
	{
		if (PreviousCustomMode == MOVE_WallRunning)
		{
			ExitWallRun();
		}
	}

	//Next, call entry code for the NEW movement mode.
	if (MovementMode == MOVE_Custom)
	{
		if (CustomMovementMode == MOVE_WallRunning)
		{
			EnterWallRun();
		}
	}
	
	Super::OnMovementModeChanged(PreviousMovementMode, PreviousCustomMode);
}

void UWallRunningCMC::EnterWallRun_Implementation()
{
	// Own logic here
}

void UWallRunningCMC::ExitWallRun_Implementation()
{
	// Own logic here
}

float UWallRunningCMC::OwnerCapsuleRadius() const
{
	return CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleRadius();
}

float UWallRunningCMC::OwnerCapsuleHalfHeight() const
{
	return CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
}
