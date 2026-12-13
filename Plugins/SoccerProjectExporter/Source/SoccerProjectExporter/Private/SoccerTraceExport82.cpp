#include "SoccerTraceExport82.h"
#include "CoreMinimal.h"
#include "CoreGlobals.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Editor.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Animation/AnimCompositeBase.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Character.h"
#include "HAL/ConsoleManager.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/DateTime.h"
#include "Misc/EngineVersion.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogSoccerTrace82, Log, All);

namespace SoccerTraceExport82
{
namespace Detail82
{
    constexpr int32 MaxRows = 60000;
    constexpr int32 MaxSeconds = 120;
    IConsoleObject* StartCommand = nullptr;
    IConsoleObject* StopCommand = nullptr;
    IConsoleObject* NotifyCommand = nullptr;
    IConsoleObject* EventCommand = nullptr;
    IConsoleVariable* Enabled = nullptr;
    FDelegateHandle PreHandle, PostHandle, EndHandle;
    TWeakObjectPtr<UWorld> TraceWorld;
    TWeakObjectPtr<UStaticMeshComponent> BallMesh;
    bool bRecording = false, bAll = false, bRowLimit = false;
    FString Folder, Csv, WorldPath, RawCsv, EventCsv;
    int32 RawRows=0, EventRows=0, RawUnsupported=0, EventDropped=0;
    TSet<FString> TurnActorsThisFrame;
    double Started = 0.0;
    int32 Seconds = 60, Rows = 0, BeforeRows = 0, AfterRows = 0, PreRows = 0, PostRows = 0;
    int32 MissingNotifyMesh = 0, UC1ReceiptRows = 0;
    uint64 FirstFrame = 0;
    // Session-only IDs. Game preparation, turn and click IDs are different domains.
    struct FLink84 { int32 Id=0; int32 Prep=0; int32 Intent=0; FString Kind; };
    TMap<FString,int32> InstanceLinks84, GameLinks84, PrepLinks84, LatestIntent84;
    TMap<int32,FLink84> Links84;
    TMap<FString,uint64> CommitFrames84;
    int32 NextLink84=0, SweepRows84=0, LinkRows84=0, UnlinkedEvents84=0, NotifyEpoch84=0;
    FString LinkCsv84, SweepCsv84, IndexCsv84;
    struct FPrevious84
    {
        int32 Row=0, Id=0, Epoch=0;
        uint64 Frame=0;
        FString Phase, Ball, Mesh, Anim;
        FVector Points[4]; bool Valid[4]={false,false,false,false};
        FVector Center=FVector::ZeroVector, Velocity=FVector::ZeroVector;
        float Radius=0.f;
    };
    TMap<FString,FPrevious84> Previous84;

