// Projet GAIA - Gameplay : creature incarnee par le joueur (vue de dessus, point & clic).
#pragma once

#include "CoreMinimal.h"
#include "Fauna/GaiaCreature.h"
#include "GaiaPlayerCreature.generated.h"

class USpringArmComponent;
class UCameraComponent;

/**
 * Enfant de AGaiaCreature : herite de tout le corps, du combat, de l'alimentation et de l'XP.
 * Ajoute seulement la camera top-down et le CHOIX entre 3 mutations a chaque niveau.
 */
UCLASS(Blueprintable)
class PROJGAIA_API AGaiaPlayerCreature : public AGaiaCreature
{
	GENERATED_BODY()

public:
	AGaiaPlayerCreature();

	/** Mutations proposees en attente de choix (vide = aucun choix en cours). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|Joueur")
	TArray<FGaiaMutation> PendingChoices;

	/** Niveaux gagnes dont le choix n'a pas encore ete fait. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|Joueur")
	int32 PendingLevelUps = 0;

	UFUNCTION(BlueprintCallable, Category = "Gaia|Joueur")
	void ChooseMutation(int32 Index);

	UFUNCTION(BlueprintCallable, Category = "Gaia|Joueur")
	void Zoom(float Delta);

	UCameraComponent* GetCamera() const { return Camera; }

protected:
	virtual void HandleLevelUp_Implementation() override;
	virtual FLinearColor GetRingColor() const override { return FLinearColor(0.f, 0.9f, 1.f); }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Camera")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Camera")
	float MinZoom = 600.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Camera")
	float MaxZoom = 5000.f;

private:
	void RollPendingChoices();
};
