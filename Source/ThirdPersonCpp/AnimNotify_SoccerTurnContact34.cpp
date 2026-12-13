#include "AnimNotify_SoccerTurnContact34.h"
#include "SoccerAICharacter.h"
#include "ThirdPersonCppCharacter.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Animation/AnimInstance.h"
#include "HAL/ConsoleManager.h"
#include "CoreGlobals.h"
#include "SoccerTraceBridge83.h"
#if WITH_EDITOR
#include "Misc/OutputDeviceRedirector.h"

namespace SoccerNativeTrace82
{
    void Emit(const TCHAR* Phase, USkeletalMeshComponent* Mesh, UAnimMontage* Montage, int32 InstanceId)
    {
        if(!IsValid(Mesh)||!IsValid(Montage)||!GLog)return;
        IConsoleManager& Manager=IConsoleManager::Get();
        const IConsoleVariable* Gate=Manager.FindConsoleVariable(TEXT("Soccer.Trace82.Enabled"));
        if(!Gate||Gate->GetInt()==0)return;
        // Direct console callback: no dependency on the optional editor plugin.
        IConsoleObject* Object=Manager.FindConsoleObject(TEXT("Soccer.TraceNotify82"));
        IConsoleCommand* Command=Object?Object->AsCommand():nullptr;
        if(!Command)return;
        TArray<FString> Args;Args.Add(Phase);Args.Add(Mesh->GetPathName());
        Args.Add(Montage->GetPathName());Args.Add(FString::FromInt(InstanceId));
        Command->Execute(Args,Mesh->GetWorld(),*GLog);
    }
}
#endif


namespace SoccerDeferredContactUC1
{
    TAutoConsoleVariable<int32> Enabled(TEXT("Soccer.UC1.Enabled"), 1,
        TEXT("1: dispatch native turn contacts after actor tick (UC1). 0: original immediate contact. Change between matches."), ECVF_Default);
    FDelegateHandle PostTickHandle, CleanupHandle;

    struct FRequest
    {
        TWeakObjectPtr<UWorld> World;
        TWeakObjectPtr<USkeletalMeshComponent> Mesh;
        TWeakObjectPtr<AActor> Owner;
        TWeakObjectPtr<UAnimInstance> Anim;
        TWeakObjectPtr<UAnimMontage> Montage;
        int32 Instance = INDEX_NONE;
        uint64 Frame = 0;
        float Position = 0.f;
        FVector LocalFeet[4];
    };
    TArray<FRequest> Pending;

    bool ReadFeet(USkeletalMeshComponent* Mesh, FVector* Out)
    {
        if (!IsValid(Mesh)) return false;
        const FName Names[] = { FName(TEXT("LeftFoot")), FName(TEXT("LeftToeBase")),
                                FName(TEXT("RightFoot")), FName(TEXT("RightToeBase")) };
        const FName Alt[] = { FName(TEXT("foot_l")), FName(TEXT("ball_l")),
                              FName(TEXT("foot_r")), FName(TEXT("ball_r")) };
        const FTransform MeshTransform = Mesh->GetComponentTransform();
        for (int32 Index = 0; Index < 4; ++Index)
        {
            const FName Bone = Mesh->GetBoneIndex(Names[Index]) != INDEX_NONE ? Names[Index] : Alt[Index];
            if (Mesh->GetBoneIndex(Bone) == INDEX_NONE) return false;
            Out[Index] = MeshTransform.InverseTransformPosition(Mesh->GetBoneLocation(Bone));
            if (Out[Index].ContainsNaN()) return false;
        }
        return true;
    }

