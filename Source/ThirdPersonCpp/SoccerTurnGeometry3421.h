#pragma once

#include "CoreMinimal.h"

class AActor;
class USkeletalMeshComponent;
class UAnimMontage;

// Read-only authored-pose and cached-pose audit. Designed for both human and AI.
// No collision, animation playback, bone refresh or movement is performed here.
namespace SoccerTurnGeometry3421
{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    constexpr float ShotStepUC68711=.005f;
    const TCHAR* BuildShotUC68711(const AActor* Shooter,USkeletalMeshComponent* Mesh,
        UAnimMontage* Clip,float Rate,float Duration,TArray<FVector>& Points);
    bool ReadShotUC68711(const TArray<FVector>& Points,float Age,int32 SideOffset,FVector (&Pair)[2]);
#endif
    // Points: left foot, left toe, right foot, right toe. Editor source data only.
    bool SampleContactLocal(const AActor* Owner, USkeletalMeshComponent* TurnMesh,
        UAnimMontage* Montage, float Marker, FVector (&Out)[4]);
    bool ReportMontage(const AActor* Owner, USkeletalMeshComponent* TurnMesh,
        UAnimMontage* Montage, int32 Index);
    void ReportImpact(const AActor* Owner, USkeletalMeshComponent* TurnMesh,
        UAnimMontage* Montage, float Marker, uint32 TurnId, const FVector& BallWorld);
}
