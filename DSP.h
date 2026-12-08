// Copyright (c) 2026 Kefren Productions
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <cmath>
#include <vector>
#include <algorithm>
struct Biquad { double b0=1,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0; double tick(double x){double y=b0*x+z1;z1=b1*x-a1*y+z2;z2=b2*x-a2*y;return y;} };
struct Engine {
 double sr=48000, sumM=0,sumS=0,display=0; size_t pos=0,nM=0,nS=0; std::vector<double> ring; Biquad shelf[2],hp[2];
 void prepare(double rate){sr=rate;nM=std::max<size_t>(1,std::llround(sr*.4));nS=std::max<size_t>(1,std::llround(sr*3));ring.assign(nS,0);pos=0;sumM=sumS=display=0;for(int c=0;c<2;++c){double k=std::tan(3.141592653589793*1681.974450955533/sr),p=k*k,t=k/.7071752369554196,d=1+p+t,vh=1.584864701130856,vb=1.258720930232562;shelf[c]={(vh+vb*t+p)/d,2*(p-vh)/d,(vh-vb*t+p)/d,2*(p-1)/d,(1-t+p)/d};k=std::tan(3.141592653589793*38.13547087602444/sr);p=k*k;t=k/.500327037324;d=1+p+t;hp[c]={1,-2,1,2*(p-1)/d,(1-t+p)/d};}}
 double tick(double l,double r,int mode){double x[2]{l,r},e=0;for(int c=0;c<2;++c){double y=hp[c].tick(shelf[c].tick(x[c]));e+=y*y;}sumM+=e-ring[(pos+nS-nM)%nS];sumS+=e-ring[pos];ring[pos]=e;pos=(pos+1)%nS;return -.691+10*std::log10(std::max(1e-12,mode==2?sumM/nM:sumS/nS));}
};

struct CurveEnvelope {double env=0,hold=0; void reset(){env=hold=0;} double tick(double l,double r,int mode,double lo,double a,double h,double rel,double sr){double raw=mode==0?std::max(std::abs(l),std::abs(r)):std::sqrt((l*l+r*r)*.5);double target=std::clamp((20*std::log10(std::max(1e-15,raw))-lo)/(-lo),0.,1.);if(target>=env){hold=h*sr*.001;env+=(target-env)*(-std::expm1(-1000/(sr*a)));}else if(hold>0)hold-=1;else env+=(target-env)*(-std::expm1(-1000/(sr*rel)));return env;}};

struct InputMeter {int count=0,n=480;double peak=0,energy=0,db=-120;void prepare(double sr){n=std::max(1,int(std::round(sr*.01)));count=0;peak=energy=0;db=-120;}double tick(double l,double r,int mode,double loudness){peak=std::max(peak,std::max(std::abs(l),std::abs(r)));energy+=(l*l+r*r)*.5;if(++count>=n){db=mode==0?20*std::log10(std::max(1e-15,peak)):10*std::log10(std::max(1e-30,energy/n));count=0;peak=energy=0;}return mode>=2?loudness:db;}};

