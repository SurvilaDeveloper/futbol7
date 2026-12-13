#pragma once
#include "CoreMinimal.h"


namespace SoccerBlueprintExport2
{
    void Run(const FString& OutputFolder = FString());
    void RunAnimationBlueprints(const FString& OutputFolder = FString());
    void RunAnimationAssets(const FString& OutputFolder = FString());
}
