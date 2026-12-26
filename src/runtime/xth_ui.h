#pragma once
#include <algorithm>
#include "imgui_internal.h"

namespace xth_ui {
inline void diamond(ImDrawList *dl, ImVec2 c, float d, ImU32 col) {
    ImVec2 q[4] = {ImVec2(c.x, c.y - d), ImVec2(c.x + d, c.y), ImVec2(c.x, c.y + d), ImVec2(c.x - d, c.y)};
    dl->AddConvexPolyFilled(q, 4, col);
}
inline void hunter_frame(ImDrawList *dl, const ImRect &r, float line, ImU32 fill, bool studs, bool selected = true) {
    const float cut = std::min(line * 4.f, std::min(r.GetWidth(), r.GetHeight()) * .22f);
    const float x = r.Min.x, y = r.Min.y, right = r.Max.x, bottom = r.Max.y;
    ImVec2 points[] = {{x+cut,y},{right-cut,y},{right,y+cut},{right,bottom-cut},
                       {right-cut,bottom},{x+cut,bottom},{x,bottom-cut},{x,y+cut}};
    if (fill) dl->AddConvexPolyFilled(points, 8, fill);
    dl->AddPolyline(points, 8, IM_COL32(21,16,11,255), ImDrawFlags_Closed, line * 3.f);
    dl->AddPolyline(points, 8, selected ? IM_COL32(255,227,133,255) : IM_COL32(255,253,240,255),
                    ImDrawFlags_Closed, selected ? line : std::max(1.f,line*.45f));
    if (!studs) return;
    const ImU32 ivory = IM_COL32(255,250,221,255);
    const ImU32 gold = IM_COL32(237,199,107,255);
    for (float at = x + cut; at + line * 3 < right - cut; at += line * 7) {
        dl->AddLine({at,y},{at+line*3,y}, ivory, line * 1.7f);
        dl->AddLine({at,bottom},{at+line*3,bottom}, ivory, line * 1.7f);
    }
    if (r.GetHeight() < ImGui::GetFontSize() * 4.f) return;
    // Repeat a square fret along the inside of each vertical border.
    for (float edge : {x, right}) {
        const float d = edge == x ? line : -line;
        const float inner = edge + 8*d;
        dl->AddRectFilled({std::min(edge+d,inner),y+cut},
                          {std::max(edge+d,inner),bottom-cut}, gold);
        dl->AddLine({inner,y+cut},{inner,bottom-cut}, ivory, line*.65f);
        for (float at = y + cut + line; at + 8*line < bottom-cut; at += 9*line) {
            ImVec2 fret[] = {{edge+2*d,at},{edge+7*d,at},{edge+7*d,at+7*line},
                            {edge+2*d,at+7*line},{edge+2*d,at+2*line},{edge+5*d,at+2*line},
                            {edge+5*d,at+5*line},{edge+4*d,at+5*line}};
            dl->AddPolyline(fret, 8, IM_COL32(52,36,20,255), ImDrawFlags_None, line*.85f);
        }
    }
    for (float at=x+cut; at+line*2<right-cut; at+=line*4) {
        diamond(dl,{at,y+line*2.5f},line*.9f,gold);
        diamond(dl,{at,bottom-line*2.5f},line*.9f,gold);
    }
}

inline void border(ImGuiWindow *w) {
    float line = std::max(1.f, ImGui::GetFontSize() * .038f);
    ImRect r(w->Pos, ImVec2(w->Pos.x+w->Size.x,w->Pos.y+w->Size.y));
    r.Expand(-line*1.5f);
    if (r.GetWidth()<12*line || r.GetHeight()<12*line) return;
    w->DrawList->PushClipRectFullScreen();
    hunter_frame(w->DrawList,r,line,0,true);
    w->DrawList->PopClipRect();
}
}
