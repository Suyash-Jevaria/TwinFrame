// Copyright (C) 2026 Suyash Jevaria
// SPDX-License-Identifier: GPL-3.0-only
// TwinFrame. One entry point per compilation. All coordinates are pixel centered.
// Flow on each grid is a full interval displacement in pixels of that level.
cbuffer Params : register(b0) {
    uint2 sizePx;       // destination for downsample, luma for search, screen for warp
    uint2 grid;         // dimensions of input vector field, or input image on downsample
    float timeT;
    uint debugView;
    uint2 reserved;
};
SamplerState linearClamp : register(s0);
#ifdef COMPARE
Texture2D<float4> oldImage : register(t0);
Texture2D<float4> newImage : register(t1);
RWTexture2D<uint> countOut : register(u0);
[numthreads(8,8,1)]
void main(uint2 id : SV_DispatchThreadID) {
    if(debugView!=0) {
        uint2 q=((id*2+1)*sizePx)/(2*grid);
        if(any(oldImage[q].rgb!=newImage[q].rgb)) InterlockedAdd(countOut[uint2(0,0)],1);
        return;
    }
    // Check the entire desktop, including small moving objects and odd borders.
    // Only a single integer is read back. Ignore alpha on the BGRA desktop.
    [loop] for(uint y=id.y; y<sizePx.y; y+=grid.y)
    [loop] for(uint x=id.x; x<sizePx.x; x+=grid.x) {
        uint2 q=uint2(x,y);
        if(any(oldImage[q].rgb!=newImage[q].rgb)) {
            InterlockedAdd(countOut[uint2(0,0)],1);
            return;
        }
    }
}
#endif
float luma(float3 rgb) { return dot(rgb, float3(0.2126, 0.7152, 0.0722)); }

#if defined(LUMA) || defined(REDUCE)
#ifdef LUMA
Texture2D<float4> source : register(t0);
float readY(uint2 p) { return luma(source[min(p, grid - 1)].rgb); }
#else
Texture2D<float> source : register(t0);
float readY(uint2 p) { return source[min(p, grid - 1)]; }
#endif
RWTexture2D<float> dest : register(u0);
[numthreads(8,8,1)]
void main(uint2 p : SV_DispatchThreadID) {
    if (any(p >= sizePx)) return;
    uint2 q = 2*p;
    dest[p] = 0.25 * (readY(q) + readY(q+uint2(0,1)) +
                      readY(q+uint2(1,0)) + readY(q+1));
}
#endif

#if defined(COARSE) || defined(FINE) || defined(REFINE)
Texture2D<float> Y0 : register(t0);
Texture2D<float> Y1 : register(t1);
RWTexture2D<float2> field : register(u0);
#endif

#ifdef COARSE
// All possible symmetric reads land on the half-texel grid from -8 to 15.
// Cache both 47x47 tiles once per block, using hardware bilinear filtering.
groupshared float tile0[2209], tile1[2209];
groupshared float scores[64];
groupshared int2 vectors[64];

bool better(float a, int2 v, float b, int2 old) {
    return a < b || (a == b && dot(v,v) < dot(old,old));
}
[numthreads(64,1,1)]
void main(uint2 block : SV_GroupID, uint lane : SV_GroupIndex) {
    float2 inv = rcp(float2(sizePx));
    [loop] for (uint i=lane; i<2209; i+=64) {
        float2 uv = (float2(block*8) - 7.5 + 0.5*float2(i%47,i/47))*inv;
        tile0[i] = Y0.SampleLevel(linearClamp,uv,0);
        tile1[i] = Y1.SampleLevel(linearClamp,uv,0);
    }
    GroupMemoryBarrierWithGroupSync();
    float best=1e10;
    int2 bestV=0;
    [loop] for (uint c=lane; c<1089; c+=64) {
        int2 v = int2(c%33,c/33)-16;
        int delta = v.x + v.y*47;
        float sad=0;
        [unroll] for (int y=0; y<8; ++y)
        [unroll] for (int x=0; x<8; ++x) {
            int k = (16 + y*2)*47 + 16 + x*2;
            sad += abs(tile0[k-delta]-tile1[k+delta]);
        }
        float cost = sad/64.0;
        if (better(cost,v,best,bestV)) { best=cost; bestV=v; }
    }
    scores[lane]=best;
    vectors[lane]=bestV;
    GroupMemoryBarrierWithGroupSync();
    [unroll] for (uint s=32; s>0; s>>=1) {
        if (lane<s) {
            float alt=scores[lane+s];
            int2 v=vectors[lane+s];
            if (better(alt,v,scores[lane],vectors[lane])) {
                scores[lane]=alt;
                vectors[lane]=v;
            }
        }
        GroupMemoryBarrierWithGroupSync();
    }
    if (lane==0) field[block]=float2(vectors[0]);
}
#endif

#if defined(FINE) || defined(REFINE)
Texture2D<float2> prior : register(t2);
int2 offset9(uint i) { return int2(i%3,i/3)-1; }
float2 atBlock(int2 p) { return prior[clamp(p, int2(0,0), int2(grid)-1)]; }
float length1(float2 v) { return abs(v.x)+abs(v.y); }

