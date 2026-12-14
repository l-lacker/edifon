#include "ui/image.h"

#include <cstring>
#include <vector>

#include "imgui_internal.h"

namespace edifon::ui {

namespace {

// Textures given up by their Image: they stay registered until the renderer has freed them, then they are deleted.
std::vector<ImTextureData*>& retired() {
    static std::vector<ImTextureData*> list;
    return list;
}

void sweep() {
    std::vector<ImTextureData*>& list = retired();
    for (std::size_t i = 0; i < list.size();) {
        ImTextureData* t = list[i];
        if (t->Status == ImTextureStatus_Destroyed) {
            ImGui::UnregisterUserTexture(t);
            IM_DELETE(t);
            list.erase(list.begin() + (long)i);
        } else {
            i++;
        }
    }
}

void retire(ImTextureData* t) {
    if (t == nullptr) return;
    // a texture the renderer never made can go at once; one it has is freed by it on the next frame
    if (t->TexID == ImTextureID_Invalid && t->BackendUserData == nullptr) {
        t->WantDestroyNextFrame = true;
        t->Status = ImTextureStatus_Destroyed;
    } else {
        t->WantDestroyNextFrame = true;
    }
    retired().push_back(t);
    sweep();
}

}  // namespace

Image::~Image() {
    // after the interface has gone (the program ends) there is nobody to free textures: leave them
    if (ImGui::GetCurrentContext() != nullptr) retire(tex_);
    tex_ = nullptr;
}

void Image::clear() {
    retire(tex_);
    tex_ = nullptr;
    width_ = height_ = 0;
}

void Image::set(int width, int height, const std::uint8_t* rgba) {
    sweep();
    if (width <= 0 || height <= 0 || rgba == nullptr) {
        clear();
        return;
    }
    if (tex_ != nullptr && (width != width_ || height != height_)) clear();
    const std::size_t bytes = (std::size_t)width * (std::size_t)height * 4;
    if (tex_ == nullptr) {
        tex_ = IM_NEW(ImTextureData)();
        tex_->Create(ImTextureFormat_RGBA32, width, height);
        tex_->UseColors = true;
        std::memcpy(tex_->Pixels, rgba, bytes);
        ImGui::RegisterUserTexture(tex_);
        width_ = width;
        height_ = height;
        askedFrame_ = ImGui::GetFrameCount();
        return;
    }
    std::memcpy(tex_->Pixels, rgba, bytes);
    // a texture the renderer has not made yet takes the new pixels when it is made
    if (tex_->Status == ImTextureStatus_OK || tex_->Status == ImTextureStatus_WantUpdates) {
        ImTextureRect r;
        r.x = 0;
        r.y = 0;
        r.w = (unsigned short)width;
        r.h = (unsigned short)height;
        tex_->Updates.resize(0);
        tex_->Updates.push_back(r);
        tex_->UpdateRect = r;
        tex_->UsedRect = r;
        tex_->SetStatus(ImTextureStatus_WantUpdates);
    }
}

bool Image::ready() const {
    return tex_ != nullptr && tex_->TexID != ImTextureID_Invalid && tex_->Status != ImTextureStatus_WantCreate;
}

int Image::framesWaiting() const {
    return tex_ == nullptr || ready() ? 0 : ImGui::GetFrameCount() - askedFrame_;
}

void Image::draw(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 tint) const {
    if (tex_ == nullptr) return;
    dl->AddImage(tex_->GetTexRef(), a, b, ImVec2(0, 0), ImVec2(1, 1), tint);
}

void drawImageFallback(ImDrawList* dl, ImVec2 at, int width, int height, const std::uint8_t* rgba, float zoom) {
    if (rgba == nullptr || width <= 0 || height <= 0 || (long long)width * height > 512 * 512) return;
    for (int y = 0; y < height; y++) {
        int x = 0;
        while (x < width) {
            const std::uint8_t* p = rgba + ((std::size_t)y * (std::size_t)width + (std::size_t)x) * 4;
            int run = 1;
            while (x + run < width && std::memcmp(p, p + run * 4, 4) == 0) run++;
            if (p[3] != 0)
                dl->AddRectFilled(ImVec2(at.x + x * zoom, at.y + y * zoom), ImVec2(at.x + (x + run) * zoom, at.y + (y + 1) * zoom), IM_COL32(p[0], p[1], p[2], p[3]));
            x += run;
        }
    }
}

}  // namespace edifon::ui
