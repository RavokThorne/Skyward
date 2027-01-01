#pragma once
#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Bake.generated.h"

// Editor only: saves the computed terrain as static meshes, so Nanite, distance fields and Lumen can use it.
UCLASS()
class USkyBake : public UObject
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Skyward") static int32 Run();
};
