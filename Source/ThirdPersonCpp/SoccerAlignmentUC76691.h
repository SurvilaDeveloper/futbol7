#pragma once
#include "SoccerContactUC7617.h"
#include "SoccerInverseUC763.h"

namespace SoccerAlignmentUC76691
{
    // Only the narrow strip just behind the plane perpendicular to the shot.
    // The ball must still be in front of the body. Keep the normal lateral
    // pass radius and width, without combining two reach extensions.
    inline bool NearPlane(int Profile,float Cursor,float Age,float Gap,float Distance,
        float BodyFront,float AimFront,float Side,float Radius,float Width,float Rear)
    {
        if ((Profile!=2 && Profile!=3) || !(Age>0.f && Age<=.120f &&
            Gap>=-11.f && Gap<=2.f && AimFront<0.f && AimFront>=-3.f &&
            AimFront>=-Rear && Radius>0.f && Width>0.f && BodyFront<=Distance+.01f &&
            std::isfinite(Radius) && std::isfinite(Rear))) return false;
        const auto& P=SoccerInverseUC763::Profiles[Profile];
        return Cursor>=P.BeginMs && Cursor<=P.EndMs &&
            SoccerContactUC7617::Lateral(Gap,Distance,BodyFront,0.f,Side,Radius,Width);
    }
}
