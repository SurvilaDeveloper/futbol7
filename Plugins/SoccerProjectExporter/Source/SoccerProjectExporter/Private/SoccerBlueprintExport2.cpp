#include "SoccerBlueprintExport2.h"
#include "CoreMinimal.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimCompositeBase.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Animation/Skeleton.h"
#include "AssetRegistryModule.h"
#include "AssetData.h"
#include "IAssetRegistry.h"
#include "Modules/ModuleManager.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/SCS_Node.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "UObject/UnrealType.h"
#include "UObject/UObjectHash.h"
#include "UObject/Package.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/DateTime.h"
#include "Misc/EngineVersion.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "Editor.h"
#include "Editor/EditorEngine.h"

DEFINE_LOG_CATEGORY_STATIC(LogSoccerExporter2, Log, All);

namespace
{
    using FJson = TSharedPtr<FJsonObject>;
    using FJsonArray = TArray<TSharedPtr<FJsonValue>>;

    FString ObjectPath(const UObject* Object)
    {
        return Object ? Object->GetPathName() : TEXT("");
    }

    FString Csv(const FString& Value)
    {
        FString Escaped = Value.Replace(TEXT("\""), TEXT("\"\""));
        if (!Escaped.IsEmpty() && (Escaped[0] == TCHAR('=') || Escaped[0] == TCHAR('+') ||
            Escaped[0] == TCHAR('-') || Escaped[0] == TCHAR('@') || Escaped[0] == TCHAR('\t') ||
            Escaped[0] == TCHAR('\r') || Escaped[0] == TCHAR('\n')))
        {
            Escaped = TEXT("'") + Escaped;
        }
        return TEXT("\"") + Escaped + TEXT("\"");
    }

    FString SafeName(const FString& Name)
    {
        // Prefix with an ordinal at call sites, also avoiding Windows reserved basenames.
        FString Out;
        for (TCHAR Ch : Name)
        {
            const bool bSafe = (Ch >= TCHAR('a') && Ch <= TCHAR('z')) ||
                (Ch >= TCHAR('A') && Ch <= TCHAR('Z')) ||
                (Ch >= TCHAR('0') && Ch <= TCHAR('9')) || Ch == TCHAR('_') || Ch == TCHAR('-');
            Out.AppendChar(bSafe ? Ch : TCHAR('_'));
        }
        return Out.Left(48);
    }

    struct FExportRun
    {
        int32 FilesWritten = 0;
        int32 WriteFailures = 0;
        int32 AssetFailures = 0;
        int32 Warnings = 0;
        FString Issues = TEXT("Severity,ObjectPath,Detail\r\n");

        void Issue(const FString& Severity, const FString& Path, const FString& Detail)
        {
            Issues += Csv(Severity) + TEXT(",") + Csv(Path) + TEXT(",") + Csv(Detail) + TEXT("\r\n");
            if (Severity == TEXT("WARNING")) { ++Warnings; }
            UE_LOG(LogSoccerExporter2, Warning, TEXT("[SoccerExporter2] %s %s %s"), *Severity, *Path, *Detail);
        }

        bool Write(const FString& Path, const FString& Contents)
        {
            IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
            if (!FFileHelper::SaveStringToFile(Contents, *Path, FFileHelper::EEncodingOptions::ForceUTF8))
            {
                ++WriteFailures;
                Issue(TEXT("ERROR"), Path, TEXT("Write failed"));
                return false;
            }
            ++FilesWritten;
            return true;
        }

