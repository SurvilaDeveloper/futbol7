#include "AnimNode_SoccerPlantUC7667.h"
#include "ThirdPersonCppCharacter.h"
#include "SoccerPlantUC7667.h"
#include "SoccerFootUC76610.h"
#include "SoccerLiftUC7673.h"
#include "SoccerTraceBridge83.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"

void FAnimNode_SoccerPlantUC7667::Initialize_AnyThread(const FAnimationInitializeContext& Context)
{
    Support67=Instance67=INDEX_NONE;
    Kick610=Instance610=INDEX_NONE;
    Last610=FVector::ZeroVector;
    Report610=0;
    Status67=0;
    Source.Initialize(Context);
}
void FAnimNode_SoccerPlantUC7667::CacheBones_AnyThread(const FAnimationCacheBonesContext& Context)
{
    Source.CacheBones(Context);
    const FBoneContainer& Required67=Context.AnimInstanceProxy->GetRequiredBones();
    static const FName Names67[]={TEXT("LeftUpLeg"),TEXT("LeftLeg"),TEXT("LeftFoot"),TEXT("LeftToeBase"),
        TEXT("RightUpLeg"),TEXT("RightLeg"),TEXT("RightFoot"),TEXT("RightToeBase")};
    for (int32 I67=0;I67<8;++I67)
    {
        Chain67[I67].BoneName=Names67[I67];
        Chain67[I67].Initialize(Required67);
    }
}
void FAnimNode_SoccerPlantUC7667::Update_AnyThread(const FAnimationUpdateContext& Context)
{
    Source.Update(Context);
}
void FAnimNode_SoccerPlantUC7667::GatherDebugData(FNodeDebugData& DebugData)
{
    Source.GatherDebugData(DebugData);
}
void FAnimNode_SoccerPlantUC7667::PreUpdate(const UAnimInstance* InAnimInstance)
{
    Support67=Kick610=INDEX_NONE;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    const int32 Previous67=Status67;
    Status67=0;
    if (!InAnimInstance) return;
    auto* Player67=Cast<AThirdPersonCppCharacter>(InAnimInstance->GetOwningActor());
    if (!Player67 || !Player67->GetMesh() || Player67->GetMesh()->GetAnimInstance()!=InAnimInstance ||
        !Player67->GetCapsuleComponent()) return;
    if (Report610 && Instance610!=INDEX_NONE)
    {
        SOCCER_TRACE_EVENT83(Player67,0,Instance610,TEXT("HUMAN_UC76610_FOOT"),
            FString::Printf(TEXT("profile=%d phase=%d ms=%.3f mode=%d status=%d before=%.3f after=%.3f xy=%.3f lift=%.3f"),
            Profile610+1,Phase610,At610,Apply610?2:1,Report610,Before610,After610,
            (Last610-UpCS67*FVector::DotProduct(Last610,UpCS67)).Size(),FVector::DotProduct(Last610,UpCS67)));
    }
    if (Lift7673 && Report610 && Instance610!=INDEX_NONE)
    {
        SOCCER_TRACE_EVENT83(Player67,0,Instance610,TEXT("HUMAN_UC7673_FOOT"),
            FString::Printf(TEXT("profile=%d phase=%d ms=%.2f status=%d highest=%.2f lift=%.2f"),
                Profile610+1,Phase610,At610,Report610,Peak7673,FVector::DotProduct(Last610,UpCS67)));
    }
    Lift7673=false;
    Report610=0;
    const int32 Old610=Instance610;
    const bool OldApply610=Apply610;
    const float OldTime610=At610;
    Instance610=INDEX_NONE;
    FVector World610=FVector::ZeroVector;
    const FTransform Mesh67=Player67->GetMesh()->GetComponentTransform();
    if (!Mesh67.GetScale3D().Equals(FVector::OneVector,.001f)) { Last610=FVector::ZeroVector; return; }
    if (Player67->ReadFootUC76610(Instance610,Profile610,Phase610,At610,Dt610,Radius610,World610,Apply610,Lift7673,LiftEnabled7673))
    {
        if (Old610!=Instance610 || OldApply610!=Apply610 || At610<=OldTime610 || At610-OldTime610>55.f)
            Last610=FVector::ZeroVector;
        Target610=Phase610==SoccerFootUC76610::Live ? Mesh67.InverseTransformPosition(World610) :
            Mesh67.InverseTransformVectorNoScale(World610);
        if (Phase610 || !Last610.IsNearlyZero()) Kick610=Profile610%2;
    }
    else Last610=FVector::ZeroVector;
    FVector World67=FVector::ZeroVector;
    int32 Side67=INDEX_NONE;
    const bool PlantValid610=Player67->ReadPlantUC7667(Instance67,Previous67,Before67,After67,Move67,
        World67,Side67,Alpha67,Apply67);
    if (!PlantValid610 && Kick610==INDEX_NONE) return;
    AnchorCS67=Mesh67.InverseTransformPosition(World67);
    UpCS67=Mesh67.InverseTransformVectorNoScale(FVector::UpVector).GetSafeNormal();
    FloorCS67=Mesh67.InverseTransformPosition(Player67->GetActorLocation()-
        FVector::UpVector*Player67->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    if (PlantValid610) Support67=Side67;
#endif
}
void FAnimNode_SoccerPlantUC7667::Evaluate_AnyThread(FPoseContext& Output)
{
    Source.Evaluate(Output);
    if (Support67==0 || Support67==1) EvaluateLeg610(Output,Support67,false);
    if ((Kick610==0 || Kick610==1) && Kick610!=Support67) EvaluateLeg610(Output,Kick610,true);
}
void FAnimNode_SoccerPlantUC7667::EvaluateLeg610(FPoseContext& Output,int32 Side610,bool Striker610)
{
    const FVector Prior610=Last610;
    if (Striker610)
    {
        Last610=FVector::ZeroVector;
        Peak7673=-1.f;
        Before610=After610=-1.f;
        Report610=1;
    }
    else
    {
        Status67=1;
        Before67=After67=Move67=0.f;
    }
    auto& Pose67=Output.Pose;
    const FBoneContainer& Required67=Pose67.GetBoneContainer();
    const int32 Base67=Side610*4;
    for (int32 J67=Base67;J67<Base67+4;++J67)
        if (!Chain67[J67].IsValidToEvaluate(Required67)) return;
    const auto Thigh67=Chain67[Base67].GetCompactPoseIndex(Required67);
    const auto Shin67=Chain67[Base67+1].GetCompactPoseIndex(Required67);
    const auto Foot67=Chain67[Base67+2].GetCompactPoseIndex(Required67);
    const auto Toe67=Chain67[Base67+3].GetCompactPoseIndex(Required67);
    if (Pose67.GetParentBoneIndex(Shin67)!=Thigh67 || Pose67.GetParentBoneIndex(Foot67)!=Shin67 ||
        Pose67.GetParentBoneIndex(Toe67)!=Foot67) return;
    FTransform Parent67=FTransform::Identity;
    for (auto P67=Pose67.GetParentBoneIndex(Thigh67);P67.GetInt()!=INDEX_NONE;P67=Pose67.GetParentBoneIndex(P67))
        Parent67=Parent67*Pose67[P67];
    const FTransform A67=Pose67[Thigh67]*Parent67;
    const FTransform B67=Pose67[Shin67]*A67;
    const FTransform C67=Pose67[Foot67]*B67;
    const FVector H67=A67.GetLocation(),K67=B67.GetLocation(),F67=C67.GetLocation();
    const FVector T67=(Pose67[Toe67]*C67).GetLocation();
    FVector Delta67=FVector::ZeroVector;
    bool Raised7673=false;
    if (Striker610)
    {
        const bool Live610=Phase610==SoccerFootUC76610::Live;
        FVector Wanted610=Target610;
        if (Live610)
        {
            const FVector Error610=SoccerFootUC76610::Residual(Target610,F67,T67);
            Before610=After610=Error610.Size()-Radius610;
            Wanted610=Lift7673 ? SoccerLiftUC7673::Goal(Error610,UpCS67,Radius610) :
                SoccerFootUC76610::Goal(Error610,UpCS67,Radius610);
        }
        const float Top7673=FMath::Max(FVector::DotProduct(F67-FloorCS67,UpCS67),
            FVector::DotProduct(T67-FloorCS67,UpCS67));
        Peak7673=Top7673;
        Raised7673=Lift7673 || FVector::DotProduct(Prior610,UpCS67)>8.001f;
        Delta67=Raised7673 ? SoccerLiftUC7673::Step(Prior610,Wanted610,UpCS67,Dt610,Top7673,
            Phase610==SoccerFootUC76610::Release) :
            SoccerFootUC76610::Advance(Prior610,Wanted610,Dt610,Phase610==SoccerFootUC76610::Release);
        if (!Raised7673 && LiftEnabled7673)
        {
            const float Over7673=FVector::DotProduct(Delta67,UpCS67)-FMath::Max(0.f,40.f-Top7673);
            if (Over7673>0.f) Delta67-=UpCS67*Over7673;
        }
        if (Delta67.Size()<.02f) { Report610=2; return; }
        Report610=3;
    }
    else
    {
        const FVector Error67=AnchorCS67-T67;
        const FVector Flat67=Error67-UpCS67*FVector::DotProduct(Error67,UpCS67);
        const float Height67=FVector::DotProduct(T67-FloorCS67,UpCS67);
        Before67=After67=Flat67.Size();
        Status67=2;
        const float Shift67=SoccerPlantUC7667::Shift(Before67,Height67,Alpha67);
        if (!(Shift67>.001f)) return;
        Delta67=Flat67*(Shift67/Before67);
        Status67=3;
    }
    FVector NewK67,NewF67;
    if (!SoccerPlantUC7667::Solve(H67,K67,F67,Delta67,NewK67,NewF67,Raised7673)) return;
    const FQuat Upper67=FQuat::FindBetweenNormals((K67-H67).GetSafeNormal(),(NewK67-H67).GetSafeNormal())*A67.GetRotation();
    const FQuat Lower67=FQuat::FindBetweenNormals((F67-K67).GetSafeNormal(),(NewF67-NewK67).GetSafeNormal())*B67.GetRotation();
    const FQuat U67=(Parent67.GetRotation().Inverse()*Upper67).GetNormalized();
    const FQuat L67=(Upper67.Inverse()*Lower67).GetNormalized();
    const FQuat End67=(Lower67.Inverse()*C67.GetRotation()).GetNormalized();
    if (U67.ContainsNaN() || L67.ContainsNaN() || End67.ContainsNaN()) return;
    if (Striker610)
    {
        const FVector Applied610=NewF67-F67;
        if (Phase610==SoccerFootUC76610::Live)
        {
            After610=SoccerFootUC76610::Residual(Target610,NewF67,T67+Applied610).Size()-Radius610;
            // Never trade a covered pose for a miss or steer away from the live target.
            if (After610>Before610+.001f)
            {
                Report610=2;
                After610=Before610;
                return;
            }
        }
        Peak7673+=FVector::DotProduct(Applied610,UpCS67);
        Last610=Applied610;
        Report610=Apply610?5:4;
        if (!Apply610) return;
    }
    else
    {
        Move67=(NewF67-F67).Size();
        const FVector Remaining67=AnchorCS67-T67-(NewF67-F67);
        After67=(Remaining67-UpCS67*FVector::DotProduct(Remaining67,UpCS67)).Size();
        Status67=4;
        if (!Apply67) return;
        Status67=5;
    }
    Pose67[Thigh67].SetRotation(U67);
    Pose67[Shin67].SetRotation(L67);
    Pose67[Foot67].SetRotation(End67);
}
