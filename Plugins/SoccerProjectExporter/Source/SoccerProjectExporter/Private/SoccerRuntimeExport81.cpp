#include "SoccerRuntimeExport81.h"
#include "CoreMinimal.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "Dom/JsonValue.h"
#include "CoreGlobals.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/GameModeBase.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/AggregateGeom.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "UObject/UnrealType.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "HAL/FileManager.h"
#include "Misc/DateTime.h"
#include "Misc/EngineVersion.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogSoccerExporter81, Log, All);

// A named namespace avoids collisions with helpers from other unity-built cpp files.
namespace SoccerRuntimeExport81
{
namespace Detail81
{
    using FJson = TSharedPtr<FJsonObject>;
    using FArr = TArray<TSharedPtr<FJsonValue>>;
    FJson NewJson() { return MakeShared<FJsonObject>(); }
    void Add(FArr& Out, const FJson& Value) { Out.Add(MakeShared<FJsonValueObject>(Value)); }
    FString Path(const UObject* Obj) { return IsValid(Obj) ? Obj->GetPathName() : FString(); }
    void Number(const FJson& J, const TCHAR* Key, float Value)
    {
        if (FMath::IsFinite(Value)) J->SetNumberField(Key, Value);
        else J->SetField(Key, MakeShared<FJsonValueNull>());
    }
    FJson Vector(const FVector& V)
    {
        FJson J=NewJson(); Number(J,TEXT("x"),V.X); Number(J,TEXT("y"),V.Y); Number(J,TEXT("z"),V.Z); return J;
    }
    FJson Transform(const FTransform& T)
    {
        FJson J=NewJson(), Q=NewJson(); const FQuat R=T.GetRotation();
        Number(Q,TEXT("x"),R.X); Number(Q,TEXT("y"),R.Y); Number(Q,TEXT("z"),R.Z); Number(Q,TEXT("w"),R.W);
        J->SetObjectField(TEXT("positionCm"),Vector(T.GetLocation())); J->SetObjectField(TEXT("rotationQuat"),Q);
        J->SetObjectField(TEXT("scale"),Vector(T.GetScale3D())); return J;
    }
    bool IsSoccerClass(const UObject* Obj, const TCHAR* NativeName)
    {
        if (!IsValid(Obj)) return false;
        const FString NativePath=FString(TEXT("/Script/ThirdPersonCpp."))+NativeName;
        for (const UClass* Type=Obj->GetClass();Type;Type=Type->GetSuperClass())
            if (Type->GetPathName()==NativePath) return true;
        return false;
    }
    UObject* ObjectProperty(UObject* Obj,const TCHAR* Name)
    {
        if (!IsValid(Obj)) return nullptr;
        FObjectPropertyBase* P=FindFProperty<FObjectPropertyBase>(Obj->GetClass(),FName(Name));
        return P ? P->GetObjectPropertyValue(P->ContainerPtrToValuePtr<void>(Obj)) : nullptr;
    }
    bool ScalarProperty(const FProperty* P)
    {
        return CastField<FNumericProperty>(P)||CastField<FBoolProperty>(P)||CastField<FEnumProperty>(P)||
            CastField<FNameProperty>(P)||CastField<FStrProperty>(P)||CastField<FTextProperty>(P)||CastField<FObjectPropertyBase>(P);
    }
    FString PropertyText(FProperty* P,UObject* Obj)
    {
        if (!Obj) return FString();
        const void* Value=P->ContainerPtrToValuePtr<void>(Obj);
        if (FObjectPropertyBase* Ref=CastField<FObjectPropertyBase>(P)) return Path(Ref->GetObjectPropertyValue(Value));
        FString Text; P->ExportTextItem(Text,Value,nullptr,Obj,PPF_None); return Text;
    }
    // Include transient reflected scalars: these may be exactly the runtime state of interest.
    // Exclude arrays, maps, sets, delegates and structs, and never invoke a game UFunction.
    FArr Properties(UObject* Obj,bool SoccerOnly)
    {
        FArr Out; if (!IsValid(Obj)) return Out;
        UObject* CDO=Obj->GetClass()->GetDefaultObject(false);
        for (TFieldIterator<FProperty> It(Obj->GetClass(),EFieldIteratorFlags::IncludeSuper);It;++It)
        {
            FProperty* P=*It; if(P->ArrayDim!=1||P->HasAnyPropertyFlags(CPF_Deprecated)||!ScalarProperty(P)) continue;
            const FString Owner=P->GetOwnerStruct()?P->GetOwnerStruct()->GetPathName():FString();
            if(SoccerOnly&&!Owner.StartsWith(TEXT("/Script/ThirdPersonCpp."))&&!Owner.StartsWith(TEXT("/Game/")))continue;
            FJson J=NewJson(); J->SetStringField(TEXT("name"),P->GetName()); J->SetStringField(TEXT("declaringType"),Owner);
            J->SetStringField(TEXT("cppType"),P->GetCPPType()); const FString Value=PropertyText(P,Obj);
            J->SetStringField(TEXT("runtime"),Value);
            if(CDO){const FString Default=PropertyText(P,CDO);J->SetStringField(TEXT("classDefault"),Default);J->SetBoolField(TEXT("differsFromClassDefault"),Value!=Default);}
            Add(Out,J);
        }
        return Out;
    }
    FJson Describe(UObject* Obj,bool SoccerOnly)
    {
        FJson J=NewJson(); J->SetStringField(TEXT("objectPath"),Path(Obj));
        J->SetBoolField(TEXT("available"),IsValid(Obj));
        if(IsValid(Obj)){J->SetStringField(TEXT("class"),Path(Obj->GetClass()));J->SetArrayField(TEXT("reflectedProperties"),Properties(Obj,SoccerOnly));}
        return J;
    }
    FJson Primitive(UPrimitiveComponent* Comp)
    {
        FJson J=NewJson(); J->SetBoolField(TEXT("available"),IsValid(Comp)); if(!IsValid(Comp))return J;
        J->SetStringField(TEXT("objectPath"),Path(Comp)); J->SetBoolField(TEXT("registered"),Comp->IsRegistered());
        J->SetObjectField(TEXT("worldTransform"),Transform(Comp->GetComponentTransform()));
        J->SetObjectField(TEXT("relativeTransform"),Transform(Comp->GetRelativeTransform()));
        Number(J,TEXT("boundsScale"),Comp->BoundsScale); Number(J,TEXT("boundsSphereRadiusCm"),Comp->Bounds.SphereRadius);
        J->SetObjectField(TEXT("boundsOriginCm"),Vector(Comp->Bounds.Origin)); J->SetObjectField(TEXT("boundsBoxExtentCm"),Vector(Comp->Bounds.BoxExtent));
        J->SetStringField(TEXT("collisionProfile"),Comp->GetCollisionProfileName().ToString());
        J->SetNumberField(TEXT("collisionEnabledEnum"),static_cast<int32>(Comp->GetCollisionEnabled()));
        J->SetNumberField(TEXT("collisionObjectTypeEnum"),static_cast<int32>(Comp->GetCollisionObjectType()));
        FArr Responses; for(int32 Index=0;Index<static_cast<int32>(ECC_MAX);++Index)
        {
            FJson Row=NewJson();Row->SetNumberField(TEXT("channelEnum"),Index);
            Row->SetNumberField(TEXT("responseEnum"),static_cast<int32>(Comp->GetCollisionResponseToChannel(static_cast<ECollisionChannel>(Index))));Add(Responses,Row);
        }
        J->SetArrayField(TEXT("collisionResponses"),Responses);
        J->SetBoolField(TEXT("simulatePhysics"),Comp->IsSimulatingPhysics());
        Number(J,TEXT("linearDamping"),Comp->GetLinearDamping()); Number(J,TEXT("angularDamping"),Comp->GetAngularDamping());
        if(FBodyInstance* Body=Comp->GetBodyInstance())
        {
            J->SetBoolField(TEXT("validPhysicsBody"),Body->IsValidBodyInstance());
            J->SetBoolField(TEXT("useCCD"),Body->bUseCCD);
            if(Body->IsValidBodyInstance())
            {
                Number(J,TEXT("bodyMassKg"),Comp->GetMass());
                if(UPhysicalMaterial* Mat=Body->GetSimplePhysicalMaterial())
                {
                    FJson Material=Describe(Mat,false); J->SetObjectField(TEXT("resolvedSimplePhysicalMaterial"),Material);
                }
            }
        }
        else J->SetBoolField(TEXT("validPhysicsBody"),false);
        return J;
    }
    FJson Actor(AActor* Item)
    {
        FJson J=Describe(Item,true);J->SetBoolField(TEXT("begunPlay"),Item->HasActorBegunPlay());
        J->SetObjectField(TEXT("actorTransform"),Transform(Item->GetActorTransform()));
        J->SetObjectField(TEXT("actorVelocityCmS"),Vector(Item->GetVelocity()));
        J->SetBoolField(TEXT("hidden"),Item->IsHidden()); return J;
    }
    FJson Ball(AActor* Item,bool& bMeshReady)
    {
        FJson J=Actor(Item);
        // Exact property read from ASoccerBall; do not substitute a different mesh.
        UStaticMeshComponent* Mesh=Cast<UStaticMeshComponent>(ObjectProperty(Item,TEXT("BallMesh")));
        J->SetObjectField(TEXT("ballMesh"),Primitive(Mesh));
        bMeshReady=IsValid(Mesh)&&Mesh->IsRegistered();
        J->SetStringField(TEXT("radiusSource"),TEXT("Reconstructed from GetBallRadiusCm in supplied HumanTurn34.2.3.10.5.3.8.5.3 source; not a direct native call"));
        if(!IsValid(Mesh)) {Number(J,TEXT("gameRadiusReconstructedCm"),22.0f);return J;}
        Number(J,TEXT("gameRadiusReconstructedCm"),FMath::Max(1.f,Mesh->Bounds.SphereRadius));
        if(FBodyInstance* BallBody=Mesh->GetBodyInstance())
        {
            if(BallBody->IsValidBodyInstance())
            {
                J->SetObjectField(TEXT("physicsVelocityCmS"),Vector(Mesh->GetPhysicsLinearVelocity()));
                J->SetObjectField(TEXT("physicsAngularVelocityDegS"),Vector(Mesh->GetPhysicsAngularVelocityInDegrees()));
            }
        }
        UStaticMesh* Asset=Mesh->GetStaticMesh();J->SetStringField(TEXT("staticMesh"),Path(Asset));
        const FVector Scale=Mesh->GetComponentTransform().GetScale3D().GetAbs();
        J->SetObjectField(TEXT("absoluteWorldScale"),Vector(Scale));
        FArr Spheres; bool Uniform=FMath::IsNearlyEqual(Scale.X,Scale.Y,1.e-5f)&&FMath::IsNearlyEqual(Scale.Y,Scale.Z,1.e-5f);
        J->SetBoolField(TEXT("uniformWorldScale"),Uniform);
        Number(J,TEXT("uniformScaleTolerance"),1.e-5f);
        if(Asset)
        {
            Number(J,TEXT("assetBoundsSphereRadiusCm"),Asset->GetBounds().SphereRadius);
            if(UBodySetup* Setup=Asset->GetBodySetup())
            {
                J->SetStringField(TEXT("bodySetup"),Path(Setup));
                J->SetNumberField(TEXT("collisionTraceFlagEnum"),static_cast<int32>(Setup->CollisionTraceFlag));
                J->SetNumberField(TEXT("boxCount"),Setup->AggGeom.BoxElems.Num());
                J->SetNumberField(TEXT("capsuleCount"),Setup->AggGeom.SphylElems.Num());
                J->SetNumberField(TEXT("convexCount"),Setup->AggGeom.ConvexElems.Num());
                for(const FKSphereElem& Elem:Setup->AggGeom.SphereElems)
                {
                    FJson Shape=NewJson();Number(Shape,TEXT("unscaledRadiusCm"),Elem.Radius);
                    Shape->SetObjectField(TEXT("worldCenterCm"),Vector(Mesh->GetComponentTransform().TransformPosition(Elem.Center)));
                    if(Uniform)Number(Shape,TEXT("scaledGeometryRadiusCm"),Elem.Radius*Scale.X);
                    Add(Spheres,Shape);
                }
                if(Uniform&&Setup->AggGeom.SphereElems.Num()==1&&Setup->AggGeom.BoxElems.Num()==0&&Setup->AggGeom.SphylElems.Num()==0&&Setup->AggGeom.ConvexElems.Num()==0)
                {
                    const float Radius=Setup->AggGeom.SphereElems[0].Radius*Scale.X;
                    Number(J,TEXT("singleSphereGeometryRadiusCm"),Radius);
                    Number(J,TEXT("gameMinusGeometryRadiusCm"),FMath::Max(1.f,Mesh->Bounds.SphereRadius)-Radius);
                }
            }
        }
        J->SetArrayField(TEXT("simpleCollisionSpheres"),Spheres);
        return J;
    }
    FJson ProfileStruct(UStruct* Type,const void* Value,UObject* Owner,int32 Depth)
    {
        FJson Fields=NewJson();
        if(!Type||!Value)return Fields;
        for(TFieldIterator<FProperty> Field(Type,EFieldIteratorFlags::IncludeSuper);Field;++Field)
        {
            FProperty* Member=*Field;
            if(Member->ArrayDim!=1||Member->HasAnyPropertyFlags(CPF_Deprecated))continue;
            const void* MemberValue=Member->ContainerPtrToValuePtr<void>(Value);
            FStructProperty* Nested=CastField<FStructProperty>(Member);
            if(Nested&&Depth<4&&Nested->Struct->GetPathName().StartsWith(TEXT("/Script/ThirdPersonCpp.")))
                Fields->SetObjectField(Member->GetName(),ProfileStruct(Nested->Struct,MemberValue,Owner,Depth+1));
            else
            {
                FString Text;Member->ExportTextItem(Text,MemberValue,nullptr,Owner,PPF_None);
                Fields->SetStringField(Member->GetName(),Text);
            }
        }
        return Fields;
    }
    FJson Profile(UObject* Obj)
    {
        FJson J=Describe(Obj,true); FJson Structs=NewJson();
        if(IsValid(Obj))
        {
            for(TFieldIterator<FProperty> It(Obj->GetClass(),EFieldIteratorFlags::IncludeSuper);It;++It)
            {
                FProperty* P=*It;
                const FString Owner=P->GetOwnerStruct()?P->GetOwnerStruct()->GetPathName():FString();
                if(!Owner.StartsWith(TEXT("/Script/ThirdPersonCpp."))||P->ArrayDim!=1||P->HasAnyPropertyFlags(CPF_Deprecated))continue;
                const void* Value=P->ContainerPtrToValuePtr<void>(Obj);
                if(FStructProperty* Struct=CastField<FStructProperty>(P))
                    Structs->SetObjectField(P->GetName(),ProfileStruct(Struct->Struct,Value,Obj,0));
                else if(CastField<FArrayProperty>(P))
                {
                    FString Text;P->ExportTextItem(Text,Value,nullptr,Obj,PPF_None);Structs->SetStringField(P->GetName(),Text);
                }
            }
        }
        J->SetObjectField(TEXT("profileStructs"),Structs);return J;
    }
    FJson Character(ACharacter* Item)
    {
        FJson J=Actor(Item);J->SetBoolField(TEXT("playerControlled"),Item->IsPlayerControlled());
        J->SetBoolField(TEXT("locallyControlled"),Item->IsLocallyControlled());
        J->SetStringField(TEXT("controller"),Path(Item->GetController()));
        J->SetObjectField(TEXT("playerProfile"),Profile(ObjectProperty(Item,TEXT("PlayerProfile"))));
        if(UCharacterMovementComponent* Move=Item->GetCharacterMovement())
        {
            FJson M=Describe(Move,false);
            Number(M,TEXT("maxWalkSpeedCmS"),Move->MaxWalkSpeed); Number(M,TEXT("getMaxSpeedCmS"),Move->GetMaxSpeed());
            Number(M,TEXT("maxAccelerationCmS2"),Move->GetMaxAcceleration()); Number(M,TEXT("groundFriction"),Move->GroundFriction);
            Number(M,TEXT("brakingDecelerationWalkingCmS2"),Move->BrakingDecelerationWalking);
            Number(M,TEXT("brakingFrictionFactor"),Move->BrakingFrictionFactor);Number(M,TEXT("rotationRateYawDegS"),Move->RotationRate.Yaw);
            M->SetObjectField(TEXT("velocityCmS"),Vector(Move->Velocity));M->SetObjectField(TEXT("currentAccelerationCmS2"),Vector(Move->GetCurrentAcceleration()));
            M->SetNumberField(TEXT("movementModeEnum"),static_cast<int32>(Move->MovementMode));
            M->SetBoolField(TEXT("movingOnGround"),Move->IsMovingOnGround()); J->SetObjectField(TEXT("movement"),M);
        }
        if(UCapsuleComponent* Cap=Item->GetCapsuleComponent())
        {
            FJson C=Primitive(Cap);Number(C,TEXT("scaledRadiusCm"),Cap->GetScaledCapsuleRadius());Number(C,TEXT("scaledHalfHeightCm"),Cap->GetScaledCapsuleHalfHeight());
            J->SetObjectField(TEXT("capsule"),C);
        }
        if(USkeletalMeshComponent* Mesh=Item->GetMesh())
        {
            FJson S=Primitive(Mesh);S->SetStringField(TEXT("skeletalMesh"),Path(ObjectProperty(Mesh,TEXT("SkeletalMesh"))));
            S->SetStringField(TEXT("physicsAsset"),Path(Mesh->GetPhysicsAsset()));
            S->SetArrayField(TEXT("meshReflectedProperties"),Properties(Mesh,false));
            if(UAnimInstance* Anim=Mesh->GetAnimInstance())
            {
                // Do not traverse live animation proxy or transient anim graph state in this stage.
                FJson A=NewJson(); A->SetStringField(TEXT("objectPath"),Path(Anim)); A->SetStringField(TEXT("class"),Path(Anim->GetClass()));
                UAnimMontage* Montage=Anim->GetCurrentActiveMontage();A->SetStringField(TEXT("activeMontage"),Path(Montage));
                if(Montage){Number(A,TEXT("montagePositionS"),Anim->Montage_GetPosition(Montage));Number(A,TEXT("montagePlayRate"),Anim->Montage_GetPlayRate(Montage));}
                S->SetObjectField(TEXT("animInstance"),A);
            }
            J->SetObjectField(TEXT("mesh"),S);
        }
        return J;
    }
    bool Write(const FString& Folder,const TCHAR* Name,const FString& Data)
    {
        return FFileHelper::SaveStringToFile(Data,*FPaths::Combine(Folder,Name),FFileHelper::EEncodingOptions::ForceUTF8);
    }

void RunImpl()
{
    if(!IsInGameThread()||!GEngine)return;
    TArray<UWorld*> Worlds;
    for(const FWorldContext& Context:GEngine->GetWorldContexts())
        if(Context.WorldType==EWorldType::PIE&&IsValid(Context.World())&&Context.World()->HasBegunPlay())Worlds.AddUnique(Context.World());
    if(Worlds.Num()==0)
    {
        UE_LOG(LogSoccerExporter81,Warning,TEXT("[SoccerExporter81] NO_ACTIVE_PIE: start a match in Play In Editor, then run Soccer.ExportRuntime."));return;
    }
    const FString Folder=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("SoccerProjectExporter"),TEXT("Exporter8_1_")+FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S"))+TEXT("_")+FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(8));
    if(!IFileManager::Get().MakeDirectory(*Folder,true)){UE_LOG(LogSoccerExporter81,Error,TEXT("[SoccerExporter81] DIRECTORY_FAILED %s"),*Folder);return;}
    if(!Write(Folder,TEXT("ExportManifest.txt"),TEXT("Exporter=8.1\r\nStatus=IN_PROGRESS\r\n"))){UE_LOG(LogSoccerExporter81,Error,TEXT("[SoccerExporter81] MANIFEST_FAILED"));return;}
    FJson Root=NewJson();Root->SetStringField(TEXT("schema"),TEXT("SoccerRuntimeSnapshot8.1"));Root->SetStringField(TEXT("utc"),FDateTime::UtcNow().ToIso8601());
    Root->SetStringField(TEXT("frameCounter"),FString::Printf(TEXT("%llu"),static_cast<unsigned long long>(GFrameCounter)));
    Root->SetStringField(TEXT("engineVersion"),FEngineVersion::Current().ToString());
    Root->SetStringField(TEXT("capturePhase"),TEXT("Manual game-thread snapshot; not a synchronized physics substep or post-animation callback"));
    FArr Reports;int32 TotalBalls=0,TotalCharacters=0,TotalManagers=0,IncompleteWorlds=0;
    for(UWorld* World:Worlds)
    {
        FJson W=NewJson();W->SetStringField(TEXT("worldPath"),Path(World));W->SetStringField(TEXT("mapName"),World->GetMapName());
        Number(W,TEXT("worldTimeS"),World->GetTimeSeconds());Number(W,TEXT("deltaTimeS"),World->GetDeltaSeconds());Number(W,TEXT("gravityZCmS2"),World->GetGravityZ());
        W->SetNumberField(TEXT("netModeEnum"),static_cast<int32>(World->GetNetMode()));
        W->SetObjectField(TEXT("gameMode"),Describe(World->GetAuthGameMode(),true));
        FArr Balls,Characters,Managers;int32 ReadyBalls=0;
        for(TActorIterator<AActor> It(World);It;++It)
        {
            AActor* Item=*It;if(!IsValid(Item))continue;
            if(IsSoccerClass(Item,TEXT("SoccerBall"))){bool Ready=false;Add(Balls,Ball(Item,Ready));if(Ready)++ReadyBalls;}
            else if(IsSoccerClass(Item,TEXT("SoccerCharacterBase"))){if(ACharacter* Player=Cast<ACharacter>(Item))Add(Characters,Character(Player));}
            else if(IsSoccerClass(Item,TEXT("SoccerMatchManager")))Add(Managers,Actor(Item));
        }
        TotalBalls+=Balls.Num();TotalCharacters+=Characters.Num();TotalManagers+=Managers.Num();
        if(Balls.Num()==0||ReadyBalls!=Balls.Num()||Characters.Num()==0)++IncompleteWorlds;
        W->SetNumberField(TEXT("ballsWithRegisteredMesh"),ReadyBalls);W->SetArrayField(TEXT("balls"),Balls);W->SetArrayField(TEXT("characters"),Characters);W->SetArrayField(TEXT("matchManagers"),Managers);Add(Reports,W);
    }
    Root->SetArrayField(TEXT("worlds"),Reports);
    FString Payload;TSharedRef<TJsonWriter<>> Writer=TJsonWriterFactory<>::Create(&Payload);
    const bool Saved=FJsonSerializer::Serialize(Root.ToSharedRef(),Writer)&&Write(Folder,TEXT("RuntimeSnapshot.json"),Payload);
    const TCHAR* Status=(!Saved||IncompleteWorlds>0)?TEXT("PARTIAL"):TEXT("COMPLETE");
    const FString Manifest=FString::Printf(TEXT("Exporter=8.1\r\nStatus=%s\r\nWorlds=%d\r\nBalls=%d\r\nCharacters=%d\r\nMatchManagers=%d\r\nIncompleteWorlds=%d\r\nJsonWritten=%d\r\nSource=PIE game-thread manual snapshot\r\n"),Status,Worlds.Num(),TotalBalls,TotalCharacters,TotalManagers,IncompleteWorlds,Saved?1:0);
    const bool ManifestSaved=Write(Folder,TEXT("ExportManifest.txt"),Manifest);
    UE_LOG(LogSoccerExporter81,Display,TEXT("[SoccerExporter81] %s worlds=%d balls=%d chars=%d folder=%s"),ManifestSaved?Status:TEXT("MANIFEST_WRITE_FAILED"),Worlds.Num(),TotalBalls,TotalCharacters,*Folder);
}
}

void Run() { Detail81::RunImpl(); }
}
