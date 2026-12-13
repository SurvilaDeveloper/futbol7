#include "CoreMinimal.h"
#include "SoccerBlueprintExport2.h"
#include "SoccerPoseExport5.h"
#include "SoccerPhysicsExport6.h"
#include "SoccerRuntimeExport81.h"
#include "SoccerTraceExport82.h"
#include "Modules/ModuleManager.h"
#include "AssetRegistryModule.h"
#include "AssetData.h"
#include "IAssetRegistry.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Framework/MultiBox/MultiBoxExtender.h"
#include "Framework/Commands/UIAction.h"
#include "HAL/ConsoleManager.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "LevelEditor.h"
#include "Editor.h"
#include "Editor/EditorEngine.h"
#include "Engine/World.h"
#include "Misc/DateTime.h"
#include "Misc/EngineVersion.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"

#define LOCTEXT_NAMESPACE "SoccerProjectExporter"
DEFINE_LOG_CATEGORY_STATIC(LogSoccerProjectExporter, Log, All);

namespace
{
    // Quote every text field, including embedded quotes and line breaks.
    FString CsvCell(const FString& Value)
    {
        FString Escaped = Value.Replace(TEXT("\""), TEXT("\"\""));
        // Protect spreadsheet viewers from formula interpretation of asset tags.
        if (!Escaped.IsEmpty() && (Escaped[0] == TCHAR('=') || Escaped[0] == TCHAR('+') ||
            Escaped[0] == TCHAR('-') || Escaped[0] == TCHAR('@') ||
            Escaped[0] == TCHAR('\t') || Escaped[0] == TCHAR('\r') || Escaped[0] == TCHAR('\n')))
        {
            Escaped = TEXT("'") + Escaped;
        }
        return TEXT("\"") + Escaped + TEXT("\"");
    }

    FString TagValue(const FAssetData& Asset, const FName TagName)
    {
        FString Value;
        Asset.GetTagValue(TagName, Value);
        return Value;
    }

    bool WriteReport(const FString& Folder, const TCHAR* Name, const FString& Content)
    {
        const FString Filename = FPaths::Combine(Folder, Name);
        if (!FFileHelper::SaveStringToFile(Content, *Filename, FFileHelper::EEncodingOptions::ForceUTF8))
        {
            UE_LOG(LogSoccerProjectExporter, Error, TEXT("[SoccerExporter1] WRITE_FAILED %s"), *Filename);
            return false;
        }
        return true;
    }
}

