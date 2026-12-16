// Projet GAIA - Gameplay : implementation de la camera du mode automatique.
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

void AGaiaExhibitionCamera::SetFocus(AGaiaCreature* Creature)
{
	bLocked = Creature != nullptr;
	PhaseTime = 0.f;
	if (Creature)
	{
		Followed = Creature;
		bFollowing = true;
	}
}

void AGaiaExhibitionCamera::AddZoom(float Delta)
{
	ZoomFactor = FMath::Clamp(ZoomFactor * (Delta > 0.f ? 0.85f : 1.f / 0.85f), 0.35f, 3.f);
}

void AGaiaExhibitionCamera::NextShot()
{
	bLocked = false;
	PhaseTime = 1000.f;
}

void AGaiaExhibitionCamera::PickCreature()
{
	const UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>();
	if (!Eco) { return; }

	// Scenes "interessantes" : chasse et fuite ; sinon les individus des generations les plus recentes.
	TArray<AGaiaCreature*> Candidates, Action;
	int32 MaxGeneration = 0;
	for (const TWeakObjectPtr<AGaiaCreature>& Ptr : Eco->GetCreatures())
	{
		AGaiaCreature* C = Ptr.Get();
		if (!C || C->IsDead() || C == Followed.Get()) { continue; }
		Candidates.Add(C);
		MaxGeneration = FMath::Max(MaxGeneration, C->Genome.Generation);
		if (C->BehaviorState == EGaiaBehaviorState::Hunt || C->BehaviorState == EGaiaBehaviorState::Flee)
		{
			Action.Add(C);
		}
	}
	TArray<AGaiaCreature*> Recent = Candidates.FilterByPredicate([MaxGeneration](const AGaiaCreature* C) { return C->Genome.Generation >= MaxGeneration - 1; });
	const TArray<AGaiaCreature*>& Pool = (Action.Num() > 0 && FMath::FRand() < 0.6f) ? Action : (Recent.Num() > 0 ? Recent : Candidates);
	Followed = Pool.Num() > 0 ? Pool[FMath::RandRange(0, Pool.Num() - 1)] : nullptr;
}

void AGaiaExhibitionCamera::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>();
	const AGaiaWorldGenerator* Gen = Eco ? Eco->GetWorldGenerator() : nullptr;
	if (!Gen) { return; }

	// Le rythme des plans suit le temps reel : accelerer la simulation ne fait pas defiler les plans plus vite.
	const float RealDelta = FApp::GetDeltaTime();
	PhaseTime += RealDelta;
	const bool bFollowedLost = bFollowing && (!Followed.IsValid() || Followed->IsDead());
	if (bFollowedLost)
	{
		bLocked = false;
	}
	if (!bLocked && (PhaseTime > (bFollowing ? FollowDuration : OrbitDuration) || bFollowedLost))
	{
		PhaseTime = 0.f;
		bFollowing = !bFollowing || bFollowedLost;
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
		TargetLocation = LookAt + (Back * 900.f + FVector(0.f, 0.f, 600.f)) * ZoomFactor;
	}
	else
	{
		OrbitAngle += OrbitSpeedDegPerSec * RealDelta;
		const float Radius = Gen->GetHalfSize() * 1.15f * FMath::Min(ZoomFactor, 1.6f);
		const FVector Center = Gen->GetWorldCenter();
		TargetLocation = Center + FVector(FMath::Cos(FMath::DegreesToRadians(OrbitAngle)) * Radius,
			FMath::Sin(FMath::DegreesToRadians(OrbitAngle)) * Radius, Gen->GetHalfSize() * 0.7f * FMath::Min(ZoomFactor, 1.6f));
		LookAt = Center + FVector(0.f, 0.f, Gen->GetSeaLevelZ() - Center.Z);
	}

	const FVector NewLocation = FMath::VInterpTo(GetActorLocation(), TargetLocation, RealDelta, bFollowing ? 3.f : 1.f);
	const FRotator NewRotation = FMath::RInterpTo(GetActorRotation(), (LookAt - NewLocation).Rotation(), RealDelta, 4.f);
	SetActorLocationAndRotation(NewLocation, NewRotation);
}
