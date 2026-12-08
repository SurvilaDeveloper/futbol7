#include "SoccerLocomotionGeometry34224.h"
#include "SoccerTurnPlanner3422.h"
#include "AnimNotifyState_SoccerLocomotionContact.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"

namespace SoccerLocomotionGeometry34224
{
    float Wrap(float Time, float Length)
    {
        if (Length <= SMALL_NUMBER || !FMath::IsFinite(Time)) return 0.f;
        const float R = FMath::Fmod(Time, Length);
        return R < 0.f ? R + Length : R;
    }
    int32 Mask(const FClip& Clip, float Phase)
    {
        if (!Clip.bLoopContinuous && (Phase<0.f || Phase>=Clip.Length)) return 0;
        Phase = Wrap(Phase, Clip.Length);
        int32 Result = 0;
        for (const auto& W : Clip.Windows)
            if (Phase >= W.Start && Phase < W.End) Result |= 1 << W.Side;
        return Result;
    }
    bool Sample(const FClip& Clip, float Phase, FPose& Out)
    {
        if (!Clip.bValid || Clip.Poses.Num() < 2 || Clip.Length <= SMALL_NUMBER) return false;
        if (!Clip.bLoopContinuous && (Phase<0.f || Phase>=Clip.Length)) return false;
        const float Index = Wrap(Phase, Clip.Length) / Clip.Length * (Clip.Poses.Num() - 1);
        const int32 I = FMath::Clamp(FMath::FloorToInt(Index), 0, Clip.Poses.Num()-2);
        const float A = FMath::Clamp(Index-I, 0.f, 1.f);
        for (int32 P=0; P<4; ++P) Out.Point[P] = FMath::Lerp(Clip.Poses[I].Point[P], Clip.Poses[I+1].Point[P], A);
        return true;
    }
    FFit Fit(const FClip& Clip, const FPose& LiveMesh, int32 RequiredMask)
    {
        FFit Result;
        if (!Clip.bValid || Clip.Poses.Num()<2) return Result;
        const int32 N = Clip.Poses.Num()-1;
        TArray<float> Errors;
        Errors.Init(-1.f,N);
        for (int32 I=0; I<N; ++I)
        {
            const float T = Clip.Length*I/N;
            if ((Mask(Clip,T)&RequiredMask) != RequiredMask) continue;
            float Sum=0.f;
            for (int32 P=0;P<4;++P) Sum += (LiveMesh.Point[P]-Clip.Poses[I].Point[P]).SizeSquared();
            const float E=FMath::Sqrt(Sum*.25f);
            if (!FMath::IsFinite(E)) continue;
            Errors[I]=E;
            if (Result.Error<0.f || E<Result.Error) { Result.Error=E; Result.Phase=T; }
        }
        if (Result.Phase<0.f) return Result;
        for (int32 I=0;I<N;++I)
        {
            if (Errors[I]<0.f) continue;
            const float D=FMath::Abs(Clip.Length*I/N-Result.Phase);
            if ((Clip.bLoopContinuous ? FMath::Min(D,Clip.Length-D) : D)<.08f) continue;
            if (Result.Alternative<0.f || Errors[I]<Result.Alternative) Result.Alternative=Errors[I];
        }
        Result.bAmbiguous=Result.Alternative>=0.f && Result.Alternative<=Result.Error+3.f;
        return Result;
    }
    FSweep Sweep(const FVector& Ball0, const FVector& Foot0, const FVector& Toe0,
        const FVector& Ball1, const FVector& Foot1, const FVector& Toe1)
    {
        FSweep Result;
        // All interpolation is relative to the moving ball. The distance function is
        // Lipschitz with max endpoint relative displacement; Bound is the sampling error bound.
        const FVector F0=Foot0-Ball0, F1=Foot1-Ball1, T0=Toe0-Ball0, T1=Toe1-Ball1;
        const float Span=FMath::Max((F1-F0).Size(),(T1-T0).Size());
        if (!FMath::IsFinite(Span)) return Result;
        const int32 N=FMath::Clamp(FMath::CeilToInt(Span/2.f), 8, 64);
        Result.Bound=Span/(2.f*N);
        for (int32 I=0;I<=N;++I)
        {
            const float A=static_cast<float>(I)/N;
            const float D=SoccerTurnPlanner3422::SegmentDistance(FVector::ZeroVector,FMath::Lerp(F0,F1,A),FMath::Lerp(T0,T1,A));
            if (FMath::IsFinite(D) && (Result.Distance<0.f || D<Result.Distance)) { Result.Distance=D; Result.Alpha=A; }
        }
        return Result;
    }
    FOpportunity Predict(const FClip& Clip, float Phase, float Rate, const FTransform& MeshWorld,
        const FVector& Forward, const FVector& PlayerVelocity, float FloorZ,
        const TArray<FSoccerBallTrajectorySample>& BallSamples, float Horizon, float MaxHeight, float MinAdvance)
    {
        FOpportunity Result;
        if (!Clip.bValid || Rate<=0.f || Horizon<=0.f) return Result;
        const int32 N=FMath::CeilToInt(Horizon*120.f);
        for (int32 I=0;I<=N;++I)
        {
            const float T=Horizon*I/N, P=Phase+Rate*T;
            const int32 M=Mask(Clip,P);
            if (!M) continue;
            FPose Pose, Prev;
            if (!Sample(Clip,P,Pose) || !Sample(Clip,P-Rate/120.f,Prev)) continue;
            FVector B;
            if (!SoccerTurnPlanner3422::SampleBall(BallSamples,T,B)) break;
            for (int32 Side=0;Side<2;++Side)
            {
                if (!(M&(1<<Side))) continue;
                const int32 J=2*Side;
                const FVector F=MeshWorld.TransformPosition(Pose.Point[J]);
                const FVector Toe=MeshWorld.TransformPosition(Pose.Point[J+1]);
                const FVector Old=MeshWorld.TransformPosition((Prev.Point[J]+Prev.Point[J+1])*.5f);
                const float Adv=120.f*FVector::DotProduct((F+Toe)*.5f-Old,Forward);
                const float H=FMath::Min(F.Z,Toe.Z)-FloorZ;
                // Provisional geometry filters, not an actual contact or support test.
                if (Adv<MinAdvance || H<0.f || H>MaxHeight) continue;
                if (Result.Next<0.f) Result.Next=T;
                const FVector Move=PlayerVelocity*T;
                const float D=SoccerTurnPlanner3422::SegmentDistance(B,F+Move,Toe+Move);
                if (Result.Distance<0.f || D<Result.Distance)
                { Result.Distance=D; Result.BestTime=T; Result.Side=Side; Result.Advance=Adv; }
            }
        }
        return Result;
    }

#if WITH_EDITOR && WITH_EDITORONLY_DATA
    static bool RawPoint(UAnimSequence* Seq, const FReferenceSkeleton& Ref, int32 Bone, float T, FVector& Out)
    {
        const auto& Names=Seq->GetAnimationTrackNames();
        const auto& Tracks=Seq->GetRawAnimationData();
        const auto& RefPose=Ref.GetRefBonePose();
        FTransform Pose=FTransform::Identity;
        int32 Depth=0;
        while (Bone!=INDEX_NONE)
        {
            if (!RefPose.IsValidIndex(Bone) || ++Depth>RefPose.Num()) return false;
            FTransform Local=RefPose[Bone];
            const int32 Track=Names.IndexOfByKey(Ref.GetBoneName(Bone));
            if (Track!=INDEX_NONE)
            {
                if (!Tracks.IsValidIndex(Track) || Tracks[Track].PosKeys.Num()==0 || Tracks[Track].RotKeys.Num()==0) return false;
                Seq->GetBoneTransform(Local,Track,T,true);
            }
            if (Local.ContainsNaN()) return false;
            Pose=Pose*Local;
            const int32 Parent=Ref.GetParentIndex(Bone);
            if (Parent>=Bone) return false;
            Bone=Parent;
        }
        Out=Pose.GetLocation();
        return !Out.ContainsNaN();
    }
#endif
    bool Build(FClip& Out, UAnimSequenceBase* Source, USkeletalMeshComponent* InMesh, const AActor* InActor)
    {
        Out=FClip(); Out.Source=Source;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        UAnimSequence* Seq=Cast<UAnimSequence>(Source);
        if (!IsValid(Seq) || !IsValid(InMesh) || !IsValid(InMesh->SkeletalMesh) || !IsValid(InActor) ||
            !IsValid(Seq->GetSkeleton()) || Seq->GetSkeleton()!=InMesh->SkeletalMesh->GetSkeleton() ||
            Seq->IsValidAdditive() || Seq->HasRootMotion() || Seq->bForceRootLock ||
            Seq->GetRawAnimationData().Num()==0 || Seq->GetRawAnimationData().Num()!=Seq->GetAnimationTrackNames().Num()) return false;
        Out.Length=Seq->GetPlayLength();
        if (!FMath::IsFinite(Out.Length) || Out.Length<.04f || Out.Length>10.f) return false;
        for (const auto& Event : Seq->Notifies)
        {
            const auto* Notify=Cast<UAnimNotifyState_SoccerLocomotionContact>(Event.NotifyStateClass);
            if (!Notify) continue;
            FWindow W; W.Start=FMath::Clamp(Event.GetTriggerTime(),0.f,Out.Length);
            W.End=FMath::Clamp(Event.GetTriggerTime()+Event.GetDuration(),0.f,Out.Length);
            W.Side=Notify->Foot==ESoccerLocomotionContactFoot::Right ? 1 : 0;
            if (W.End>W.Start) Out.Windows.Add(W);
        }
        if (Out.Windows.Num()==0) return false;
        const FReferenceSkeleton& Ref=Seq->GetSkeleton()->GetReferenceSkeleton();
        const TCHAR* Names[4][2]={{TEXT("LeftFoot"),TEXT("foot_l")},{TEXT("LeftToeBase"),TEXT("ball_l")},{TEXT("RightFoot"),TEXT("foot_r")},{TEXT("RightToeBase"),TEXT("ball_r")}};
        int32 Bones[4];
        for (int32 P=0;P<4;++P)
        {
            Bones[P]=INDEX_NONE;
            for (int32 K=0;K<2;++K)
            {
                const FName Name(Names[P][K]);
                if (InMesh->GetBoneIndex(Name)!=INDEX_NONE && Ref.FindBoneIndex(Name)!=INDEX_NONE) { Bones[P]=Ref.FindBoneIndex(Name); break; }
            }
            if (Bones[P]==INDEX_NONE) return false;
        }
        const int32 N=FMath::CeilToInt(Out.Length*60.f);
        Out.Poses.SetNum(N+1);
        for (int32 I=0;I<=N;++I)
            for (int32 P=0;P<4;++P)
                if (!RawPoint(Seq,Ref,Bones[P],Out.Length*I/N,Out.Poses[I].Point[P])) { Out.Poses.Reset(); return false; }
        float Seam=0.f;
        for (int32 P=0;P<4;++P) Seam=FMath::Max(Seam,FVector::Dist(Out.Poses[0].Point[P],Out.Poses.Last().Point[P]));
        UE_LOG(LogTemp,Display,TEXT("[LocoGeo34224] SEAM %s d=%.1f"),*GetNameSafe(Seq),Seam);
        // A non-looping or discontinuous source cannot support a wrap forecast.
        Out.bLoopContinuous=Seam<=10.f;
        Out.bValid=true;
        UE_LOG(LogTemp,Display,TEXT("[LocoGeo34224] CLIP %s ms=%.1f n=%d w=%d"),*GetNameSafe(Seq),1000.f*Out.Length,N+1,Out.Windows.Num());
        const FTransform MeshWorld=InMesh->GetComponentTransform(), ActorWorld=InActor->GetActorTransform();
        for (int32 W=0;W<Out.Windows.Num();++W)
        {
            const auto& Window=Out.Windows[W];
            UE_LOG(LogTemp,Display,TEXT("[LocoGeo34224] WIN w=%d side=%d from=%.1f to=%.1f"),W,Window.Side,1000.f*Window.Start,1000.f*Window.End);
            const int32 Steps=FMath::Max(1,FMath::CeilToInt((Window.End-Window.Start)*60.f));
            for (int32 I=0;I<=Steps;++I)
            {
                const float T=FMath::Lerp(Window.Start,Window.End,static_cast<float>(I)/Steps);
                FPose Pose;
                if (T>=Out.Length) Pose=Out.Poses.Last();
                else Sample(Out,T,Pose);
                for (int32 P=0;P<4;++P)
                {
                    const FVector A=ActorWorld.InverseTransformPosition(MeshWorld.TransformPosition(Pose.Point[P]));
                    UE_LOG(LogTemp,Display,TEXT("[LocoGeo34224] RAW w=%d t=%.1f p=%d x=%.1f y=%.1f z=%.1f"),W,T*1000.f,P,A.X,A.Y,A.Z);
                }
            }
        }
        return true;
#else
        (void)InMesh; (void)InActor;
        return false;
#endif
    }
}
