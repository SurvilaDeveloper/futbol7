#include "SoccerTurnGeometry3421.h"
#include "AnimNotify_SoccerTurnContact34.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimCompositeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"

#if WITH_EDITOR && WITH_EDITORONLY_DATA
namespace
{
    struct FSource3421
    {
        const FAnimSegment* Segment = nullptr;
        UAnimSequence* Sequence = nullptr;
        float Rate = 0.f;
        float Start = 0.f;
        float End = 0.f;
    };

    struct FPoint3421
    {
        bool bValid = false;
        FVector Position = FVector::ZeroVector;
    };

    const TCHAR* const Labels3421[] = { TEXT("LF"), TEXT("LT"), TEXT("RF"), TEXT("RT") };
    const TCHAR* const Candidates3421[4][4] = {
        { TEXT("LeftFoot"), TEXT("foot_l"), TEXT("Foot_L"), nullptr },
        { TEXT("LeftToeBase"), TEXT("ball_l"), TEXT("toe_l"), TEXT("LeftToe") },
        { TEXT("RightFoot"), TEXT("foot_r"), TEXT("Foot_R"), nullptr },
        { TEXT("RightToeBase"), TEXT("ball_r"), TEXT("toe_r"), TEXT("RightToe") }
    };

    FName ResolveBone3421(const FReferenceSkeleton& Ref, USkeletalMeshComponent* TurnMesh, int32 Point)
    {
        for (const TCHAR* Candidate : Candidates3421[Point])
        {
            if (!Candidate) continue;
            const FName Name(Candidate);
            if (Ref.FindBoneIndex(Name) != INDEX_NONE && TurnMesh->GetBoneIndex(Name) != INDEX_NONE)
                return Name;
        }
        return NAME_None;
    }

    // Only unambiguous forward, non-additive source segments are calibrated.
    // Do not guess an authored pose for unsupported montages.
    const TCHAR* ResolveSource3421(UAnimMontage* Montage, float Marker, FSource3421& Out)
    {
        if (!IsValid(Montage) || !FMath::IsFinite(Marker)) return TEXT("MONTAGE");
        if (Montage->SlotAnimTracks.Num() != 1) return TEXT("SLOT_COUNT");
        for (const FAnimSegment& Segment : Montage->SlotAnimTracks[0].AnimTrack.AnimSegments)
        {
            if (!IsValid(Segment.AnimReference)) continue;
            const float Rate = Segment.GetValidPlayRate();
            const float End = Segment.GetEndPos();
            if (!FMath::IsFinite(Rate) || !FMath::IsFinite(End) || !FMath::IsFinite(Segment.StartPos) ||
                !FMath::IsFinite(Segment.AnimStartTime) || !FMath::IsFinite(Segment.AnimEndTime) ||
                Marker < Segment.StartPos || Marker >= End) continue;
            if (Out.Segment) return TEXT("OVERLAP");
            Out.Segment = &Segment;
            Out.Sequence = Cast<UAnimSequence>(Segment.AnimReference);
            Out.Rate = Rate;
            Out.Start = Segment.StartPos;
            Out.End = End;
        }
        if (!Out.Segment || !IsValid(Out.Sequence)) return TEXT("SOURCE_SEQUENCE");
        if (Out.Rate <= KINDA_SMALL_NUMBER || Out.Segment->LoopingCount != 1)
            return TEXT("REVERSE_OR_LOOP");
        if (Out.Sequence->IsValidAdditive()) return TEXT("ADDITIVE");
        if (!IsValid(Out.Sequence->GetSkeleton())) return TEXT("SKELETON");
        const auto& Tracks = Out.Sequence->GetRawAnimationData();
        if (Tracks.Num() == 0 || Tracks.Num() != Out.Sequence->GetAnimationTrackNames().Num())
            return TEXT("RAW_TRACKS");
        if (Out.Segment->AnimStartTime < 0.f || Out.Segment->AnimEndTime > Out.Sequence->GetPlayLength() + .001f ||
            Out.Segment->AnimEndTime <= Out.Segment->AnimStartTime) return TEXT("SOURCE_RANGE");
        return nullptr;
    }

