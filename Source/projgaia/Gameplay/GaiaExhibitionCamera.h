// Projet GAIA - Gameplay : camera du mode automatique (realisateur qui filme l'ecosysteme).
#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraActor.h"
#include "GaiaExhibitionCamera.generated.h"

class AGaiaCreature;

/**
 * Realisateur automatique. Alterne deux plans :
 *  - un survol orbital lent de tout le monde genere ;
 *  - un suivi rapproche d'une creature choisie pour l'interet de la scene : chasse ou fuite en priorite,
 *    sinon un individu des generations les plus recentes (on voit ce que l'evolution a produit).
 * L'utilisateur peut imposer la creature suivie (clic) : le plan reste alors sur elle jusqu'a sa mort.
 */
UCLASS()
class PROJGAIA_API AGaiaExhibitionCamera : public ACameraActor
{
	GENERATED_BODY()

public:
	AGaiaExhibitionCamera();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Exposition")
	float OrbitDuration = 14.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Exposition")
	float FollowDuration = 14.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Exposition")
	float OrbitSpeedDegPerSec = 6.f;

	/** Creature actuellement suivie (affichee par le HUD). */
	UFUNCTION(BlueprintPure, Category = "Gaia|Exposition")
	AGaiaCreature* GetFollowedCreature() const { return bFollowing ? Followed.Get() : nullptr; }

	/** Impose la creature suivie (nullptr = rend la main au realisateur automatique). */
	UFUNCTION(BlueprintCallable, Category = "Gaia|Exposition")
	void SetFocus(AGaiaCreature* Creature);

	UFUNCTION(BlueprintPure, Category = "Gaia|Exposition")
	bool IsFocusLocked() const { return bLocked && Followed.IsValid(); }

	/** Rapproche (+) ou eloigne (-) la camera. */
	void AddZoom(float Delta);

	/** Passe tout de suite au plan suivant. */
	void NextShot();

protected:
	virtual void Tick(float DeltaSeconds) override;

private:
	void PickCreature();

	float PhaseTime = 0.f;
	float OrbitAngle = 0.f;
	float ZoomFactor = 1.f;
	bool bFollowing = false;
	bool bLocked = false;
	TWeakObjectPtr<AGaiaCreature> Followed;
};
