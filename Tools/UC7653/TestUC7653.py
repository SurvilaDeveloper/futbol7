"""Extract actual C++ decisions and exercise them without an Unreal installation."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess
d=Path(__file__).resolve().parents[2]/'Source/ThirdPersonCpp'
s=(d/'ThirdPersonCppCharacter.cpp').read_text(encoding='utf-8-sig')
def part(a,b):
 i=s.index(a)
 return s[i:s.index(b,i)]
guard=part('    bool KeepLeg7653=false;','    if (KeepLeg7653)')
choice=part('            if (KeepLeg7653 && (bLegacy861','\n        }\n    }\n\n    if (bImmediate76131')
allow=part('    const bool Allow16=!KeepLeg7653','    if (EnabledUC7617(Stride75.Mode) && Pick16')
assert 'PrepareShotUC7616(KickMontage,KeepLeg7653)' in s
src=r'''
#include <cassert>
#include <cmath>
#include <cstring>
#include "SoccerShotGateUC7616.h"
#include "SoccerTimingUC765.h"
#define TEXT(x) x
struct Obj {
 int Order=2, Mode=3; bool Done=true,enabled=true;
 float speed=0, distance=1.07f;
 Obj* Get(){return this;}
 bool Equals(Obj&,float){return true;}
 int GetValueOnGameThread(){return enabled;}
 Obj& GetBallPhysicsVelocity(){return *this;}
 float Size(){return speed;}
 float GetActorLocation(){return 0;}
 float AimDummy=0,At=0,Center=0;
};
struct Run : Obj { bool Roll766=false; Obj Clip,Ball,Aim; };
struct FVector {
 static float Dist(float,float){return 0;}
 static float Dist2D(float,float d){return d;}
};
namespace FMath{bool IsFinite(float v){return std::isfinite(v);}float Abs(float v){return std::fabs(v);}}
bool EnabledUC7617(int m){return m==3;}
bool IsValid(Obj* o){return o!=nullptr;}
float GetActorLocation(){return 1.07f;}
''' + part('    bool PreferOutsideUC68786(', '    // Additional candidates') + r'''
int main(){
 for(int k=0;k<9;++k){
 Run Run764;
 Obj *ControlledBall=&Run764.Ball, *Original86=&Run764.Clip,*Commit764=Original86;
 Obj CVarRollingUC766,CVarTimingUC765,CVarApproachUC764,Stride75,PendingKickTarget;
 int OrderUC741=2;
 bool bImmediate76131=true,bRunClip76131=true;
 if(k==1) ControlledBall->speed=40.029f;
 if(k==2) Commit764=nullptr;
 if(k==3) CVarTimingUC765.enabled=false;
 if(k==4) ++OrderUC741;
 if(k==5) bRunClip76131=false;
 if(k==6) Run764.Done=false;
 if(k>=7){ Run764.Roll766=true; ControlledBall->speed=100.f; CVarRollingUC766.enabled=k==7; }
''' + guard + r'''
#endif
 assert(KeepLeg7653==((k==0 || k==7) && WITH_EDITOR));
 bool bLegacy861=PreferOutsideUC68786(-6.68f,0.f,118.139f,2.121f);
 assert(bLegacy861);
 bool bEnabled861=true,bWouldSwitch861=false;
 Obj Left,*Other86=&Left,*KickMontage=Original86;
 const char* Decision86="";
''' + choice + r'''
 assert((KickMontage==Original86)==KeepLeg7653);
 assert((std::strcmp(Decision86,"KEEP7653")==0)==KeepLeg7653);
 Obj *Alternative16=Other86,*Clip16=Original86;
 const float Radius16=11;
 const bool Leaving16=false;
 SoccerShotGateUC7616::FFoot Chosen16{118.139f,22.f,3,true},Other16{2.121f,1.f,3,true};
''' + allow + r'''
 assert(Pick16==(KeepLeg7653?EShotDecision16::Adjust:EShotDecision16::Switch));
 assert(SoccerTimingUC765::StaleStart(1,0,0));
 }
}
'''
with TemporaryDirectory() as t:
 p=Path(t)/'test.cpp'
 p.write_text(src)
 for editor in ('1','0'):
  subprocess.run(['g++','-std=c++14','-I',str(d),'-DWITH_EDITOR='+editor,'-DWITH_EDITORONLY_DATA='+editor,str(p),'-o',str(p.with_suffix(''))],check=True)
  subprocess.run([str(p.with_suffix(''))],check=True)
print('18 selection tests passed')