class FSoccerProjectExporterModule final : public IModuleInterface
{
public:
    virtual void StartupModule() override
    {
        if (IsRunningCommandlet())
        {
            return;
        }
        ExportCommand = IConsoleManager::Get().RegisterConsoleCommand(
            TEXT("Soccer.ExportInventory"),
            TEXT("Export a read-only inventory of saved /Game assets to Saved/SoccerProjectExporter."),
            FConsoleCommandDelegate::CreateRaw(this, &FSoccerProjectExporterModule::ExportInventory),
            ECVF_Default);

        BlueprintCommand = IConsoleManager::Get().RegisterConsoleCommand(
            TEXT("Soccer.ExportBlueprints"),
            TEXT("Export Blueprint graphs, class defaults and component templates (editor only)."),
            FConsoleCommandDelegate::CreateRaw(this, &FSoccerProjectExporterModule::ExportBlueprints),
            ECVF_Default);
        AnimBlueprintCommand = IConsoleManager::Get().RegisterConsoleCommand(
            TEXT("Soccer.ExportAnimBlueprints"),
            TEXT("Export Animation Blueprint graphs, blend spaces and skeleton settings (editor only)."),
            FConsoleCommandDelegate::CreateRaw(this, &FSoccerProjectExporterModule::ExportAnimBlueprints),
            ECVF_Default);
        AnimationAssetCommand = IConsoleManager::Get().RegisterConsoleCommand(
            TEXT("Soccer.ExportAnimations"),
            TEXT("Export animation sequences, montages, segments and notifies (editor only)."),
            FConsoleCommandDelegate::CreateRaw(this, &FSoccerProjectExporterModule::ExportAnimationAssets),
            ECVF_Default);
        PoseCommand = IConsoleManager::Get().RegisterConsoleCommand(
            TEXT("Soccer.ExportBoneTrajectories"),
            TEXT("Export raw animation bone poses and foot trajectories (editor only)."),
            FConsoleCommandDelegate::CreateRaw(this, &FSoccerProjectExporterModule::ExportBoneTrajectories),
            ECVF_Default);
        PhysicsCommand = IConsoleManager::Get().RegisterConsoleCommand(
            TEXT("Soccer.ExportPhysics"),
            TEXT("Export physics assets, collision geometry, component templates and loaded editor world."),
            FConsoleCommandDelegate::CreateRaw(this, &FSoccerProjectExporterModule::ExportPhysics),
            ECVF_Default);
        CompleteCommand = IConsoleManager::Get().RegisterConsoleCommand(
            TEXT("Soccer.ExportComplete"),
            TEXT("Export a single report. No args or all: stages 1-6; light: 1,2,3,4,6; or list stage numbers separated by spaces (e.g. 1 6)."),
            FConsoleCommandWithArgsDelegate::CreateRaw(this, &FSoccerProjectExporterModule::ExportComplete),
            ECVF_Default);
        RuntimeCommand81 = IConsoleManager::Get().RegisterConsoleCommand(
            TEXT("Soccer.ExportRuntime"),
            TEXT("Capture current soccer character and ball settings in active PIE worlds (manual snapshot)."),
            FConsoleCommandDelegate::CreateStatic(&SoccerRuntimeExport81::Run), ECVF_Default);
        SoccerTraceExport82::Startup();
        FLevelEditorModule& LevelEditor = FModuleManager::LoadModuleChecked<FLevelEditorModule>(TEXT("LevelEditor"));
        MenuExtender = MakeShareable(new FExtender());
        MenuExtender->AddMenuExtension(TEXT("WindowLayout"), EExtensionHook::After, nullptr,
            FMenuExtensionDelegate::CreateRaw(this, &FSoccerProjectExporterModule::AddMenuEntry));
        LevelEditor.GetMenuExtensibilityManager()->AddExtender(MenuExtender);
        UE_LOG(LogSoccerProjectExporter, Display, TEXT("[SoccerExporter1] READY command=Soccer.ExportInventory"));
    }

    virtual void ShutdownModule() override
    {
        if (RuntimeCommand81) SoccerTraceExport82::Shutdown();
        if (RuntimeCommand81)
        {
            IConsoleManager::Get().UnregisterConsoleObject(RuntimeCommand81);
            RuntimeCommand81 = nullptr;
        }
        if (CompleteCommand)
        {
            IConsoleManager::Get().UnregisterConsoleObject(CompleteCommand);
            CompleteCommand = nullptr;
        }
        if (PhysicsCommand)
        {
            IConsoleManager::Get().UnregisterConsoleObject(PhysicsCommand);
            PhysicsCommand = nullptr;
        }
        if (PoseCommand)
        {
            IConsoleManager::Get().UnregisterConsoleObject(PoseCommand);
            PoseCommand = nullptr;
        }
        if (AnimationAssetCommand)
        {
            IConsoleManager::Get().UnregisterConsoleObject(AnimationAssetCommand);
            AnimationAssetCommand = nullptr;
        }
        if (AnimBlueprintCommand)
        {
            IConsoleManager::Get().UnregisterConsoleObject(AnimBlueprintCommand);
            AnimBlueprintCommand = nullptr;
        }
        if (BlueprintCommand)
        {
            IConsoleManager::Get().UnregisterConsoleObject(BlueprintCommand);
            BlueprintCommand = nullptr;
        }
        if (ExportCommand)
        {
            IConsoleManager::Get().UnregisterConsoleObject(ExportCommand);
            ExportCommand = nullptr;
        }
        if (MenuExtender.IsValid() && FModuleManager::Get().IsModuleLoaded(TEXT("LevelEditor")))
        {
            FLevelEditorModule& LevelEditor = FModuleManager::GetModuleChecked<FLevelEditorModule>(TEXT("LevelEditor"));
            LevelEditor.GetMenuExtensibilityManager()->RemoveExtender(MenuExtender);
        }
        MenuExtender.Reset();
    }

private:
    IConsoleObject* ExportCommand = nullptr;
    IConsoleObject* BlueprintCommand = nullptr;
    IConsoleObject* AnimBlueprintCommand = nullptr;
    IConsoleObject* AnimationAssetCommand = nullptr;
    IConsoleObject* PoseCommand = nullptr;
    IConsoleObject* PhysicsCommand = nullptr;
    IConsoleObject* CompleteCommand = nullptr;
    IConsoleObject* RuntimeCommand81 = nullptr;
    TSharedPtr<FExtender> MenuExtender;
    bool bExporting = false;

