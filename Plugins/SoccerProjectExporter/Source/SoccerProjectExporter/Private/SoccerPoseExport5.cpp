#include "SoccerPoseExport5.h"
#include "CoreMinimal.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimCompositeBase.h"
#include "Animation/Skeleton.h"
#include "AssetRegistryModule.h"
#include "AssetData.h"
#include "IAssetRegistry.h"
#include "Modules/ModuleManager.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/DateTime.h"
#include "Misc/EngineVersion.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "Misc/ScopedSlowTask.h"
#include "UObject/Package.h"
#include "Editor.h"
#include "Editor/EditorEngine.h"

DEFINE_LOG_CATEGORY_STATIC(LogSoccerPoseExport5, Log, All);

namespace
{
    constexpr float Step5 = .005f;
    constexpr int32 MaxSamples5 = 100000;
    const TCHAR* TransformColumns5 = TEXT("LocalX,LocalY,LocalZ,LocalQX,LocalQY,LocalQZ,LocalQW,LocalSX,LocalSY,LocalSZ,SkeletonX,SkeletonY,SkeletonZ,SkeletonQX,SkeletonQY,SkeletonQZ,SkeletonQW,SkeletonSX,SkeletonSY,SkeletonSZ");
    const TCHAR* FootNames5[] = { TEXT("LeftFoot"), TEXT("LeftToeBase"), TEXT("RightFoot"), TEXT("RightToeBase") };

    FString Csv5(const FString& Value)
    {
        FString S = Value.Replace(TEXT("\""), TEXT("\"\""));
        if (!S.IsEmpty() && (S[0] == TCHAR('=') || S[0] == TCHAR('+') || S[0] == TCHAR('-') || S[0] == TCHAR('@') || S[0] == TCHAR('\t') || S[0] == TCHAR('\r') || S[0] == TCHAR('\n')))
            S = TEXT("'") + S;
        return TEXT("\"") + S + TEXT("\"");
    }
    FString Time5(float Value) { return FString::Printf(TEXT("%.9g"), static_cast<double>(Value)); }
    FString Path5(const UObject* Obj) { return Obj ? Obj->GetPathName() : TEXT(""); }
    FString Transform5(const FTransform& T)
    {
        const FVector P = T.GetLocation(), S = T.GetScale3D();
        const FQuat Q = T.GetRotation();
        return FString::Printf(TEXT("%.6f,%.6f,%.6f,%.9f,%.9f,%.9f,%.9f,%.6f,%.6f,%.6f"), P.X,P.Y,P.Z,Q.X,Q.Y,Q.Z,Q.W,S.X,S.Y,S.Z);
    }
    FString Pair5(const FTransform& Local, const FTransform& Accum)
    { return Transform5(Local) + TEXT(",") + Transform5(Accum); }

    struct FRun5
    {
        FString Folder;
        FString Issues = TEXT("Severity,AssetPath,Message\r\n");
        int32 Errors = 0, Warnings = 0, WriteFailures = 0;
        void Issue(const TCHAR* Severity, const FString& Asset, const FString& Message)
        {
            if (FCString::Strcmp(Severity, TEXT("ERROR")) == 0) { ++Errors; }
            else { ++Warnings; }
            Issues += Csv5(Severity) + TEXT(",") + Csv5(Asset) + TEXT(",") + Csv5(Message) + TEXT("\r\n");
            UE_LOG(LogSoccerPoseExport5, Warning, TEXT("[SoccerExporter5] %s %s %s"), Severity, *Asset, *Message);
        }
        bool Write(const FString& Relative, const FString& Content)
        {
            const FString Full = FPaths::Combine(Folder, Relative);
            if (IFileManager::Get().MakeDirectory(*FPaths::GetPath(Full), true) &&
                FFileHelper::SaveStringToFile(Content, *Full, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) return true;
            ++WriteFailures;
            Issue(TEXT("ERROR"), Relative, TEXT("WRITE_FAILED"));
            return false;
        }
    };

