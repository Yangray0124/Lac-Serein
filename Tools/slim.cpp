// Makes the simplified levels for Tools/figures.py and Tools/props.py with the meshoptimizer that comes with the engine.
#include <Utility/meshoptimizer/meshoptimizer.h>
// Positions and four further values per vertex: normal and texture tile. Returns the number of indices written.
extern "C" __declspec(dllexport) size_t slim(unsigned *out,const unsigned *indices,size_t count,const float *points,const float *extra,size_t vertices,size_t goal,float error,int rough) {
    const float weights[4]={.35f,.35f,.35f,.6f};
    size_t n=meshopt_simplifyWithAttributes(out,indices,count,points,vertices,12,extra,16,weights,4,nullptr,goal,error,rough?meshopt_SimplifyPermissive|meshopt_SimplifyPrune:0,nullptr);
    return n;
}
extern "C" __declspec(dllexport) size_t order(unsigned *indices,size_t count,size_t vertices) {
    meshopt_optimizeVertexCache(indices,indices,count,vertices);
    return count;
}
