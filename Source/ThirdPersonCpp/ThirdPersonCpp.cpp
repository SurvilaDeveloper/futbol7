// Copyright Epic Games, Inc. All Rights Reserved.

#include "ThirdPersonCpp.h"
#include "Modules/ModuleManager.h"

#include "AnimNotify_SoccerTurnContact34.h"

class FThirdPersonCppGameModuleUC1 : public FDefaultGameModuleImpl
{
public:
    virtual void StartupModule() override
    {
        FDefaultGameModuleImpl::StartupModule();
        UAnimNotify_SoccerTurnContact34::StartupUC1();
    }
    virtual void ShutdownModule() override
    {
        UAnimNotify_SoccerTurnContact34::ShutdownUC1();
        FDefaultGameModuleImpl::ShutdownModule();
    }
};

IMPLEMENT_PRIMARY_GAME_MODULE(FThirdPersonCppGameModuleUC1, ThirdPersonCpp, "ThirdPersonCpp");
 