    FString Path(const UObject* Obj) { return IsValid(Obj) ? Obj->GetPathName() : FString(); }
    FString Quote(const FString& Value) { return TEXT("\"") + Value.Replace(TEXT("\""), TEXT("\"\"")) + TEXT("\""); }
    FString Num(double V) { return FMath::IsFinite(V) ? FString::Printf(TEXT("%.6f"),V) : FString(); }
    FString Int(int64 V) { return FString::Printf(TEXT("%lld"),static_cast<long long>(V)); }
    FString Key84(const FString& Actor,const FString& Anim,const FString& Id)
    { return Actor+TEXT("|")+Anim+TEXT("|")+Id; }
    int32 NewLink84(const FString& Kind,int32 Intent=0)
    {
        const int32 Id=++NextLink84;
        FLink84 L;L.Id=Id;L.Kind=Kind;L.Intent=Intent;Links84.Add(Id,L);return Id;
    }
    int32 InstanceLink84(const FString& Actor,const FString& Anim,int32 Instance)
    {
        if(Anim.IsEmpty()||Instance==INDEX_NONE)return 0;
        const FString K=Key84(Actor,Anim,Int(Instance));
        if(const int32* Existing=InstanceLinks84.Find(K))return *Existing;
        const int32 Id=NewLink84(TEXT("TURN_INSTANCE"));InstanceLinks84.Add(K,Id);return Id;
    }
    int32 PrepLink84(const FString& Actor,const FString& Anim,const FString& GameId)
    {
        const FString K=Key84(Actor,Anim,GameId);
        if(const int32* Existing=PrepLinks84.Find(K))return *Existing;
        const int32 Id=NewLink84(TEXT("PREPARATION"),LatestIntent84.FindRef(Actor));PrepLinks84.Add(K,Id);return Id;
    }
    FString Token84(const FString& Detail,const TCHAR* Name)
    {
        const FString Prefix=FString(Name)+TEXT("=");
        TArray<FString> Tokens;Detail.ParseIntoArrayWS(Tokens);
        for(const FString& Token:Tokens)if(Token.StartsWith(Prefix))return Token.Mid(Prefix.Len());
        return FString();
    }
    void LinkRow84(const TCHAR* Source,int32 Row,int32 Id,const TCHAR* Basis)
    {
        LinkCsv84+=Quote(Source)+TEXT(",")+Int(Row)+TEXT(",")+(Id?Int(Id):FString())+TEXT(",")+Quote(Basis)+TEXT("\r\n");++LinkRows84;
    }
    void Sweep84(const FString& Actor,const FPrevious84& Current)
    {
        const FPrevious84* Prev=Previous84.Find(Actor);
        if(Prev&&Current.Id>0&&Prev->Id==Current.Id&&Prev->Frame==Current.Frame&&Prev->Epoch==Current.Epoch&&
           !Current.Ball.IsEmpty()&&Prev->Ball==Current.Ball&&Prev->Mesh==Current.Mesh&&Prev->Anim==Current.Anim&&
           ((Prev->Phase==TEXT("PRE_WORLD_ACTOR_TICK")&&(Current.Phase==TEXT("NOTIFY_BEFORE")||Current.Phase==TEXT("UC1_RECEIPT")||Current.Phase==TEXT("POST_WORLD_ACTOR_TICK")))||
            (Prev->Phase==TEXT("NOTIFY_AFTER")&&Current.Phase==TEXT("POST_WORLD_ACTOR_TICK"))||
            (Prev->Phase==TEXT("UC1_RECEIPT")&&Current.Phase==TEXT("NOTIFY_BEFORE"))))
        {
            constexpr int32 Steps84=32;
            for(int32 Side=0;Side<2;++Side)
            {
                const int32 I=Side*2;
                if(!Prev->Valid[I]||!Prev->Valid[I+1]||!Current.Valid[I]||!Current.Valid[I+1])continue;
                const FVector A0=Prev->Points[I]-Prev->Center, B0=Prev->Points[I+1]-Prev->Center;
                const FVector A1=Current.Points[I]-Current.Center, B1=Current.Points[I+1]-Current.Center;
                const float D0=FMath::ClosestPointOnSegment(FVector::ZeroVector,A0,B0).Size();
                const float D1=FMath::ClosestPointOnSegment(FVector::ZeroVector,A1,B1).Size();
                float Best=D0, Fraction=0.f;
                for(int32 Step=1;Step<=Steps84;++Step)
                {
                    const float U=static_cast<float>(Step)/Steps84;
                    const FVector A=FMath::Lerp(A0,A1,U), B=FMath::Lerp(B0,B1,U);
                    const float D=FMath::ClosestPointOnSegment(FVector::ZeroVector,A,B).Size();
                    if(D<Best){Best=D;Fraction=U;}
                }
                // Lipschitz bound for this linear interpolation model only.
                const float Bound=FMath::Max((A1-A0).Size(),(B1-B0).Size())/(2.f*Steps84);
                const float Lower=FMath::Max(0.f,Best-Bound);
                TArray<FString> F;
                F.Add(Int(++SweepRows84));F.Add(Int(Current.Id));F.Add(Int(Prev->Row));F.Add(Int(Current.Row));F.Add(Int(Current.Frame));
                F.Add(Quote(Prev->Phase));F.Add(Quote(Current.Phase));F.Add(Quote(Side==0?TEXT("LEFT"):TEXT("RIGHT")));
                F.Add(Num(D0));F.Add(Num(D1));F.Add(Num(Best));F.Add(Num(Lower));F.Add(Num(Fraction));F.Add(Num(Bound));
                F.Add(Num(Current.Radius));F.Add(Num(FVector::Dist(Prev->Velocity,Current.Velocity)));
                SweepCsv84+=FString::Join(F,TEXT(","))+TEXT("\r\n");
            }
        }
        Previous84.Add(Actor,Current);
    }
    bool IsSoccer(const UObject* Obj,const TCHAR* Name)
    {
        if (!IsValid(Obj)) return false;
        const FString TypePath=FString(TEXT("/Script/ThirdPersonCpp."))+Name;
        for(const UClass* Type=Obj->GetClass();Type;Type=Type->GetSuperClass())
            if(Type->GetPathName()==TypePath)return true;
        return false;
    }
    bool Selected(ACharacter* Player)
    {
        return IsSoccer(Player,TEXT("SoccerCharacterBase")) && Player->HasActorBegunPlay() && (bAll || Player->IsPlayerControlled());
    }
    bool Write(const TCHAR* Name,const FString& Text)
    {
        return FFileHelper::SaveStringToFile(Text,*FPaths::Combine(Folder,Name),FFileHelper::EEncodingOptions::ForceUTF8);
    }
    void AddVec(TArray<FString>& Fields,const FVector& V,bool bValid=true)
    {
        Fields.Add(bValid?Num(V.X):FString());Fields.Add(bValid?Num(V.Y):FString());Fields.Add(bValid?Num(V.Z):FString());
    }
    void AddQuat(TArray<FString>& Fields,const FQuat& Q)
    {
        Fields.Add(Num(Q.X));Fields.Add(Num(Q.Y));Fields.Add(Num(Q.Z));Fields.Add(Num(Q.W));
    }
    void ResolveBall(UWorld* World)
    {
        BallMesh.Reset(); int32 BallCount=0;
        for(TActorIterator<AActor> It(World);It;++It)
        {
            AActor* Item=*It;
            if(!IsSoccer(Item,TEXT("SoccerBall")))continue;
            ++BallCount;
            FObjectPropertyBase* Prop=FindFProperty<FObjectPropertyBase>(Item->GetClass(),FName(TEXT("BallMesh")));
            if(Prop)BallMesh=Cast<UStaticMeshComponent>(Prop->GetObjectPropertyValue(Prop->ContainerPtrToValuePtr<void>(Item)));
        }
        // Never pick an arbitrary ball in a multi-ball exercise.
        if(BallCount!=1)BallMesh.Reset();
    }
    bool ReadBone(USkeletalMeshComponent* Mesh,const FName Bone,FVector& Out)
    {
        const int32 Index=Mesh->GetBoneIndex(Bone);
        if(Index==INDEX_NONE||!Mesh->GetComponentSpaceTransforms().IsValidIndex(Index))return false;
        // Read the cached pose only. Do not tick, refresh, or wait on animation tasks.
        Out=Mesh->GetBoneLocation(Bone);
        return !Out.ContainsNaN();
    }
    FString Locomotion(UAnimInstance* Anim)
    {
        if(!IsValid(Anim))return FString();
        FFloatProperty* Prop=FindFProperty<FFloatProperty>(Anim->GetClass(),FName(TEXT("LocomotionBlendSpeed")));
        return Prop?Num(Prop->GetPropertyValue_InContainer(Anim)):FString();
    }
    FString Marker(UAnimMontage* Montage)
    {
        if(!IsValid(Montage))return FString();
        int32 Count=0;float Time=0.f;
        for(const FAnimNotifyEvent& Event:Montage->Notifies)
            if(IsValid(Event.Notify)&&Event.Notify->GetClass()->GetName()==TEXT("AnimNotify_SoccerTurnContact34"))
            {++Count;Time=Event.GetTriggerTime();}
        return Count==1?Num(Time):FString();
    }
    bool IsTurnMontage(UAnimMontage* Montage)
    {
        if(!IsValid(Montage))return false;
        if(!Marker(Montage).IsEmpty())return true;
        for(const auto& Slot:Montage->SlotAnimTracks)
            for(const auto& Segment:Slot.AnimTrack.AnimSegments)
                if(IsValid(Segment.AnimReference)&&Segment.AnimReference->GetName().Contains(TEXT("Turn")))return true;
        return false;
    }
    // Source-only sample, not a replacement for the cached pose or a blended pose.
    bool SourceBone83(UAnimSequence* Seq,FName Bone,float T,FVector& Point)
    {
        const FReferenceSkeleton& Ref=Seq->GetSkeleton()->GetReferenceSkeleton();
        const auto& RefPose=Ref.GetRawRefBonePose();const auto& Names=Seq->GetAnimationTrackNames();
        const auto& Tracks=Seq->GetRawAnimationData();
        if(Tracks.Num()==0||Tracks.Num()!=Names.Num())return false;
        int32 Index=Ref.FindBoneIndex(Bone);if(!RefPose.IsValidIndex(Index))return false;
        FTransform Acc=FTransform::Identity;int32 Depth=0;
        while(Index!=INDEX_NONE)
        {
            if(!RefPose.IsValidIndex(Index)||++Depth>RefPose.Num())return false;
            FTransform Local=RefPose[Index];const int32 Track=Names.IndexOfByKey(Ref.GetBoneName(Index));
            if(Track!=INDEX_NONE)
            {
                if(!Tracks.IsValidIndex(Track)||Tracks[Track].PosKeys.Num()==0||Tracks[Track].RotKeys.Num()==0)return false;
                Seq->GetBoneTransform(Local,Track,T,true);
            }
            if(Local.ContainsNaN())return false;
            Acc=Acc*Local;const int32 Parent=Ref.GetParentIndex(Index);if(Parent>=Index)return false;Index=Parent;
        }
        Point=Acc.GetLocation();return !Point.ContainsNaN();
    }
    void RawSample83(UAnimMontage* Montage,float T,const TCHAR* Kind,const FTransform& MeshWorld,
        const FVector& BallCenter,bool bBall,const FName* Bones,const FVector* Cached,const bool* Valid)
    {
        TArray<FString> F;F.Add(Int(Rows));F.Add(Quote(Kind));F.Add(Num(T));
        UAnimSequence* Seq=nullptr;float SourceTime=0.f;const TCHAR* Status=TEXT("UNSUPPORTED_SEGMENT");
        if(Montage->SlotAnimTracks.Num()==1 && Montage->SlotAnimTracks[0].AnimTrack.AnimSegments.Num()==1)
        {
            const FAnimSegment& Seg=Montage->SlotAnimTracks[0].AnimTrack.AnimSegments[0];
            Seq=Cast<UAnimSequence>(Seg.AnimReference);const float Rate=IsValid(Seq)?Seg.GetValidPlayRate():0.f;
            if(IsValid(Seq)&&IsValid(Seq->GetSkeleton())&&!Seq->IsValidAdditive()&&!Seq->HasRootMotion()&&!Seq->bForceRootLock &&
                Seg.LoopingCount==1&&FMath::IsFinite(Rate)&&Rate>KINDA_SMALL_NUMBER&&FMath::IsFinite(T)&&T>=Seg.StartPos-.0001f&&T<=Seg.GetEndPos()+.0001f&&
                Seg.AnimStartTime>=0.f&&Seg.AnimEndTime<=Seq->GetPlayLength()+.001f&&Seg.AnimEndTime>Seg.AnimStartTime)
            {
                SourceTime=FMath::Clamp(Seg.AnimStartTime+(T-Seg.StartPos)*Rate,Seg.AnimStartTime,Seg.AnimEndTime);
                Status=TEXT("OK");
            }
        }
        FVector Raw[4];bool Good[4]={false,false,false,false};
        if(FCString::Strcmp(Status,TEXT("OK"))==0)
        {
            for(int32 I=0;I<4;++I)Good[I]=SourceBone83(Seq,Bones[I],SourceTime,Raw[I]);
            if(!Good[0]||!Good[1]||!Good[2]||!Good[3])Status=TEXT("MISSING_RAW_BONE");
        }
        F.Add(Quote(Path(Seq)));F.Add(FCString::Strcmp(Status,TEXT("UNSUPPORTED_SEGMENT"))!=0?Num(SourceTime):FString());F.Add(Quote(Status));
        FVector WorldRaw[4]={FVector::ZeroVector,FVector::ZeroVector,FVector::ZeroVector,FVector::ZeroVector};
        for(int32 I=0;I<4;++I)
        {
            if(Good[I])WorldRaw[I]=MeshWorld.TransformPosition(Raw[I]);
            AddVec(F,WorldRaw[I],Good[I]);
        }
        for(int32 I=0;I<4;++I)F.Add(Good[I]&&Valid[I]?Num(FVector::Dist(WorldRaw[I],Cached[I])):FString());
        for(int32 Side=0;Side<2;++Side)
        {
            const int32 I=Side*2;
            F.Add(bBall&&Good[I]&&Good[I+1]?Num(FVector::Dist(BallCenter,FMath::ClosestPointOnSegment(BallCenter,WorldRaw[I],WorldRaw[I+1]))):FString());
        }
        RawCsv+=FString::Join(F,TEXT(","))+TEXT("\r\n");++RawRows;
        if(FCString::Strcmp(Status,TEXT("OK"))!=0)++RawUnsupported;
    }
    void Sample(ACharacter* Player,USkeletalMeshComponent* Mesh,const TCHAR* Phase,float Delta,
        UAnimMontage* EventMontage=nullptr,int32 EventInstance=INDEX_NONE,bool bEvent=false)
    {
        if(!bRecording||!Selected(Player)||!IsValid(Mesh)||!Mesh->IsRegistered())return;
        if(Rows>=MaxRows){bRowLimit=true;return;}
        UWorld* World=TraceWorld.Get();if(!World||Mesh->GetWorld()!=World)return;
        UAnimInstance* Anim=Mesh->GetAnimInstance();
        UAnimMontage* Montage=bEvent?EventMontage:(Anim?Anim->GetCurrentActiveMontage():nullptr);
        FAnimMontageInstance* Instance=(Anim&&Montage)?Anim->GetActiveInstanceForMontage(Montage):nullptr;
        if(bEvent&&Instance&&Instance->GetInstanceID()!=EventInstance)Instance=nullptr;
        const int32 InstanceId=bEvent?EventInstance:(Instance?Instance->GetInstanceID():INDEX_NONE);
        TArray<FString> F;F.Reserve(65);
        F.Add(Int(++Rows));F.Add(Int(GFrameCounter));F.Add(Int(GFrameCounter-FirstFrame));F.Add(Num(FPlatformTime::Seconds()-Started));
        F.Add(Num(World->GetTimeSeconds()));F.Add(Num(Delta));F.Add(Quote(Phase));F.Add(Quote(Path(Player)));F.Add(Player->IsPlayerControlled()?TEXT("1"):TEXT("0"));
        F.Add(Quote(Path(Mesh)));F.Add(Quote(Path(Anim)));F.Add(Quote(Path(Montage)));F.Add(InstanceId==INDEX_NONE?FString():Int(InstanceId));
        F.Add(Instance?TEXT("1"):TEXT("0"));F.Add(Instance?Num(Anim->Montage_GetPosition(Montage)):FString());
        F.Add(Instance?Num(Instance->GetWeight()):FString());F.Add(Instance?Num(Anim->Montage_GetPlayRate(Montage)):FString());
        F.Add(Montage?Num(Montage->RateScale):FString());F.Add(Marker(Montage));F.Add(Locomotion(Anim));
        AddVec(F,Player->GetActorLocation());AddQuat(F,Player->GetActorQuat());AddVec(F,Player->GetVelocity());
        const FTransform MeshTransform=Mesh->GetComponentTransform();AddVec(F,MeshTransform.GetLocation());AddQuat(F,MeshTransform.GetRotation());AddVec(F,MeshTransform.GetScale3D());
        UStaticMeshComponent* Ball=BallMesh.Get();const bool bBall=IsValid(Ball)&&Ball->IsRegistered();
        const FVector BallCenter=bBall?Ball->GetComponentLocation():FVector::ZeroVector;
        F.Add(Quote(bBall?Path(Ball):FString()));AddVec(F,BallCenter,bBall);AddVec(F,bBall?Ball->GetPhysicsLinearVelocity():FVector::ZeroVector,bBall);
        F.Add(bBall?Num(Ball->Bounds.SphereRadius):FString());
        const FName Bones[]={FName(TEXT("LeftFoot")),FName(TEXT("LeftToeBase")),FName(TEXT("RightFoot")),FName(TEXT("RightToeBase"))};
        FVector Points[4]={FVector::ZeroVector,FVector::ZeroVector,FVector::ZeroVector,FVector::ZeroVector};bool Valid[4];
        for(int32 Index=0;Index<4;++Index){Valid[Index]=ReadBone(Mesh,Bones[Index],Points[Index]);AddVec(F,Points[Index],Valid[Index]);}
        for(int32 Side=0;Side<2;++Side)
        {
            const int32 Index=Side*2;
            F.Add(bBall&&Valid[Index]&&Valid[Index+1]?Num(FVector::Dist(BallCenter,FMath::ClosestPointOnSegment(BallCenter,Points[Index],Points[Index+1]))):FString());
        }
        Csv+=FString::Join(F,TEXT(","));Csv+=TEXT("\r\n");
        const int32 LinkId84=IsTurnMontage(Montage)?InstanceLink84(Path(Player),Path(Anim),InstanceId):0;
        if(LinkId84)LinkRow84(TEXT("TRACE"),Rows,LinkId84,TEXT("ACTOR_ANIM_INSTANCE"));
        FPrevious84 Current84;Current84.Row=Rows;Current84.Id=LinkId84;Current84.Frame=GFrameCounter;Current84.Epoch=NotifyEpoch84;
        Current84.Phase=Phase;Current84.Ball=bBall?Path(Ball):FString();Current84.Mesh=Path(Mesh);Current84.Anim=Path(Anim);
        Current84.Center=BallCenter;Current84.Velocity=bBall?Ball->GetPhysicsLinearVelocity():FVector::ZeroVector;
        Current84.Radius=bBall?Ball->Bounds.SphereRadius:0.f;
        for(int32 I=0;I<4;++I){Current84.Points[I]=Points[I];Current84.Valid[I]=Valid[I];}
        Sweep84(Path(Player),Current84);
        if(IsTurnMontage(Montage))
        {
            const FString MarkerTime=Marker(Montage);
            if(Instance)RawSample83(Montage,Anim->Montage_GetPosition(Montage),TEXT("CURRENT"),MeshTransform,BallCenter,bBall,Bones,Points,Valid);
            if(bEvent&&!MarkerTime.IsEmpty())RawSample83(Montage,FCString::Atof(*MarkerTime),TEXT("MARKER"),MeshTransform,BallCenter,bBall,Bones,Points,Valid);
        }
        if(FCString::Strcmp(Phase,TEXT("NOTIFY_BEFORE"))==0)++BeforeRows;
        else if(FCString::Strcmp(Phase,TEXT("NOTIFY_AFTER"))==0)++AfterRows;
        else if(FCString::Strcmp(Phase,TEXT("UC1_RECEIPT"))==0)++UC1ReceiptRows;
        else if(FCString::Strcmp(Phase,TEXT("PRE_WORLD_ACTOR_TICK"))==0)++PreRows;
        else ++PostRows;
    }
    void Finish(const TCHAR* Reason)
    {
        if(!bRecording)return;
        bRecording=false;if(Enabled)Enabled->Set(0,ECVF_SetByCode);
        const bool bTraceSaved=Write(TEXT("TraceSamples.csv"),Csv);
        const bool bRawSaved=Write(TEXT("RawPoseComparison.csv"),RawCsv);
        const bool bEventSaved=Write(TEXT("TurnEvents.csv"),EventCsv);
        IndexCsv84=TEXT("maneuverId,kind,preparationId,intentContextId\r\n");
        for(int32 Id=1;Id<=NextLink84;++Id)
        {
            const FLink84& L=Links84.FindChecked(Id);
            IndexCsv84+=Int(Id)+TEXT(",")+Quote(L.Kind)+TEXT(",")+(L.Prep?Int(L.Prep):FString())+TEXT(",")+(L.Intent?Int(L.Intent):FString())+TEXT("\r\n");
        }
        const bool bLinks=Write(TEXT("ManeuverLinks.csv"),LinkCsv84);
        const bool bIndex=Write(TEXT("ManeuverIndex.csv"),IndexCsv84);
        const bool bSweep=Write(TEXT("FootSweep.csv"),SweepCsv84);
        const bool bSaved=bTraceSaved&&bRawSaved&&bEventSaved&&bLinks&&bIndex&&bSweep;
        const TCHAR* Status=!bSaved||Rows==0||bRowLimit||MissingNotifyMesh>0||BeforeRows!=AfterRows||EventDropped>0?TEXT("PARTIAL"):TEXT("COMPLETE");
        FString Manifest=FString::Printf(TEXT("Exporter=8.4\r\nStatus=%s\r\nStopReason=%s\r\nEngineVersion=%s\r\nWorld=%s\r\nSelection=%s\r\nRequestedSeconds=%d\r\nElapsedWallSeconds=%.6f\r\nRows=%d\r\nPreRows=%d\r\nPostRows=%d\r\nNotifyBeforeRows=%d\r\nNotifyAfterRows=%d\r\nNativeNotifyObserved=%d\r\nMissingNotifyMesh=%d\r\nCsvWritten=%d\r\nRowLimit=%d\r\nPoseSource=Cached component bone transforms, not forced evaluation\r\nBallSource=Single registered SoccerBall mesh, center is component location\r\n"),
            Status,Reason,*FEngineVersion::Current().ToString(),*WorldPath,bAll?TEXT("all"):TEXT("human"),Seconds,FPlatformTime::Seconds()-Started,Rows,PreRows,PostRows,BeforeRows,AfterRows,(BeforeRows>0||UC1ReceiptRows>0)?1:0,MissingNotifyMesh,bTraceSaved?1:0,bRowLimit?1:0);
        Manifest+=FString::Printf(TEXT("RawRows=%d\r\nRawUnsupported=%d\r\nEventRows=%d\r\nEventDropped=%d\r\nRawWritten=%d\r\nEventsWritten=%d\r\nBotSampling=Turn montage only; may lack PRE for first-frame notify\r\nPredictionSource=Game diagnostic hooks; SHADOW_PLAN is observational, not selected decision\r\n"),RawRows,RawUnsupported,EventRows,EventDropped,bRawSaved?1:0,bEventSaved?1:0);
        Manifest+=FString::Printf(TEXT("ManeuverIds=%d\r\nLinkRows=%d\r\nSweepRows=%d\r\nUnlinkedEvents=%d\r\nLinksWritten=%d\r\nIndexWritten=%d\r\nSweepWritten=%d\r\nSweepModel=Same-frame cached world-space endpoints, linear ball-relative interpolation, 32 intervals; no known notify impulse crossing; not a collision test\r\nIntentContext=Latest accepted human target event, contextual only\r\n"),NextLink84,LinkRows84,SweepRows84,UnlinkedEvents84,bLinks?1:0,bIndex?1:0,bSweep?1:0);
        Manifest+=FString::Printf(TEXT("UC1ReceiptRows=%d\r\nUC1TraceSemantics=UC1_RECEIPT is native marker; NOTIFY_BEFORE/AFTER surround deferred handler when UC1 enabled; otherwise original immediate handler\r\n"),UC1ReceiptRows);
        const bool bManifest=Write(TEXT("ExportManifest.txt"),Manifest);
        UE_LOG(LogSoccerTrace82,Display,TEXT("[SoccerExporter84] %s rows=%d notifyBefore=%d notifyAfter=%d reason=%s folder=%s"),bManifest?Status:TEXT("MANIFEST_WRITE_FAILED"),Rows,BeforeRows,AfterRows,Reason,*Folder);
        Csv.Empty();RawCsv.Empty();EventCsv.Empty();TurnActorsThisFrame.Reset();TraceWorld.Reset();BallMesh.Reset();
        LinkCsv84.Empty();SweepCsv84.Empty();IndexCsv84.Empty();Previous84.Reset();InstanceLinks84.Reset();GameLinks84.Reset();PrepLinks84.Reset();LatestIntent84.Reset();Links84.Reset();CommitFrames84.Reset();
    }
    void Tick(UWorld* World,ELevelTick TickType,float Delta,bool bPre)
    {
        if(!bRecording||TraceWorld.Get()!=World||TickType==LEVELTICK_TimeOnly||TickType==LEVELTICK_ViewportsOnly)return;
        // Re-resolve once before each world actor tick; notify and post share the same ball identity.
        if(bPre){ResolveBall(World);TurnActorsThisFrame.Reset();}
        for(TActorIterator<ACharacter> It(World);It;++It)
        {
            ACharacter* Player=*It;
            if(!Selected(Player))continue;
            USkeletalMeshComponent* Mesh=Player->GetMesh();
            UAnimInstance* Anim=IsValid(Mesh)?Mesh->GetAnimInstance():nullptr;
            if(!Player->IsPlayerControlled())
            {
                const FString ActorPath=Path(Player);
                const bool bTurn=IsTurnMontage(Anim?Anim->GetCurrentActiveMontage():nullptr);
                if(bPre&&bTurn)TurnActorsThisFrame.Add(ActorPath);
                if(!bTurn&&!TurnActorsThisFrame.Contains(ActorPath))continue;
            }
            Sample(Player,Mesh,bPre?TEXT("PRE_WORLD_ACTOR_TICK"):TEXT("POST_WORLD_ACTOR_TICK"),Delta);
        }
        if(!bPre&&Rows>=MaxRows)bRowLimit=true;
        if(!bPre&&(bRowLimit||FPlatformTime::Seconds()-Started>=Seconds))Finish(bRowLimit?TEXT("ROW_LIMIT"):TEXT("TIME_LIMIT"));
    }
    void Pre(UWorld* World,ELevelTick TickType,float Delta){Tick(World,TickType,Delta,true);}
    void Post(UWorld* World,ELevelTick TickType,float Delta){Tick(World,TickType,Delta,false);}
    void End(bool bSimulating){(void)bSimulating;Finish(TEXT("END_PIE"));}
    void Stop(){Finish(TEXT("MANUAL"));}
    void NativeNotify(const TArray<FString>& Args)
    {
        if(!bRecording||!IsInGameThread()||Args.Num()!=4)return;
        if(Args[0]!=TEXT("before")&&Args[0]!=TEXT("after")&&Args[0]!=TEXT("receipt"))return;
        USkeletalMeshComponent* Mesh=FindObject<USkeletalMeshComponent>(nullptr,*Args[1]);
        if(!IsValid(Mesh)){++MissingNotifyMesh;return;}
        if(Mesh->GetWorld()!=TraceWorld.Get())return;
        if(Args[0]==TEXT("after"))++NotifyEpoch84;
        ACharacter* Player=Cast<ACharacter>(Mesh->GetOwner());if(!Selected(Player))return;
        UAnimMontage* Montage=FindObject<UAnimMontage>(nullptr,*Args[2]);
        if(!IsValid(Montage)){++MissingNotifyMesh;return;}
        TurnActorsThisFrame.Add(Path(Player));
        Sample(Player,Mesh,Args[0]==TEXT("receipt")?TEXT("UC1_RECEIPT"):(Args[0]==TEXT("before")?TEXT("NOTIFY_BEFORE"):TEXT("NOTIFY_AFTER")),Mesh->GetWorld()->GetDeltaSeconds(),Montage,FCString::Atoi(*Args[3]),true);
    }
    void NativeEvent83(const TArray<FString>& Args)
    {
        if(!bRecording||!IsInGameThread()||Args.Num()!=5)return;
        ACharacter* Player=FindObject<ACharacter>(nullptr,*Args[0]);
        if(!IsValid(Player)||Player->GetWorld()!=TraceWorld.Get()||!Selected(Player))return;
        if(EventRows>=20000){++EventDropped;return;}
        USkeletalMeshComponent* Mesh=Player->GetMesh();UAnimInstance* Anim=IsValid(Mesh)?Mesh->GetAnimInstance():nullptr;
        TArray<FString> F;
        F.Add(Int(++EventRows));F.Add(Int(GFrameCounter));F.Add(Num(FPlatformTime::Seconds()-Started));F.Add(Num(Player->GetWorld()->GetTimeSeconds()));
        F.Add(Quote(Args[0]));F.Add(Quote(Path(Anim)));F.Add(Args[1]);F.Add(Args[2]);F.Add(Quote(Args[3]));F.Add(Quote(Args[4]));
        EventCsv+=FString::Join(F,TEXT(","))+TEXT("\r\n");
        const FString& Stage=Args[3];const FString& Detail=Args[4];const FString AnimPath=Path(Anim);
        const FString GameKey=Key84(Args[0],AnimPath,Args[1]);
        const int32 InstanceId=FCString::Atoi(*Args[2]);const bool bGameId=Args[1]!=TEXT("0");
        int32 Id=0;const TCHAR* Basis=TEXT("UNRESOLVED");
        if(Stage==TEXT("HUMAN_INTENT"))
        {
            Id=NewLink84(TEXT("INTENT"));LatestIntent84.Add(Args[0],Id);Basis=TEXT("TARGET_EVENT");
        }
        else if(Stage.StartsWith(TEXT("HUMAN_ORDER_")))
        {
            Id=LatestIntent84.FindRef(Args[0]);Basis=Id?TEXT("LATEST_TARGET_CONTEXT"):TEXT("UNRESOLVED");
        }
        else if(Stage.StartsWith(TEXT("HUMAN_APPROACH_"))&&Stage!=TEXT("HUMAN_APPROACH_COMMIT"))
        {
            if(bGameId){Id=PrepLink84(Args[0],AnimPath,Args[1]);Basis=TEXT("PREPARATION_GAME_ID");}
        }
        else if(Stage==TEXT("HUMAN_APPROACH_COMMIT"))
        {
            // The expected turn ID is not proof of ARM. Keep this proposal separate until ARM links it.
            const FString Prep=Token84(Detail,TEXT("prepId"));
            if(!Prep.IsEmpty()&&Prep!=TEXT("0")){Id=PrepLink84(Args[0],AnimPath,Prep);Basis=TEXT("COMMIT_PREPARATION");}
            if(Id&&bGameId){GameLinks84.Add(GameKey,Id);CommitFrames84.Add(GameKey,GFrameCounter);}
        }
        else if(Stage==TEXT("HUMAN_ARM")||Stage==TEXT("AI_ARM"))
        {
            const uint64* CommitFrame=CommitFrames84.Find(GameKey);
            const int32 PendingPrep=Stage==TEXT("HUMAN_ARM")&&bGameId&&CommitFrame&&*CommitFrame==GFrameCounter?GameLinks84.FindRef(GameKey):0;
            CommitFrames84.Remove(GameKey);
            Id=InstanceLink84(Args[0],AnimPath,InstanceId);
            if(!Id)Id=NewLink84(TEXT("TURN_WITHOUT_INSTANCE"));
            FLink84& L=Links84.FindChecked(Id);L.Kind=InstanceId!=INDEX_NONE?TEXT("TURN_ARMED"):TEXT("TURN_ARM_WITHOUT_INSTANCE");
            if(Stage==TEXT("AI_ARM")&&Token84(Detail,TEXT("played"))==TEXT("0"))L.Kind=TEXT("TURN_PLAY_FAILED");
            L.Intent=Stage==TEXT("HUMAN_ARM")?LatestIntent84.FindRef(Args[0]):0;
            const FLink84* P=Links84.Find(PendingPrep);
            if(P&&P->Kind==TEXT("PREPARATION")&&P->Intent==L.Intent)L.Prep=PendingPrep;
            if(bGameId)GameLinks84.Add(GameKey,Id);
            Basis=InstanceId!=INDEX_NONE?TEXT("ARM_INSTANCE"):TEXT("ARM_NO_INSTANCE");
        }
        else if(InstanceId!=INDEX_NONE)
        {
            Id=InstanceLink84(Args[0],AnimPath,InstanceId);Basis=TEXT("ACTOR_ANIM_INSTANCE");
        }
        else if(bGameId)
        {
            const int32 Candidate=GameLinks84.FindRef(GameKey);const FLink84* L=Links84.Find(Candidate);
            if(L&&L->Kind.StartsWith(TEXT("TURN_"))){Id=Candidate;Basis=TEXT("TURN_GAME_ID");}
        }
        if(!Id){++UnlinkedEvents84;Basis=TEXT("UNRESOLVED");}
        LinkRow84(TEXT("EVENT"),EventRows,Id,Basis);
    }
    void Start(const TArray<FString>& Args)
    {
        if(!IsInGameThread()||!GEngine||!Enabled)return;
        if(bRecording){UE_LOG(LogSoccerTrace82,Warning,TEXT("[SoccerExporter84] ALREADY_RECORDING"));return;}
        if(Args.Num()>2||(Args.Num()>0&&Args[0]!=TEXT("human")&&Args[0]!=TEXT("all"))||
            (Args.Num()>1&&(!Args[1].IsNumeric()||FCString::Atoi(*Args[1])<1||FCString::Atoi(*Args[1])>MaxSeconds)))
        {UE_LOG(LogSoccerTrace82,Warning,TEXT("Usage: Soccer.TraceStart [human|all] [1..120 seconds]"));return;}
        bAll=Args.Num()>0&&Args[0]==TEXT("all");Seconds=Args.Num()>1?FCString::Atoi(*Args[1]):60;
        TArray<UWorld*> Worlds;
        for(const FWorldContext& Context:GEngine->GetWorldContexts())
            if(Context.WorldType==EWorldType::PIE&&IsValid(Context.World())&&Context.World()->HasBegunPlay())Worlds.AddUnique(Context.World());
        if(Worlds.Num()!=1){UE_LOG(LogSoccerTrace82,Warning,TEXT("[SoccerExporter84] REQUIRE_ONE_ACTIVE_PIE_WORLD count=%d"),Worlds.Num());return;}
        UWorld* World=Worlds[0];int32 Count=0;
        for(TActorIterator<ACharacter> It(World);It;++It)if(Selected(*It))++Count;
        if(Count==0){UE_LOG(LogSoccerTrace82,Warning,TEXT("[SoccerExporter84] NO_SELECTED_PLAYERS start match first"));return;}
        ResolveBall(World);if(!BallMesh.IsValid()){UE_LOG(LogSoccerTrace82,Warning,TEXT("[SoccerExporter84] REQUIRE_ONE_SOCCER_BALL"));return;}
        Folder=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("SoccerProjectExporter"),TEXT("Exporter8_4_")+FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S"))+TEXT("_")+FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(8));
        if(!IFileManager::Get().MakeDirectory(*Folder,true)||!Write(TEXT("ExportManifest.txt"),TEXT("Exporter=8.4\r\nStatus=IN_PROGRESS\r\n")))
        {UE_LOG(LogSoccerTrace82,Error,TEXT("[SoccerExporter84] DIRECTORY_OR_MANIFEST_FAILED"));return;}
        Csv=TEXT("row,frame,frameFromStart,wallElapsedS,worldTimeS,deltaS,phase,actor,playerControlled,mesh,animInstance,montage,montageInstanceId,instanceAvailable,montagePositionS,instanceWeight,montagePlayRate,assetRateScale,turnMarkerS,locomotionBlendSpeed,actorX,actorY,actorZ,actorQx,actorQy,actorQz,actorQw,actorVx,actorVy,actorVz,meshX,meshY,meshZ,meshQx,meshQy,meshQz,meshQw,meshSx,meshSy,meshSz,ballMesh,ballX,ballY,ballZ,ballVx,ballVy,ballVz,ballBoundsRadius,leftFootX,leftFootY,leftFootZ,leftToeX,leftToeY,leftToeZ,rightFootX,rightFootY,rightFootZ,rightToeX,rightToeY,rightToeZ,leftSegmentDistance,rightSegmentDistance\r\n");
        RawCsv=TEXT("traceRow,kind,montageTimeS,sourceSequence,sourceTimeS,status,leftFootX,leftFootY,leftFootZ,leftToeX,leftToeY,leftToeZ,rightFootX,rightFootY,rightFootZ,rightToeX,rightToeY,rightToeZ,errorLF,errorLT,errorRF,errorRT,rawLeftSegmentDistance,rawRightSegmentDistance\r\n");
        EventCsv=TEXT("event,frame,wallElapsedS,worldTimeS,actor,animInstance,gameId,montageInstanceId,stage,detail\r\n");
        RawRows=EventRows=RawUnsupported=EventDropped=0;TurnActorsThisFrame.Reset();
        NextLink84=SweepRows84=LinkRows84=UnlinkedEvents84=NotifyEpoch84=0;
        Previous84.Reset();InstanceLinks84.Reset();GameLinks84.Reset();PrepLinks84.Reset();LatestIntent84.Reset();Links84.Reset();CommitFrames84.Reset();
        LinkCsv84=TEXT("source,row,maneuverId,basis\r\n");
        SweepCsv84=TEXT("sweep,maneuverId,fromTraceRow,toTraceRow,frame,fromPhase,toPhase,foot,startDistance,endDistance,sampledMin,linearLowerBound,fractionAtSampledMin,linearErrorBound,ballBoundsRadius,ballVelocityChange\r\n");
        TraceWorld=World;WorldPath=Path(World);Started=FPlatformTime::Seconds();FirstFrame=GFrameCounter;
        Rows=BeforeRows=AfterRows=PreRows=PostRows=MissingNotifyMesh=UC1ReceiptRows=0;bRowLimit=false;bRecording=true;
        Enabled->Set(1,ECVF_SetByCode);
        UE_LOG(LogSoccerTrace82,Display,TEXT("[SoccerExporter84] START selection=%s players=%d seconds=%d folder=%s"),bAll?TEXT("all"):TEXT("human"),Count,Seconds,*Folder);
    }
}
void Startup()
{
    using namespace Detail82;
    Enabled=IConsoleManager::Get().RegisterConsoleVariable(TEXT("Soccer.Trace82.Enabled"),0,TEXT("Internal notify trace gate. Use Soccer.TraceStart and Soccer.TraceStop."),ECVF_Default);
    StartCommand=IConsoleManager::Get().RegisterConsoleCommand(TEXT("Soccer.TraceStart"),TEXT("Start read-only PIE trace: human|all, duration 1..120 seconds."),FConsoleCommandWithArgsDelegate::CreateStatic(&Start),ECVF_Default);
    StopCommand=IConsoleManager::Get().RegisterConsoleCommand(TEXT("Soccer.TraceStop"),TEXT("Stop trace and save CSV."),FConsoleCommandDelegate::CreateStatic(&Stop),ECVF_Default);
    NotifyCommand=IConsoleManager::Get().RegisterConsoleCommand(TEXT("Soccer.TraceNotify82"),TEXT("Internal native notify diagnostic; do not call manually."),FConsoleCommandWithArgsDelegate::CreateStatic(&NativeNotify),ECVF_Default);
    EventCommand=IConsoleManager::Get().RegisterConsoleCommand(TEXT("Soccer.TraceEvent83"),TEXT("Internal game diagnostic bridge."),FConsoleCommandWithArgsDelegate::CreateStatic(&NativeEvent83),ECVF_Default);
    PreHandle=FWorldDelegates::OnWorldPreActorTick.AddStatic(&Pre);PostHandle=FWorldDelegates::OnWorldPostActorTick.AddStatic(&Post);
    EndHandle=FEditorDelegates::EndPIE.AddStatic(&End);
}
void Shutdown()
{
    using namespace Detail82;
    Finish(TEXT("MODULE_SHUTDOWN"));
    FWorldDelegates::OnWorldPreActorTick.Remove(PreHandle);FWorldDelegates::OnWorldPostActorTick.Remove(PostHandle);FEditorDelegates::EndPIE.Remove(EndHandle);
    if(StartCommand)IConsoleManager::Get().UnregisterConsoleObject(StartCommand);StartCommand=nullptr;
    if(StopCommand)IConsoleManager::Get().UnregisterConsoleObject(StopCommand);StopCommand=nullptr;
    if(NotifyCommand)IConsoleManager::Get().UnregisterConsoleObject(NotifyCommand);NotifyCommand=nullptr;
    if(EventCommand)IConsoleManager::Get().UnregisterConsoleObject(EventCommand);EventCommand=nullptr;
    if(Enabled)IConsoleManager::Get().UnregisterConsoleObject(Enabled);Enabled=nullptr;
}
}
