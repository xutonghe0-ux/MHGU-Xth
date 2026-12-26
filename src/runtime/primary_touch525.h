#pragma once
#include <cstdint>
#include <cmath>
// Caller holds its own mutex. IDs include the device to distinguish equal finger IDs.
struct PrimaryTouch525 {
    enum { DOWN, MOVE, UP, CANCEL };
    bool down=false,pending=false;
    int64_t device=0,finger=0;
    float u=0,v=0;
    void reset(){down=pending=false;}
    bool event(int kind,int64_t dev,int64_t id,float x,float y){
        if(kind==DOWN){
            if(down || !std::isfinite(x) || !std::isfinite(y))return false;
            device=dev;finger=id;down=true;pending=true;
        }else if(!down || dev!=device || id!=finger)return false;
        if(std::isfinite(x) && std::isfinite(y)){u=x;v=y;}
        if(kind==UP)down=false;
        if(kind==CANCEL)reset();
        return true;
    }
    bool sample(float *x,float *y){
        if(!down && !pending)return false;
        *x=u;*y=v;pending=false;return true;
    }
};
