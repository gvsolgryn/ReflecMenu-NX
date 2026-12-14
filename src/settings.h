#pragma once

#include <string>
#include <vector>

#include <windows.h>

#include "config.h"

class Renderer;

enum class SettingsResult { None, Saved, Cancelled };

// In-app settings screen (ImGui widgets). Edits a copy of the config and writes
// the INI on Save; settings that have no widget (font, COM port, ...) are kept.
class SettingsScreen {
public:
    // `korean`: the loaded font has Hangul glyphs; otherwise labels are English.
    void Open(const Config& config, const std::wstring& ini_path, bool korean);

    // Draws one frame. Call between Renderer::BeginFrame and EndFrame.
    SettingsResult Draw(HWND owner, Renderer& renderer, float width, float height, float scale);

    // The saved config, valid after Draw returned Saved.
    const Config& saved() const { return saved_; }

private:
    struct DraftGame {
        std::string name;
        std::string launch;
        std::string image;
        int         orientation = kNoOrientation;
        bool        launch_exists = false;
        bool        image_exists = false;
    };

    const char* T(const char* korean, const char* english) const { return korean_ ? korean : english; }
    std::wstring Resolve(const std::string& path) const;
    void Refresh(DraftGame& game) const;
    Config Build() const;
    bool Browse(HWND owner, const wchar_t* filter, std::string& path);

    void DrawAutoStart();
    void DrawMenuScreen(HWND owner, Renderer& renderer, float scale);
    void DrawGames(HWND owner, Renderer& renderer, float scale);
    void DrawImagePreview(Renderer& renderer, const std::string& path, bool exists, float scale);

    Config                 base_;
    Config                 saved_;
    std::wstring           ini_path_;
    std::wstring           base_dir_;
    bool                   korean_ = false;
    bool                   auto_start_ = true;
    int                    timeout_ = 5;
    int                    menu_orientation_ = kNoOrientation;
    int                    touch_rotate_ = 0;
    bool                   windowed_ = false;
    int                    window_width_ = 1280;
    int                    window_height_ = 720;
    std::string            background_;
    bool                   background_exists_ = false;
    std::vector<DraftGame> games_;
    std::string            error_;
    float                  label_width_ = 0.0f;
};
