#pragma once
#include "CoreMinimal.h"
#include "AnimGraphNode_Base.h"
#include "AnimNode_SoccerPlantUC7667.h"
#include "AnimGraphNode_SoccerPlantUC7667.generated.h"

UCLASS()
class STRIDEEDITORUC75_API UAnimGraphNode_SoccerPlantUC7667 : public UAnimGraphNode_Base
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Settings")
    FAnimNode_SoccerPlantUC7667 Node;

    virtual FText GetNodeTitle(ENodeTitleType::Type TitleType) const override
    { return NSLOCTEXT("SoccerPlant", "Title7667", "Soccer Plant UC7667"); }
    virtual FText GetTooltipText() const override
    { return NSLOCTEXT("SoccerPlant", "Tip7667", "Human support leg IK. Connect after the kick Slot, before Output Pose."); }
    virtual FString GetNodeCategory() const override { return TEXT("Soccer"); }
};
