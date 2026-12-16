// Projet GAIA - Gameplay : implementation de la camera d'exposition.
#include "Gameplay/GaiaExhibitionCamera.h"

#include "Camera/CameraComponent.h"
#include "Core/GaiaEcosystemSubsystem.h"
#include "Fauna/GaiaCreature.h"
#include "World/GaiaWorldGenerator.h"

AGaiaExhibitionCamera::AGaiaExhibitionCamera()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	GetCameraComponent()->SetFieldOfView(70.f);
	GetCameraComponent()->bConstrainAspectRatio = false;
}

void AGaiaExhibitionCamera::PickCreature()
{
	const UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>();
	if (!Eco) { return; }

	// Priorite aux scenes "interessantes" : chasse et fuite.
	TArray<AGaiaCreature*> Candidates, Interesting;
	for (const TWeakObjectPtr<AGaiaCreature>& Ptr : Eco->GetCreatures())
	{
		AGaiaCreature* C = Ptr.Get();
		if (!C || C->IsDead()) { continue; }
		Candidates.Add(C);
		if (C->BehaviorState == EGaiaBehaviorState::Hunt || C->BehaviorState == EGaiaBehaviorState::Flee)
		{
			Interesting.Add(C);
		}
	}
	const TArray<AGaiaCreature*>& Pool = Interesting.Num() > 0 ? Interesting : Candidates;
	Followed = Pool.Num() > 0 ? Pool[FMath::RandRange(0, Pool.Num() - 1)] : nullptr;
}

void AGaiaExhibitionCamera::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>();
	const AGaiaWorldGenerator* Gen = Eco ? Eco->GetWorldGenerator() : nullptr;
	if (!Gen) { return; }

	PhaseTime += DeltaSeconds;
	if (PhaseTime > (bFollowing ? FollowDuration : OrbitDuration) || (bFollowing && (!Followed.IsValid() || Followed->IsDead())))
	{
		PhaseTime = 0.f;
		bFollowing = !bFollowing;
		if (bFollowing)
		{
			PickCreature();
			bFollowing = Followed.IsValid();
		}
	}

	FVector TargetLocation;
	FVector LookAt;
	if (bFollowing && Followed.IsValid())
	{
		LookAt = Followed->GetActorLocation();
		const FVector Back = -Followed->GetActorForwardVector().GetSafeNormal2D();
		TargetLocation = LookAt + Back * 900.f + FVector(0.f, 0.f, 550.f);
	}
	else
	{
		OrbitAngle += OrbitSpeedDegPerSec * DeltaSeconds;
		const float Radius = Gen->GetHalfSize() * 1.15f;
		const FVector Center = Gen->GetWorldCenter();
		TargetLocation = Center + FVector(FMath::Cos(FMath::DegreesToRadians(OrbitAngle)) * Radius,
			FMath::Sin(FMath::DegreesToRadians(OrbitAngle)) * Radius, Gen->GetHalfSize() * 0.7f);
		LookAt = Center + FVector(0.f, 0.f, Gen->GetSeaLevelZ() - Center.Z);
	}

	const FVector NewLocation = FMath::VInterpTo(GetActorLocation(), TargetLocation, DeltaSeconds, bFollowing ? 2.5f : 1.f);
	const FRotator NewRotation = FMath::RInterpTo(GetActorRotation(), (LookAt - NewLocation).Rotation(), DeltaSeconds, 3.f);
	SetActorLocationAndRotation(NewLocation, NewRotation);
}
