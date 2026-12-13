#include "SoccerPhysicsExport6.h"
#include "CoreMinimal.h"
#include "AssetRegistryModule.h"
#include "AssetData.h"
#include "IAssetRegistry.h"
#include "Modules/ModuleManager.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/StaticMeshSocket.h"
#include "Animation/Skeleton.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/AggregateGeom.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/PhysicsSettings.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Engine/CollisionProfile.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/SCS_Node.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Components/BoxComponent.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/Actor.h"
#include "GameFramework/WorldSettings.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UObject/UnrealType.h"
#include "UObject/UObjectHash.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/DateTime.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/EngineVersion.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "Editor.h"
#include "Editor/EditorEngine.h"

DEFINE_LOG_CATEGORY_STATIC(LogSoccerExporter6, Log, All);
namespace
{
    using FJson = TSharedPtr<FJsonObject>;
    using FArr = TArray<TSharedPtr<FJsonValue>>;
    FJson NewJson() { return MakeShared<FJsonObject>(); }
    void Add(FArr& A, const FJson& J) { A.Add(MakeShared<FJsonValueObject>(J)); }
    FString Path(const UObject* O) { return O ? O->GetPathName() : TEXT(""); }
    FString CsvPhysics6(const FString& S)
    {
        FString E = S.Replace(TEXT("\""), TEXT("\"\""));
        if (!E.IsEmpty() && (E[0]=='=' || E[0]=='+' || E[0]=='-' || E[0]=='@' || E[0]=='\t' || E[0]=='\r' || E[0]=='\n')) E=TEXT("'")+E;
        return TEXT("\"")+E+TEXT("\"");
    }
    FJson Vector(const FVector& V)
    { FJson J=NewJson(); J->SetNumberField(TEXT("x"),V.X); J->SetNumberField(TEXT("y"),V.Y); J->SetNumberField(TEXT("z"),V.Z); return J; }
    FJson Transform(const FTransform& T)
    {
        FJson J=NewJson(), Q=NewJson(); const FQuat R=T.GetRotation();
        Q->SetNumberField(TEXT("x"),R.X); Q->SetNumberField(TEXT("y"),R.Y); Q->SetNumberField(TEXT("z"),R.Z); Q->SetNumberField(TEXT("w"),R.W);
        J->SetObjectField(TEXT("translationCm"),Vector(T.GetTranslation())); J->SetObjectField(TEXT("rotationQuat"),Q); J->SetObjectField(TEXT("scale"),Vector(T.GetScale3D())); return J;
    }
    FJson Bounds(const FBoxSphereBounds& B)
    { FJson J=NewJson(); J->SetObjectField(TEXT("originCm"),Vector(B.Origin)); J->SetObjectField(TEXT("boxExtentCm"),Vector(B.BoxExtent)); J->SetNumberField(TEXT("sphereRadiusCm"),B.SphereRadius); return J; }
    // Preserve the exact Unreal text representation of reflected values, including struct members.
    FArr Props(UStruct* Type, void* Base, UObject* Owner)
    {
        FArr A; if (!Type || !Base) return A;
        for (TFieldIterator<FProperty> It(Type,EFieldIteratorFlags::IncludeSuper); It; ++It)
        {
            FProperty* P=*It;
            if(P->HasAnyPropertyFlags(CPF_Transient|CPF_Deprecated|CPF_SkipSerialization)) continue;
            FJson J=NewJson(); J->SetStringField(TEXT("name"),P->GetName()); J->SetStringField(TEXT("cppType"),P->GetCPPType());
            J->SetStringField(TEXT("declaringType"),P->GetOwnerStruct()?P->GetOwnerStruct()->GetPathName():TEXT(""));
            FArr Values;
            for(int32 I=0;I<P->ArrayDim;++I)
            { FString S; P->ExportTextItem(S,P->ContainerPtrToValuePtr<void>(Base,I),nullptr,Owner,PPF_None); Values.Add(MakeShared<FJsonValueString>(S)); }
            J->SetArrayField(TEXT("values"),Values); Add(A,J);
        }
        return A;
    }
    FJson Describe(UObject* O)
    {
        FJson J=NewJson(); J->SetStringField(TEXT("objectPath"),Path(O)); J->SetStringField(TEXT("class"),O?Path(O->GetClass()):TEXT(""));
        J->SetBoolField(TEXT("available"),O!=nullptr); if(O) J->SetArrayField(TEXT("properties"),Props(O->GetClass(),O,O)); return J;
    }
    UObject* ObjectProperty(UObject* O,const TCHAR* Name)
    {
        if(!O) return nullptr;
        FObjectPropertyBase* P=FindFProperty<FObjectPropertyBase>(O->GetClass(),FName(Name));
        return P?P->GetObjectPropertyValue(P->ContainerPtrToValuePtr<void>(O)):nullptr;
    }
    bool ObjectArray(UObject* O,const TCHAR* Name,TArray<UObject*>& Out)
    {
        if(!O) return false;
        FArrayProperty* P=FindFProperty<FArrayProperty>(O->GetClass(),FName(Name));
        FObjectPropertyBase* Inner=P?CastField<FObjectPropertyBase>(P->Inner):nullptr;
        if(!Inner) return false;
        FScriptArrayHelper H(P,P->ContainerPtrToValuePtr<void>(O));
        for(int32 I=0;I<H.Num();++I) Out.Add(Inner->GetObjectPropertyValue(H.GetRawPtr(I)));
        return true;
    }
    FArr RefPose(const FReferenceSkeleton& R)
    {
        FArr A; const TArray<FTransform>& Local=R.GetRawRefBonePose(); TArray<FTransform> Acc;
        if(Local.Num()!=R.GetRawBoneNum()) return A;
        for(int32 I=0;I<R.GetRawBoneNum();++I)
        {
            const int32 Parent=R.GetParentIndex(I); const FTransform& L=Local[I];
            FTransform C=L; if(Acc.IsValidIndex(Parent)) C=L*Acc[Parent]; Acc.Add(C);
            FJson J=NewJson(); J->SetNumberField(TEXT("index"),I); J->SetNumberField(TEXT("parentIndex"),Parent); J->SetStringField(TEXT("bone"),R.GetBoneName(I).ToString());
            J->SetObjectField(TEXT("local"),Transform(L)); J->SetObjectField(TEXT("meshSpace"),Transform(C)); Add(A,J);
        }
        return A;
    }
    struct FRun
    {
        FString Folder, Issues=TEXT("Severity,ObjectPath,Detail\r\n"), Inventory=TEXT("ObjectPath,Class,Scope,File,DirtyBefore,DirtyAfter,Status\r\n");
        int32 Errors=0,Warnings=0,Files=0,Assets=0,Components=0,DirtyChanged=0;
        TArray<UObject*> Queue; TSet<UObject*> Seen; TArray<TStrongObjectPtr<UObject>> KeepAlive;
        void Issue(bool Error,const FString& Object,const FString& Detail)
        {
            if(Error) ++Errors; else ++Warnings;
            Issues+=CsvPhysics6(Error?TEXT("ERROR"):TEXT("WARNING"))+TEXT(",")+CsvPhysics6(Object)+TEXT(",")+CsvPhysics6(Detail)+TEXT("\r\n");
            UE_LOG(LogSoccerExporter6,Warning,TEXT("[SoccerExporter6] %s %s"),*Object,*Detail);
        }
        bool Write(const FString& Rel,const FString& S)
        {
            const FString Full=FPaths::Combine(Folder,Rel); IFileManager::Get().MakeDirectory(*FPaths::GetPath(Full),true);
            if(!FFileHelper::SaveStringToFile(S,*Full,FFileHelper::EEncodingOptions::ForceUTF8)){Issue(true,Rel,TEXT("Write failed"));return false;} ++Files;return true;
        }
        bool Json(const FString& Rel,const FJson& J)
        {
            FString S; TSharedRef<TJsonWriter<>> W=TJsonWriterFactory<>::Create(&S);
            if(!FJsonSerializer::Serialize(J.ToSharedRef(),W)){Issue(true,Rel,TEXT("JSON serialization failed"));return false;}return Write(Rel,S);
        }
        void Enqueue(UObject* O)
        {
            if(!O || Seen.Contains(O)) return;
            if(!(O->IsA<UStaticMesh>()||O->IsA<USkeletalMesh>()||O->IsA<USkeleton>()||O->IsA<UPhysicsAsset>()||O->IsA<UPhysicalMaterial>())) return;
            Seen.Add(O); Queue.Add(O); KeepAlive.Emplace(O);
        }
    };
    FJson Body(FRun& Run,UBodySetup* B)
    {
        FJson J=Describe(B); if(!B) return J;
        Run.Enqueue(ObjectProperty(B,TEXT("PhysMaterial")));
        FStructProperty* Agg=FindFProperty<FStructProperty>(B->GetClass(),FName(TEXT("AggGeom")));
        FArr Groups;
        if(Agg)
        {
            void* Base=Agg->ContainerPtrToValuePtr<void>(B);
            for(TFieldIterator<FArrayProperty> It(Agg->Struct);It;++It)
            {
                FArrayProperty* P=*It; FStructProperty* Inner=CastField<FStructProperty>(P->Inner); if(!Inner)continue;
                FScriptArrayHelper H(P,P->ContainerPtrToValuePtr<void>(Base)); FJson G=NewJson(); FArr Shapes;
                G->SetStringField(TEXT("type"),P->GetName()); G->SetNumberField(TEXT("count"),H.Num());
                for(int32 I=0;I<H.Num();++I){FJson S=NewJson();S->SetNumberField(TEXT("index"),I);S->SetArrayField(TEXT("properties"),Props(Inner->Struct,H.GetRawPtr(I),B));Add(Shapes,S);}
                G->SetArrayField(TEXT("shapes"),Shapes); Add(Groups,G);
            }
        }
        else Run.Issue(true,Path(B),TEXT("AggGeom reflection not found"));
        J->SetArrayField(TEXT("shapeGroups"),Groups);
        // Separate numeric sphere data: radii are in unscaled BodySetup coordinates.
        FArr Spheres;
        for(const FKSphereElem& S:B->AggGeom.SphereElems){FJson E=NewJson();E->SetObjectField(TEXT("centerCm"),Vector(S.Center));E->SetNumberField(TEXT("radiusCm"),S.Radius);Add(Spheres,E);}
        J->SetArrayField(TEXT("spheres"),Spheres);return J;
    }
    FJson Component(FRun& Run,UPrimitiveComponent* C,const FString& Origin,const FString& OwnerPath)
    {
        FJson J=Describe(C); ++Run.Components;
        J->SetStringField(TEXT("origin"),Origin); J->SetStringField(TEXT("ownerPath"),OwnerPath);
        J->SetObjectField(TEXT("relativeTransform"),Transform(C->GetRelativeTransform()));
        J->SetNumberField(TEXT("boundsScale"),C->BoundsScale);
        J->SetStringField(TEXT("collisionProfileName"),C->GetCollisionProfileName().ToString());
        J->SetNumberField(TEXT("collisionEnabledEnum"),static_cast<int32>(C->GetCollisionEnabled()));
        J->SetNumberField(TEXT("collisionObjectTypeEnum"),static_cast<int32>(C->GetCollisionObjectType()));
        FArr Responses;
        for(int32 I=0;I<static_cast<int32>(ECC_MAX);++I)
        {FJson E=NewJson();E->SetNumberField(TEXT("channelEnum"),I);E->SetNumberField(TEXT("responseEnum"),static_cast<int32>(C->GetCollisionResponseToChannel(static_cast<ECollisionChannel>(I))));Add(Responses,E);}
        J->SetArrayField(TEXT("collisionResponses"),Responses);
        if(FStructProperty* BI=FindFProperty<FStructProperty>(C->GetClass(),FName(TEXT("BodyInstance"))))
        {
            void* Base=BI->ContainerPtrToValuePtr<void>(C);
            J->SetArrayField(TEXT("bodyInstanceProperties"),Props(BI->Struct,Base,C));
            if(FObjectPropertyBase* P=FindFProperty<FObjectPropertyBase>(BI->Struct,FName(TEXT("PhysMaterialOverride"))))
            {UObject* PM=P->GetObjectPropertyValue(P->ContainerPtrToValuePtr<void>(Base));Run.Enqueue(PM);J->SetStringField(TEXT("physicalMaterialOverride"),Path(PM));}
        }
        J->SetStringField(TEXT("attachParent"),Path(C->GetAttachParent()));
        J->SetStringField(TEXT("attachSocket"),C->GetAttachSocketName().ToString());
        if(Origin==TEXT("editor_world")) { J->SetObjectField(TEXT("editorWorldTransform"),Transform(C->GetComponentTransform())); J->SetObjectField(TEXT("editorWorldBounds"),Bounds(C->Bounds)); }
        if(UStaticMeshComponent* S=Cast<UStaticMeshComponent>(C))
        {
            UStaticMesh* M=S->GetStaticMesh(); Run.Enqueue(M); J->SetStringField(TEXT("staticMesh"),Path(M));
            if(M)
            {
                J->SetObjectField(TEXT("unscaledMeshBounds"),Bounds(M->GetBounds()));
                J->SetObjectField(TEXT("meshBoundsRelativeTransformOnly"),Bounds(M->GetBounds().TransformBy(S->GetRelativeTransform())));
                J->SetObjectField(TEXT("calculatedComponentBoundsRelativeTransformOnly"),Bounds(C->CalcBounds(S->GetRelativeTransform())));
                UBodySetup* B=M->GetBodySetup(); FArr Scaled;
                const FVector Scale=S->GetRelativeScale3D().GetAbs();
                if(B && FMath::IsNearlyEqual(Scale.X,Scale.Y) && FMath::IsNearlyEqual(Scale.Y,Scale.Z))
                    for(const FKSphereElem& E:B->AggGeom.SphereElems){ FJson V=NewJson();V->SetNumberField(TEXT("radiusCm"),E.Radius*Scale.X); V->SetObjectField(TEXT("centerRelativeCm"),Vector(S->GetRelativeTransform().TransformPosition(E.Center)));Add(Scaled,V); }
                J->SetArrayField(TEXT("uniformRelativeScaleCollisionSpheres"),Scaled);
            }
        }
        if(USkeletalMeshComponent* S=Cast<USkeletalMeshComponent>(C))
        {
            UObject* M=ObjectProperty(S,TEXT("SkeletalMesh")); Run.Enqueue(M); J->SetStringField(TEXT("skeletalMesh"),Path(M));
            UObject* P=S->GetPhysicsAsset(); Run.Enqueue(P); J->SetStringField(TEXT("physicsAssetResolved"),Path(P));
        }
        if(UCapsuleComponent* S=Cast<UCapsuleComponent>(C)) {J->SetNumberField(TEXT("unscaledCapsuleRadiusCm"),S->GetUnscaledCapsuleRadius());J->SetNumberField(TEXT("unscaledCapsuleHalfHeightCm"),S->GetUnscaledCapsuleHalfHeight());}
        if(USphereComponent* S=Cast<USphereComponent>(C)) J->SetNumberField(TEXT("unscaledSphereRadiusCm"),S->GetUnscaledSphereRadius());
        if(UBoxComponent* S=Cast<UBoxComponent>(C)) J->SetObjectField(TEXT("unscaledBoxExtentCm"),Vector(S->GetUnscaledBoxExtent()));
        FArr Materials;
        for(int32 I=0;I<C->GetNumMaterials();++I)
        {
            UMaterialInterface* M=C->GetMaterial(I); UPhysicalMaterial* P=M?M->GetPhysicalMaterial():nullptr; Run.Enqueue(P);
            FJson V=NewJson(); V->SetNumberField(TEXT("index"),I); V->SetStringField(TEXT("material"),Path(M)); V->SetStringField(TEXT("materialPhysicalMaterial"),Path(P)); Add(Materials,V);
        }
        J->SetArrayField(TEXT("materials"),Materials);
        // The BodyInstance template (including overrides) is included in reflected properties.
        return J;
    }
    void Blueprint(FRun& Run,UBlueprint* BP,FArr& Output)
    {
        UClass* Class=BP->GeneratedClass; if(!Class){Run.Issue(true,Path(BP),TEXT("Missing generated class"));return;}
        UObject* CDO=Class->GetDefaultObject(); if(!CDO){Run.Issue(true,Path(BP),TEXT("Missing CDO"));return;}
        TSet<UPrimitiveComponent*> Seen;
        auto Record=[&](UObject* O,const FString& Origin){UPrimitiveComponent* C=Cast<UPrimitiveComponent>(O);if(C&&!Seen.Contains(C)){Seen.Add(C);Add(Output,Component(Run,C,Origin,Path(BP)));}};
        TArray<UObject*> Objects; GetObjectsWithOuter(CDO,Objects,true);for(UObject* O:Objects) Record(O,TEXT("CDO_subobject"));
        if(AActor* A=Cast<AActor>(CDO))for(UActorComponent* C:A->GetComponents()) Record(C,TEXT("CDO_component"));
        UBlueprintGeneratedClass* Actual=Cast<UBlueprintGeneratedClass>(Class);
        for(UBlueprintGeneratedClass* Decl=Actual;Decl;Decl=Cast<UBlueprintGeneratedClass>(Decl->GetSuperClass()))
            if(Decl->SimpleConstructionScript)for(USCS_Node* N:Decl->SimpleConstructionScript->GetAllNodes()) if(N)Record(N->GetActualComponentTemplate(Actual),TEXT("SCS_effective_template"));
    }
    FJson Asset(FRun& Run,UObject* O)
    {
        FJson J=Describe(O);
        if(UStaticMesh* M=Cast<UStaticMesh>(O))
        {
            J->SetObjectField(TEXT("meshBounds"),Bounds(M->GetBounds())); J->SetObjectField(TEXT("bodySetup"),Body(Run,M->GetBodySetup()));
            TArray<UObject*> Sockets; ObjectArray(M,TEXT("Sockets"),Sockets); FArr A;for(UObject* S:Sockets)Add(A,Describe(S));J->SetArrayField(TEXT("sockets"),A);
        }
        else if(USkeletalMesh* SkeletalMeshAsset=Cast<USkeletalMesh>(O))
        {
            USkeleton* S=SkeletalMeshAsset->GetSkeleton(); UPhysicsAsset* P=SkeletalMeshAsset->GetPhysicsAsset(); Run.Enqueue(S);Run.Enqueue(P);
            J->SetStringField(TEXT("skeleton"),Path(S)); J->SetStringField(TEXT("physicsAsset"),Path(P));
            J->SetObjectField(TEXT("meshBounds"),Bounds(SkeletalMeshAsset->GetBounds())); J->SetArrayField(TEXT("referencePose"),RefPose(SkeletalMeshAsset->GetRefSkeleton()));
            FArr A;for(USkeletalMeshSocket* Socket:SkeletalMeshAsset->GetActiveSocketList())Add(A,Describe(Socket));J->SetArrayField(TEXT("activeSockets"),A);
        }
        else if(USkeleton* S=Cast<USkeleton>(O))
        {
            J->SetArrayField(TEXT("referencePose"),RefPose(S->GetReferenceSkeleton())); TArray<UObject*> Sockets; FArr A;
            if(!ObjectArray(S,TEXT("Sockets"),Sockets)) Run.Issue(false,Path(S),TEXT("Sockets property unavailable; see skeletal mesh activeSockets"));
            for(UObject* Socket:Sockets)Add(A,Describe(Socket));J->SetArrayField(TEXT("sockets"),A);
        }
        else if(UPhysicsAsset* P=Cast<UPhysicsAsset>(O))
        {
            TArray<UObject*> Bodies,Constraints; FArr B,C;
            if(!ObjectArray(P,TEXT("SkeletalBodySetups"),Bodies))Run.Issue(true,Path(P),TEXT("SkeletalBodySetups not found"));
            if(!ObjectArray(P,TEXT("ConstraintSetup"),Constraints))Run.Issue(true,Path(P),TEXT("ConstraintSetup not found"));
            for(UObject* Entry:Bodies)Add(B,Body(Run,Cast<UBodySetup>(Entry)));for(UObject* Entry:Constraints)Add(C,Describe(Entry));
            J->SetArrayField(TEXT("bodies"),B);J->SetArrayField(TEXT("constraints"),C);
            // UE4 stores this table natively, not necessarily as a reflected property.
            FArr Disabled;
            for(int32 I=0;I<Bodies.Num();++I)for(int32 K=I+1;K<Bodies.Num();++K)
                if(P->CollisionDisableTable.Contains(FRigidBodyIndexPair(I,K))){FJson D=NewJson();D->SetNumberField(TEXT("bodyIndexA"),I);D->SetNumberField(TEXT("bodyIndexB"),K);Add(Disabled,D);}
            J->SetArrayField(TEXT("disabledCollisionPairs"),Disabled);
        }
        return J;
    }
}