        bool Json(const FString& Path, const FJson& Root)
        {
            FString Contents;
            TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Contents);
            if (!FJsonSerializer::Serialize(Root.ToSharedRef(), Writer))
            {
                ++WriteFailures;
                Issue(TEXT("ERROR"), Path, TEXT("JSON serialization failed"));
                return false;
            }
            return Write(Path, Contents);
        }
    };

    FJson DescribePinType(const FEdGraphPinType& Type)
    {
        FJson Result = MakeShared<FJsonObject>();
        Result->SetStringField(TEXT("category"), Type.PinCategory.ToString());
        Result->SetStringField(TEXT("subcategory"), Type.PinSubCategory.ToString());
        Result->SetStringField(TEXT("subcategoryObject"), ObjectPath(Type.PinSubCategoryObject.Get()));
        Result->SetNumberField(TEXT("containerType"), static_cast<int32>(Type.ContainerType));
        Result->SetBoolField(TEXT("reference"), Type.bIsReference);
        Result->SetBoolField(TEXT("const"), Type.bIsConst);
        Result->SetStringField(TEXT("mapValueCategory"), Type.PinValueType.TerminalCategory.ToString());
        Result->SetStringField(TEXT("mapValueSubcategory"), Type.PinValueType.TerminalSubCategory.ToString());
        Result->SetStringField(TEXT("mapValueObject"), ObjectPath(Type.PinValueType.TerminalSubCategoryObject.Get()));
        return Result;
    }

    // Read the actual reflected values, including inherited and non-editable fields.
    // Text is Unreal's own property representation, not a reimportable object dump.
    // Null default pointer avoids comparing against an archetype and dropping equal values.
    FJsonArray DescribeProperties(UObject* Object)
    {
        FJsonArray Result;
        if (!Object) { return Result; }
        for (TFieldIterator<FProperty> It(Object->GetClass(), EFieldIteratorFlags::IncludeSuper); It; ++It)
        {
            FProperty* Prop = *It;
            if (Prop->HasAnyPropertyFlags(CPF_Transient | CPF_Deprecated | CPF_SkipSerialization)) { continue; }
            FJson Row = MakeShared<FJsonObject>();
            Row->SetStringField(TEXT("name"), Prop->GetName());
            Row->SetStringField(TEXT("declaringType"), Prop->GetOwnerStruct() ? Prop->GetOwnerStruct()->GetPathName() : TEXT(""));
            Row->SetStringField(TEXT("cppType"), Prop->GetCPPType());
            Row->SetStringField(TEXT("category"), Prop->GetMetaData(TEXT("Category")));
            Row->SetBoolField(TEXT("editable"), Prop->HasAnyPropertyFlags(CPF_Edit));
            Row->SetStringField(TEXT("flagsHex"), FString::Printf(TEXT("%016llX"), static_cast<unsigned long long>(Prop->GetPropertyFlags())));
            FJsonArray Values;
            for (int32 Index = 0; Index < Prop->ArrayDim; ++Index)
            {
                FString Value;
                Prop->ExportTextItem(Value, Prop->ContainerPtrToValuePtr<void>(Object, Index), nullptr, Object, PPF_None);
                Values.Add(MakeShared<FJsonValueString>(Value));
            }
            Row->SetArrayField(TEXT("values"), Values);
            Result.Add(MakeShared<FJsonValueObject>(Row));
        }
        return Result;
    }

    FJson DescribeObject(UObject* Object)
    {
        FJson Result = MakeShared<FJsonObject>();
        Result->SetStringField(TEXT("objectPath"), ObjectPath(Object));
        Result->SetStringField(TEXT("class"), Object ? ObjectPath(Object->GetClass()) : TEXT(""));
        Result->SetBoolField(TEXT("available"), Object != nullptr);
        Result->SetArrayField(TEXT("properties"), DescribeProperties(Object));
        return Result;
    }

    FJson DescribeVariables(UBlueprint* Blueprint)
    {
        FJson Result = MakeShared<FJsonObject>();
        Result->SetStringField(TEXT("blueprint"), ObjectPath(Blueprint));
        FJsonArray Variables;
        for (const FBPVariableDescription& Var : Blueprint->NewVariables)
        {
            FJson Entry = MakeShared<FJsonObject>();
            Entry->SetStringField(TEXT("name"), Var.VarName.ToString());
            Entry->SetStringField(TEXT("guid"), Var.VarGuid.ToString());
            Entry->SetStringField(TEXT("friendlyName"), Var.FriendlyName);
            Entry->SetStringField(TEXT("category"), Var.Category.ToString());
            Entry->SetObjectField(TEXT("type"), DescribePinType(Var.VarType));
            Entry->SetStringField(TEXT("declaredDefault"), Var.DefaultValue);
            Entry->SetStringField(TEXT("flagsHex"), FString::Printf(TEXT("%016llX"), static_cast<unsigned long long>(Var.PropertyFlags)));
            Variables.Add(MakeShared<FJsonValueObject>(Entry));
        }
        Result->SetArrayField(TEXT("declaredVariables"), Variables);
        return Result;
    }

    FJson DescribeComponents(UBlueprint* Blueprint, UObject* CDO, FExportRun& Run)
    {
        FJson Result = MakeShared<FJsonObject>();
        Result->SetStringField(TEXT("blueprint"), ObjectPath(Blueprint));
        FJsonArray Components;
        TSet<UActorComponent*> NativeSeen;
        TArray<UObject*> DefaultObjects;
        if (CDO)
        {
            GetObjectsWithOuter(CDO, DefaultObjects, true);
        }
        // Native default subobjects are not necessarily listed in AActor::GetComponents on a CDO.
        for (UObject* Object : DefaultObjects)
        {
            UActorComponent* Component = Cast<UActorComponent>(Object);
            if (!Component || NativeSeen.Contains(Component)) { continue; }
            NativeSeen.Add(Component);
            FJson Entry = DescribeObject(Component);
            Entry->SetStringField(TEXT("origin"), TEXT("CDO_subobject"));
            Entry->SetStringField(TEXT("name"), Component->GetName());
            Components.Add(MakeShared<FJsonValueObject>(Entry));
        }
        if (AActor* ActorCDO = Cast<AActor>(CDO))
        {
            for (UActorComponent* Component : ActorCDO->GetComponents())
            {
                if (!Component || NativeSeen.Contains(Component)) { continue; }
                NativeSeen.Add(Component);
                FJson Entry = DescribeObject(Component);
                Entry->SetStringField(TEXT("origin"), TEXT("CDO_component"));
                Entry->SetStringField(TEXT("name"), Component->GetName());
                Components.Add(MakeShared<FJsonValueObject>(Entry));
            }
        }
        UBlueprintGeneratedClass* ActualClass = Cast<UBlueprintGeneratedClass>(Blueprint->GeneratedClass);
        // Resolve inherited SCS templates against the most derived generated class.
        for (UBlueprintGeneratedClass* Declaring = ActualClass; Declaring;
             Declaring = Cast<UBlueprintGeneratedClass>(Declaring->GetSuperClass()))
        {
            if (!Declaring->SimpleConstructionScript) { continue; }
            for (USCS_Node* Node : Declaring->SimpleConstructionScript->GetAllNodes())
            {
                if (!Node) { continue; }
                UActorComponent* Component = Node->GetActualComponentTemplate(ActualClass);
                if (!Component)
                {
                    Run.Issue(TEXT("WARNING"), ObjectPath(Blueprint), TEXT("Missing SCS component template: ") + Node->GetVariableName().ToString());
                }
                FJson Entry = DescribeObject(Component);
                Entry->SetStringField(TEXT("origin"), TEXT("SCS_effective_template"));
                Entry->SetStringField(TEXT("declaringClass"), ObjectPath(Declaring));
                Entry->SetStringField(TEXT("name"), Node->GetVariableName().ToString());
                Entry->SetStringField(TEXT("nodePath"), ObjectPath(Node));
                Entry->SetArrayField(TEXT("scsNodeProperties"), DescribeProperties(Node));
                Components.Add(MakeShared<FJsonValueObject>(Entry));
            }
        }
        Result->SetArrayField(TEXT("components"), Components);
        Result->SetNumberField(TEXT("count"), Components.Num());
        return Result;
    }

    FJson DescribeGraph(UEdGraph* Graph, const FString& Kind)
    {
        FJson Root = MakeShared<FJsonObject>();
        Root->SetStringField(TEXT("graphPath"), ObjectPath(Graph));
        Root->SetStringField(TEXT("name"), Graph->GetName());
        Root->SetStringField(TEXT("kind"), Kind);
        Root->SetStringField(TEXT("graphClass"), ObjectPath(Graph->GetClass()));
        Root->SetStringField(TEXT("outerPath"), ObjectPath(Graph->GetOuter()));
        FJsonArray Subgraphs;
        for (UEdGraph* Child : Graph->SubGraphs)
        {
            if (Child) { Subgraphs.Add(MakeShared<FJsonValueString>(ObjectPath(Child))); }
        }
        Root->SetArrayField(TEXT("subgraphPaths"), Subgraphs);
        FJsonArray Nodes;
        for (UEdGraphNode* Node : Graph->Nodes)
        {
            if (!Node) { continue; }
            FJson Entry = MakeShared<FJsonObject>();
            Entry->SetStringField(TEXT("objectPath"), ObjectPath(Node));
            Entry->SetStringField(TEXT("guid"), Node->NodeGuid.ToString());
            Entry->SetStringField(TEXT("nodeClass"), ObjectPath(Node->GetClass()));
            Entry->SetStringField(TEXT("title"), Node->GetNodeTitle(ENodeTitleType::FullTitle).ToString());
            Entry->SetNumberField(TEXT("x"), Node->NodePosX);
            Entry->SetNumberField(TEXT("y"), Node->NodePosY);
            Entry->SetStringField(TEXT("comment"), Node->NodeComment);
            Entry->SetArrayField(TEXT("properties"), DescribeProperties(Node));
            FJsonArray Pins;
            for (UEdGraphPin* Pin : Node->Pins)
            {
                if (!Pin) { continue; }
                FJson P = MakeShared<FJsonObject>();
                P->SetStringField(TEXT("id"), Pin->PinId.ToString());
                P->SetStringField(TEXT("name"), Pin->PinName.ToString());
                P->SetStringField(TEXT("direction"), Pin->Direction == EGPD_Input ? TEXT("Input") : TEXT("Output"));
                P->SetObjectField(TEXT("type"), DescribePinType(Pin->PinType));
                P->SetStringField(TEXT("defaultValue"), Pin->DefaultValue);
                P->SetStringField(TEXT("autogeneratedDefaultValue"), Pin->AutogeneratedDefaultValue);
                P->SetStringField(TEXT("defaultObject"), ObjectPath(Pin->DefaultObject));
                P->SetStringField(TEXT("defaultText"), Pin->DefaultTextValue.ToString());
                P->SetBoolField(TEXT("hidden"), Pin->bHidden);
                P->SetBoolField(TEXT("orphaned"), Pin->bOrphanedPin);
                P->SetStringField(TEXT("parentPin"), Pin->ParentPin ? Pin->ParentPin->PinId.ToString() : TEXT(""));
                FJsonArray Links;
                for (UEdGraphPin* Linked : Pin->LinkedTo)
                {
                    if (!Linked) { continue; }
                    UEdGraphNode* Owner = Linked->GetOwningNode();
                    FJson L = MakeShared<FJsonObject>();
                    L->SetStringField(TEXT("nodePath"), ObjectPath(Owner));
                    L->SetStringField(TEXT("nodeGuid"), Owner ? Owner->NodeGuid.ToString() : TEXT(""));
                    L->SetStringField(TEXT("pinId"), Linked->PinId.ToString());
                    L->SetStringField(TEXT("pinName"), Linked->PinName.ToString());
                    Links.Add(MakeShared<FJsonValueObject>(L));
                }
                P->SetArrayField(TEXT("links"), Links);
                Pins.Add(MakeShared<FJsonValueObject>(P));
            }
            Entry->SetArrayField(TEXT("pins"), Pins);
            Nodes.Add(MakeShared<FJsonValueObject>(Entry));
        }
        Root->SetNumberField(TEXT("nodeCount"), Nodes.Num());
        Root->SetArrayField(TEXT("nodes"), Nodes);
        return Root;
    }

    FString GraphKind(UBlueprint* BP, UEdGraph* Graph, bool bAnimation = false)
    {
        if (bAnimation)
        {
            const FString ClassName = Graph->GetClass()->GetName();
            const FString OwnerClass = Graph->GetOuter() ? Graph->GetOuter()->GetClass()->GetName() : FString();
            if (ClassName == TEXT("AnimationStateMachineGraph")) { return TEXT("StateMachines"); }
            if (ClassName.Contains(TEXT("Transition")) || OwnerClass == TEXT("AnimStateTransitionNode")) { return TEXT("Transitions"); }
            if (OwnerClass == TEXT("AnimStateConduitNode")) { return TEXT("Conduits"); }
            if (ClassName == TEXT("AnimationStateGraph") || OwnerClass == TEXT("AnimStateNode")) { return TEXT("States"); }
            if (ClassName == TEXT("AnimationGraph") || Graph->GetName() == TEXT("AnimGraph")) { return TEXT("AnimGraphs"); }
        }
        if (Graph->GetName() == TEXT("UserConstructionScript")) { return TEXT("ConstructionScript"); }
        if (BP->UbergraphPages.Contains(Graph)) { return TEXT("EventGraphs"); }
        if (BP->FunctionGraphs.Contains(Graph)) { return TEXT("Functions"); }
        if (BP->MacroGraphs.Contains(Graph)) { return TEXT("Macros"); }
        if (BP->DelegateSignatureGraphs.Contains(Graph)) { return TEXT("Delegates"); }
        return TEXT("OtherGraphs");
    }

    void AddGraphRecursive(UEdGraph* Graph, TSet<UEdGraph*>& Seen, TArray<UEdGraph*>& Out)
    {
        if (!Graph || Seen.Contains(Graph)) { return; }
        Seen.Add(Graph);
        Out.Add(Graph);
        for (UEdGraph* SubGraph : Graph->SubGraphs)
        {
            AddGraphRecursive(SubGraph, Seen, Out);
        }
    }

    // Graphs owned by state/transition nodes may not be exposed in the root lists.
    // Keep the validated GetAllGraphs/SubGraphs traversal, then look for additional
    // persistent graph objects owned by the AnimBlueprint. Never traverse other assets.
    void CollectOwnedAnimationGraphs(UBlueprint* Blueprint, TSet<UEdGraph*>& Seen, TArray<UEdGraph*>& Out)
    {
        TArray<UObject*> OwnedObjects;
        GetObjectsWithOuter(Blueprint, OwnedObjects, true);
        for (UObject* Object : OwnedObjects)
        {
            UEdGraph* Graph = Cast<UEdGraph>(Object);
            if (!Graph || Graph->HasAnyFlags(RF_Transient | RF_ClassDefaultObject | RF_ArchetypeObject)) { continue; }
            AddGraphRecursive(Graph, Seen, Out);
        }
    }

    // Flat index of all animation nodes and explicit directed links within state machines.
    // Paths/GUIDs are identical to those in each full graph JSON; no inferred transitions.
    void IndexAnimationGraph(UEdGraph* Graph, const FString& Kind, FString& NodeIndex, FString& StateLinks)
    {
        for (UEdGraphNode* Node : Graph->Nodes)
        {
            if (!Node) { continue; }
            NodeIndex += Csv(ObjectPath(Graph)) + TEXT(",") + Csv(Kind) + TEXT(",") +
                Csv(ObjectPath(Node)) + TEXT(",") + Csv(Node->NodeGuid.ToString()) + TEXT(",") +
                Csv(ObjectPath(Node->GetClass())) + TEXT(",") + Csv(Node->GetNodeTitle(ENodeTitleType::FullTitle).ToString()) + TEXT("\r\n");
            if (Kind != TEXT("StateMachines")) { continue; }
            for (UEdGraphPin* Pin : Node->Pins)
            {
                if (!Pin || Pin->Direction != EGPD_Output) { continue; }
                for (UEdGraphPin* Link : Pin->LinkedTo)
                {
                    if (!Link || !Link->GetOwningNode()) { continue; }
                    StateLinks += Csv(ObjectPath(Graph)) + TEXT(",") + Csv(ObjectPath(Node)) + TEXT(",") +
                        Csv(Pin->PinName.ToString()) + TEXT(",") + Csv(ObjectPath(Link->GetOwningNode())) + TEXT(",") +
                        Csv(Link->PinName.ToString()) + TEXT("\r\n");
                }
            }
        }
    }

    bool IsAnimationSupportAsset(const FAssetData& Asset)
    {
        return Asset.AssetClass == FName(TEXT("BlendSpace")) || Asset.AssetClass == FName(TEXT("BlendSpace1D")) ||
            Asset.AssetClass == FName(TEXT("AimOffsetBlendSpace")) || Asset.AssetClass == FName(TEXT("AimOffsetBlendSpace1D")) ||
            Asset.AssetClass == FName(TEXT("Skeleton"));
    }

    void ExportAnimationSupportAssets(const TArray<FAssetData>& Assets, const FString& Folder, FExportRun& Run,
        int32& Selected, int32& Exported)
    {
        FString Inventory = TEXT("ObjectPath,Class,File,DirtyAtRead,DirtyAfterRead,Result\r\n");
        for (const FAssetData& Asset : Assets)
        {
            if (!IsAnimationSupportAsset(Asset)) { continue; }
            ++Selected;
            const FString Path = Asset.ObjectPath.ToString();
            const FString File = FString::Printf(TEXT("AnimationSupport/%03d_%s.json"), Selected, *SafeName(Asset.AssetName.ToString()));
            UObject* Object = Asset.GetAsset();
            if (!Object)
            {
                ++Run.AssetFailures;
                Run.Issue(TEXT("ERROR"), Path, TEXT("Animation support asset load failed"));
                Inventory += Csv(Path) + TEXT(",") + Csv(Asset.AssetClass.ToString()) + TEXT(",") + Csv(File) + TEXT(",,,LOAD_FAILED\r\n");
                continue;
            }
            const bool bDirtyAtRead = Object->GetOutermost()->IsDirty();
            if (bDirtyAtRead) { Run.Issue(TEXT("WARNING"), Path, TEXT("Support asset dirty at read")); }
            FJson Data = DescribeObject(Object);
            Data->SetStringField(TEXT("assetPath"), Path);
            const bool bOK = Run.Json(FPaths::Combine(Folder, File), Data);
            const bool bDirtyAfter = Object->GetOutermost()->IsDirty();
            if (!bDirtyAtRead && bDirtyAfter) { Run.Issue(TEXT("WARNING"), Path, TEXT("Support asset became dirty; never saved by exporter")); }
            if (bOK) { ++Exported; } else { ++Run.AssetFailures; }
            Inventory += Csv(Path) + TEXT(",") + Csv(Asset.AssetClass.ToString()) + TEXT(",") + Csv(File) +
                FString::Printf(TEXT(",%d,%d,%s\r\n"), bDirtyAtRead ? 1 : 0, bDirtyAfter ? 1 : 0, bOK ? TEXT("OK") : TEXT("PARTIAL"));
        }
        Run.Write(FPaths::Combine(Folder, TEXT("AnimationSupportInventory.csv")), Inventory);
    }
}

