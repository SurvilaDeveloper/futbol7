#pragma once
#include "CoreMinimal.h"
#include "AnimGraphNode_Base.h"
#include "AnimNode_SoccerStrideUC75.h"
#include "AnimGraphNode_SoccerStrideUC75.generated.h"

UCLASS()
class STRIDEEDITORUC75_API UAnimGraphNode_SoccerStrideUC75 : public UAnimGraphNode_Base
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Settings")
    FAnimNode_SoccerStrideUC75 Node;

    virtual FText GetNodeTitle(ENodeTitleType::Type TitleType) const override
    { return NSLOCTEXT("SoccerStride", "Title75", "Soccer Stride UC75"); }
    virtual FText GetTooltipText() const override
    { return NSLOCTEXT("SoccerStride", "Tooltip75", "Human locomotion stride adjustment. Default off."); }
    virtual FString GetNodeCategory() const override { return TEXT("Soccer"); }
};
