#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "GaiaEdible.generated.h"

UINTERFACE(MinimalAPI, BlueprintType)
class UGaiaEdible : public UInterface
{
	GENERATED_BODY()
};

class PROJGAIA_API IGaiaEdible
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Gaia|Food")
	float Consume(AActor* Eater, float RequestedAmount);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Gaia|Food")
	bool IsEdible() const;
};
