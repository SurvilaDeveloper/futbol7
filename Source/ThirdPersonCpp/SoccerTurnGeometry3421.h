#pragma once

#include "CoreMinimal.h"

class AActor;
class USkeletalMeshComponent;
class UAnimMontage;

// Read-only authored-pose and cached-pose audit. Designed for both human and AI.
// No collision, animation playback, bone refresh or movement is performed here.
namespace SoccerTurnGeometry3421
{
    // Points: left foot, left toe, right foot, right toe. Editor source data only.
    bool SampleContactLocal(const AActor* Owner, USkeletalMeshComponent* TurnMesh,
        UAnimMontage* Montage, float Marker, FVector (&Out)[4]);
    bool ReportMontage(const AActor* Owner, USkeletalMeshComponent* TurnMesh,
        UAnimMontage* Montage, int32 Index);
    void ReportImpact(const AActor* Owner, USkeletalMeshComponent* TurnMesh,
        UAnimMontage* Montage, float Marker, uint32 TurnId, const FVector& BallWorld);
}