    void Cleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources)
    {
        Pending.RemoveAll([World](const FRequest& Request) { return !Request.World.IsValid() || Request.World.Get() == World; });
    }

    void PostActorTick(UWorld* World, ELevelTick TickType, float DeltaSeconds)
    {
        if (!IsInGameThread() || !IsValid(World) || !World->IsGameWorld()) return;
        // Remove before calling game logic; a handler can cancel or start another action.
        TArray<FRequest> Work;
        for (int32 Index = 0; Index < Pending.Num(); )
        {
            if (!Pending[Index].World.IsValid()) { Pending.RemoveAt(Index); continue; }
            if (Pending[Index].World.Get() != World) { ++Index; continue; }
            Work.Add(Pending[Index]);
            Pending.RemoveAt(Index);
        }
        for (const FRequest& Request : Work)
        {
            USkeletalMeshComponent* Mesh = Request.Mesh.Get();
            AActor* Owner = Request.Owner.Get();
            UAnimMontage* Montage = Request.Montage.Get();
            UAnimInstance* Anim = Request.Anim.Get();
            if (!IsValid(Mesh) || !IsValid(Owner) || !IsValid(Montage) || !IsValid(Anim) ||
                Mesh->GetWorld() != World || Mesh->GetOwner() != Owner || Mesh->GetAnimInstance() != Anim)
            {
                UE_LOG(LogTemp, Display, TEXT("[UC1] DROP inst=%d reason=IDENTITY"), Request.Instance);
                continue; // existing action cleanup remains responsible for invalid objects
            }
            FAnimMontageInstance* Instance = Anim->GetActiveInstanceForMontage(Montage);
            const float Position = Instance ? Anim->Montage_GetPosition(Montage) : -1.f;
            const float Advance = Position - Request.Position;
            float PoseDelta = 0.f;
            FVector Current[4];
            const bool bFeet = ReadFeet(Mesh, Current);
            if (bFeet)
                for (int32 Index = 0; Index < 4; ++Index)
                    PoseDelta = FMath::Max(PoseDelta, FVector::Dist(Current[Index], Request.LocalFeet[Index]));
            const TCHAR* Reason = TEXT("OK");
            if (Request.Frame != GFrameCounter || TickType == LEVELTICK_TimeOnly || TickType == LEVELTICK_ViewportsOnly)
                Reason = TEXT("FRAME_EXPIRED");
            else if (!Instance || Instance->GetInstanceID() != Request.Instance || !Anim->Montage_IsPlaying(Montage))
                Reason = TEXT("MONTAGE_CHANGED");
            else if (!FMath::IsFinite(DeltaSeconds) || DeltaSeconds <= 0.f || DeltaSeconds > .075f)
                Reason = TEXT("FRAME_TOO_LONG");
            else if (!FMath::IsFinite(Advance) || Advance < -.001f || Advance > .12f)
                Reason = TEXT("MARKER_WINDOW");
            else if (!bFeet || PoseDelta <= .05f)
                Reason = TEXT("POSE_NOT_CHANGED");
            const bool bReady = FCString::Strcmp(Reason, TEXT("OK")) == 0;
            UE_LOG(LogTemp, Display, TEXT("[UC1] %s actor=%s inst=%d frame=%llu pos=%.1f advance=%.1f pose=%.2f dt=%.1f why=%s"),
                bReady ? TEXT("DISPATCH") : TEXT("DROP"), *GetNameSafe(Owner), Request.Instance,
                static_cast<unsigned long long>(GFrameCounter), Position*1000.f, Advance*1000.f, PoseDelta, DeltaSeconds*1000.f, Reason);
            SOCCER_TRACE_EVENT83(Owner,0,Request.Instance,bReady?TEXT("UC1_DISPATCH"):TEXT("UC1_DROP"),
                FString::Printf(TEXT("reason=%s receiptS=%.6f positionS=%.6f advanceS=%.6f poseDeltaCm=%.6f dtS=%.6f"),
                    Reason,Request.Position,Position,Advance,PoseDelta,DeltaSeconds));
#if WITH_EDITOR
            if (bReady) SoccerNativeTrace82::Emit(TEXT("before"), Mesh, Montage, Request.Instance);
#endif
            // The original handlers recheck active instance, possession, game rules and contact.
            if (ASoccerAICharacter* Bot = Cast<ASoccerAICharacter>(Owner))
                Bot->HandleTurnContactNotify34(Mesh, Montage, Request.Instance, true, bReady);
            else if (AThirdPersonCppCharacter* Human = Cast<AThirdPersonCppCharacter>(Owner))
                Human->HandleHumanTurnContactNotify34(Mesh, Montage, Request.Instance, true, bReady);
#if WITH_EDITOR
            if (bReady) SoccerNativeTrace82::Emit(TEXT("after"), Mesh, Montage, Request.Instance);
#endif
        }
    }
}

void UAnimNotify_SoccerTurnContact34::StartupUC1()
{
    using namespace SoccerDeferredContactUC1;
    if (!PostTickHandle.IsValid()) PostTickHandle = FWorldDelegates::OnWorldPostActorTick.AddStatic(&PostActorTick);
    if (!CleanupHandle.IsValid()) CleanupHandle = FWorldDelegates::OnWorldCleanup.AddStatic(&Cleanup);
}

void UAnimNotify_SoccerTurnContact34::ShutdownUC1()
{
    using namespace SoccerDeferredContactUC1;
    FWorldDelegates::OnWorldPostActorTick.Remove(PostTickHandle);
    FWorldDelegates::OnWorldCleanup.Remove(CleanupHandle);
    PostTickHandle.Reset(); CleanupHandle.Reset(); Pending.Reset();
}

bool UAnimNotify_SoccerTurnContact34::IsDeferredContactEnabledUC1()
{
    return SoccerDeferredContactUC1::Enabled.GetValueOnGameThread() != 0;
}