static void RunBlueprintExport(bool bAnimation, const FString& OutputFolder)
{
    const TCHAR* Label = bAnimation ? TEXT("SoccerExporter3") : TEXT("SoccerExporter2");
    if (!GEditor || GEditor->PlayWorld)
    {
        UE_LOG(LogSoccerExporter2, Warning, TEXT("[%s] STOP_PLAY_FIRST"), Label);
        return;
    }
    const TCHAR* AssetClass = bAnimation ? TEXT("AnimBlueprint") : TEXT("Blueprint");
    UE_LOG(LogSoccerExporter2, Display, TEXT("[%s] START scope=/Game class=%s"), Label, AssetClass);
    IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
    Registry.SearchAllAssets(true);
    TArray<FAssetData> Assets;
    if (!Registry.GetAssetsByPath(FName(TEXT("/Game")), Assets, true, true))
    {
        UE_LOG(LogSoccerExporter2, Error, TEXT("[%s] QUERY_FAILED"), Label);
        return;
    }
    Assets.Sort([](const FAssetData& A, const FAssetData& B) { return A.ObjectPath.ToString() < B.ObjectPath.ToString(); });
    const FString Stamp = FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
    const FString Folder = !OutputFolder.IsEmpty() ? OutputFolder : FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SoccerProjectExporter"),
        FString::Printf(TEXT("Exporter%d_%s_%s"), bAnimation ? 3 : 2, *Stamp, *FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(8))));
    if (!IFileManager::Get().MakeDirectory(*Folder, true))
    {
        UE_LOG(LogSoccerExporter2, Error, TEXT("[%s] DIRECTORY_FAILED %s"), Label, *Folder);
        return;
    }
    FExportRun Run;
    FString Inventory = TEXT("ObjectPath,Folder,GeneratedClass,ParentClass,BlueprintStatus,DirtyAtRead,DirtyAfterRead,Graphs,Nodes,Result\r\n");
    int32 Selected = 0, Exported = 0, GraphTotal = 0, NodeTotal = 0, AnimSkipped = 0;
    int32 SupportSelected = 0, SupportExported = 0, OwnedGraphExtras = 0;
    FString AnimationNodes = TEXT("GraphPath,GraphKind,NodePath,NodeGuid,NodeClass,Title\r\n");
    FString StateLinks = TEXT("GraphPath,FromNode,FromPin,ToNode,ToPin\r\n");
    for (const FAssetData& Asset : Assets)
    {
        if (!bAnimation && Asset.AssetClass == FName(TEXT("AnimBlueprint"))) { ++AnimSkipped; continue; }
        if (Asset.AssetClass != FName(AssetClass)) { continue; }
        ++Selected;
        const FString Path = Asset.ObjectPath.ToString();
        const FString Relative = FString::Printf(TEXT("%s/%03d_%s"), bAnimation ? TEXT("AnimationBlueprints") : TEXT("Blueprints"), Selected, *SafeName(Asset.AssetName.ToString()));
        const FString BPFolder = FPaths::Combine(Folder, Relative);
        UE_LOG(LogSoccerExporter2, Display, TEXT("[%s] ASSET %d %s"), Label, Selected, *Path);
        UBlueprint* Blueprint = Cast<UBlueprint>(Asset.GetAsset());
        if (!Blueprint)
        {
            ++Run.AssetFailures;
            Run.Issue(TEXT("ERROR"), Path, TEXT("Blueprint load failed"));
            Inventory += Csv(Path) + TEXT(",") + Csv(Relative) + TEXT(",,,,,,0,0,LOAD_FAILED\r\n");
            continue;
        }
        const bool bDirtyAtRead = Blueprint->GetOutermost()->IsDirty();
        if (bDirtyAtRead) { Run.Issue(TEXT("WARNING"), Path, TEXT("Package is dirty; export reflects loaded state, not necessarily disk")); }
        const int32 BeforeFailures = Run.WriteFailures;
        UObject* CDO = Blueprint->GeneratedClass ? Blueprint->GeneratedClass->GetDefaultObject(false) : nullptr;
        if (!CDO) { Run.Issue(TEXT("WARNING"), Path, TEXT("Generated class/CDO unavailable; no compile or construction requested")); }
        FJson Meta = MakeShared<FJsonObject>();
        Meta->SetStringField(TEXT("assetPath"), Path);
        Meta->SetStringField(TEXT("parentClass"), ObjectPath(Blueprint->ParentClass));
        Meta->SetStringField(TEXT("generatedClass"), ObjectPath(Blueprint->GeneratedClass));
        Meta->SetNumberField(TEXT("blueprintStatus"), static_cast<int32>(Blueprint->Status));
        Meta->SetBoolField(TEXT("dirtyAtRead"), bDirtyAtRead);
        Meta->SetBoolField(TEXT("cdoAvailable"), CDO != nullptr);
        FJsonArray Hierarchy;
        for (UClass* Class = Blueprint->GeneratedClass; Class; Class = Class->GetSuperClass())
        {
            Hierarchy.Add(MakeShared<FJsonValueString>(ObjectPath(Class)));
        }
        Meta->SetArrayField(TEXT("classHierarchy"), Hierarchy);
        Run.Json(FPaths::Combine(BPFolder, TEXT("Blueprint.json")), Meta);
        Run.Json(FPaths::Combine(BPFolder, TEXT("Variables.json")), DescribeVariables(Blueprint));
        Run.Json(FPaths::Combine(BPFolder, TEXT("ClassDefaults.json")), DescribeObject(CDO));
        if (bAnimation)
        {
            // AnimBlueprint settings (including target skeleton and compiler settings)
            // plus ClassDefaults.json for AnimInstance settings such as RootMotionMode.
            Run.Json(FPaths::Combine(BPFolder, TEXT("AnimBlueprintSettings.json")), DescribeObject(Blueprint));
        }
        else
        {
            Run.Json(FPaths::Combine(BPFolder, TEXT("Components.json")), DescribeComponents(Blueprint, CDO, Run));
        }
        TArray<UEdGraph*> AllGraphs, Graphs;
        Blueprint->GetAllGraphs(AllGraphs);
        TSet<UEdGraph*> Seen;
        for (UEdGraph* Graph : AllGraphs) { AddGraphRecursive(Graph, Seen, Graphs); }
        if (bAnimation)
        {
            const int32 Before = Graphs.Num();
            CollectOwnedAnimationGraphs(Blueprint, Seen, Graphs);
            OwnedGraphExtras += Graphs.Num() - Before;
            if (Graphs.Num() == 0) { Run.Issue(TEXT("WARNING"), Path, TEXT("No animation graphs found")); }
        }
        Graphs.Sort([](const UEdGraph& A, const UEdGraph& B) { return A.GetPathName() < B.GetPathName(); });
        FString GraphInventory = bAnimation ? TEXT("GraphPath,Kind,File,Nodes,GraphClass,OuterPath\r\n") : TEXT("GraphPath,Kind,File,Nodes\r\n");
        int32 BPNodeCount = 0, GraphIndex = 0;
        for (UEdGraph* Graph : Graphs)
        {
            const FString Kind = GraphKind(Blueprint, Graph, bAnimation);
            const FString File = FString::Printf(TEXT("%s/%03d_%s.txt"), *Kind, ++GraphIndex, *SafeName(Graph->GetName()));
            const FJson Data = DescribeGraph(Graph, Kind);
            if (bAnimation) { Data->SetArrayField(TEXT("graphProperties"), DescribeProperties(Graph)); }
            const int32 Count = static_cast<int32>(Data->GetNumberField(TEXT("nodeCount")));
            BPNodeCount += Count;
            Run.Json(FPaths::Combine(BPFolder, File), Data);
            GraphInventory += Csv(ObjectPath(Graph)) + TEXT(",") + Csv(Kind) + TEXT(",") + Csv(File) + FString::Printf(TEXT(",%d"), Count);
            if (bAnimation)
            {
                GraphInventory += TEXT(",") + Csv(ObjectPath(Graph->GetClass())) + TEXT(",") + Csv(ObjectPath(Graph->GetOuter()));
                IndexAnimationGraph(Graph, Kind, AnimationNodes, StateLinks);
            }
            GraphInventory += TEXT("\r\n");
        }
        Run.Write(FPaths::Combine(BPFolder, TEXT("GraphInventory.csv")), GraphInventory);
        GraphTotal += Graphs.Num();
        NodeTotal += BPNodeCount;
        const bool bDirtyAfter = Blueprint->GetOutermost()->IsDirty();
        if (!bDirtyAtRead && bDirtyAfter) { Run.Issue(TEXT("WARNING"), Path, TEXT("Package became dirty during reading; exporter never saves assets")); }
        const bool bAssetOK = CDO && Run.WriteFailures == BeforeFailures;
        if (bAssetOK) { ++Exported; } else { ++Run.AssetFailures; }
        Inventory += Csv(Path) + TEXT(",") + Csv(Relative) + TEXT(",") + Csv(ObjectPath(Blueprint->GeneratedClass)) + TEXT(",") + Csv(ObjectPath(Blueprint->ParentClass)) +
            FString::Printf(TEXT(",%d,%d,%d,%d,%d,%s\r\n"), static_cast<int32>(Blueprint->Status), bDirtyAtRead ? 1 : 0, bDirtyAfter ? 1 : 0, Graphs.Num(), BPNodeCount, bAssetOK ? TEXT("OK") : TEXT("PARTIAL"));
    }
    if (bAnimation)
    {
        Run.Write(FPaths::Combine(Folder, TEXT("AnimBlueprintInventory.csv")), Inventory);
        Run.Write(FPaths::Combine(Folder, TEXT("AnimationNodes.csv")), AnimationNodes);
        Run.Write(FPaths::Combine(Folder, TEXT("StateMachineLinks.csv")), StateLinks);
        ExportAnimationSupportAssets(Assets, Folder, Run, SupportSelected, SupportExported);
    }
    else { Run.Write(FPaths::Combine(Folder, TEXT("BlueprintInventory.csv")), Inventory); }
    Run.Write(FPaths::Combine(Folder, TEXT("Issues.csv")), Run.Issues);
    const bool bComplete = Selected > 0 && Run.AssetFailures == 0 && Run.WriteFailures == 0 && Run.Warnings == 0;
    const FString Manifest = bAnimation ? FString::Printf(TEXT("SoccerProjectExporter - Exporter 3\r\nEngine=%s\r\nUTC=%s\r\nScope=/Game recursive; exact AnimBlueprint, BlendSpace, BlendSpace1D, AimOffsetBlendSpace, AimOffsetBlendSpace1D, Skeleton\r\nSelected=%d\r\nExported=%d\r\nGraphs=%d\r\nNodes=%d\r\nAdditionalOwnedGraphs=%d\r\nSupportSelected=%d\r\nSupportExported=%d\r\nFilesBeforeManifest=%d\r\nAssetFailures=%d\r\nWriteFailures=%d\r\nWarnings=%d\r\nStatus=%s\r\n\r\nEditor graph objects and reflected defaults; includes graph ownership, pin links and reflected node settings. StateMachineLinks lists actual outgoing pin links, not evaluated conditions. Graph classification is based on class and owner names; OtherGraphs are retained. Additional owned graphs can include editor orphan graphs. Blend space samples, axes and skeleton slot groups are exported as reflected property text where present. Transient/deprecated/skip-serialization properties excluded. No runtime pose evaluation, montage/sequence sampling, asset renaming, compilation or saving. Loading may resolve dependencies or dirty packages.\r\n"),
        *FEngineVersion::Current().ToString(), *Stamp, Selected, Exported, GraphTotal, NodeTotal, OwnedGraphExtras, SupportSelected, SupportExported, Run.FilesWritten, Run.AssetFailures, Run.WriteFailures, Run.Warnings, bComplete ? TEXT("COMPLETE") : TEXT("PARTIAL")) : FString::Printf(TEXT("SoccerProjectExporter - Exporter 2\r\nEngine=%s\r\nUTC=%s\r\nScope=/Game recursive; exact AssetClass=Blueprint\r\nSelected=%d\r\nExported=%d\r\nAnimBlueprintsDeferred=%d\r\nGraphs=%d\r\nNodes=%d\r\nFilesBeforeManifest=%d\r\nAssetFailures=%d\r\nWriteFailures=%d\r\nWarnings=%d\r\nStatus=%s\r\n\r\nReads loaded editor objects. Does not compile, spawn, run construction scripts or save assets. Loading may resolve dependencies or dirty packages. Class defaults and component templates are not runtime instances. Transient/deprecated/skip-serialization properties excluded. Object references are paths; external object contents are not recursively dumped. Graph TXT files contain structured JSON, not clipboard-import text. AnimBlueprint-specific graphs, Level Blueprints, map instance overrides, animation/physics assets and runtime behavior are out of scope.\r\n"),
        *FEngineVersion::Current().ToString(), *Stamp, Selected, Exported, AnimSkipped, GraphTotal, NodeTotal, Run.FilesWritten, Run.AssetFailures, Run.WriteFailures, Run.Warnings,
        bComplete ? TEXT("COMPLETE") : TEXT("PARTIAL"));
    const bool bManifestOK = Run.Write(FPaths::Combine(Folder, TEXT("ExportManifest.txt")), Manifest);
    UE_LOG(LogSoccerExporter2, Display, TEXT("[%s] %s blueprints=%d/%d graphs=%d nodes=%d warnings=%d errors=%d"),
        Label, bComplete && bManifestOK ? TEXT("DONE") : TEXT("PARTIAL"), Exported, Selected, GraphTotal, NodeTotal, Run.Warnings, Run.AssetFailures + Run.WriteFailures);
    UE_LOG(LogSoccerExporter2, Display, TEXT("[%s] OUTPUT %s"), Label, *Folder);
    if (OutputFolder.IsEmpty()) { FPlatformProcess::ExploreFolder(*Folder); }
}

