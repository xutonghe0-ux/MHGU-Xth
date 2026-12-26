#include "xth_ui.h"
#include <cassert>
#include <cmath>
#include <cstdio>
int main(){
    ImGui::CreateContext();
    auto& io=ImGui::GetIO();
    io.IniFilename=nullptr;
    unsigned char *pixels;int w,h;
    io.Fonts->GetTexDataAsRGBA32(&pixels,&w,&h);
    int count=0;
    for(ImVec2 size:{ImVec2(1280,720),ImVec2(3168,1440),ImVec2(2048,1536),ImVec2(1920,1080)}){
        io.DisplaySize=size;
        for(float f:{.18f,.46f,.92f}){
            ImGui::NewFrame();
            ImGui::SetNextWindowPos({12,12});
            ImGui::SetNextWindowSize({size.x*f,size.y*f});
            ImGui::Begin("Xth",nullptr,ImGuiWindowFlags_NoTitleBar);
            auto *win=ImGui::GetCurrentWindow();
            auto *dl=win->DrawList;
            int n=dl->VtxBuffer.Size,depth=dl->_ClipRectStack.Size;
            auto cursor=ImGui::GetCursorScreenPos();
            xth_ui::border(win);
            xth_ui::hunter_frame(dl,ImRect(36,36,180,84),1.5f,IM_COL32(174,126,39,255),false);
            assert(dl->VtxBuffer.Size>n && dl->_ClipRectStack.Size==depth);
            assert(cursor.x==ImGui::GetCursorScreenPos().x && cursor.y==ImGui::GetCursorScreenPos().y);
            for(int i=n;i<dl->VtxBuffer.Size;i++){
                auto pos=dl->VtxBuffer[i].pos;
                assert(std::isfinite(pos.x)&&std::isfinite(pos.y));
                assert(pos.x>=0 && pos.y>=0 && pos.x<size.x && pos.y<size.y);
            }
            ImGui::End(); ImGui::Render(); ++count;
        }
    }
    ImGui::DestroyContext();
    printf("PASS %d ImGui frame sizes, vertex bounds, clipping and cursor\n",count);
}
