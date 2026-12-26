struct AmmoGeom { Rect row,hit; float half_line; float line_left,line_right,line_y; };
static AmmoGeom ammo_geom(const State &s,const Zones &z) {
    if(hud_has_bar(config_live_touch_hud()) && weapon_ranged(weapon_hunter())==WEAPON_BOWGUN){
        float cx=s.w*(3055.f/3200)+s.h*s.layout.ammo_dx;
        float cy=s.h*(465.f/1440+s.layout.ammo_dy),k=s.layout.ammoScale615;
        Rect row={cx-s.h*.18f*k,cy-s.h*.105f*k,cx+s.h*.18f*k,cy+s.h*.105f*k,true};
        return {row,row,s.h*.035f*k,row.x0,row.x1,cy};
    }
    // Selected-ammo row is above the native item selector. Follow its published canvas position.
    Rect row={s.w*.51f-s.h*.18f,s.h*.741f,s.w*.51f+s.h*.18f,s.h*.781f,true};
    Pic pic=picture(s.w,s.h);float x0=1e30f,x1=-1e30f,y0=1e30f,y1=-1e30f;
    bool found=false;
    if(!stale(z,TZ_ITEM))for(int i=0;i<z.n[TZ_ITEM];i++) {
        if(z.gy[TZ_ITEM][i]<550 || z.gy[TZ_ITEM][i]>=600)continue;
        float x=pic.x0+z.cx[TZ_ITEM][i]*pic.w/1280.f;
        float y=pic.y0+z.cy[TZ_ITEM][i]*pic.h/720.f;
        if(!std::isfinite(x)||!std::isfinite(y)||x<0||x>s.w||y<0||y>s.h)continue;
        x0=std::min(x0,x);x1=std::max(x1,x);y0=std::min(y0,y);y1=std::max(y1,y);found=true;
    }
    if(found) {
        float cx=(x0+x1)*.5f,cy=(y0+y1)*.5f;
        float hw=std::max((x1-x0)*.5f+s.h*.025f,s.h*.18f);
        row={cx-hw,cy-s.h*.021f,cx+hw,cy+s.h*.021f,true};
    }
    return {row,row,(row.y1-row.y0)*.5f,row.x0,row.x1,(row.y0+row.y1)*.5f};
}

#include "ammo_name617.h"
static void draw_ammo617(ImDrawList *dl,ImFont *font,const State &s,float w,float h,float a){
    AmmoSlot617 slots[3]{};hudbar_ammo617(slots);
    AmmoGeom geom=ammo_geom(s,zones());
    float x0=geom.row.x0,x1=geom.row.x1,top=geom.row.y0;
    float cell=(geom.row.y1-top)/3.f;
    for(int i=0;i<3;i++){
        ImVec2 lo(x0,top+i*cell),hi(x1,top+(i+1)*cell);
        dl->AddRectFilled(lo,hi,fade(IM_COL32(24,20,15,175),a),cell*.08f);
        dl->AddRect(lo,hi,fade(IM_COL32(221,190,68,255),a*(i==1?1.f:.45f)),cell*.08f,0,std::max(1.f,h*.0015f));
        std::string label=slots[i].id?ammo_name617(hud_name_lookup(slots[i].id),slots[i].count):"—";
        float size=cell*(i==1?.45f:.38f);
        float width=font->CalcTextSizeA(size,FLT_MAX,0,label.c_str()).x;
        if(width>x1-x0-cell*.2f)size*=(x1-x0-cell*.2f)/width;
        ImVec2 extent=font->CalcTextSizeA(size,FLT_MAX,0,label.c_str());
        ImVec2 at((x0+x1-extent.x)*.5f,top+(i+.5f)*cell-extent.y*.5f);
        dl->AddText(font,size,{at.x+1,at.y+1},fade(IM_COL32(0,0,0,255),a),label.c_str());
        dl->AddText(font,size,at,fade(i==1?IM_COL32(255,230,135,255):IM_COL32(240,230,205,255),a),label.c_str());
    }
}
