// Projet GAIA - Gameplay : camera du "mode exposition" (visite automatique de l'ecosysteme).
#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraActor.h"
#include "GaiaExhibitionCamera.generated.h"

class AGaiaCreature;

/**
 * Alterne deux plans :
 *  - un survol orbital lent de tout le monde genere ;
 *  - un suivi rapproche d'une creature tiree au hasard (de preference en chasse ou en fuite).
 */
UCLASS()
class PROJGAIA_API AGaiaExhibitionCamera : public ACameraActor
{
	GENERATED_BODY()

public:
	AGaiaExhibitionCamera();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Exposition")
	float OrbitDuration = 16.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Exposition")
	float FollowDuration = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Exposition")
	float OrbitSpeedDegPerSec = 6.f;

	/** Creature actuellement suivie (affichee par le HUD). */
	UFUNCTION(BlueprintPure, Category = "Gaia|Exposition")
	AGaiaCreature* GetFollowedCreature() const { return Followed.Get(); }

protected:
	virtual void Tick(float DeltaSeconds) override;

private:
	void PickCreature();

	float PhaseTime = 0.f;
	float OrbitAngle = 0.f;
	bool bFollowing = false;
	TWeakObjectPtr<AGaiaCreature> Followed;
};