    float SourceTime3421(const FSource3421& Source, float MontageTime)
    {
        return FMath::Clamp(Source.Segment->AnimStartTime + (MontageTime - Source.Start) * Source.Rate,
            Source.Segment->AnimStartTime, Source.Segment->AnimEndTime);
    }

    bool SampleBone3421(const FSource3421& Source, FName Bone, float SourceTime, FTransform& Out)
    {
        if (Bone.IsNone()) return false;
        const FReferenceSkeleton& Ref = Source.Sequence->GetSkeleton()->GetReferenceSkeleton();
        const auto& Names = Source.Sequence->GetAnimationTrackNames();
        const auto& Tracks = Source.Sequence->GetRawAnimationData();
        const auto& RefPose = Ref.GetRefBonePose();
        int32 BoneIndex = Ref.FindBoneIndex(Bone);
        if (!RefPose.IsValidIndex(BoneIndex)) return false;
        Out = FTransform::Identity;
        int32 Depth = 0;
        while (BoneIndex != INDEX_NONE)
        {
            if (!RefPose.IsValidIndex(BoneIndex) || ++Depth > RefPose.Num()) return false;
            FTransform Local = RefPose[BoneIndex];
            const int32 Track = Names.IndexOfByKey(Ref.GetBoneName(BoneIndex));
            if (Track != INDEX_NONE)
            {
                if (!Tracks.IsValidIndex(Track) || Tracks[Track].PosKeys.Num() == 0 || Tracks[Track].RotKeys.Num() == 0)
                    return false;
                Source.Sequence->GetBoneTransform(Local, Track, SourceTime, true);
            }
            if (Local.ContainsNaN()) return false;
            // UE transforms compose child-local then parent, up to the root.
            Out = Out * Local;
            const int32 Parent = Ref.GetParentIndex(BoneIndex);
            if (Parent >= BoneIndex) return false;
            BoneIndex = Parent;
        }
        return !Out.ContainsNaN();
    }

    FPoint3421 AuthoredPoint3421(const FSource3421& Source, FName Bone, float Time,
        const FTransform& MeshToWorld)
    {
        FPoint3421 Point;
        FTransform BonePose;
        if (!SampleBone3421(Source, Bone, SourceTime3421(Source, Time), BonePose)) return Point;
        Point.Position = MeshToWorld.TransformPosition(BonePose.GetLocation());
        Point.bValid = !Point.Position.ContainsNaN();
        return Point;
    }

    FPoint3421 CachedPoint3421(USkeletalMeshComponent* TurnMesh, FName Bone)
    {
        FPoint3421 Point;
        if (Bone.IsNone() || TurnMesh->GetBoneIndex(Bone) == INDEX_NONE) return Point;
        Point.Position = TurnMesh->GetBoneLocation(Bone);
        Point.bValid = !Point.Position.ContainsNaN();
        return Point;
    }

    float Distance3421(const FPoint3421& Point, const FVector& BallWorld)
    {
        return Point.bValid ? FVector::Dist(Point.Position, BallWorld) : -1.f;
    }

    float SegmentDistance3421(const FPoint3421& Foot, const FPoint3421& Toe, const FVector& BallWorld)
    {
        if (!Foot.bValid || !Toe.bValid) return -1.f;
        const FVector Axis = Toe.Position - Foot.Position;
        const float LengthSquared = Axis.SizeSquared();
        if (LengthSquared <= KINDA_SMALL_NUMBER) return -1.f;
        const float Alpha = FMath::Clamp(FVector::DotProduct(BallWorld - Foot.Position, Axis) / LengthSquared, 0.f, 1.f);
        return FVector::Dist(BallWorld, Foot.Position + Alpha * Axis);
    }
}
#endif