void SoccerPhysicsExport6::Run(const FString& OutputFolder)
{
    if(!GEditor||GEditor->PlayWorld||!IsInGameThread()){UE_LOG(LogSoccerExporter6,Warning,TEXT("[SoccerExporter6] STOP_PLAY_FIRST"));return;}
    IAssetRegistry& Registry=FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();Registry.SearchAllAssets(true);
    TArray<FAssetData> Entries;if(!Registry.GetAssetsByPath(FName(TEXT("/Game")),Entries,true,true)){UE_LOG(LogSoccerExporter6,Error,TEXT("[SoccerExporter6] QUERY_FAILED"));return;}
    Entries.Sort([](const FAssetData& A,const FAssetData& B){return A.ObjectPath.ToString()<B.ObjectPath.ToString();});
    FRun Run; const FString Stamp=FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
    Run.Folder=!OutputFolder.IsEmpty() ? OutputFolder : FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("SoccerProjectExporter"),FString::Printf(TEXT("Exporter6_%s_%s"),*Stamp,*FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(8))));
    if(!IFileManager::Get().MakeDirectory(*Run.Folder,true)){UE_LOG(LogSoccerExporter6,Error,TEXT("[SoccerExporter6] DIRECTORY_FAILED"));return;}
    UE_LOG(LogSoccerExporter6,Display,TEXT("[SoccerExporter6] START"));
    FJson Settings=NewJson(); Settings->SetObjectField(TEXT("physicsSettings"),Describe(GetMutableDefault<UPhysicsSettings>()));Settings->SetObjectField(TEXT("collisionProfileSettings"),Describe(GetMutableDefault<UCollisionProfile>()));Run.Json(TEXT("ProjectPhysics.json"),Settings);
    FString ConfigText=TEXT("; Effective editor Engine.ini sections, read only.\r\n");
    const TCHAR* Sections[]={TEXT("/Script/Engine.PhysicsSettings"),TEXT("/Script/Engine.CollisionProfile")};
    for(const TCHAR* Section:Sections)
    {
        TArray<FString> Lines; ConfigText+=FString::Printf(TEXT("\r\n[%s]\r\n"),Section);
        if(GConfig && GConfig->GetSection(Section,Lines,GEngineIni))for(const FString& Line:Lines)ConfigText+=Line+TEXT("\r\n");
        else ConfigText+=TEXT("; Section not available. See reflected settings.\r\n");
    }
    Run.Write(TEXT("EffectivePhysicsConfig.txt"),ConfigText);
    FArr Templates, WorldComponents; int32 Blueprints=0, ProjectAssets=0;
    for(const FAssetData& E:Entries)
    {
        const FString Cl=E.AssetClass.ToString();
        if(Cl!=TEXT("Blueprint")&&Cl!=TEXT("StaticMesh")&&Cl!=TEXT("SkeletalMesh")&&Cl!=TEXT("Skeleton")&&Cl!=TEXT("PhysicalMaterial")&&Cl!=TEXT("PhysicsAsset"))continue;
        UObject* O=E.GetAsset();if(!O){Run.Issue(true,E.ObjectPath.ToString(),TEXT("Asset load failed"));continue;}
        if(UBlueprint* BP=Cast<UBlueprint>(O))
        {
            const bool Before=BP->GetOutermost()->IsDirty(); Blueprint(Run,BP,Templates);++Blueprints;
            if(!Before&&BP->GetOutermost()->IsDirty()){++Run.DirtyChanged;Run.Issue(false,Path(BP),TEXT("Blueprint became dirty during description; not saved"));}
        }
        else {Run.Enqueue(O);++ProjectAssets;}
    }
    // Explicitly include the engine sphere used by ASoccerBall, even though it is outside /Game.
    UStaticMesh* Ball=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if(!Ball)Run.Issue(true,TEXT("/Engine/BasicShapes/Sphere.Sphere"),TEXT("Known ball mesh not found"));else Run.Enqueue(Ball);
    FJson T=NewJson();T->SetArrayField(TEXT("components"),Templates);Run.Json(TEXT("BlueprintPhysicsComponents.json"),T);
    UWorld* World=GEditor->GetEditorWorldContext().World();FJson W=NewJson(); W->SetStringField(TEXT("world"),Path(World));
    if(World)
    {
        W->SetObjectField(TEXT("worldSettings"),Describe(World->GetWorldSettings()));
        for(TActorIterator<AActor> It(World);It;++It){AActor* A=*It;for(UActorComponent* AC:A->GetComponents())if(UPrimitiveComponent* C=Cast<UPrimitiveComponent>(AC))Add(WorldComponents,Component(Run,C,TEXT("editor_world"),Path(A)));}
    }
    else Run.Issue(false,TEXT("EditorWorld"),TEXT("No editor world loaded"));
    W->SetArrayField(TEXT("components"),WorldComponents);Run.Json(TEXT("LoadedEditorWorld.json"),W);
    // Queue may grow when following mesh/physics/skeleton/material references. No actor spawning or physics state creation.
    for(int32 I=0;I<Run.Queue.Num();++I)
    {
        UObject* O=Run.Queue[I];const bool Before=O->GetOutermost()->IsDirty();FJson J=Asset(Run,O);
        FString Safe=O->GetName();for(TCHAR& Ch:Safe.GetCharArray()){if(Ch!=0&&!((Ch>='a'&&Ch<='z')||(Ch>='A'&&Ch<='Z')||(Ch>='0'&&Ch<='9'))&&Ch!='_'&&Ch!='-')Ch='_';}
        const FString File=FString::Printf(TEXT("Assets/%03d_%s_%s.json"),I+1,*O->GetClass()->GetName(),*Safe.Left(64));
        const bool After=O->GetOutermost()->IsDirty(); if(!Before&&After){++Run.DirtyChanged;Run.Issue(false,Path(O),TEXT("Package became dirty during description; not saved"));}
        const bool OK=Run.Json(File,J); if(OK)++Run.Assets;
        Run.Inventory+=CsvPhysics6(Path(O))+TEXT(",")+CsvPhysics6(O->GetClass()->GetName())+TEXT(",")+CsvPhysics6(Path(O).StartsWith(TEXT("/Game/"))?TEXT("Game"):TEXT("ReferencedExternal"))+TEXT(",")+CsvPhysics6(File)+FString::Printf(TEXT(",%d,%d,%s\r\n"),Before?1:0,After?1:0,OK?TEXT("OK"):TEXT("FAILED"));
    }
    Run.Write(TEXT("PhysicsAssetInventory.csv"),Run.Inventory);Run.Write(TEXT("Issues.csv"),Run.Issues);
    const FString Manifest=FString::Printf(TEXT("SoccerProjectExporter - Exporter 6\r\nEngine=%s\r\nUTC=%s\r\nScope=/Game physics assets + referenced external assets + current editor world\r\nBlueprints=%d\r\nProjectPhysicsAssetsDiscovered=%d\r\nAssetsExported=%d\r\nPrimitiveComponents=%d\r\nEditorWorld=%s\r\nWarnings=%d\r\nErrors=%d\r\nDirtyChangedDuringDescription=%d\r\nFilesBeforeManifest=%d\r\nStatus=%s\r\nNo runtime body state, no other maps loaded, no collision cooking, no save.\r\n"),*FEngineVersion::Current().ToString(),*Stamp,Blueprints,ProjectAssets,Run.Assets,Run.Components,*Path(World),Run.Warnings,Run.Errors,Run.DirtyChanged,Run.Files,Run.Errors?TEXT("PARTIAL"):TEXT("COMPLETE"));
    Run.Write(TEXT("ExportManifest.txt"),Manifest);UE_LOG(LogSoccerExporter6,Display,TEXT("[SoccerExporter6] DONE assets=%d components=%d errors=%d folder=%s"),Run.Assets,Run.Components,Run.Errors,*Run.Folder);if (OutputFolder.IsEmpty()) { FPlatformProcess::ExploreFolder(*Run.Folder); }
}
