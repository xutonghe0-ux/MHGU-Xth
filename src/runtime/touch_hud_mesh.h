// fix172: independently implemented CPU geometry reuse for the existing touch HUD.
#pragma once
#include "imgui_internal.h"
#include <cstring>

struct TouchHudMeshMark {
    int vertices, indices, command;
    unsigned int base;
    ImDrawCmdHeader header;
    explicit TouchHudMeshMark(const ImDrawList &dl)
        : vertices(dl.VtxBuffer.Size), indices(dl.IdxBuffer.Size), command(dl.CmdBuffer.Size - 1),
          base(dl._VtxCurrentIdx), header(dl._CmdHeader) {}
};

// One texture/clip segment only. Anything more complex stays on the ordinary path.
// Indices are stored relative to this fragment, never to last frame's draw list.
struct TouchHudMesh {
    ImVector<ImDrawVert> vertices;
    ImVector<ImDrawIdx> indices;
    ImDrawCmdHeader header = {};
    bool valid = false;

    void clear() { vertices.clear(); indices.clear(); valid = false; }
    bool capture(const ImDrawList &dl, const TouchHudMeshMark &mark) {
        valid = false;
        const int nv = dl.VtxBuffer.Size - mark.vertices, ni = dl.IdxBuffer.Size - mark.indices;
        if (nv <= 0 || nv > 16384 || ni <= 0 || ni > 98304 || mark.command < 0) return false;
        if (dl._CmdHeader.TexRef != mark.header.TexRef ||
            memcmp(&dl._CmdHeader.ClipRect, &mark.header.ClipRect, sizeof(ImVec4)) ||
            dl._CmdHeader.VtxOffset != mark.header.VtxOffset) return false;
        for (int i = mark.command; i < dl.CmdBuffer.Size; ++i) {
            const ImDrawCmd &cmd = dl.CmdBuffer[i];
            if (cmd.UserCallback) return false;
            if (!cmd.ElemCount || cmd.IdxOffset + cmd.ElemCount <= (unsigned)mark.indices) continue;
            if (cmd.TexRef != mark.header.TexRef || cmd.VtxOffset != mark.header.VtxOffset ||
                memcmp(&cmd.ClipRect, &mark.header.ClipRect, sizeof(ImVec4))) return false;
        }
        for (int i = mark.indices; i < dl.IdxBuffer.Size; ++i) {
            unsigned index = dl.IdxBuffer[i];
            if (index < mark.base || index - mark.base >= (unsigned)nv) return false;
        }
        vertices.resize(nv);
        indices.resize(ni);
        memcpy(vertices.Data, dl.VtxBuffer.Data + mark.vertices, nv * sizeof(ImDrawVert));
        for (int i = 0; i < ni; ++i) indices[i] = (ImDrawIdx)(dl.IdxBuffer[mark.indices + i] - mark.base);
        header = mark.header;
        valid = true;
        return true;
    }
    bool append(ImDrawList &dl) const {
        if (!valid || dl._CmdHeader.TexRef != header.TexRef ||
            memcmp(&dl._CmdHeader.ClipRect, &header.ClipRect, sizeof(ImVec4))) return false;
        if (sizeof(ImDrawIdx) == 2 && dl._VtxCurrentIdx + vertices.Size >= 65536 &&
            !(dl.Flags & ImDrawListFlags_AllowVtxOffset)) return false;
        // PrimReserve handles 16-bit index rollover by opening a new VtxOffset segment.
        dl.PrimReserve(indices.Size, vertices.Size);
        const unsigned base = dl._VtxCurrentIdx;
        memcpy(dl._VtxWritePtr, vertices.Data, vertices.Size * sizeof(ImDrawVert));
        for (int i = 0; i < indices.Size; ++i) dl._IdxWritePtr[i] = (ImDrawIdx)(base + indices[i]);
        dl._VtxWritePtr += vertices.Size;
        dl._IdxWritePtr += indices.Size;
        dl._VtxCurrentIdx += vertices.Size;
        return true;
    }
};

// Cached text still uses its baked glyphs. Keep those bakes live without retaining
// pointers: ImGui can move its baked-font pool between frames.
struct TouchHudFontUses {
    ImVector<ImGuiID> ids;
    void clear() { ids.clear(); }
    bool capture(ImFont *font) {
        ids.resize(0);
        ImFontAtlasBuilder *builder = font->OwnerAtlas->Builder;
        if (!builder) return false;
        for (int i = 0; i < builder->BakedPool.Size; ++i) {
            const ImFontBaked &baked = builder->BakedPool[i];
            if (baked.OwnerFont != font || baked.WantDestroy || baked.LastUsedFrame != builder->FrameCount) continue;
            if (ids.Size == 64) { ids.resize(0); return false; }
            ids.push_back(baked.BakedId);
        }
        return true;
    }
    bool touch(ImFont *font) const {
        ImFontAtlasBuilder *builder = font->OwnerAtlas->Builder;
        if (!builder) return false;
        for (ImGuiID id : ids) {
            auto *baked = (ImFontBaked *)builder->BakedMap.GetVoidPtr(id);
            if (!baked || baked->WantDestroy || baked->OwnerFont != font) return false;
            baked->LastUsedFrame = builder->FrameCount;
        }
        return true;
    }
};