bool UAnimNotify_SoccerTurnContact34::QueueContactUC1(USkeletalMeshComponent* Mesh, UAnimMontage* Montage, int32 InstanceId)
{
    using namespace SoccerDeferredContactUC1;
    if (!IsInGameThread() || !PostTickHandle.IsValid() || !IsValid(Mesh) || !IsValid(Montage) ||
        !IsValid(Mesh->GetWorld()) || !IsValid(Mesh->GetOwner()) || InstanceId == INDEX_NONE) return false;
    UAnimInstance* Anim = Mesh->GetAnimInstance();
    FAnimMontageInstance* Instance = IsValid(Anim) ? Anim->GetActiveInstanceForMontage(Montage) : nullptr;
    if (!Instance || Instance->GetInstanceID() != InstanceId) return false;
    for (const FRequest& Existing : Pending)
        if (Existing.Mesh.Get() == Mesh && Existing.Anim.Get() == Anim && Existing.Montage.Get() == Montage && Existing.Instance == InstanceId)
            return true; // duplicate marker cannot schedule a second impulse
    FRequest Request;
    Request.World = Mesh->GetWorld(); Request.Mesh = Mesh; Request.Owner = Mesh->GetOwner();
    Request.Anim = Anim; Request.Montage = Montage; Request.Instance = InstanceId;
    Request.Frame = GFrameCounter; Request.Position = Anim->Montage_GetPosition(Montage);
    if (!FMath::IsFinite(Request.Position) || !ReadFeet(Mesh, Request.LocalFeet)) return false;
    Pending.Add(Request);
    UE_LOG(LogTemp, Display, TEXT("[UC1] QUEUE actor=%s inst=%d frame=%llu pos=%.1f"),
        *GetNameSafe(Mesh->GetOwner()), InstanceId, static_cast<unsigned long long>(Request.Frame), Request.Position*1000.f);
    return true;
}

UAnimNotify_SoccerTurnContact34::UAnimNotify_SoccerTurnContact34(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    bIsNativeBranchingPoint = true;
}

FString UAnimNotify_SoccerTurnContact34::GetNotifyName_Implementation() const
{
    return TEXT("Soccer Turn Contact 34");
}

void UAnimNotify_SoccerTurnContact34::BranchingPointNotify(FBranchingPointNotifyPayload& BranchingPointPayload)
{
    if (!IsInGameThread()) return;
    USkeletalMeshComponent* NotifyMesh = BranchingPointPayload.SkelMeshComponent;
    UAnimMontage* NotifyMontage = Cast<UAnimMontage>(BranchingPointPayload.SequenceAsset);
    if (!IsValid(NotifyMesh) || !IsValid(NotifyMontage) ||
        !NotifyMesh->GetWorld() || !NotifyMesh->GetWorld()->IsGameWorld()) return;
#if WITH_EDITOR
    const bool bImmediateUC1 = !IsDeferredContactEnabledUC1();
    SoccerNativeTrace82::Emit(bImmediateUC1 ? TEXT("before") : TEXT("receipt"), NotifyMesh, NotifyMontage, BranchingPointPayload.MontageInstanceID);
#endif
    if (ASoccerAICharacter* Bot34 = Cast<ASoccerAICharacter>(NotifyMesh->GetOwner()))
        Bot34->HandleTurnContactNotify34(NotifyMesh, NotifyMontage, BranchingPointPayload.MontageInstanceID);
    else if (AThirdPersonCppCharacter* Human34 = Cast<AThirdPersonCppCharacter>(NotifyMesh->GetOwner()))
        Human34->HandleHumanTurnContactNotify34(NotifyMesh, NotifyMontage, BranchingPointPayload.MontageInstanceID);
#if WITH_EDITOR
    if (bImmediateUC1) SoccerNativeTrace82::Emit(TEXT("after"), NotifyMesh, NotifyMontage, BranchingPointPayload.MontageInstanceID);
#endif
}

float UAnimNotify_SoccerTurnContact34::ResolveImpactDelay(UAnimMontage* Montage,
    bool bEnabled, float Legacy, bool& bOutNotify, float& OutMarkerTime)
{
    bOutNotify = false;
    OutMarkerTime = -1.f;
    if (!bEnabled || !IsValid(Montage) ||
        !FMath::IsFinite(Montage->RateScale) || Montage->RateScale <= KINDA_SMALL_NUMBER)
        return Legacy;
    int32 MarkerCount = 0;
    float MarkerTime = -1.f;
    for (const FAnimNotifyEvent& Event : Montage->Notifies)
    {
        if (Cast<UAnimNotify_SoccerTurnContact34>(Event.Notify))
        {
            ++MarkerCount;
            MarkerTime = Event.GetTriggerTime();
        }
    }
    // A marker at zero can run before the montage instance is captured.
    // Reject ambiguous, non-finite and end-of-montage markers as well.
    if (MarkerCount != 1 || !FMath::IsFinite(MarkerTime) ||
        MarkerTime < 0.020f || MarkerTime >= Montage->GetPlayLength() - 0.005f)
        return Legacy;
    OutMarkerTime = MarkerTime;
    bOutNotify = true;
    return MarkerTime / Montage->RateScale;
}