    // Times in the source sequence, not runtime elapsed time. Store exact float
    // values used by the sampler; do not snap event times to the 5 ms grid.
    struct FMarker5
    {
        FString Owner, Source, Name, Boundary, Status;
        int32 Index = 0;
        float OwnerTime = 0.f, SourceTime = 0.f;
    };
    void AddMarker5(FRun5& Run, TArray<FMarker5>& Markers, TMap<FString,TArray<float>>& ExtraTimes,
        UAnimSequenceBase* Owner, int32 Index, float Time, const TCHAR* Boundary)
    {
        FMarker5 M;
        M.Owner = Path5(Owner); M.Index = Index; M.Name = Owner->Notifies[Index].NotifyName.ToString();
        M.Boundary = Boundary; M.OwnerTime = Time; M.Status = TEXT("UNMAPPED");
        UAnimSequence* Source = Cast<UAnimSequence>(Owner);
        float SourceTime = Time;
        if (UAnimMontage* Montage = Cast<UAnimMontage>(Owner))
        {
            // Deliberately support the project's simple forward single-segment montages.
            // Do not invent a source pose for layered, overlapping, looping or reverse montages.
            if (Montage->SlotAnimTracks.Num() == 1 && Montage->SlotAnimTracks[0].AnimTrack.AnimSegments.Num() == 1)
            {
                const FAnimSegment& Segment = Montage->SlotAnimTracks[0].AnimTrack.AnimSegments[0];
                if (IsValid(Segment.AnimReference) && Segment.LoopingCount == 1)
                {
                    const float Rate = Segment.GetValidPlayRate();
                    if (FMath::IsFinite(Rate) && Rate > SMALL_NUMBER && FMath::IsFinite(Segment.StartPos) && FMath::IsFinite(Segment.AnimStartTime) && FMath::IsFinite(Segment.AnimEndTime) && Segment.AnimStartTime <= Segment.AnimEndTime && FMath::IsFinite(Time) && Time >= Segment.StartPos - .001f && Time <= Segment.GetEndPos() + .001f)
                    {
                        Source = Cast<UAnimSequence>(Segment.AnimReference);
                        SourceTime = FMath::Clamp(Segment.AnimStartTime + (Time - Segment.StartPos) * Rate,
                            Segment.AnimStartTime, Segment.AnimEndTime);
                    }
                }
            }
        }
        if (IsValid(Source) && FMath::IsFinite(Source->GetPlayLength()) && Source->GetPlayLength() >= 0.f && FMath::IsFinite(SourceTime) && SourceTime >= -.001f && SourceTime <= Source->GetPlayLength() + .001f)
        {
            M.Source = Path5(Source); M.SourceTime = FMath::Clamp(SourceTime, 0.f, Source->GetPlayLength());
            M.Status = TEXT("MAPPED");
            ExtraTimes.FindOrAdd(M.Source).Add(M.SourceTime);
        }
        else { Run.Issue(TEXT("WARNING"), M.Owner, FString::Printf(TEXT("Notify %d %s: source time unsupported"), Index, Boundary)); }
        Markers.Add(MoveTemp(M));
    }

    bool ValidateRef5(const FReferenceSkeleton& Ref)
    {
        const int32 N = Ref.GetRawBoneNum();
        if (N <= 0 || Ref.GetRawRefBonePose().Num() != N) return false;
        for (int32 I = 0; I < N; ++I)
        {
            const int32 Parent = Ref.GetParentIndex(I);
            if (Parent >= I || Parent < INDEX_NONE || (I > 0 && Parent == INDEX_NONE) || Ref.GetRawRefBonePose()[I].ContainsNaN()) return false;
        }
        return true;
    }
    bool WriteReference5(FRun5& Run, const FString& File, const FReferenceSkeleton& Ref)
    {
        FString Text = FString(TEXT("BoneIndex,BoneName,ParentIndex,ParentName,")) + TransformColumns5 + TEXT("\r\n");
        TArray<FTransform> Accum;
        Accum.SetNum(Ref.GetRawBoneNum());
        for (int32 I=0; I<Accum.Num(); ++I)
        {
            const int32 Parent = Ref.GetParentIndex(I);
            const FTransform& Local = Ref.GetRawRefBonePose()[I];
            Accum[I] = Parent == INDEX_NONE ? Local : Local * Accum[Parent];
            if (Accum[I].ContainsNaN()) return false;
            Text += FString::Printf(TEXT("%d,"), I) + Csv5(Ref.GetBoneName(I).ToString()) + FString::Printf(TEXT(",%d,"), Parent) +
                Csv5(Parent == INDEX_NONE ? FString() : Ref.GetBoneName(Parent).ToString()) + TEXT(",") + Pair5(Local, Accum[I]) + TEXT("\r\n");
        }
        return Run.Write(File, Text);
    }