    void AddMenuEntry(FMenuBuilder& Builder)
    {
        Builder.AddMenuEntry(
            LOCTEXT("ExportInventory", "Soccer Tools - Export Asset Inventory"),
            LOCTEXT("ExportInventoryTooltip", "Write a read-only CSV inventory of saved project assets."),
            FSlateIcon(),
            FUIAction(FExecuteAction::CreateRaw(this, &FSoccerProjectExporterModule::ExportInventory)));
        Builder.AddMenuEntry(
            LOCTEXT("ExportBlueprints", "Soccer Tools - Export Blueprints"),
            LOCTEXT("ExportBlueprintsTooltip", "Write Blueprint graphs, defaults and component templates."),
            FSlateIcon(),
            FUIAction(FExecuteAction::CreateRaw(this, &FSoccerProjectExporterModule::ExportBlueprints)));
        Builder.AddMenuEntry(
            LOCTEXT("ExportAnimBlueprints", "Soccer Tools - Export Animation Blueprints"),
            LOCTEXT("ExportAnimBlueprintsTooltip", "Write animation graphs, state machines, blend spaces and skeleton settings."),
            FSlateIcon(),
            FUIAction(FExecuteAction::CreateRaw(this, &FSoccerProjectExporterModule::ExportAnimBlueprints)));
        Builder.AddMenuEntry(
            LOCTEXT("ExportAnimationAssets", "Soccer Tools - Export Animations"),
            LOCTEXT("ExportAnimationAssetsTooltip", "Write animation sequence, montage, segment and notify metadata."),
            FSlateIcon(),
            FUIAction(FExecuteAction::CreateRaw(this, &FSoccerProjectExporterModule::ExportAnimationAssets)));
        Builder.AddMenuEntry(
            LOCTEXT("ExportBoneTrajectories", "Soccer Tools - Export Bone Trajectories"),
            LOCTEXT("ExportBoneTrajectoriesTooltip", "Sample raw animation bone transforms and foot trajectories every 5 ms."),
            FSlateIcon(),
            FUIAction(FExecuteAction::CreateRaw(this, &FSoccerProjectExporterModule::ExportBoneTrajectories)));
        Builder.AddMenuEntry(
            LOCTEXT("ExportPhysics", "Soccer Tools - Export Physics"),
            LOCTEXT("ExportPhysicsTooltip", "Write physics assets, collision shapes, materials, component templates and editor world."),
            FSlateIcon(),
            FUIAction(FExecuteAction::CreateRaw(this, &FSoccerProjectExporterModule::ExportPhysics)));
        Builder.AddMenuEntry(
            LOCTEXT("ExportComplete7", "Soccer Tools - Export Complete Report"),
            LOCTEXT("ExportComplete7Tooltip", "Run all six exporters into one folder. Includes large raw pose CSV files."),
            FSlateIcon(),
            FUIAction(FExecuteAction::CreateRaw(this, &FSoccerProjectExporterModule::ExportCompleteAll7)));
        Builder.AddMenuEntry(
            LOCTEXT("ExportLight7", "Soccer Tools - Export Complete Report (Light)"),
            LOCTEXT("ExportLight7Tooltip", "Run stages 1, 2, 3, 4 and 6; omit large raw pose CSV files."),
            FSlateIcon(),
            FUIAction(FExecuteAction::CreateRaw(this, &FSoccerProjectExporterModule::ExportCompleteLight7)));
    }

