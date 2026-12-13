#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#if WITH_EDITOR
#include "HAL/ConsoleManager.h"
#include "Misc/OutputDeviceRedirector.h"
#include "CoreGlobals.h"
#endif
namespace SoccerTraceBridge83
{
    inline bool Active()
    {
#if WITH_EDITOR
        const IConsoleVariable* Gate=IConsoleManager::Get().FindConsoleVariable(TEXT("Soccer.Trace82.Enabled"));
        return IsInGameThread() && Gate && Gate->GetInt()!=0;
#else
        return false;
#endif
    }
    inline void Emit(const AActor* Owner,uint32 Id,int32 Instance,const TCHAR* Stage,const FString& Detail)
    {
#if WITH_EDITOR
        if(!Active()||!IsValid(Owner)||!GLog)return;
        IConsoleObject* Obj=IConsoleManager::Get().FindConsoleObject(TEXT("Soccer.TraceEvent83"));
        IConsoleCommand* Cmd=Obj?Obj->AsCommand():nullptr;
        if(!Cmd)return;
        TArray<FString> Args;
        Args.Add(Owner->GetPathName()); Args.Add(FString::Printf(TEXT("%u"),Id));
        Args.Add(FString::FromInt(Instance)); Args.Add(Stage); Args.Add(Detail);
        Cmd->Execute(Args,Owner->GetWorld(),*GLog);
#endif
    }
}
// Arguments (including formatting) are not evaluated outside an active editor trace.
#if WITH_EDITOR
#define SOCCER_TRACE_EVENT83(Owner,Id,Instance,Stage,Detail) do { if(SoccerTraceBridge83::Active()) SoccerTraceBridge83::Emit(Owner,Id,Instance,Stage,Detail); } while(false)
#else
#define SOCCER_TRACE_EVENT83(Owner,Id,Instance,Stage,Detail) do {} while(false)
#endif
