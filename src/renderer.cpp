#include "renderer.h"

#include <cstring>
#include <cwchar>

#include "image.h"
#include "imgui_impl_dx9.h"
#include "log.h"

Renderer::~Renderer()
{
    Shutdown();
}

bool Renderer::Init(HWND window, int width, int height, std::wstring* error)
{
    Shutdown();
    width_ = width;
    height_ = height;

    d3d_ = Direct3DCreate9(D3D_SDK_VERSION);
    if (!d3d_) {
        if (error) {
            *error = L"Direct3DCreate9 failed";
        }
        return false;
    }

    params_ = {};
    params_.Windowed = TRUE;
    params_.SwapEffect = D3DSWAPEFFECT_DISCARD;
    params_.BackBufferFormat = D3DFMT_UNKNOWN;
    params_.BackBufferCount = 1;
    params_.BackBufferWidth = static_cast<UINT>(width);
    params_.BackBufferHeight = static_cast<UINT>(height);
    params_.hDeviceWindow = window;
    params_.PresentationInterval = D3DPRESENT_INTERVAL_ONE;

    const HRESULT hr = d3d_->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window,
                                          D3DCREATE_SOFTWARE_VERTEXPROCESSING, &params_, &device_);
    if (FAILED(hr)) {
        if (error) {
            wchar_t text[64];
            _snwprintf(text, 63, L"CreateDevice failed (0x%08lX)", static_cast<unsigned long>(hr));
            text[63] = L'\0';
            *error = text;
        }
        Shutdown();
        return false;
    }

    backend_ = ImGui_ImplDX9_Init(device_);
    if (!backend_) {
        if (error) {
            *error = L"ImGui_ImplDX9_Init failed";
        }
        Shutdown();
        return false;
    }
    return true;
}

void Renderer::Shutdown()
{
    if (backend_) {
        ImGui_ImplDX9_Shutdown();
        backend_ = false;
    }
    for (CachedImage& image : images_) {
        if (image.texture) {
            image.texture->Release();
        }
    }
    images_.clear();
    if (device_) {
        device_->Release();
        device_ = nullptr;
    }
    if (d3d_) {
        d3d_->Release();
        d3d_ = nullptr;
    }
    lost_ = false;
}

void Renderer::Resize(int width, int height)
{
    if (!device_ || width <= 0 || height <= 0 || (width == width_ && height == height_)) {
        return;
    }
    width_ = width;
    height_ = height;
    params_.BackBufferWidth = static_cast<UINT>(width);
    params_.BackBufferHeight = static_cast<UINT>(height);
    ResetDevice();
}

bool Renderer::ResetDevice()
{
    ImGui_ImplDX9_InvalidateDeviceObjects();
    const HRESULT hr = device_->Reset(&params_);
    if (FAILED(hr)) {
        lost_ = true;
        return false;
    }
    ImGui_ImplDX9_CreateDeviceObjects();
    lost_ = false;
    return true;
}

Texture Renderer::GetImage(const std::wstring& path)
{
    if (path.empty() || !device_) {
        return Texture{};
    }
    for (const CachedImage& cached : images_) {
        if (cached.path == path) {
            return cached.info;
        }
    }

    CachedImage cached;
    cached.path = path;
    Image image;
    std::wstring error;
    if (!LoadImageFile(path, image, &error)) {
        Log(L"image: %ls: %ls", path.c_str(), error.c_str());
    } else if (!(cached.texture = Upload(image))) {
        Log(L"image: %ls: texture upload failed (%dx%d)", path.c_str(), image.width, image.height);
    } else {
        cached.info.id = static_cast<ImTextureID>(reinterpret_cast<UINT_PTR>(cached.texture));
        cached.info.width = image.width;
        cached.info.height = image.height;
    }
    images_.push_back(cached);
    return cached.info;
}

IDirect3DTexture9* Renderer::Upload(const Image& image)
{
    if (image.width <= 0 || image.height <= 0) {
        return nullptr;
    }
    IDirect3DTexture9* texture = nullptr;
    if (FAILED(device_->CreateTexture(static_cast<UINT>(image.width), static_cast<UINT>(image.height), 1, 0,
                                      D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &texture, nullptr))) {
        return nullptr;
    }
    D3DLOCKED_RECT locked;
    if (FAILED(texture->LockRect(0, &locked, nullptr, 0))) {
        texture->Release();
        return nullptr;
    }
    const size_t row_bytes = static_cast<size_t>(image.width) * sizeof(uint32_t);
    for (int y = 0; y < image.height; ++y) {
        std::memcpy(static_cast<uint8_t*>(locked.pBits) + static_cast<size_t>(y) * locked.Pitch,
                    image.pixels.data() + static_cast<size_t>(y) * image.width, row_bytes);
    }
    texture->UnlockRect(0);
    return texture;
}

bool Renderer::BeginFrame(float delta_seconds)
{
    if (!device_) {
        return false;
    }
    if (lost_) {
        const HRESULT state = device_->TestCooperativeLevel();
        if (state == D3DERR_DEVICELOST) {
            return false;
        }
        if (state == D3DERR_DEVICENOTRESET && !ResetDevice()) {
            return false;
        }
        lost_ = false;
    }

    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(static_cast<float>(width_), static_cast<float>(height_));
    io.DeltaTime = delta_seconds > 0.0f ? delta_seconds : 1.0f / 60.0f;
    ImGui_ImplDX9_NewFrame();
    ImGui::NewFrame();
    return true;
}

void Renderer::EndFrame()
{
    ImGui::Render();
    device_->SetRenderState(D3DRS_ZENABLE, FALSE);
    device_->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    device_->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
    device_->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);
    if (SUCCEEDED(device_->BeginScene())) {
        ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
        device_->EndScene();
    }
    const HRESULT hr = device_->Present(nullptr, nullptr, nullptr, nullptr);
    if (hr == D3DERR_DEVICELOST) {
        lost_ = true;
    }
}
