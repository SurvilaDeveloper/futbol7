#include "SoccerLocomotionTiming342241.h"
#include "SoccerTurnPlanner3422.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "Animation/BlendSpaceBase.h"

namespace SoccerLocomotionTiming342241
{
    namespace
    {
        // UE4's protected static accessor is intended for derived types accessing
        // an instance. No cast to a derived UObject and no new AnimInstance required.
        // It completes outstanding evaluation on the game thread before proxy access.
        struct FProxyReader : public UAnimInstance
        {
            static FAnimInstanceProxy* Read(UAnimInstance* Instance)
            {
                return GetProxyOnGameThreadStatic<FAnimInstanceProxy>(Instance);
            }
        };
        struct FPlayers
        {
            const FAnimTickRecord* Best = nullptr;
            float Other = 0.f;
            void Consider(const FAnimTickRecord& R)
            {
                const float W=R.EffectiveBlendWeight;
                if (!R.SourceAsset || !FMath::IsFinite(W) || W<=.001f) return;
                // Do not count the same player twice if exposed in two arrays.
                if (Best && Best->SourceAsset==R.SourceAsset && Best->TimeAccumulator && Best->TimeAccumulator==R.TimeAccumulator) return;
                if (!Best || W>Best->EffectiveBlendWeight)
                {
                    if (Best) Other+=Best->EffectiveBlendWeight;
                    Best=&R;
                }
                else Other+=W;
            }
        };
        // UE4 changed sync-group storage from an indexed array to a named map.
        // Prefer the map when the engine exposes it; otherwise use the array.
        template<class P> auto ReadGroups(P& Proxy, FPlayers& Players, int)
            -> decltype(Proxy.GetSyncGroupMapRead(), bool())
        {
            for (const auto& Group : Proxy.GetSyncGroupMapRead())
                for (const auto& Record : Group.Value.ActivePlayers) Players.Consider(Record);
            return true;
        }
        template<class P> auto ReadGroups(P& Proxy, FPlayers& Players, long)
            -> decltype(Proxy.GetSyncGroupRead(), bool())
        {
            for (const auto& Group : Proxy.GetSyncGroupRead())
                for (const auto& Record : Group.ActivePlayers) Players.Consider(Record);
            return true;
        }
        template<class P> bool ReadGroups(P&, FPlayers&, ...) { return false; }
        template<class P> auto ReadUngrouped(P& Proxy, FPlayers& Players, int)
            -> decltype(Proxy.GetUngroupedActivePlayersRead(), bool())
        {
            for (const auto& Record : Proxy.GetUngroupedActivePlayersRead()) Players.Consider(Record);
            return true;
        }
        template<class P> bool ReadUngrouped(P&, FPlayers&, ...) { return false; }
        bool Append(FClock& Out,UAnimSequence* Seq,int32 Index,float Phase,float Weight)
        {
            if (!IsValid(Seq) || !FMath::IsFinite(Phase) || !FMath::IsFinite(Weight) || Weight<=0.f) return false;
            const float L=Seq->GetPlayLength();
            if (!FMath::IsFinite(L) || L<.04f || Phase<-.001f || Phase>L+.001f) return false;
            FClockSample S; S.Source=Seq; S.Index=Index; S.Length=L;
            S.Phase=FMath::Clamp(Phase,0.f,L); S.Weight=Weight;
            Out.Samples.Add(S); return true;
        }
    }
    bool ReadClock(UAnimInstance* Instance, uint64 Frame, float Now, FClock& Out)
    {
        Out=FClock();
        if (!IsInGameThread() || !IsValid(Instance)) return false;
        FAnimInstanceProxy* Proxy=FProxyReader::Read(Instance);
        if (!Proxy) return false;
        FPlayers Players;
        const bool bGroups=ReadGroups(*Proxy,Players,0);
        const bool bUngrouped=ReadUngrouped(*Proxy,Players,0);
        if (!bGroups || !bUngrouped || !Players.Best) return false;
        const auto& R=*Players.Best;
        if (!R.TimeAccumulator) return false;
        Out.Instance=Instance; Out.Player=R.SourceAsset;
        Out.PlayerKey=reinterpret_cast<UPTRINT>(R.TimeAccumulator);
        Out.Frame=Frame; Out.Time=Now; Out.NodeWeight=R.EffectiveBlendWeight;
        Out.OtherWeight=Players.Other; Out.ConfiguredRate=R.PlayRateMultiplier; Out.bLoop=R.bLooping;
        if (Cast<UBlendSpaceBase>(R.SourceAsset))
        {
            Out.bBlend=true;
            if (!R.BlendSpace.BlendSampleDataCache) return false;
            for (const auto& S : *R.BlendSpace.BlendSampleDataCache)
            {
                if (!FMath::IsFinite(S.TotalWeight)) return false;
                if (S.TotalWeight<=.001f) continue;
                if (!Append(Out,S.Animation,S.SampleDataIndex,S.Time,S.TotalWeight)) return false;
                Out.bPerBone |= S.PerBoneBlendData.Num()>0;
            }
        }
        else if (UAnimSequence* Seq=Cast<UAnimSequence>(R.SourceAsset))
        {
            if (!Append(Out,Seq,INDEX_NONE,*R.TimeAccumulator,1.f)) return false;
        }
        else return false;
        return Out.Samples.Num()>0;
    }
    const FClockSample* FindSample(const FClock& Clock,const FClockSample& Sample)
    {
        for (const auto& S:Clock.Samples)
            if (S.Source.IsValid() && S.Source==Sample.Source && S.Index==Sample.Index) return &S;
        return nullptr;
    }
    bool SamePlayer(const FClock& A,const FClock& B)
    {
        return A.Instance.IsValid() && A.Player.IsValid() && A.Instance==B.Instance && A.Player==B.Player &&
            A.PlayerKey!=0 && A.PlayerKey==B.PlayerKey && A.bLoop==B.bLoop && A.bPerBone==B.bPerBone;
    }
    // A source/weight change invalidates the constant-weight model; it is not a
    // gameplay rejection. Record phase discontinuities separately from mixing.
    int32 Continuity(const FClock& From,const FClock& To,float Dt)
    {
        if (!SamePlayer(From,To) || To.NodeWeight<.90f || To.OtherWeight>.10f ||
            FMath::Abs(From.NodeWeight-To.NodeWeight)>.10f || From.Samples.Num()!=To.Samples.Num()) return 1;
        float WeightChange=0.f;
        for (const auto& S:From.Samples)
        {
            const auto* T=FindSample(To,S);
            if (!T) return 1;
            WeightChange+=FMath::Abs(S.Weight-T->Weight);
        }
        if (WeightChange>.15f) return 1;
        for (const auto& S:From.Samples)
        {
            const auto* T=FindSample(To,S);
            if (T->Rate<0.f || S.Rate<0.f) return 2;
            const float Error=SoccerLocomotionTiming342241::PhaseError(S.Phase+S.Rate*Dt,T->Phase,S.Length,From.bLoop);
            if (Error<0.f || Error>.05f) return 2;
        }
        return 0;
    }
    float MeasuredRate(float Previous,float Current,float Length,float Dt,bool bLoop)
    {
        if (!FMath::IsFinite(Previous) || !FMath::IsFinite(Current) || !FMath::IsFinite(Length) ||
            !FMath::IsFinite(Dt) || Dt<=SMALL_NUMBER || Dt>.12f || Length<.04f ||
            Previous<0.f || Current<0.f || Previous>Length+.001f || Current>Length+.001f) return -1.f;
        // Only accept a forward wrap whose total advance is plausible. This is
        // not proof against a clock reset near the cycle boundary.
        float Delta=Current-Previous;
        if (Delta<0.f && bLoop && Previous>Length*.5f && Current<Length*.5f) Delta+=Length;
        const float Rate=Delta/Dt;
        if (Rate<.05f || Rate>8.f || Delta>=Length*.5f) return -1.f;
        return Rate;
    }
    float PhaseError(float A,float B,float Length,bool bLoop)
    {
        if (Length<=SMALL_NUMBER || !FMath::IsFinite(A) || !FMath::IsFinite(B)) return -1.f;
        if (!bLoop) return FMath::Abs(A-B);
        const float D=FMath::Abs(SoccerLocomotionGeometry34224::Wrap(A,Length)-SoccerLocomotionGeometry34224::Wrap(B,Length));
        return FMath::Min(D,Length-D);
    }
    bool BlendPose(const TArray<FWeightedClip>& Clips,float Ahead,SoccerLocomotionGeometry34224::FPose& Out,
        float& LeftWeight,float& RightWeight)
    {
        using namespace SoccerLocomotionGeometry34224;
        Out=FPose(); LeftWeight=RightWeight=0.f;
        float Total=0.f;
        for (const auto& C:Clips)
        {
            if (!C.Clip || C.Weight<=0.f || !FMath::IsFinite(C.Weight) || C.Rate<=0.f) return false;
            float T=C.Phase+C.Rate*Ahead;
            if ((!C.bLoop || !C.Clip->bLoopContinuous) && (T<0.f || T>=C.Clip->Length)) return false;
            FPose P;
            if (!Sample(*C.Clip,T,P)) return false;
            const int32 M=Mask(*C.Clip,T);
            if (M&1) LeftWeight+=C.Weight;
            if (M&2) RightWeight+=C.Weight;
            for (int32 I=0;I<4;++I) Out.Point[I]+=P.Point[I]*C.Weight;
            Total+=C.Weight;
        }
        if (Total<.90f || Total>1.10f) return false;
        for (int32 I=0;I<4;++I) Out.Point[I]=Out.Point[I]*(1.f/Total);
        LeftWeight/=Total; RightWeight/=Total;
        return true;
    }
    SoccerLocomotionGeometry34224::FOpportunity Predict(const TArray<FWeightedClip>& Clips,
        const FTransform& MeshWorld,const FVector& Forward,const FVector& Velocity,float FloorZ,
        const TArray<FSoccerBallTrajectorySample>& BallSamples,float Horizon)
    {
        using namespace SoccerLocomotionGeometry34224;
        FOpportunity O;
        if (Horizon<=0.f) return O;
        const int32 N=FMath::CeilToInt(Horizon*120.f);
        for (int32 I=0;I<=N;++I)
        {
            const float T=Horizon*I/N;
            FPose P,Prev; float L,R,OldL,OldR;
            if (!BlendPose(Clips,T,P,L,R) || !BlendPose(Clips,T-1.f/120.f,Prev,OldL,OldR)) continue;
            FVector B;
            if (!SoccerTurnPlanner3422::SampleBall(BallSamples,T,B)) break;
            for (int32 Side=0;Side<2;++Side)
            {
                if ((Side==0?L:R)<.5f) continue;
                const int32 J=2*Side;
                const FVector F=MeshWorld.TransformPosition(P.Point[J]), Toe=MeshWorld.TransformPosition(P.Point[J+1]);
                const FVector Old=MeshWorld.TransformPosition((Prev.Point[J]+Prev.Point[J+1])*.5f);
                const float Adv=120.f*FVector::DotProduct((F+Toe)*.5f-Old,Forward);
                const float H=FMath::Min(F.Z,Toe.Z)-FloorZ;
                if (Adv<30.f || H<0.f || H>30.f) continue;
                if (O.Next<0.f) O.Next=T;
                const FVector Move=Velocity*T;
                const float D=SoccerTurnPlanner3422::SegmentDistance(B,F+Move,Toe+Move);
                if (O.Distance<0.f || D<O.Distance) { O.Distance=D; O.Side=Side; O.BestTime=T; O.Advance=Adv; }
            }
        }
        return O;
    }
}