#if WITH_EDITOR && WITH_EDITORONLY_DATA
// Freeze the outgoing local pose once. Predict a slot blend in bone space,
// then compose each chain. No later mesh samples enter this forecast.
const TCHAR* SoccerTurnGeometry3421::BuildShotUC68711(const AActor* Shooter,
    USkeletalMeshComponent* Mesh, UAnimMontage* Clip, float Rate, float Duration,
    TArray<FVector>& Points)
{
    Points.Reset();
    if (!IsValid(Shooter) || !IsValid(Mesh) || !IsValid(Mesh->SkeletalMesh) ||
        !IsValid(Clip) || !FMath::IsFinite(Rate) || Rate<=0.f ||
        !FMath::IsFinite(Duration) || Duration<0.f) return TEXT("INPUT");
    FSource3421 Src;
    if (const TCHAR* Reason=ResolveSource3421(Clip,0.f,Src)) return Reason;
    if (Mesh->SkeletalMesh->GetSkeleton()!=Src.Sequence->GetSkeleton()) return TEXT("MISMATCH");
    if (Src.Sequence->HasRootMotion() || Src.Sequence->bForceRootLock) return TEXT("ROOT");
    const auto& Ref=Src.Sequence->GetSkeleton()->GetReferenceSkeleton();
    const auto& Raw=Src.Sequence->GetRawAnimationData();
    const auto& TrackNames=Src.Sequence->GetAnimationTrackNames();
    const FTransform ActorWorld=Shooter->GetActorTransform();
    const FTransform MeshWorld=Mesh->GetComponentTransform();
    struct FJoint68711
    {
        int32 Track=INDEX_NONE;
        int32 Parent=INDEX_NONE;
        FTransform Initial=FTransform::Identity;
        FTransform Result=FTransform::Identity;
        bool Used=false;
    };
    TArray<FJoint68711> Joints;
    Joints.SetNum(Ref.GetNum());
    int32 Ends[4];
    for (int32 K=0;K<4;++K)
    {
        const FName Bone=ResolveBone3421(Ref,Mesh,K);
        int32 Index=Ref.FindBoneIndex(Bone);
        if (Index==INDEX_NONE) return TEXT("FOOT");
        Ends[K]=Index;
        while (Index!=INDEX_NONE && !Joints[Index].Used)
        {
            auto& J=Joints[Index];
            const FName Name=Ref.GetBoneName(Index);
            J.Parent=Ref.GetParentIndex(Index);
            if (J.Parent>=Index || J.Parent<INDEX_NONE) return TEXT("HIERARCHY");
            J.Track=TrackNames.IndexOfByKey(Name);
            if (!Raw.IsValidIndex(J.Track) || !Raw[J.Track].PosKeys.Num() ||
                !Raw[J.Track].RotKeys.Num()) return TEXT("TRACK");
            // Mesh and USkeleton may use different bone indices.
            const int32 MeshIndex=Mesh->GetBoneIndex(Name);
            if (MeshIndex==INDEX_NONE) return TEXT("BONE");
            FTransform ParentWorld=MeshWorld;
            if (J.Parent!=INDEX_NONE)
            {
                const int32 ParentIndex=Mesh->GetBoneIndex(Ref.GetBoneName(J.Parent));
                if (ParentIndex==INDEX_NONE) return TEXT("PARENT");
                ParentWorld=Mesh->GetBoneTransform(ParentIndex);
            }
            J.Initial=Mesh->GetBoneTransform(MeshIndex).GetRelativeTransform(ParentWorld);
            if (J.Initial.ContainsNaN()) return TEXT("BASE");
            J.Used=true;
            Index=J.Parent;
        }
    }
    const int32 Last=FMath::CeilToInt(FMath::Clamp(Duration+.060f,.18f,.50f)/ShotStepUC68711);
    Points.Reserve(4*(Last+1));
    for (int32 Tick=0;Tick<=Last;++Tick)
    {
        const float Age=Tick*ShotStepUC68711;
        const float Cursor=Age*Rate;
        if (Cursor>=Src.End) break;
        const float Time=SourceTime3421(Src,Cursor);
        const float Weight=Duration<=KINDA_SMALL_NUMBER?1.f:FAlphaBlend::AlphaToBlendOption(
            FMath::Clamp(Age/Duration,0.f,1.f),Clip->BlendIn.GetBlendOption(),Clip->BlendIn.GetCustomCurve());
        if (!FMath::IsFinite(Weight)) return TEXT("WEIGHT");
        for (auto& J:Joints)
        {
            if (!J.Used) continue;
            FTransform Authored=FTransform::Identity;
            Src.Sequence->GetBoneTransform(Authored,J.Track,Time,true);
            if (Authored.ContainsNaN()) return TEXT("KEY");
            FTransform Local;
            Local.Blend(J.Initial,Authored,FMath::Clamp(Weight,0.f,1.f));
            J.Result=J.Parent==INDEX_NONE?Local:Local*Joints[J.Parent].Result;
            if (J.Result.ContainsNaN()) return TEXT("POSE");
        }
        for (int32 End:Ends)
        {
            const FVector P=ActorWorld.InverseTransformPosition(
                MeshWorld.TransformPosition(Joints[End].Result.GetLocation()));
            if (P.ContainsNaN()) return TEXT("POINT");
            Points.Add(P);
        }
    }
    return Points.Num()>=8?nullptr:TEXT("SHORT");
}
bool SoccerTurnGeometry3421::ReadShotUC68711(const TArray<FVector>& Points,float Age,
    int32 SideOffset,FVector (&Pair)[2])
{
    if (!FMath::IsFinite(Age) || Age<0.f || (SideOffset!=0 && SideOffset!=2) ||
        Points.Num()<8 || Points.Num()%4!=0) return false;
    const int32 Last=Points.Num()/4-1;
    if (Age>Last*ShotStepUC68711+.000001f) return false;
    const float Index=FMath::Min(Age/ShotStepUC68711,float(Last));
    const int32 Lo=FMath::FloorToInt(Index);
    const int32 Hi=FMath::Min(Lo+1,Last);
    for (int32 K=0;K<2;++K)
        Pair[K]=FMath::Lerp(Points[4*Lo+SideOffset+K],Points[4*Hi+SideOffset+K],Index-Lo);
    return true;
}
#endif
bool SoccerTurnGeometry3421::SampleContactLocal(const AActor* Owner, USkeletalMeshComponent* TurnMesh,
    UAnimMontage* Montage, float Marker, FVector (&Out)[4])
{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (!IsValid(Owner) || !IsValid(TurnMesh) || !IsValid(TurnMesh->SkeletalMesh)) return false;
    FSource3421 Source;
    if (ResolveSource3421(Montage, Marker, Source) ||
        TurnMesh->SkeletalMesh->GetSkeleton() != Source.Sequence->GetSkeleton() ||
        Source.Sequence->HasRootMotion() || Source.Sequence->bForceRootLock) return false;
    const FReferenceSkeleton& Ref = Source.Sequence->GetSkeleton()->GetReferenceSkeleton();
    const FTransform ActorWorld = Owner->GetActorTransform();
    const FTransform MeshWorld = TurnMesh->GetComponentTransform();
    for (int32 Point = 0; Point < 4; ++Point)
    {
        const FPoint3421 P = AuthoredPoint3421(Source, ResolveBone3421(Ref, TurnMesh, Point), Marker, MeshWorld);
        if (!P.bValid) return false;
        Out[Point] = ActorWorld.InverseTransformPosition(P.Position);
        if (Out[Point].ContainsNaN()) return false;
    }
    return true;
#else
    return false;
#endif
}

