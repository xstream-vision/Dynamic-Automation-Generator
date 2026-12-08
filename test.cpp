// Copyright (c) 2026 Kefren Productions
// SPDX-License-Identifier: AGPL-3.0-only
#include "DSP.h"
#include <cassert>
#include <iostream>
int main(){for(double sr:{44100.,48000.,96000.,192000.}){Engine e;e.prepare(sr);double v=0;for(int i=0;i<sr*4;i++)v=e.tick(.1*std::sin(2*3.141592653589793*1000*i/sr),.1*std::sin(2*3.141592653589793*1000*i/sr),3);std::cout<<sr<<" "<<v<<"\n";assert(std::abs(v+20)<.2);CurveEnvelope c;c.env=1;for(int i=0;i<std::llround(sr*.15);++i)c.tick(0,0,0,-60,10,0,150,sr);assert(std::abs(c.env-std::exp(-1.))<.001);c.env=1;c.hold=std::llround(sr*.05);for(int i=0;i<std::llround(sr*.05);++i)c.tick(0,0,0,-60,10,50,150,sr);assert(c.env==1);}}
