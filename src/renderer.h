#pragma once

#include <string>
#include <vector>

#include <d3d9.h>
#include <windows.h>

#include "imgui.h"

struct Image;

struct Texture {
    ImTextureID id = 0;   // 0 = no image
    int         width = 0;
    int         height = 0;

    explicit operator bool() const { return id != 0; }
};

// D3D9 device + Dear ImGui DX9 backend. The ImGui context must exist before Init.
class Renderer {
public:
    Renderer() = default;
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool Init(HWND window, int width, int height, std::wstring* error);
    void Shutdown();
    void Resize(int width, int height);

    // Decodes and uploads the image file on first use and caches it by path for
    // the renderer's lifetime (managed pool survives device resets). Returns
    // an empty Texture for an empty path or when the file cannot be loaded
    // (logged once per path).
    Texture GetImage(const std::wstring& path);

    int width() const { return width_; }
    int height() const { return height_; }

    // Returns false when the device is lost; skip the frame (no ImGui calls).
    bool BeginFrame(float delta_seconds);
    void EndFrame();

private:
    struct CachedImage {
        std::wstring       path;
        IDirect3DTexture9* texture = nullptr;   // null = load failed
        Texture            info;
    };

    bool ResetDevice();
    IDirect3DTexture9* Upload(const Image& image);

    IDirect3D9*           d3d_ = nullptr;
    IDirect3DDevice9*     device_ = nullptr;
    D3DPRESENT_PARAMETERS params_ = {};
    std::vector<CachedImage> images_;
    int                   width_ = 0;
    int                   height_ = 0;
    bool                  lost_ = false;
    bool                  backend_ = false;
};
