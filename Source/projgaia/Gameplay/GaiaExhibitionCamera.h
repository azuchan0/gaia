#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraActor.h"
#include "GaiaExhibitionCamera.generated.h"

class AGaiaCreature;

UCLASS()
class PROJGAIA_API AGaiaExhibitionCamera : public ACameraActor
{
	GENERATED_BODY()

public:
	AGaiaExhibitionCamera();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Exhibition")
	float OrbitDuration = 14.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Exhibition")
	float FollowDuration = 14.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Exhibition")
	float OrbitSpeedDegPerSec = 6.f;

	UFUNCTION(BlueprintPure, Category = "Gaia|Exhibition")
	AGaiaCreature* GetFollowedCreature() const { return bFollowing ? Followed.Get() : nullptr; }

	UFUNCTION(BlueprintCallable, Category = "Gaia|Exhibition")
	void SetFocus(AGaiaCreature* Creature);

	UFUNCTION(BlueprintPure, Category = "Gaia|Exhibition")
	bool IsFocusLocked() const { return bLocked && Followed.IsValid(); }

	void AddZoom(float Delta);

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