bool SoccerTurnGeometry3421::ReportMontage(const AActor* Owner, USkeletalMeshComponent* TurnMesh,
    UAnimMontage* Montage, int32 Index)
{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    UE_LOG(LogTemp, Display, TEXT("[TurnGeo3421] ASSET n=%d %s"), Index, *GetNameSafe(Montage));
    if (!IsValid(Owner) || !IsValid(TurnMesh) || !IsValid(TurnMesh->SkeletalMesh) || !IsValid(Montage))
    {
        UE_LOG(LogTemp, Display, TEXT("[TurnGeo3421] SKIP n=%d why=ASSET_OR_MESH"), Index);
        return false;
    }
    bool bNotify = false;
    float Marker = -1.f;
    UAnimNotify_SoccerTurnContact34::ResolveImpactDelay(Montage, true, 0.f, bNotify, Marker);
    FSource3421 Source;
    const TCHAR* Failure = bNotify ? ResolveSource3421(Montage, Marker, Source) : TEXT("MARKER");
    if (Failure)
    {
        UE_LOG(LogTemp, Display, TEXT("[TurnGeo3421] SKIP n=%d why=%s"), Index, Failure);
        return false;
    }
    UE_LOG(LogTemp, Display, TEXT("[TurnGeo3421] SEQ n=%d %s"), Index, *GetNameSafe(Source.Sequence));
    UE_LOG(LogTemp, Display, TEXT("[TurnGeo3421] MESH n=%d %s"), Index, *GetNameSafe(TurnMesh->SkeletalMesh));
    UE_LOG(LogTemp, Display, TEXT("[TurnGeo3421] SKEL n=%d same=%d"), Index,
        TurnMesh->SkeletalMesh->GetSkeleton() == Source.Sequence->GetSkeleton() ? 1 : 0);
    UE_LOG(LogTemp, Display, TEXT("[TurnGeo3421] MARK n=%d m=%.1f s=%.1f rate=%.2f"),
        Index, Marker*1000.f, SourceTime3421(Source, Marker)*1000.f, Source.Rate);
    UE_LOG(LogTemp, Display, TEXT("[TurnGeo3421] ROOT n=%d motion=%d lock=%d"), Index,
        Source.Sequence->HasRootMotion() ? 1 : 0, Source.Sequence->bForceRootLock ? 1 : 0);
    const FReferenceSkeleton& Ref = Source.Sequence->GetSkeleton()->GetReferenceSkeleton();
    FName Bones[4];
    for (int32 Point = 0; Point < 4; ++Point)
    {
        Bones[Point] = ResolveBone3421(Ref, TurnMesh, Point);
        UE_LOG(LogTemp, Display, TEXT("[TurnGeo3421] BONE n=%d %s=%s"), Index, Labels3421[Point], *Bones[Point].ToString());
    }
    const FTransform MeshWorld = TurnMesh->GetComponentTransform();
    const FTransform ActorWorld = Owner->GetActorTransform();
    // Actor-local coordinates: X forward, Y right, Z up, origin at actor.
    // Sample source geometry (not a blended/retargeted AnimBP pose).
    int32 Counts[4] = {0, 0, 0, 0};
    for (int32 Sample = -2; Sample <= 2; ++Sample)
    {
        const float Time = FMath::Clamp(Marker + Sample / 30.f, Source.Start, Source.End);
        for (int32 Point = 0; Point < 4; ++Point)
        {
            const FPoint3421 P = AuthoredPoint3421(Source, Bones[Point], Time, MeshWorld);
            if (!P.bValid) continue;
            const FVector Local = ActorWorld.InverseTransformPosition(P.Position);
            UE_LOG(LogTemp, Display, TEXT("[TurnGeo3421] RAW n=%d k=%d %s x=%.1f y=%.1f z=%.1f"),
                Index, Sample, Labels3421[Point], Local.X, Local.Y, Local.Z);
            ++Counts[Point];
        }
        UE_LOG(LogTemp, Display, TEXT("[TurnGeo3421] TIME n=%d k=%d m=%.1f s=%.1f"),
            Index, Sample, Time*1000.f, SourceTime3421(Source, Time)*1000.f);
    }
    UE_LOG(LogTemp, Display, TEXT("[TurnGeo3421] END n=%d lf=%d lt=%d rf=%d rt=%d"),
        Index, Counts[0], Counts[1], Counts[2], Counts[3]);
    return Counts[0] == 5 && Counts[2] == 5;
#else
    return false;
#endif
}

