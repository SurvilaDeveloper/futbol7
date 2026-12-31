#include "../../Source/ThirdPersonCpp/SoccerAwayUC766103.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace SoccerAwayUC766103;

// Approximate replay: pre-tick runner velocity and actor basis, launch-time
// ball and aim from UC766102. No recorded future after launch is assumed.
struct Row { int id,p,hit; float dt,x,y,u,v,rx,ry,a,b,z,vz; };
static const Row rows[]={
    {97,2,0,0.016794f,56.307f,-3.37f,181.367f,94.793f,937.12f,208.344f,339.852f,-1608.609f,11.0f,0.0f},
    {101,2,0,0.015055f,50.468f,-0.173f,323.495f,0.33f,878.455f,6.397f,52.502f,1585.586f,11.0f,-0.0f},
    {102,2,0,0.012429f,53.336f,0.004f,56.599f,0.069f,753.957f,-0.09f,-65.854f,1585.617f,11.0f,0.0f},
    {119,3,1,0.066010f,4.769f,-1.396f,417.016f,-12.786f,959.949f,-9.72f,386.313f,-1284.76f,17.6f,-69.5f},
    {178,3,1,0.019811f,51.292f,-31.482f,134.957f,114.844f,649.942f,211.256f,-236.804f,-2258.253f,11.0f,0.0f},
    {329,3,1,0.015884f,61.762f,-27.219f,76.351f,-7.321f,832.467f,478.115f,674.51f,-949.657f,11.0f,0.0f},
    {464,3,1,0.018993f,46.088f,7.227f,264.422f,15.177f,847.957f,-189.491f,2587.085f,-10110.894f,11.0f,0.0f},
    {525,2,0,0.015889f,42.287f,-8.201f,255.42f,-125.714f,955.565f,-92.169f,204.99f,2372.506f,11.0f,-0.0f},
    {527,2,1,0.019032f,50.375f,22.48f,35.351f,-26.49f,604.735f,-260.33f,562.638f,2397.567f,11.0f,0.0f},
    {533,2,0,0.013423f,38.131f,-2.794f,510.235f,-19.762f,855.543f,29.83f,136.533f,-1464.481f,31.6f,-227.7f},
    {535,3,1,0.013491f,45.896f,0.017f,86.662f,0.357f,959.999f,-0.328f,-59.783f,-1457.215f,11.0f,0.0f},
    {541,2,0,0.012158f,55.161f,-0.097f,208.698f,-186.063f,936.917f,-209.245f,282.082f,1295.189f,11.0f,0.0f},
    {542,2,1,0.015973f,53.342f,20.276f,30.389f,-32.443f,604.566f,-269.594f,322.8f,1367.779f,11.0f,0.0f},
    {548,1,0,0.019889f,69.098f,7.727f,100.413f,128.827f,207.101f,34.78f,1489.561f,-809.945f,11.0f,0.0f},
    {564,2,1,0.014441f,49.486f,3.603f,265.688f,-4.982f,950.26f,-136.405f,595.507f,-1969.209f,11.0f,-0.0f},
    {586,5,1,0.017500f,35.25f,11.989f,18.137f,9.673f,-202.842f,-54.369f,3234.275f,-422.581f,11.0f,0.0f},
    {592,3,1,0.016244f,17.039f,-45.719f,419.635f,-37.108f,354.154f,433.852f,-347.099f,-2887.352f,11.0f,-5.4f},
    {706,2,1,0.018370f,32.41f,17.99f,195.979f,-18.801f,222.612f,-69.656f,-134.508f,2604.516f,11.0f,0.0f},
    {746,3,1,0.020112f,44.585f,3.154f,280.732f,72.986f,959.954f,-9.029f,1083.756f,-5312.229f,11.0f,0.0f},
    {753,3,1,0.016607f,49.743f,0.331f,5.838f,6.393f,434.728f,-2.729f,-295.218f,-5002.655f,11.0f,0.0f},
    {872,4,0,0.016369f,65.702f,0.823f,162.29f,-52.166f,956.379f,-83.267f,2077.777f,1781.047f,11.0f,0.0f},
    {898,4,1,0.019656f,71.899f,-5.569f,53.487f,-15.153f,400.768f,135.256f,3458.74f,-177.886f,11.0f,0.0f}
};
int main()
{
    int rejects=0,plans=0,changedHits=0;
    for(const auto& r:rows)
    {
        const float speed=Length(r.u,r.v);
        FInput in{r.p,r.dt,speed,(r.u*r.x+r.v*r.y)/speed/Length(r.x,r.y),
            r.rx,r.ry,960,120,53,11,76,55,12,r.a,r.b,{1,1},3};
        auto read=[&](float t,FPoint& q){
            q={r.x+r.u*t*(1-t),r.y+r.v*t*(1-t),std::fmax(8.85f,r.z-2.15f+r.vz*t-490*t*t)};
            return true;
        };
        FChoice old;
        const auto c=Search(in,read,old);
        if(!r.hit){++rejects;plans+=c.Index>=0;}
        else changedHits+=c.Index>=0;
        assert((c.Index>=0)==(r.id==97 || r.id==872));
        in.Radial=-1;assert(Search(in,read,old).Index<0);
        in.Radial=1;in.Frame=.05f;assert(Search(in,read,old).Index<0);
        in.Frame=.016f;in.Speed=0;assert(Search(in,read,old).Index<0);
        in.Speed=200;assert(Search(in,[](float,FPoint&){return false;},old).Index<0);
    }
    assert(rejects==8 && plans==2 && !changedHits);
    printf("Approximate replay: %d/%d rejects, %d/%d launches changed\n",plans,rejects,
        changedHits,int(sizeof(rows)/sizeof(rows[0]))-rejects);
    int cases=0,steps=0,switches=0;
    for(int p=0;p<6;++p)for(float dt:{.010f,.016f,.025f,.033f})
    for(int x=35;x<80;x+=3)for(int y=-25;y<=25;y+=5)
    for(int yaw=-100;yaw<=100;yaw+=10)
    {
        const float ang=yaw*.01745329252f;
        FInput in{p,dt,260,1,840,0,800,120,53,11,76,55,12,
            2500*std::cos(ang),2500*std::sin(ang),{1,1},3};
        auto read=[&](float t,FPoint& q){q={x+t*260,float(y),11};return true;};
        FChoice old;
        auto c=Search(in,read,old);
        ++cases;
        if(old.Aligned)assert(c.Index<0);
        if(c.Index<0)continue;
        assert(c.Index/2==p/2 && c.Aligned && c.Gap<=10 && c.Time<=.20f);
        assert(std::fabs(c.Side)<=(p/2==1?65.f:55.f));
        if(c.Index!=p)++switches;
        if(c.Steps){
            ++steps;
            assert(c.Steps<=3 && dt*c.Steps<=.07501f);
            const float travel=Length(c.X,c.Y);
            assert(travel<=30.001f && travel/c.Steps<=16.001f && travel/(dt*c.Steps)<=800.01f);
            in.Budget=0;
            assert(Search(in,read,old).Steps==0);
        }
    }
    assert(steps && switches);
    printf("%d synthetic geometries, %d stride plans, %d paired choices OK\n",cases,steps,switches);
}