    struct FSequenceResult5
    {
        FString Status = TEXT("FAILED"), Skeleton, RefFile, PoseFile, FootFile, TrackFile;
        int32 Bones=0, Tracks=0, Frames=0, Samples=0;
        float Length=0.f;
        bool bDirtyAtRead=false, bDirtyAfter=false;
    };

    void SampleSequence5(FRun5& Run, UAnimSequence* Seq, const FString& Prefix, const TArray<float>* Extras,
        TMap<FString,FString>& RefFiles, FSequenceResult5& Result)
    {
        const FString Path = Path5(Seq);
        Result.Length = Seq->GetPlayLength(); Result.Frames = Seq->GetNumberOfFrames();
        Result.Skeleton = Path5(Seq->GetSkeleton());
        if (!IsValid(Seq->GetSkeleton()) || !FMath::IsFinite(Result.Length) || Result.Length < 0.f || Result.Length/Step5 > MaxSamples5 ||
            Seq->IsValidAdditive() || Seq->HasRootMotion() || Seq->bForceRootLock)
        {
            Run.Issue(TEXT("ERROR"), Path, TEXT("Unsupported skeleton, duration, additive or root-motion settings")); return;
        }
        const FReferenceSkeleton& Ref = Seq->GetSkeleton()->GetReferenceSkeleton();
        if (!ValidateRef5(Ref)) { Run.Issue(TEXT("ERROR"), Path, TEXT("Invalid raw reference hierarchy")); return; }
        Result.Bones = Ref.GetRawBoneNum();
        const auto& Names = Seq->GetAnimationTrackNames();
        const auto& Tracks = Seq->GetRawAnimationData();
        Result.Tracks = Tracks.Num();
        if (Tracks.Num() == 0 || Tracks.Num() != Names.Num()) { Run.Issue(TEXT("ERROR"), Path, TEXT("Missing/mismatched raw tracks")); return; }
        TArray<int32> TrackForBone; TrackForBone.Init(INDEX_NONE, Result.Bones);
        for (int32 I=0; I<Names.Num(); ++I)
        {
            const int32 Bone = Ref.FindBoneIndex(Names[I]);
            if (!TrackForBone.IsValidIndex(Bone) || TrackForBone[Bone] != INDEX_NONE || Tracks[I].PosKeys.Num() == 0 || Tracks[I].RotKeys.Num() == 0)
            { Run.Issue(TEXT("ERROR"), Path, TEXT("Invalid, duplicate or empty raw track: ") + Names[I].ToString()); return; }
            TrackForBone[Bone] = I;
        }
        const FString* ExistingRef = RefFiles.Find(Result.Skeleton);
        if (ExistingRef) { Result.RefFile = *ExistingRef; }
        else
        {
            Result.RefFile = FString::Printf(TEXT("Skeletons/%03d_ReferencePose.csv"), RefFiles.Num()+1);
            if (!WriteReference5(Run, Result.RefFile, Ref)) { Run.Issue(TEXT("ERROR"), Path, TEXT("Reference export failed")); return; }
            RefFiles.Add(Result.Skeleton, Result.RefFile);
        }
        int32 FootBones[4]; bool bFeet = true;
        for (int32 I=0; I<4; ++I)
        {
            FootBones[I] = Ref.FindBoneIndex(FName(FootNames5[I]));
            bFeet = bFeet && TrackForBone.IsValidIndex(FootBones[I]);
        }
        if (!bFeet) Run.Issue(TEXT("WARNING"), Path, TEXT("Missing named foot/toe bones; full pose only"));
        TArray<float> Times;
        TSet<float> GridTimes, NativeTimes, EventTimes;
        for (int32 I=0; I<MaxSamples5; ++I)
        {
            const float T = I * Step5;
            if (T >= Result.Length) break;
            Times.Add(T); GridTimes.Add(T);
        }
        Times.Add(Result.Length);
        if (Extras) for (float T : *Extras) { const float E=FMath::Clamp(T,0.f,Result.Length); Times.Add(E); EventTimes.Add(E); }
        // Include the native frame grid as well, without confusing it with the interpolated grid.
        if (Result.Frames > 1 && Result.Frames <= MaxSamples5)
            for (int32 I=0; I<Result.Frames; ++I) { const float T=Result.Length * (static_cast<float>(I)/(Result.Frames-1)); Times.Add(T); NativeTimes.Add(T); }
        Times.Sort();
        int32 Unique=0;
        for (float T : Times) if (Unique == 0 || T != Times[Unique-1]) { Times[Unique++] = T; }
        Times.SetNum(Unique);
        Result.Samples = Times.Num();
        if (static_cast<int64>(Result.Samples)*Result.Bones > 1000000)
        { Run.Issue(TEXT("ERROR"),Path,TEXT("Safety limit: more than one million bone rows in one sequence")); return; }
        Result.PoseFile = TEXT("Poses/") + Prefix + TEXT(".csv");
        Result.TrackFile = TEXT("Tracks/") + Prefix + TEXT(".csv");
        if (bFeet) Result.FootFile = TEXT("Feet/") + Prefix + TEXT(".csv");
        FString TrackText = TEXT("BoneIndex,BoneName,RawTrackIndex,Source,PositionKeys,RotationKeys,ScaleKeys\r\n");
        for (int32 I=0; I<Result.Bones; ++I)
        {
            const int32 Track=TrackForBone[I];
            TrackText += FString::Printf(TEXT("%d,"),I) + Csv5(Ref.GetBoneName(I).ToString()) + FString::Printf(TEXT(",%d,%s,"),Track, Track==INDEX_NONE?TEXT("SKELETON_REFERENCE"):TEXT("RAW_TRACK"));
            TrackText += Track==INDEX_NONE ? TEXT(",,\r\n") : FString::Printf(TEXT("%d,%d,%d\r\n"),Tracks[Track].PosKeys.Num(),Tracks[Track].RotKeys.Num(),Tracks[Track].ScaleKeys.Num());
        }
        FString PoseText = FString(TEXT("SampleIndex,TimeSec,Grid5ms,NativeFrame,NotifyBoundary,Endpoint,BoneIndex,")) + TransformColumns5 + TEXT("\r\n");
        FString FootText = TEXT("SampleIndex,TimeSec,Grid5ms,NativeFrame,NotifyBoundary,Endpoint,LeftFootX,LeftFootY,LeftFootZ,LeftToeBaseX,LeftToeBaseY,LeftToeBaseZ,RightFootX,RightFootY,RightFootZ,RightToeBaseX,RightToeBaseY,RightToeBaseZ\r\n");
        TArray<FTransform> Accum; Accum.SetNum(Result.Bones);
        for (int32 Sample=0; Sample<Times.Num(); ++Sample)
        {
            const float T=Times[Sample];
            const FString Key=FString::Printf(TEXT("%d,"), Sample) + Time5(T) + FString::Printf(TEXT(",%d,%d,%d,%d,"), GridTimes.Contains(T)?1:0, NativeTimes.Contains(T)?1:0, EventTimes.Contains(T)?1:0, T==Result.Length?1:0);
            for (int32 Bone=0; Bone<Result.Bones; ++Bone)
            {
                FTransform Local = Ref.GetRawRefBonePose()[Bone];
                const int32 Track=TrackForBone[Bone], Parent=Ref.GetParentIndex(Bone);
                if (Track != INDEX_NONE) Seq->GetBoneTransform(Local, Track, T, true);
                Accum[Bone] = Parent==INDEX_NONE ? Local : Local * Accum[Parent];
                if (Local.ContainsNaN() || Accum[Bone].ContainsNaN())
                { Run.Issue(TEXT("ERROR"), Path, FString::Printf(TEXT("Invalid transform at sample %d bone %d"),Sample,Bone)); return; }
                PoseText += Key + FString::Printf(TEXT("%d,"),Bone) + Pair5(Local, Accum[Bone]) + TEXT("\r\n");
            }
            if (bFeet)
            {
                FootText += Key.LeftChop(1);
                for (int32 I=0; I<4; ++I)
                {
                    const FVector P=Accum[FootBones[I]].GetLocation();
                    FootText += FString::Printf(TEXT(",%.6f,%.6f,%.6f"),P.X,P.Y,P.Z);
                }
                FootText += TEXT("\r\n");
            }
        }
        bool bOK=Run.Write(Result.TrackFile,TrackText);
        bOK=Run.Write(Result.PoseFile,PoseText) && bOK;
        if (bFeet) bOK=Run.Write(Result.FootFile,FootText) && bOK;
        Result.Status=bOK ? TEXT("OK") : TEXT("WRITE_FAILED");
    }
}

void SoccerPoseExport5::Run(const FString& OutputFolder)
{
    if (!GEditor || GEditor->PlayWorld || !IsInGameThread())
    { UE_LOG(LogSoccerPoseExport5, Warning, TEXT("[SoccerExporter5] STOP_PLAY_FIRST")); return; }
    IAssetRegistry& Registry=FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
    Registry.SearchAllAssets(true);
    TArray<FAssetData> Assets;
    if (!Registry.GetAssetsByPath(FName(TEXT("/Game")),Assets,true,true))
    { UE_LOG(LogSoccerPoseExport5, Error, TEXT("[SoccerExporter5] QUERY_FAILED")); return; }
    Assets.Sort([](const FAssetData& A,const FAssetData& B){ return A.ObjectPath.ToString()<B.ObjectPath.ToString(); });
    TArray<FAssetData> Sequences, Montages;
    for (const FAssetData& Asset : Assets)
    {
        if (Asset.AssetClass==FName(TEXT("AnimSequence"))) Sequences.Add(Asset);
        else if (Asset.AssetClass==FName(TEXT("AnimMontage"))) Montages.Add(Asset);
    }
    const FString Stamp=FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
    FRun5 Run;
    Run.Folder=!OutputFolder.IsEmpty() ? OutputFolder : FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("SoccerProjectExporter"),
        FString::Printf(TEXT("Exporter5_%s_%s"),*Stamp,*FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(8))));
    if (!IFileManager::Get().MakeDirectory(*Run.Folder,true))
    { UE_LOG(LogSoccerPoseExport5, Error, TEXT("[SoccerExporter5] DIRECTORY_FAILED %s"),*Run.Folder); return; }
    // Load metadata first, then sample each sequence only once with all event times.
    TMap<FString,TArray<float>> ExtraTimes;
    TArray<FMarker5> Markers;
    TMap<FString,FString> RefFiles;
    TSet<FString> CompletedPaths;
    FString Inventory=TEXT("SequencePath,SkeletonPath,ReferenceFile,PoseFile,FootFile,TrackFile,LengthSec,Frames,Bones,RawTracks,Samples,DirtyAtRead,DirtyAfterRead,Result\r\n");
    int32 Exported=0, Attempted=0, Mapped=0;
    int64 TotalSamples=0, TotalBoneRows=0;
    bool bCancelled=false;
    FScopedSlowTask Progress(static_cast<float>(Sequences.Num()+Montages.Num()), FText::FromString(TEXT("Soccer Exporter 5: bone trajectories")));
    Progress.MakeDialog(true);
    for (const FAssetData& Asset : Montages)
    {
        if (Progress.ShouldCancel()) { bCancelled=true; break; }
        Progress.EnterProgressFrame(1.f,FText::FromString(Asset.AssetName.ToString()));
        UAnimMontage* Montage=Cast<UAnimMontage>(Asset.GetAsset());
        if (!Montage) { Run.Issue(TEXT("ERROR"),Asset.ObjectPath.ToString(),TEXT("Montage load failed")); continue; }
        const bool bDirty=Montage->GetOutermost()->IsDirty();
        for (int32 I=0; I<Montage->Notifies.Num(); ++I)
        {
            const FAnimNotifyEvent& E=Montage->Notifies[I];
            AddMarker5(Run,Markers,ExtraTimes,Montage,I,E.GetTriggerTime(),TEXT("TRIGGER"));
            if (E.GetDuration()>0.f) AddMarker5(Run,Markers,ExtraTimes,Montage,I,E.GetEndTriggerTime(),TEXT("END"));
        }
        if (bDirty || Montage->GetOutermost()->IsDirty()) Run.Issue(TEXT("WARNING"),Path5(Montage),TEXT("Montage package dirty"));
    }
    for (const FAssetData& Asset : Sequences)
    {
        if (bCancelled || Progress.ShouldCancel()) { bCancelled=true; break; }
        ++Attempted;
        Progress.EnterProgressFrame(1.f,FText::FromString(Asset.AssetName.ToString()));
        const FString Path=Asset.ObjectPath.ToString();
        UE_LOG(LogSoccerPoseExport5,Display,TEXT("[SoccerExporter5] SEQUENCE %d/%d %s"),Attempted,Sequences.Num(),*Path);
        FSequenceResult5 R;
        UAnimSequence* Seq=Cast<UAnimSequence>(Asset.GetAsset());
        if (!Seq) Run.Issue(TEXT("ERROR"),Path,TEXT("Sequence load failed"));
        else
        {
            R.bDirtyAtRead=Seq->GetOutermost()->IsDirty();
            for (int32 I=0; I<Seq->Notifies.Num(); ++I)
            {
                const FAnimNotifyEvent& E=Seq->Notifies[I];
                AddMarker5(Run,Markers,ExtraTimes,Seq,I,E.GetTriggerTime(),TEXT("TRIGGER"));
                if (E.GetDuration()>0.f) AddMarker5(Run,Markers,ExtraTimes,Seq,I,E.GetEndTriggerTime(),TEXT("END"));
            }
            // Asset names are valid UE object names; numeric prefix also disambiguates duplicates.
            const FString Prefix=FString::Printf(TEXT("%03d_%s"),Attempted,*Asset.AssetName.ToString());
            SampleSequence5(Run,Seq,Prefix,ExtraTimes.Find(Path),RefFiles,R);
            R.bDirtyAfter=Seq->GetOutermost()->IsDirty();
            if (R.bDirtyAtRead || R.bDirtyAfter) Run.Issue(TEXT("WARNING"),Path,TEXT("Sequence package dirty"));
        }
        if (R.Status==TEXT("OK"))
        { ++Exported; TotalSamples+=R.Samples; TotalBoneRows+=static_cast<int64>(R.Samples)*R.Bones; CompletedPaths.Add(Path); }
        Inventory += Csv5(Path)+TEXT(",")+Csv5(R.Skeleton)+TEXT(",")+Csv5(R.RefFile)+TEXT(",")+Csv5(R.PoseFile)+TEXT(",")+Csv5(R.FootFile)+TEXT(",")+Csv5(R.TrackFile)+TEXT(",")+Time5(R.Length)+
            FString::Printf(TEXT(",%d,%d,%d,%d,%d,%d,"),R.Frames,R.Bones,R.Tracks,R.Samples,R.bDirtyAtRead?1:0,R.bDirtyAfter?1:0)+Csv5(R.Status)+TEXT("\r\n");
    }
    FString MarkerText=TEXT("OwnerAssetPath,NotifyIndex,NotifyName,Boundary,OwnerTimeSec,SourceSequencePath,SourceTimeSec,Status\r\n");
    for (const FMarker5& M : Markers)
    {
        const bool bAvailable=M.Status==TEXT("MAPPED") && CompletedPaths.Contains(M.Source);
        if (bAvailable) ++Mapped;
        else if (M.Status==TEXT("MAPPED") && !bCancelled) Run.Issue(TEXT("ERROR"),M.Owner,TEXT("Mapped notify has no exported source pose"));
        MarkerText += Csv5(M.Owner)+FString::Printf(TEXT(",%d,"),M.Index)+Csv5(M.Name)+TEXT(",")+Csv5(M.Boundary)+TEXT(",")+Time5(M.OwnerTime)+TEXT(",")+Csv5(M.Source)+TEXT(",")+
            (M.Status==TEXT("MAPPED")?Time5(M.SourceTime):FString())+TEXT(",")+Csv5(bAvailable?TEXT("SAMPLED"):M.Status==TEXT("MAPPED")?TEXT("SOURCE_NOT_EXPORTED"):TEXT("UNMAPPED"))+TEXT("\r\n");
    }
    Run.Write(TEXT("SequenceInventory.csv"),Inventory);
    Run.Write(TEXT("NotifySamples.csv"),MarkerText);
    Run.Write(TEXT("Issues.csv"),Run.Issues);
    const bool bComplete=!bCancelled && Sequences.Num()>0 && Exported==Sequences.Num() && Run.Errors==0 && Run.Warnings==0 && Run.WriteFailures==0;
    const FString Manifest=FString::Printf(TEXT("SoccerProjectExporter - Exporter 5\r\nEngine=%s\r\nUTC=%s\r\nScope=/Game exact AnimSequence; montage notify mapping\r\nStepSec=0.005\r\nSequencesSelected=%d\r\nSequencesAttempted=%d\r\nSequencesExported=%d\r\nMontagesSelected=%d\r\nSkeletons=%d\r\nSamples=%lld\r\nBoneRows=%lld\r\nNotifyBoundaries=%d\r\nNotifyBoundariesSampled=%d\r\nErrors=%d\r\nWarnings=%d\r\nWriteFailures=%d\r\nStatus=%s\r\n\r\nRaw source tracks via GetBoneTransform(raw=true), parent-local and accumulated skeleton space (child * parent). Missing tracks use skeleton reference pose. Raw bones only; virtual bones excluded. Includes time zero, endpoint, 5ms grid, native frame grid and supported notify boundary times. No actor/mesh transform, retargeting, compression, IK, blending, runtime evaluation or physics. Non-additive/no-root-motion/no-force-root-lock only. Montage mapping supports one slot, one forward non-looping segment; source times use valid segment play rate, not runtime montage rate. Trigger times include engine offsets. No asset edits or saves requested.\r\n"),
        *FEngineVersion::Current().ToString(),*Stamp,Sequences.Num(),Attempted,Exported,Montages.Num(),RefFiles.Num(),static_cast<long long>(TotalSamples),static_cast<long long>(TotalBoneRows),Markers.Num(),Mapped,Run.Errors,Run.Warnings,Run.WriteFailures,bCancelled?TEXT("CANCELLED"):bComplete?TEXT("COMPLETE"):TEXT("PARTIAL"));
    const bool bManifest=Run.Write(TEXT("ExportManifest.txt"),Manifest);
    UE_LOG(LogSoccerPoseExport5,Display,TEXT("[SoccerExporter5] %s sequences=%d/%d samples=%lld"), bComplete && bManifest?TEXT("DONE"):bCancelled?TEXT("CANCELLED"):TEXT("PARTIAL"),Exported,Sequences.Num(),static_cast<long long>(TotalSamples));
    if (OutputFolder.IsEmpty()) { FPlatformProcess::ExploreFolder(*Run.Folder); }
}