void SoccerTurnGeometry3421::ReportImpact(const AActor* Owner, USkeletalMeshComponent* TurnMesh,
    UAnimMontage* Montage, float Marker, uint32 TurnId, const FVector& BallWorld)
{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (!IsValid(Owner) || !IsValid(TurnMesh) || !IsValid(TurnMesh->SkeletalMesh) || BallWorld.ContainsNaN()) return;
    FSource3421 Source;
    const TCHAR* Failure = ResolveSource3421(Montage, Marker, Source);
    if (Failure)
    {
        UE_LOG(LogTemp, Display, TEXT("[TurnGeo3421] LIVE_SKIP id=%u why=%s"), TurnId, Failure);
        return;
    }
    const FReferenceSkeleton& Ref = Source.Sequence->GetSkeleton()->GetReferenceSkeleton();
    const FTransform MeshWorld = TurnMesh->GetComponentTransform();
    const FTransform ActorWorld = Owner->GetActorTransform();
    const FVector LocalBall = ActorWorld.InverseTransformPosition(BallWorld);
    UE_LOG(LogTemp, Display, TEXT("[TurnGeo3421] BALL id=%u x=%.1f y=%.1f z=%.1f"),
        TurnId, LocalBall.X, LocalBall.Y, LocalBall.Z);
    FPoint3421 Raw[4], Cached[4];
    for (int32 Point = 0; Point < 4; ++Point)
    {
        const FName Bone = ResolveBone3421(Ref, TurnMesh, Point);
        Raw[Point] = AuthoredPoint3421(Source, Bone, Marker, MeshWorld);
        Cached[Point] = CachedPoint3421(TurnMesh, Bone);
        if (Raw[Point].bValid)
        {
            const FVector LocalRaw = ActorWorld.InverseTransformPosition(Raw[Point].Position);
            UE_LOG(LogTemp, Display, TEXT("[TurnGeo3421] HIT_RAW id=%u %s x=%.1f y=%.1f z=%.1f"),
                TurnId, Labels3421[Point], LocalRaw.X, LocalRaw.Y, LocalRaw.Z);
        }
        if (Cached[Point].bValid)
        {
            const FVector LocalCached = ActorWorld.InverseTransformPosition(Cached[Point].Position);
            UE_LOG(LogTemp, Display, TEXT("[TurnGeo3421] HIT_CACHE id=%u %s x=%.1f y=%.1f z=%.1f"),
                TurnId, Labels3421[Point], LocalCached.X, LocalCached.Y, LocalCached.Z);
        }
        const float Error = Raw[Point].bValid && Cached[Point].bValid ?
            FVector::Dist(Raw[Point].Position, Cached[Point].Position) : -1.f;
        UE_LOG(LogTemp, Display, TEXT("[TurnGeo3421] CMP id=%u %s raw=%.1f cache=%.1f diff=%.1f"),
            TurnId, Labels3421[Point], Distance3421(Raw[Point], BallWorld), Distance3421(Cached[Point], BallWorld), Error);
    }
    // Foot-to-toe line segment is a measurement, NOT yet a hit volume.
    for (int32 Side = 0; Side < 2; ++Side)
    {
        const int32 Foot = 2 * Side;
        UE_LOG(LogTemp, Display, TEXT("[TurnGeo3421] SEG id=%u side=%s raw=%.1f cache=%.1f"),
            TurnId, Side == 0 ? TEXT("L") : TEXT("R"),
            SegmentDistance3421(Raw[Foot], Raw[Foot+1], BallWorld),
            SegmentDistance3421(Cached[Foot], Cached[Foot+1], BallWorld));
    }
#endif
}