void SoccerBlueprintExport2::Run(const FString& OutputFolder)
{
    RunBlueprintExport(false, OutputFolder);
}

void SoccerBlueprintExport2::RunAnimationBlueprints(const FString& OutputFolder)
{
    RunBlueprintExport(true, OutputFolder);
}

// Exporter 4: asset-local time coordinates; no montage is played and no pose is sampled.
namespace
{
    FString Number4(double Value)
    {
        return FMath::IsFinite(Value) ? FString::Printf(TEXT("%.9g"), Value) : TEXT("");
    }

    // Export reflected structs using their actual storage, including link and blend settings.
    // Individual properties are preserved as Unreal text, like Exporter 2/3.
    FJsonArray AnimationProperties4(UStruct* Type, const void* Data, UObject* Owner, bool bAsset)
    {
        FJsonArray Rows;
        for (TFieldIterator<FProperty> It(Type, EFieldIteratorFlags::IncludeSuper); It; ++It)
        {
            FProperty* Prop = *It;
            if (Prop->HasAnyPropertyFlags(CPF_Transient | CPF_Deprecated | CPF_SkipSerialization)) { continue; }
            const FString Name = Prop->GetName();
            // Large raw/compressed pose payloads are intentionally deferred to Exporter 5.
            // Notify/slot/section data have their own structured records below.
            if (bAsset && (Name.Contains(TEXT("RawAnimationData")) || Name.Contains(TEXT("Compressed")) ||
                Name.Contains(TEXT("SourceRawAnimationData")) || Name == TEXT("Notifies") ||
                Name == TEXT("SlotAnimTracks") || Name == TEXT("CompositeSections"))) { continue; }
            FJson Entry = MakeShared<FJsonObject>();
            Entry->SetStringField(TEXT("name"), Name);
            Entry->SetStringField(TEXT("cppType"), Prop->GetCPPType());
            Entry->SetStringField(TEXT("declaringType"), ObjectPath(Prop->GetOwnerStruct()));
            FJsonArray Values;
            for (int32 Index = 0; Index < Prop->ArrayDim; ++Index)
            {
                FString Value;
                const void* ValuePtr = bAsset ? Prop->ContainerPtrToValuePtr<void>(Owner, Index) : Prop->ContainerPtrToValuePtr<void>(Data, Index);
                Prop->ExportTextItem(Value, ValuePtr, nullptr, Owner, PPF_None);
                Values.Add(MakeShared<FJsonValueString>(Value));
            }
            Entry->SetArrayField(TEXT("values"), Values);
            Rows.Add(MakeShared<FJsonValueObject>(Entry));
        }
        return Rows;
    }

