#include "../../Source/ThirdPersonCpp/SoccerContactUC7617.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
struct V {
    float x,y,z;
    V operator+(V b)const{return {x+b.x,y+b.y,z+b.z};}
    V operator-(V b)const{return {x-b.x,y-b.y,z-b.z};}
    V operator*(float f)const{return {x*f,y*f,z*f};}
    float dot(V b)const{return x*b.x+y*b.y+z*b.z;}
    float Size()const{return std::sqrt(dot(*this));}
};
float distance(V p,V a,V b){
    V d=b-a;
    return (p-(a+d*std::min(1.f,std::max(0.f,(p-a).dot(d)/std::max(.0001f,d.dot(d)))))).Size();
}
int main(){
    using namespace SoccerContactUC7617;
    assert(Lateral(6.443f,63.876f,63.87f,24.77f,58.88f,76,55));
    assert(Lateral(4.102f,62.373f,62.37f,24.92f,57.18f,76,55));
    assert(Lateral(6.162f,63.236f,63.19f,4.33f,-63.09f,76,55));
    assert(!Lateral(8.1f,63,60,5,62,76,55));
    assert(!Lateral(5,77,70,38,63,76,55));
    assert(!Lateral(5,68,60,8,67,76,55));
    assert(!Lateral(5,61,-1,1,60,76,55));
    assert(!Lateral(5,61,60,-1,60,76,55));
    assert(Adjust(true,false,true,2,17.84f,57.64f));
    assert(!Adjust(false,false,true,2,17.84f,57.64f));
    assert(!Adjust(true,false,false,0,-999,20));
    assert(Repeat(true,0,0,0) && !Repeat(false,0,0,0));
    assert(!Repeat(true,5,0,0) && !Repeat(true,0,-7,0) && !Repeat(true,0,0,55));
    assert(Adjust(false,true,true,3,5,40) && !Adjust(true,true,true,3,15,8));
    V a{-24,0,0},b{-24,10,0},c{24,0,0},d{24,10,0},p{0,0,0};
    assert(Sweep(.02f,.05f,13,13,11,a,b,c,d,p,p,distance)<0);
    assert(Sweep(.02f,.07f,13,13,11,a,b,c,d,p,p,distance)==13);
    assert(Sweep(.11f,.13f,13,13,11,a,b,c,d,p,p,distance)==13);
    assert(Sweep(.02f,.05f,13,23,11,a,b,c,d,p,p,distance)==23);
    assert(Sweep(.02f,.05f,13,13,11,a,b,c,d,p,V{50,0,0},distance)==13);
    float t0,t1,g0,g1;
    while(std::scanf("%f%f%f%f",&t0,&t1,&g0,&g1)==4){
        V v[6];
        for(auto& x:v) if(std::scanf("%f%f%f",&x.x,&x.y,&x.z)!=3)return 2;
        std::printf("%.4f\n",Sweep(t0,t1,g0,g1,11,v[0],v[1],v[2],v[3],v[4],v[5],distance));
    }
}
