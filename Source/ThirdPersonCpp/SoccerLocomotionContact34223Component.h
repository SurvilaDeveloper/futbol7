#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AnimNotifyState_SoccerLocomotionContact.h"
#include "SoccerLocomotionContact34223Component.generated.h"

class ASoccerBall;
class USkeletalMeshComponent;
class UAnimSequenceBase;

// Per-character observer. No changes to animation, movement, physics or orders.
UCLASS(ClassGroup=(Soccer), meta=(BlueprintSpawnableComponent))
class THIRDPERSONCPP_API USoccerLocomotionContact34223Component : public UActorComponent
{
    GENERATED_BODY()
public:
    USoccerLocomotionContact34223Component();

    UPROPERTY(EditAnywhere, Category = "Soccer|Locomotion Contact 34223")
    bool bLogLocomotionContact34223 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Locomotion Contact 34223", meta=(ClampMin="50.0"))
    float LogBallDistance34223 = 400.f;

    void SetObservedBall34223(ASoccerBall* InBall);
    void ObserveWindow34223(USkeletalMeshComponent* InMesh, UAnimSequenceBase* Animation,
        UAnimNotifyState_SoccerLocomotionContact* Notify, ESoccerLocomotionContactFoot Foot, bool bBegin);
    void CloseWindow34223(USkeletalMeshComponent* InMesh, UAnimSequenceBase* Animation,
        UAnimNotifyState_SoccerLocomotionContact* Notify);

    // Ages of callback evidence in frames: -1 means no recent active window.
    // Age 1 is deliberately exposed as uncertain, not treated as contact authorization.
    void ReadWindowEvidence34223(int32& OutLeftAge, int32& OutRightAge) const;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
        FActorComponentTickFunction* ThisTickFunction) override;

private:
    struct FWindow34223
    {
        TWeakObjectPtr<UAnimSequenceBase> Animation;
        TWeakObjectPtr<UAnimNotifyState_SoccerLocomotionContact> Notify;
        ESoccerLocomotionContactFoot Foot = ESoccerLocomotionContactFoot::Left;
        uint64 LastFrame = 0;
        float FirstTime = 0.f;
        uint32 Id = 0;
        bool bReported = false;
        bool bSawBegin = false;
        int32 SampleCount = 0;
    };
    struct FFootSample34223
    {
        FVector MidWorld = FVector::ZeroVector;
        FVector MidLocal = FVector::ZeroVector;
        float Time = 0.f;
        bool bValid = false;
    };
    TWeakObjectPtr<USkeletalMeshComponent> ObservedMesh34223;
    TWeakObjectPtr<ASoccerBall> ObservedBall34223;
    TArray<FWindow34223> Windows34223;
    FFootSample34223 PreviousFeet34223[2];
    uint32 Serial34223 = 0;
    bool IsNearObservedBall34223() const;
    void ReportOpen34223(FWindow34223& Window);
    void CloseAt34223(int32 Index, const TCHAR* Reason);
    void Clear34223(const TCHAR* Reason);
};
