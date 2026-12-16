// Projet GAIA - Interface "comestible" : tout acteur qui peut etre mange (plantes, carcasses...).
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "GaiaEdible.generated.h"

UINTERFACE(MinimalAPI, BlueprintType)
class UGaiaEdible : public UInterface
{
	GENERATED_BODY()
};

/**
 * Communication Faune -> Flore sans dependance directe : la creature ne connait que cette interface.
 * Un Blueprint peut l'implementer (ex. fruit ramassable) sans toucher au C++.
 */
class PROJGAIA_API IGaiaEdible
{
	GENERATED_BODY()

public:
	/** Preleve jusqu'a RequestedAmount de nourriture. Retourne la quantite reellement obtenue. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Gaia|Nourriture")
	float Consume(AActor* Eater, float RequestedAmount);

	/** Vrai s'il reste quelque chose a manger. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Gaia|Nourriture")
	bool IsEdible() const;
};
