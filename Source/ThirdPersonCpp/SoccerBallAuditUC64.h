#pragma once
#include "CoreMinimal.h"
#include <cmath>

// Pure diagnostic timeline: never consumed by gameplay selection/physics.
namespace SoccerBallAuditUC64
{
    struct FWindow
    {
        bool bActive=false;
        uint32 Id=0;
        float Start=0.f;
        int32 NextSample=0, Samples=0, Body=0, Engine=0, Ground=0, GroundOmitted=0, OtherOmitted=0;
        void Begin(uint32 NewId,float Now)
        {
            *this=FWindow();
            bActive=true; Id=NewId; Start=Now;
        }
        // One actual observation per tick. If several checkpoints fall between
        // ticks report the latest due checkpoint, never synthesize samples.
        float TakeSample(float Elapsed)
        {
            const float Targets[]={.05f,.10f,.20f,.40f,.80f,1.20f,2.f,3.f};
            if (!bActive || !std::isfinite(Elapsed) || Elapsed<0.f) return -1.f;
            float Due=-1.f;
            while (NextSample<8 && Elapsed+.0001f>=Targets[NextSample])
                Due=Targets[NextSample++];
            if (Due>=0.f) ++Samples;
            return Due;
        }
        void Contact(bool bBody,bool bGround,bool bReported)
        {
            if (!bActive) return;
            if (bBody) ++Body;
            else ++Engine;
            if (bGround) { ++Ground; if (!bReported) ++GroundOmitted; }
            else if (!bReported) ++OtherOmitted;
        }
    };

    struct FHitBudget
    {
        uint64 Frame=static_cast<uint64>(-1);
        int32 OtherEmitted=0, OtherOmitted=0, GroundOmitted=0;
        uint32 GroundLaunch=0;
        float LastGround=-1000.f;
        bool bGroundSeen=false;
        void Advance(uint64 NewFrame)
        {
            if (Frame==NewFrame) return;
            Frame=NewFrame; OtherEmitted=OtherOmitted=GroundOmitted=0;
        }
        bool Allow(bool bGround,uint32 LaunchId,float Now)
        {
            if (bGround)
            {
                // Record first ground contact per new launch; thereafter at
                // most five per second. All callbacks count in the summary.
                if (bGroundSeen && GroundLaunch==LaunchId && Now>=LastGround && Now-LastGround<.20f)
                { ++GroundOmitted; return false; }
                GroundLaunch=LaunchId; LastGround=Now; bGroundSeen=true; return true;
            }
            if (OtherEmitted>=12) { ++OtherOmitted; return false; }
            ++OtherEmitted; return true;
        }
    };
}
