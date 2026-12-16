#pragma once

#include "CoreMinimal.h"
#include "Fauna/GaiaCreature.h"
#include "GaiaPlayerCreature.generated.h"

class USpringArmComponent;
class UCameraComponent;

UCLASS(Blueprintable)
class PROJGAIA_API AGaiaPlayerCreature : public AGaiaCreature
{
	GENERATED_BODY()

public:
	AGaiaPlayerCreature();

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|Player")
	TArray<FGaiaMutation> PendingChoices;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|Player")
	int32 PendingLevelUps = 0;

	UFUNCTION(BlueprintCallable, Category = "Gaia|Player")
	void ChooseMutation(int32 Index);

	UFUNCTION(BlueprintCallable, Category = "Gaia|Player")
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