    void ExportPhysics()
    {
        if (bExporting)
        {
            UE_LOG(LogSoccerProjectExporter, Warning, TEXT("[SoccerExporter6] BUSY"));
            return;
        }
        TGuardValue<bool> ExportGuard(bExporting, true);
        SoccerPhysicsExport6::Run();
    }

    void ExportBoneTrajectories()
    {
        if (bExporting)
        {
            UE_LOG(LogSoccerProjectExporter, Warning, TEXT("[SoccerExporter5] BUSY"));
            return;
        }
        TGuardValue<bool> ExportGuard(bExporting, true);
        SoccerPoseExport5::Run();
    }

    void ExportAnimationAssets()
    {
        if (bExporting)
        {
            UE_LOG(LogSoccerProjectExporter, Warning, TEXT("[SoccerExporter4] BUSY"));
            return;
        }
        TGuardValue<bool> ExportGuard(bExporting, true);
        SoccerBlueprintExport2::RunAnimationAssets();
    }

    void ExportAnimBlueprints()
    {
        if (bExporting)
        {
            UE_LOG(LogSoccerProjectExporter, Warning, TEXT("[SoccerExporter3] BUSY"));
            return;
        }
        TGuardValue<bool> ExportGuard(bExporting, true);
        SoccerBlueprintExport2::RunAnimationBlueprints();
    }

    void ExportBlueprints()
    {
        if (bExporting)
        {
            UE_LOG(LogSoccerProjectExporter, Warning, TEXT("[SoccerExporter2] BUSY"));
            return;
        }
        TGuardValue<bool> ExportGuard(bExporting, true);
        SoccerBlueprintExport2::Run();
    }

    void ExportInventory()
    {
        if (bExporting)
        {
            UE_LOG(LogSoccerProjectExporter, Warning, TEXT("[SoccerExporter1] BUSY"));
            return;
        }
        TGuardValue<bool> ExportGuard(bExporting, true);
        RunInventory7(FString());
    }