float mad8(float2 center, float2 v) {
    float2 inv = rcp(float2(sizePx));
    float2 a=(center-v*0.5)*inv, b=(center+v*0.5)*inv;
    float total=0;
    [loop] for (int y=0; y<8; ++y) {
        [unroll] for (int x=0; x<8; ++x) {
            float2 d=float2(x,y)*inv;
            total += abs(Y0.SampleLevel(linearClamp,a+d,0) -
                         Y1.SampleLevel(linearClamp,b+d,0));
        }
    }
    return total*(1.0/64.0);
}
void consider(float2 center, float2 v, float2 pred, inout float best, inout float2 win) {
    if (all(v==win) || all(v==0)) return; // zero was scored first
    float score=mad8(center,v)+0.0015*length1(v-pred);
    if (score<best) { best=score; win=v; }
}
[numthreads(8,8,1)]
void main(uint2 block : SV_DispatchThreadID) {
    if (any(block*8>=sizePx)) return;
    float2 center=float2(block*8)+0.5;
    float2 win=0;
    float best=mad8(center,0)*0.95-0.0005;
    if (best<=0) { field[block]=0; return; }
#ifdef FINE
    int2 parent=int2(block/2);
    float2 pred=2*atBlock(parent);
    consider(center,pred,pred,best,win);
    [loop] for (int i=0; i<9; ++i) {
        float2 v=2*atBlock(parent+offset9(i));
        if (any(v!=pred)) consider(center,v,pred,best,win);
    }
    [loop] for (int roundId=0; roundId<3; ++roundId) {
        float2 anchor=win;
        float stepSize=roundId==2 ? 0.5 : 1.0;
        [loop] for (int j=0; j<9; ++j)
            if (j!=4) consider(center,anchor+stepSize*offset9(j),pred,best,win);
    }
#else
    // L1 vector median (medoid). It is a prediction, never an unconditional filter.
    float2 n[9];
    [unroll] for (int i=0; i<9; ++i) n[i]=atBlock(int2(block)+offset9(i));
    float minimum=1e10;
    float2 pred=0;
    [unroll] for (int j=0; j<9; ++j) {
        float sum=0;
        [unroll] for (int k=0; k<9; ++k) sum+=length1(n[j]-n[k]);
        if (sum<minimum) { minimum=sum; pred=n[j]; }
    }
    consider(center,pred,pred,best,win);
    [loop] for (int m=0; m<9; ++m)
        if (any(n[m]!=pred)) consider(center,n[m],pred,best,win);
#endif
    field[block]=win;
}
#endif

#ifdef WARP
Texture2D<float4> prevImage : register(t0);
Texture2D<float4> nextImage : register(t1);
Texture2D<float2> flow : register(t2);
RWTexture2D<unorm float4> outputImage : register(u0);
[numthreads(8,8,1)]
void main(uint2 p : SV_DispatchThreadID) {
    if (any(p>=sizePx)) return;
    if (timeT==1) { outputImage[p]=float4(nextImage[p].rgb,1); return; }
    float2 pos=float2(p)+0.5;
    // Each vector covers 16 screen pixels. Normalize by padded block count.
    float2 cell=pos/16.0;
    int2 base=int2(floor(cell-0.5));
    float2 inv=rcp(float2(sizePx));
    float best=1e10, diff=0;
    float2 velocity=0;
    float3 a=0, b=0;
    [unroll] for (int i=0; i<5; ++i) {
        int2 q=clamp(base+int2(i&1,(i>>1)&1),int2(0,0),int2(grid)-1);
        float2 v=2.0*(i==4 ? flow.SampleLevel(linearClamp,cell/float2(grid),0) : flow[q]);
        float3 x=prevImage.SampleLevel(linearClamp,(pos-timeT*v)*inv,0).rgb;
        float3 y=nextImage.SampleLevel(linearClamp,(pos+(1-timeT)*v)*inv,0).rgb;
        float d=abs(luma(x)-luma(y));
        float cost=d+(i==4 ? 0 : 0.02);
        if (cost<best) { best=cost; diff=d; velocity=v; a=x; b=y; }
    }
    float conf=saturate((diff-0.06)/0.12);
    float3 rgb=lerp(lerp(a,b,timeT),timeT<0.5 ? a : b,conf);
    if (timeT>1) {
        // Sample the latest image and reject unreliable predictions.
        float2 past=pos-timeT*velocity;
        bool valid=all(past>=0.5) && all(past<=float2(sizePx)-0.5);
        float3 here=nextImage[p].rgb;
        float3 delta=abs(a-b);
        float err=max(delta.r,max(delta.g,delta.b));
        float trust=valid ? 1-smoothstep(0.05,0.20,err) : 0;
        float2 local=flow[p/16];
        if (all(local==0) && all(abs(here-prevImage[p].rgb)<0.008)) trust=0;
        rgb=lerp(here,b,trust);
    }
    if (debugView) {
        float3 tint=0.5+0.5*cos(atan2(velocity.y,velocity.x+1e-6)+float3(0,2.0944,4.1888));
        rgb=lerp(rgb,tint,0.7*saturate(length(velocity)/12.0));
    }
    outputImage[p]=float4(rgb,1);
}
#endif