    FString ClassPath4(const UObject* Object)
    {
        return Object ? ObjectPath(Object->GetClass()) : TEXT("");
    }

    void SetNumber4(const FJson& Row, const TCHAR* Key, double Value)
    {
        if (FMath::IsFinite(Value)) { Row->SetNumberField(Key, Value); }
        else { Row->SetField(Key, MakeShared<FJsonValueNull>()); }
    }

    FString TickType4(const FAnimNotifyEvent& Event)
    {
        return Event.MontageTickType == EMontageNotifyTickType::BranchingPoint ? TEXT("BranchingPoint") :
            Event.MontageTickType == EMontageNotifyTickType::Queued ? TEXT("Queued") : TEXT("Unknown");
    }
}

void SoccerBlueprintExport2::RunAnimationAssets(const FString& OutputFolder)
{
    if (!GEditor || GEditor->PlayWorld)
    {
        UE_LOG(LogSoccerExporter2, Warning, TEXT("[SoccerExporter4] STOP_PLAY_FIRST"));
        return;
    }
    IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
    Registry.SearchAllAssets(true);
    TArray<FAssetData> Assets;
    if (!Registry.GetAssetsByPath(FName(TEXT("/Game")), Assets, true, true))
    {
        UE_LOG(LogSoccerExporter2, Error, TEXT("[SoccerExporter4] QUERY_FAILED"));
        return;
    }
    Assets.Sort([](const FAssetData& A, const FAssetData& B) { return A.ObjectPath.ToString() < B.ObjectPath.ToString(); });
    const FString Stamp = FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
    const FString Folder = !OutputFolder.IsEmpty() ? OutputFolder : FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SoccerProjectExporter"),
        FString::Printf(TEXT("Exporter4_%s_%s"), *Stamp, *FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(8))));
    if (!IFileManager::Get().MakeDirectory(*Folder, true))
    {
        UE_LOG(LogSoccerExporter2, Error, TEXT("[SoccerExporter4] DIRECTORY_FAILED %s"), *Folder);
        return;
    }
    FExportRun Run;
    FString Inventory = TEXT("ObjectPath,Class,File,Skeleton,LengthSec,RateScale,SequenceFrames,NotifyCount,SlotCount,SegmentCount,SectionCount,DirtyAtRead,DirtyAfterRead,Result\r\n");
    FString NotifyTable = TEXT("AssetPath,Index,NotifyName,NotifyClass,NotifyStateClass,TrackIndex,TriggerSec,EndTriggerSec,DurationSec,MontageTickType,TriggerWeightThreshold,TriggerChance\r\n");
    FString SegmentTable = TEXT("MontagePath,SlotIndex,SlotName,SegmentIndex,SourcePath,StartPosSec,EndPosSec,AnimStartSec,AnimEndSec,AnimPlayRate,ValidPlayRate,LoopingCount\r\n");
    FString SectionTable = TEXT("MontagePath,SectionIndex,SectionName,NextSectionName,StartSec,EndSec\r\n");
    int32 Selected = 0, Exported = 0, SeqSelected = 0, MontSelected = 0, SeqExported = 0, MontExported = 0;
    int32 NotifyTotal = 0, SegmentTotal = 0, SectionTotal = 0;
    for (const FAssetData& Asset : Assets)
    {
        const bool bMontage = Asset.AssetClass == FName(TEXT("AnimMontage"));
        if (!bMontage && Asset.AssetClass != FName(TEXT("AnimSequence"))) { continue; }
        ++Selected;
        if (bMontage) { ++MontSelected; } else { ++SeqSelected; }
        const FString Path = Asset.ObjectPath.ToString();
        const FString File = FString::Printf(TEXT("%s/%03d_%s.json"), bMontage ? TEXT("Montages") : TEXT("Sequences"), Selected, *SafeName(Asset.AssetName.ToString()));
        UE_LOG(LogSoccerExporter2, Display, TEXT("[SoccerExporter4] ASSET %d %s"), Selected, *Path);
        UAnimSequenceBase* Anim = Cast<UAnimSequenceBase>(Asset.GetAsset());
        UAnimMontage* Montage = Cast<UAnimMontage>(Anim);
        UAnimSequence* Sequence = Cast<UAnimSequence>(Anim);
        if (!Anim || (bMontage ? !Montage : !Sequence))
        {
            ++Run.AssetFailures;
            Run.Issue(TEXT("ERROR"), Path, TEXT("Animation load/type failed"));
            Inventory += Csv(Path) + TEXT(",") + Csv(Asset.AssetClass.ToString()) + TEXT(",") + Csv(File) + TEXT(",,,,,,,,,,,LOAD_FAILED\r\n");
            continue;
        }
        const bool bDirtyAtRead = Anim->GetOutermost()->IsDirty();
        if (bDirtyAtRead) { Run.Issue(TEXT("WARNING"), Path, TEXT("Package is dirty; reflects loaded state")); }
        const int32 BeforeFailures = Run.WriteFailures;
        FJson Root = MakeShared<FJsonObject>();
        Root->SetStringField(TEXT("assetPath"), Path);
        Root->SetStringField(TEXT("class"), ClassPath4(Anim));
        Root->SetStringField(TEXT("skeleton"), ObjectPath(Anim->GetSkeleton()));
        Root->SetBoolField(TEXT("dirtyAtRead"), bDirtyAtRead);
        SetNumber4(Root, TEXT("lengthSec"), Anim->GetPlayLength());
        SetNumber4(Root, TEXT("rateScale"), Anim->RateScale);
        Root->SetArrayField(TEXT("properties"), AnimationProperties4(Anim->GetClass(), Anim, Anim, true));
        if (Sequence)
        {
            const int32 Frames = Sequence->GetNumberOfFrames();
            Root->SetNumberField(TEXT("sequenceFrames"), Frames);
            Root->SetNumberField(TEXT("rawTrackCount"), Sequence->GetRawAnimationData().Num());
            Root->SetBoolField(TEXT("hasRootMotion"), Sequence->HasRootMotion());
            Root->SetBoolField(TEXT("forceRootLock"), Sequence->bForceRootLock);
            Root->SetBoolField(TEXT("validAdditive"), Sequence->IsValidAdditive());
            FJsonArray TrackNames;
            for (const FName& TrackName : Sequence->GetAnimationTrackNames())
            {
                TrackNames.Add(MakeShared<FJsonValueString>(TrackName.ToString()));
            }
            Root->SetArrayField(TEXT("rawTrackNames"), TrackNames);
        }
        FJsonArray Events;
        for (int32 Index = 0; Index < Anim->Notifies.Num(); ++Index)
        {
            const FAnimNotifyEvent& Event = Anim->Notifies[Index];
            FJson Row = MakeShared<FJsonObject>();
            Row->SetNumberField(TEXT("index"), Index);
            Row->SetStringField(TEXT("notifyName"), Event.NotifyName.ToString());
            Row->SetStringField(TEXT("notifyClass"), ClassPath4(Event.Notify));
            Row->SetStringField(TEXT("notifyStateClass"), ClassPath4(Event.NotifyStateClass));
            Row->SetNumberField(TEXT("trackIndex"), Event.TrackIndex);
            SetNumber4(Row, TEXT("triggerSec"), Event.GetTriggerTime());
            SetNumber4(Row, TEXT("endTriggerSec"), Event.GetEndTriggerTime());
            SetNumber4(Row, TEXT("durationSec"), Event.GetDuration());
            Row->SetStringField(TEXT("montageTickType"), TickType4(Event));
            SetNumber4(Row, TEXT("triggerWeightThreshold"), Event.TriggerWeightThreshold);
            SetNumber4(Row, TEXT("triggerChance"), Event.NotifyTriggerChance);
            Row->SetArrayField(TEXT("eventProperties"), AnimationProperties4(FAnimNotifyEvent::StaticStruct(), &Event, Anim, false));
            Row->SetObjectField(TEXT("notifyObject"), DescribeObject(Event.Notify));
            Row->SetObjectField(TEXT("notifyStateObject"), DescribeObject(Event.NotifyStateClass));
            Events.Add(MakeShared<FJsonValueObject>(Row));
            NotifyTable += Csv(Path) + FString::Printf(TEXT(",%d,"), Index) + Csv(Event.NotifyName.ToString()) + TEXT(",") + Csv(ClassPath4(Event.Notify)) + TEXT(",") + Csv(ClassPath4(Event.NotifyStateClass)) + FString::Printf(TEXT(",%d,"), Event.TrackIndex) +
                Number4(Event.GetTriggerTime()) + TEXT(",") + Number4(Event.GetEndTriggerTime()) + TEXT(",") + Number4(Event.GetDuration()) + TEXT(",") + Csv(TickType4(Event)) + TEXT(",") + Number4(Event.TriggerWeightThreshold) + TEXT(",") + Number4(Event.NotifyTriggerChance) + TEXT("\r\n");
            ++NotifyTotal;
        }
        Root->SetArrayField(TEXT("notifies"), Events);
        int32 AssetSegments = 0;
        if (Montage)
        {
            FJsonArray Slots;
            for (int32 SlotIndex = 0; SlotIndex < Montage->SlotAnimTracks.Num(); ++SlotIndex)
            {
                const FSlotAnimationTrack& Slot = Montage->SlotAnimTracks[SlotIndex];
                FJson SlotRow = MakeShared<FJsonObject>();
                SlotRow->SetNumberField(TEXT("index"), SlotIndex);
                SlotRow->SetStringField(TEXT("slotName"), Slot.SlotName.ToString());
                FJsonArray Segments;
                for (int32 SegmentIndex = 0; SegmentIndex < Slot.AnimTrack.AnimSegments.Num(); ++SegmentIndex)
                {
                    const FAnimSegment& Segment = Slot.AnimTrack.AnimSegments[SegmentIndex];
                    FJson Row = MakeShared<FJsonObject>();
                    Row->SetNumberField(TEXT("index"), SegmentIndex);
                    Row->SetStringField(TEXT("sourcePath"), ObjectPath(Segment.AnimReference));
                    SetNumber4(Row, TEXT("startPosSec"), Segment.StartPos);
                    SetNumber4(Row, TEXT("animStartSec"), Segment.AnimStartTime);
                    SetNumber4(Row, TEXT("animEndSec"), Segment.AnimEndTime);
                    SetNumber4(Row, TEXT("animPlayRate"), Segment.AnimPlayRate);
                    Row->SetNumberField(TEXT("loopingCount"), Segment.LoopingCount);
                    FString EndPos, ValidRate;
                    if (IsValid(Segment.AnimReference))
                    {
                        const float Rate = Segment.GetValidPlayRate();
                        const float End = Segment.GetEndPos();
                        SetNumber4(Row, TEXT("validPlayRate"), Rate);
                        SetNumber4(Row, TEXT("endPosSec"), End);
                        ValidRate = Number4(Rate); EndPos = Number4(End);
                    }
                    else { Run.Issue(TEXT("WARNING"), Path, TEXT("Segment has no valid source")); }
                    Row->SetArrayField(TEXT("properties"), AnimationProperties4(FAnimSegment::StaticStruct(), &Segment, Anim, false));
                    Segments.Add(MakeShared<FJsonValueObject>(Row));
                    SegmentTable += Csv(Path) + FString::Printf(TEXT(",%d,"), SlotIndex) + Csv(Slot.SlotName.ToString()) + FString::Printf(TEXT(",%d,"), SegmentIndex) + Csv(ObjectPath(Segment.AnimReference)) + TEXT(",") + Number4(Segment.StartPos) + TEXT(",") + EndPos + TEXT(",") + Number4(Segment.AnimStartTime) + TEXT(",") + Number4(Segment.AnimEndTime) + TEXT(",") + Number4(Segment.AnimPlayRate) + TEXT(",") + ValidRate + FString::Printf(TEXT(",%d\r\n"), Segment.LoopingCount);
                    ++AssetSegments; ++SegmentTotal;
                }
                SlotRow->SetArrayField(TEXT("segments"), Segments);
                Slots.Add(MakeShared<FJsonValueObject>(SlotRow));
            }
            Root->SetArrayField(TEXT("slots"), Slots);
            FJsonArray Sections;
            for (int32 SectionIndex = 0; SectionIndex < Montage->CompositeSections.Num(); ++SectionIndex)
            {
                const FCompositeSection& Section = Montage->CompositeSections[SectionIndex];
                float Start = 0.f, End = 0.f;
                Montage->GetSectionStartAndEndTime(SectionIndex, Start, End);
                FJson Row = MakeShared<FJsonObject>();
                Row->SetNumberField(TEXT("index"), SectionIndex);
                Row->SetStringField(TEXT("name"), Section.SectionName.ToString());
                Row->SetStringField(TEXT("nextSectionName"), Section.NextSectionName.ToString());
                SetNumber4(Row, TEXT("startSec"), Start);
                SetNumber4(Row, TEXT("endSec"), End);
                Row->SetArrayField(TEXT("properties"), AnimationProperties4(FCompositeSection::StaticStruct(), &Section, Anim, false));
                Sections.Add(MakeShared<FJsonValueObject>(Row));
                SectionTable += Csv(Path) + FString::Printf(TEXT(",%d,"), SectionIndex) + Csv(Section.SectionName.ToString()) + TEXT(",") + Csv(Section.NextSectionName.ToString()) + TEXT(",") + Number4(Start) + TEXT(",") + Number4(End) + TEXT("\r\n");
                ++SectionTotal;
            }
            Root->SetArrayField(TEXT("sections"), Sections);
        }
        const bool bDirtyAfter = Anim->GetOutermost()->IsDirty();
        Root->SetBoolField(TEXT("dirtyAfterRead"), bDirtyAfter);
        if (!bDirtyAtRead && bDirtyAfter) { Run.Issue(TEXT("WARNING"), Path, TEXT("Package became dirty during reading; exporter does not save")); }
        Run.Json(FPaths::Combine(Folder, File), Root);
        const bool bOK = Run.WriteFailures == BeforeFailures;
        if (bOK) { ++Exported; if (bMontage) { ++MontExported; } else { ++SeqExported; } }
        else { ++Run.AssetFailures; }
        Inventory += Csv(Path) + TEXT(",") + Csv(Asset.AssetClass.ToString()) + TEXT(",") + Csv(File) + TEXT(",") + Csv(ObjectPath(Anim->GetSkeleton())) + TEXT(",") + Number4(Anim->GetPlayLength()) + TEXT(",") + Number4(Anim->RateScale) + TEXT(",") + (Sequence ? FString::FromInt(Sequence->GetNumberOfFrames()) : TEXT("")) + FString::Printf(TEXT(",%d,%d,%d,%d,%d,%d,%s\r\n"), Anim->Notifies.Num(), Montage ? Montage->SlotAnimTracks.Num() : 0, AssetSegments, Montage ? Montage->CompositeSections.Num() : 0, bDirtyAtRead ? 1 : 0, bDirtyAfter ? 1 : 0, bOK ? TEXT("OK") : TEXT("PARTIAL"));
    }
    Run.Write(FPaths::Combine(Folder, TEXT("AnimationInventory.csv")), Inventory);
    Run.Write(FPaths::Combine(Folder, TEXT("Notifies.csv")), NotifyTable);
    Run.Write(FPaths::Combine(Folder, TEXT("MontageSegments.csv")), SegmentTable);
    Run.Write(FPaths::Combine(Folder, TEXT("MontageSections.csv")), SectionTable);
    Run.Write(FPaths::Combine(Folder, TEXT("Issues.csv")), Run.Issues);
    const bool bComplete = Selected > 0 && Run.AssetFailures == 0 && Run.WriteFailures == 0 && Run.Warnings == 0;
    const FString Manifest = FString::Printf(TEXT("SoccerProjectExporter - Exporter 4\r\nEngine=%s\r\nUTC=%s\r\nScope=/Game recursive; exact AnimSequence and AnimMontage\r\nSelected=%d\r\nExported=%d\r\nSequencesSelected=%d\r\nSequencesExported=%d\r\nMontagesSelected=%d\r\nMontagesExported=%d\r\nNotifies=%d\r\nSegments=%d\r\nSections=%d\r\nFilesBeforeManifest=%d\r\nAssetFailures=%d\r\nWriteFailures=%d\r\nWarnings=%d\r\nStatus=%s\r\n\r\nAll times in seconds in the owning asset timeline, not elapsed runtime. Sequence notifies are not duplicated onto montage timelines. TriggerSec includes the engine trigger offset. MontageTickType is configured enum, not proof of actual dispatch ordering. Segment rates and references are separate from asset RateScale and runtime requested rate. Sections describe saved links, not runtime overrides. Reflected settings include blend and root-motion parameters where available; no pose keys or runtime bone positions are evaluated. No asset edits, compile, playback or save requested. Loading may dirty assets.\r\n"), *FEngineVersion::Current().ToString(), *Stamp, Selected, Exported, SeqSelected, SeqExported, MontSelected, MontExported, NotifyTotal, SegmentTotal, SectionTotal, Run.FilesWritten, Run.AssetFailures, Run.WriteFailures, Run.Warnings, bComplete ? TEXT("COMPLETE") : TEXT("PARTIAL"));
    const bool bManifestOK = Run.Write(FPaths::Combine(Folder, TEXT("ExportManifest.txt")), Manifest);
    UE_LOG(LogSoccerExporter2, Display, TEXT("[SoccerExporter4] %s assets=%d/%d sequences=%d montages=%d notifies=%d segments=%d sections=%d"), bComplete && bManifestOK ? TEXT("DONE") : TEXT("PARTIAL"), Exported, Selected, SeqExported, MontExported, NotifyTotal, SegmentTotal, SectionTotal);
    UE_LOG(LogSoccerExporter2, Display, TEXT("[SoccerExporter4] OUTPUT %s"), *Folder);
    if (OutputFolder.IsEmpty()) { FPlatformProcess::ExploreFolder(*Folder); }
}