    void RunInventory7(const FString& OutputFolder)
    {
        UE_LOG(LogSoccerProjectExporter, Display, TEXT("[SoccerExporter1] START scope=/Game"));
        FAssetRegistryModule& RegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
        IAssetRegistry& Registry = RegistryModule.Get();
        // Wait for indexing. This does not call GetAsset() or load asset objects.
        Registry.SearchAllAssets(true);
        TArray<FAssetData> Assets;
        const bool bQueryOK = Registry.GetAssetsByPath(FName(TEXT("/Game")), Assets, true, true);
        if (!bQueryOK || Assets.Num() == 0)
        {
            UE_LOG(LogSoccerProjectExporter, Error, TEXT("[SoccerExporter1] NO_ASSETS query=%d count=%d"), bQueryOK ? 1 : 0, Assets.Num());
            return;
        }
        Assets.Sort([](const FAssetData& A, const FAssetData& B)
        {
            return A.ObjectPath.ToString() < B.ObjectPath.ToString();
        });

        const FString Stamp = FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
        const FString RunName = FString::Printf(TEXT("Exporter1_%s_%s"), *Stamp, *FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(8));
        const FString Folder = !OutputFolder.IsEmpty() ? OutputFolder : FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SoccerProjectExporter"), RunName));
        if (!IFileManager::Get().MakeDirectory(*Folder, true))
        {
            UE_LOG(LogSoccerProjectExporter, Error, TEXT("[SoccerExporter1] DIRECTORY_FAILED %s"), *Folder);
            return;
        }

        FString Inventory = TEXT("AssetClass,AssetName,ObjectPath,PackageName,PackagePath,GeneratedClass,ParentClass,NativeParentClass,Skeleton\r\n");
        TMap<FName, int32> Counts;
        for (const FAssetData& Asset : Assets)
        {
            ++Counts.FindOrAdd(Asset.AssetClass);
            Inventory += CsvCell(Asset.AssetClass.ToString()) + TEXT(",")
                + CsvCell(Asset.AssetName.ToString()) + TEXT(",")
                + CsvCell(Asset.ObjectPath.ToString()) + TEXT(",")
                + CsvCell(Asset.PackageName.ToString()) + TEXT(",")
                + CsvCell(Asset.PackagePath.ToString()) + TEXT(",")
                + CsvCell(TagValue(Asset, FName(TEXT("GeneratedClass")))) + TEXT(",")
                + CsvCell(TagValue(Asset, FName(TEXT("ParentClass")))) + TEXT(",")
                + CsvCell(TagValue(Asset, FName(TEXT("NativeParentClass")))) + TEXT(",")
                + CsvCell(TagValue(Asset, FName(TEXT("Skeleton")))) + TEXT("\r\n");
        }
        TArray<FName> Classes;
        Counts.GetKeys(Classes);
        Classes.Sort([](const FName& A, const FName& B) { return A.ToString() < B.ToString(); });
        FString Summary = TEXT("AssetClass,Count\r\n");
        for (const FName& ClassName : Classes)
        {
            Summary += CsvCell(ClassName.ToString()) + FString::Printf(TEXT(",%d\r\n"), Counts.FindChecked(ClassName));
        }
        const bool bInventoryOK = WriteReport(Folder, TEXT("AssetInventory.csv"), Inventory);
        const bool bSummaryOK = WriteReport(Folder, TEXT("AssetClassSummary.csv"), Summary);
        const FString Manifest = FString::Printf(
            TEXT("SoccerProjectExporter - Exporter 1\r\nEngine=%s\r\nUTC=%s\r\nScope=/Game recursive\r\nSavedRegistryOnly=true\r\nAssets=%d\r\nClasses=%d\r\nInventoryWritten=%d\r\nSummaryWritten=%d\r\nStatus=%s\r\n\r\nEmpty optional tags mean the registry did not provide a value.\r\nNo Blueprint graphs, effective defaults, dependency graph, animations or runtime pose data are exported yet.\r\n"),
            *FEngineVersion::Current().ToString(), *Stamp, Assets.Num(), Classes.Num(),
            bInventoryOK ? 1 : 0, bSummaryOK ? 1 : 0,
            (bInventoryOK && bSummaryOK) ? TEXT("COMPLETE") : TEXT("PARTIAL"));
        const bool bManifestOK = WriteReport(Folder, TEXT("ExportManifest.txt"), Manifest);
        if (!(bInventoryOK && bSummaryOK && bManifestOK))
        {
            UE_LOG(LogSoccerProjectExporter, Error, TEXT("[SoccerExporter1] PARTIAL folder=%s"), *Folder);
            return;
        }
        UE_LOG(LogSoccerProjectExporter, Display, TEXT("[SoccerExporter1] DONE assets=%d classes=%d"), Assets.Num(), Classes.Num());
        UE_LOG(LogSoccerProjectExporter, Display, TEXT("[SoccerExporter1] OUTPUT %s"), *Folder);
        if (OutputFolder.IsEmpty()) { FPlatformProcess::ExploreFolder(*Folder); }
    }

    void ExportCompleteAll7()
    {
        const TArray<FString> Args7;
        ExportComplete(Args7);
    }

    void ExportCompleteLight7()
    {
        TArray<FString> Args7;
        Args7.Add(TEXT("light"));
        ExportComplete(Args7);
    }

    // Read child manifests, not Output Log text. Each child writes its own report.
    FString ReadStageStatus7(const FString& StageFolder7) const
    {
        FString Manifest7;
        if (!FFileHelper::LoadFileToString(Manifest7, *FPaths::Combine(StageFolder7, TEXT("ExportManifest.txt"))))
        {
            return TEXT("NO_MANIFEST");
        }
        TArray<FString> Lines7;
        Manifest7.ParseIntoArrayLines(Lines7);
        for (const FString& Line7 : Lines7)
        {
            if (Line7.StartsWith(TEXT("Status=")))
            {
                const FString Status7 = Line7.Mid(7).TrimStartAndEnd();
                if (Status7 == TEXT("COMPLETE") || Status7 == TEXT("PARTIAL") || Status7 == TEXT("CANCELLED"))
                {
                    return Status7;
                }
                return TEXT("INVALID_STATUS");
            }
        }
        return TEXT("INVALID_STATUS");
    }

    void ExportComplete(const TArray<FString>& Args7)
    {
        if (bExporting || !IsInGameThread() || !GEditor || GEditor->PlayWorld)
        {
            UE_LOG(LogSoccerProjectExporter, Warning, TEXT("[SoccerExporter7] BUSY_OR_STOP_PLAY_FIRST"));
            return;
        }
        const TCHAR* Names7[] = { TEXT("Inventory"), TEXT("Blueprints"), TEXT("AnimBlueprints"), TEXT("Animations"), TEXT("BoneTrajectories"), TEXT("Physics") };
        bool Selected7[6] = { false, false, false, false, false, false };
        if (Args7.Num() == 0 || (Args7.Num() == 1 && Args7[0].Equals(TEXT("all"), ESearchCase::IgnoreCase)))
        {
            for (bool& Flag7 : Selected7) { Flag7 = true; }
        }
        else if (Args7.Num() == 1 && Args7[0].Equals(TEXT("light"), ESearchCase::IgnoreCase))
        {
            for (int32 Stage7 = 0; Stage7 < 6; ++Stage7) { Selected7[Stage7] = Stage7 != 4; }
        }
        else
        {
            for (const FString& Arg7 : Args7)
            {
                if (Arg7.Len() != 1 || Arg7[0] < TCHAR('1') || Arg7[0] > TCHAR('6'))
                {
                    UE_LOG(LogSoccerProjectExporter, Error, TEXT("[SoccerExporter7] INVALID_SELECTION. Use all, light or stage numbers 1 2 3 4 5 6 separated by spaces."));
                    return;
                }
                Selected7[Arg7[0] - TCHAR('1')] = true;
            }
        }
        TGuardValue<bool> ExportGuard7(bExporting, true);
        const FDateTime Start7 = FDateTime::UtcNow();
        const FString Stamp7 = Start7.ToString(TEXT("%Y%m%d-%H%M%S"));
        const FString RunName7 = FString::Printf(TEXT("Exporter7_%s_%s"), *Stamp7, *FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(8));
        const FString Root7 = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SoccerProjectExporter"), RunName7));
        if (!IFileManager::Get().MakeDirectory(*Root7, true))
        {
            UE_LOG(LogSoccerProjectExporter, Error, TEXT("[SoccerExporter7] DIRECTORY_FAILED %s"), *Root7);
            return;
        }
        const UWorld* World7 = GEditor->GetEditorWorldContext().World();
        const FString WorldPath7 = World7 ? World7->GetPathName() : TEXT("NONE");
        FString States7[6];
        double Seconds7[6] = {};
        int32 SelectedCount7 = 0;
        for (int32 Stage7 = 0; Stage7 < 6; ++Stage7)
        {
            States7[Stage7] = Selected7[Stage7] ? TEXT("PENDING") : TEXT("SKIPPED");
            if (Selected7[Stage7]) { ++SelectedCount7; }
        }
        // Checkpoint after every stage: an interrupted export cannot look complete.
        const auto SaveCommon7 = [&](const TCHAR* Overall7) -> bool
        {
            int32 CompleteCount7 = 0;
            FString Table7 = TEXT("Stage,Name,Selected,RelativeFolder,Status,ElapsedSec\r\n");
            FString StageLines7;
            for (int32 Index7 = 0; Index7 < 6; ++Index7)
            {
                if (States7[Index7] == TEXT("COMPLETE")) { ++CompleteCount7; }
                const FString Relative7 = Selected7[Index7] ? FString::Printf(TEXT("Exporter%d"), Index7 + 1) : FString();
                Table7 += FString::Printf(TEXT("%d,%s,%d,%s,%s,%.3f\r\n"), Index7 + 1, Names7[Index7], Selected7[Index7] ? 1 : 0, *Relative7, *States7[Index7], Seconds7[Index7]);
                StageLines7 += FString::Printf(TEXT("Exporter%d=%s\r\n"), Index7 + 1, *States7[Index7]);
            }
            const bool bTable7 = WriteReport(Root7, TEXT("StageSummary.csv"), Table7);
            const FString Common7 = FString::Printf(TEXT("SoccerProjectExporter - Exporter 7\r\nEngine=%s\r\nUTC=%s\r\nEditorWorld=%s\r\nSelectedStages=%d\r\nCompleteStages=%d\r\nRawPoseStageSelected=%d\r\nElapsedSec=%.3f\r\nStatus=%s\r\n%s\r\nStatus applies to selected stages only. Child manifests and Issues.csv remain authoritative for detailed scope and warnings. Static editor report, not runtime. No project source or config files copied; no asset saves.\r\n"),
                *FEngineVersion::Current().ToString(), *Stamp7, *WorldPath7, SelectedCount7, CompleteCount7, Selected7[4] ? 1 : 0, (FDateTime::UtcNow() - Start7).GetTotalSeconds(), bTable7 ? Overall7 : TEXT("PARTIAL"), *StageLines7);
            const bool bCommon7 = WriteReport(Root7, TEXT("ExportManifest.txt"), Common7);
            return bTable7 && bCommon7;
        };
        if (!SaveCommon7(TEXT("IN_PROGRESS"))) { return; }
        bool bCancelled7 = false;
        bool bReportOK7 = true;
        UE_LOG(LogSoccerProjectExporter, Display, TEXT("[SoccerExporter7] START selected=%d world=%s"), SelectedCount7, *WorldPath7);
        for (int32 Stage7 = 0; Stage7 < 6; ++Stage7)
        {
            if (!Selected7[Stage7]) { continue; }
            if (bCancelled7 || !bReportOK7)
            {
                States7[Stage7] = TEXT("NOT_RUN");
                continue;
            }
            States7[Stage7] = TEXT("RUNNING");
            if (!SaveCommon7(TEXT("IN_PROGRESS")))
            {
                States7[Stage7] = TEXT("NOT_RUN");
                bReportOK7 = false;
                continue;
            }
            const FString StageFolder7 = FPaths::Combine(Root7, FString::Printf(TEXT("Exporter%d"), Stage7 + 1));
            const FDateTime StageStart7 = FDateTime::UtcNow();
            UE_LOG(LogSoccerProjectExporter, Display, TEXT("[SoccerExporter7] STAGE %d START %s"), Stage7 + 1, Names7[Stage7]);
            switch (Stage7)
            {
            case 0: RunInventory7(StageFolder7); break;
            case 1: SoccerBlueprintExport2::Run(StageFolder7); break;
            case 2: SoccerBlueprintExport2::RunAnimationBlueprints(StageFolder7); break;
            case 3: SoccerBlueprintExport2::RunAnimationAssets(StageFolder7); break;
            case 4: SoccerPoseExport5::Run(StageFolder7); break;
            case 5: SoccerPhysicsExport6::Run(StageFolder7); break;
            default: break;
            }
            States7[Stage7] = ReadStageStatus7(StageFolder7);
            Seconds7[Stage7] = (FDateTime::UtcNow() - StageStart7).GetTotalSeconds();
            bCancelled7 = States7[Stage7] == TEXT("CANCELLED");
            UE_LOG(LogSoccerProjectExporter, Display, TEXT("[SoccerExporter7] STAGE %d %s sec=%.3f"), Stage7 + 1, *States7[Stage7], Seconds7[Stage7]);
            bReportOK7 = SaveCommon7(TEXT("IN_PROGRESS"));
        }
        bool bAllSelectedComplete7 = bReportOK7;
        for (int32 Stage7 = 0; Stage7 < 6; ++Stage7)
        {
            if (Selected7[Stage7] && States7[Stage7] != TEXT("COMPLETE")) { bAllSelectedComplete7 = false; }
        }
        const TCHAR* Final7 = bCancelled7 ? TEXT("CANCELLED") : bAllSelectedComplete7 ? TEXT("COMPLETE") : TEXT("PARTIAL");
        const bool bFinalWrite7 = SaveCommon7(Final7);
        UE_LOG(LogSoccerProjectExporter, Display, TEXT("[SoccerExporter7] %s OUTPUT %s"), bFinalWrite7 ? Final7 : TEXT("PARTIAL_REPORT_WRITE_FAILED"), *Root7);
        FPlatformProcess::ExploreFolder(*Root7);
    }

};

IMPLEMENT_MODULE(FSoccerProjectExporterModule, SoccerProjectExporter)
#undef LOCTEXT_NAMESPACE
