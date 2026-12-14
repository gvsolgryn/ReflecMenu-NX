#include "settings.h"

#include <algorithm>
#include <cfloat>
#include <cstdio>

#include <commdlg.h>

#include "imgui.h"
#include "layout.h"
#include "log.h"
#include "renderer.h"
#include "util.h"

namespace {

const wchar_t kLaunchFilter[] = L"Programs (*.bat;*.cmd;*.exe)\0*.bat;*.cmd;*.exe\0All files (*.*)\0*.*\0";
const wchar_t kImageFilter[] = L"Images (*.png;*.jpg;*.jpeg;*.bmp)\0*.png;*.jpg;*.jpeg;*.bmp\0All files (*.*)\0*.*\0";

const ImVec4 kErrorColor(1.0f, 0.45f, 0.45f, 1.0f);
const ImVec4 kHintColor(0.7f, 0.7f, 0.7f, 1.0f);

int StringResize(ImGuiInputTextCallbackData* data)
{
    if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
        auto* text = static_cast<std::string*>(data->UserData);
        text->resize(static_cast<size_t>(data->BufTextLen));
        data->Buf = text->data();
    }
    return 0;
}

bool InputString(const char* id, std::string& text, float width)
{
    ImGui::SetNextItemWidth(width);
    return ImGui::InputText(id, text.data(), text.capacity() + 1, ImGuiInputTextFlags_CallbackResize, StringResize,
                            &text);
}

// Orientation combo: index 0 = none, 1..4 = spice2x values 0..3.
bool OrientationCombo(const char* id, int& orientation, bool korean, float width)
{
    static const char* const kKorean[] = {"변경 안 함", "세로 90° (Portrait)", "세로 270° (Portrait flipped)",
                                          "가로 0° (Landscape)", "가로 180° (Landscape flipped)"};
    static const char* const kEnglish[] = {"Don't change", "Portrait 90°", "Portrait flipped 270°", "Landscape 0°",
                                           "Landscape flipped 180°"};
    int index = orientation + 1;
    ImGui::SetNextItemWidth(width);
    if (ImGui::Combo(id, &index, korean ? kKorean : kEnglish, 5)) {
        orientation = index - 1;
        return true;
    }
    return false;
}

}  // namespace

void SettingsScreen::Open(const Config& config, const std::wstring& ini_path, bool korean)
{
    base_ = config;
    ini_path_ = FullPath(ini_path);
    base_dir_ = DirectoryOf(ini_path_);
    korean_ = korean;
    auto_start_ = config.auto_start;
    timeout_ = config.timeout_seconds > 0 ? config.timeout_seconds : 5;
    menu_orientation_ = config.orientation;
    touch_rotate_ = config.touch_rotate;
    windowed_ = config.windowed;
    window_width_ = config.window_width;
    window_height_ = config.window_height;
    background_ = WideToUtf8(RelativeTo(base_dir_, config.background));
    background_exists_ = FileExists(config.background);
    games_.clear();
    for (const GameEntry& game : config.games) {
        DraftGame draft;
        draft.name = WideToUtf8(game.name);
        draft.launch = WideToUtf8(RelativeTo(base_dir_, game.launch));
        draft.image = WideToUtf8(RelativeTo(base_dir_, game.image));
        draft.orientation = game.orientation;
        Refresh(draft);
        games_.push_back(draft);
    }
    error_.clear();
}

std::wstring SettingsScreen::Resolve(const std::string& path) const
{
    return ResolvePath(base_dir_, Trim(Utf8ToWide(path)));
}

void SettingsScreen::Refresh(DraftGame& game) const
{
    game.launch_exists = FileExists(Resolve(game.launch));
    game.image_exists = FileExists(Resolve(game.image));
}

Config SettingsScreen::Build() const
{
    Config config = base_;
    config.auto_start = auto_start_;
    config.timeout_seconds = std::clamp(timeout_, 1, 3600);
    config.orientation = menu_orientation_;
    config.touch_rotate = touch_rotate_;
    config.windowed = windowed_;
    config.window_width = std::clamp(window_width_, kMinWindowWidth, kMaxWindowSide);
    config.window_height = std::clamp(window_height_, kMinWindowHeight, kMaxWindowSide);
    config.background = Resolve(background_);
    config.games.clear();
    for (const DraftGame& draft : games_) {
        GameEntry game;
        game.name = Trim(Utf8ToWide(draft.name));
        game.launch = Resolve(draft.launch);
        game.image = Resolve(draft.image);
        game.orientation = draft.orientation;
        config.games.push_back(game);
    }
    return config;
}

bool SettingsScreen::Browse(HWND owner, const wchar_t* filter, std::string& path)
{
    const std::wstring current = Resolve(path);
    std::wstring initial_dir = current.empty() ? base_dir_ : DirectoryOf(current);

    wchar_t file[MAX_PATH * 4] = L"";
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = file;
    ofn.nMaxFile = static_cast<DWORD>(sizeof(file) / sizeof(file[0]));
    ofn.lpstrInitialDir = initial_dir.c_str();
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    const BOOL picked = GetOpenFileNameW(&ofn);

    // The dialog consumed the button release; tell ImGui the button is up.
    ImGui::GetIO().AddMouseButtonEvent(0, false);
    if (!picked) {
        const DWORD code = CommDlgExtendedError();
        if (code != 0) {
            Log(L"settings: file dialog failed (0x%lX)", static_cast<unsigned long>(code));
        }
        return false;
    }
    path = WideToUtf8(RelativeTo(base_dir_, file));
    return true;
}

SettingsResult SettingsScreen::Draw(HWND owner, Renderer& renderer, float width, float height, float scale)
{
    SettingsResult result = SettingsResult::None;
    const float s = std::max(scale, 0.5f);

    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImVec2(width, height));
    ImGui::PushFont(nullptr, 34.0f * s);
    ImGui::Begin("##settings", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBringToFrontOnFocus);

    label_width_ = 300.0f * s;
    const ImGuiStyle& style = ImGui::GetStyle();

    // Header: title + Save / Cancel stay visible while the body scrolls.
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(T("ReflecMenu 설정", "ReflecMenu settings"));
    const char* save_label = T("저장", "Save");
    const char* cancel_label = T("취소", "Cancel");
    const float button_w = 200.0f * s;
    ImGui::SameLine(ImGui::GetWindowWidth() - style.WindowPadding.x - button_w * 2 - style.ItemSpacing.x);
    if (ImGui::Button(save_label, ImVec2(button_w, 0))) {
        Config config = Build();
        std::wstring error;
        if (SaveConfig(ini_path_, config, &error)) {
            Log(L"settings: saved %ls (%u games)", ini_path_.c_str(), static_cast<unsigned>(config.games.size()));
            saved_ = config;
            result = SettingsResult::Saved;
        } else {
            error_ = std::string(T("저장 실패: ", "Cannot save: ")) + WideToUtf8(error);
        }
    }
    ImGui::SameLine();
    if (ImGui::Button(cancel_label, ImVec2(button_w, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        result = SettingsResult::Cancelled;
    }
    if (!error_.empty()) {
        ImGui::TextColored(kErrorColor, "%s", error_.c_str());
    }
    ImGui::Separator();

    ImGui::BeginChild("##body", ImVec2(0, 0), ImGuiChildFlags_None);
    DrawAutoStart();
    ImGui::Spacing();
    DrawMenuScreen(owner, renderer, s);
    ImGui::Spacing();
    DrawGames(owner, renderer, s);
    ImGui::EndChild();

    ImGui::End();
    ImGui::PopFont();
    return result;
}

void SettingsScreen::DrawAutoStart()
{
    ImGui::SeparatorText(T("자동 시작", "Auto start"));
    ImGui::Checkbox(T("부팅 후 첫 화면에서 자동 시작", "Auto start on the first menu after boot"), &auto_start_);
    ImGui::BeginDisabled(!auto_start_);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(T("대기 시간 (초)", "Delay (seconds)"));
    ImGui::SameLine(label_width_);
    ImGui::SetNextItemWidth(label_width_);
    if (ImGui::InputInt("##timeout", &timeout_, 1, 5)) {
        timeout_ = std::clamp(timeout_, 1, 3600);
    }
    ImGui::EndDisabled();
    ImGui::TextColored(kHintColor, "%s",
                       T("마지막으로 플레이한 게임을 실행합니다. 화면을 만지면 취소됩니다.",
                         "Starts the last played game. Touching the screen cancels it."));
}

void SettingsScreen::DrawMenuScreen(HWND owner, Renderer& renderer, float scale)
{
    ImGui::SeparatorText(T("메뉴 화면", "Menu screen"));
    const float field_w = 600.0f * scale;

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(T("메뉴 화면 회전", "Menu rotation"));
    ImGui::SameLine(label_width_);
    OrientationCombo("##menu_orientation", menu_orientation_, korean_, field_w);

    static const char* const kTouch[] = {"0°", "90°", "180°", "270°"};
    int touch_index = touch_rotate_ / 90;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(T("터치 회전", "Touch rotation"));
    ImGui::SameLine(label_width_);
    ImGui::SetNextItemWidth(field_w);
    if (ImGui::Combo("##touch_rotate", &touch_index, kTouch, 4)) {
        touch_rotate_ = touch_index * 90;
    }

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(T("창 모드", "Window mode"));
    ImGui::SameLine(label_width_);
    ImGui::Checkbox(T("창으로 실행 (PC 테스트용)##windowed", "Run in a window (PC testing)##windowed"), &windowed_);
    ImGui::BeginDisabled(!windowed_);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(T("창 크기", "Window size"));
    ImGui::SameLine(label_width_);
    const float size_w = 280.0f * scale;
    ImGui::SetNextItemWidth(size_w);
    ImGui::InputInt("##window_width", &window_width_, 10, 100);   // clamped on save, not while typing
    ImGui::SameLine();
    ImGui::TextUnformatted("x");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(size_w);
    ImGui::InputInt("##window_height", &window_height_, 10, 100);
    ImGui::EndDisabled();
    ImGui::TextColored(kHintColor, "%s",
                       T("저장하면 바로 적용됩니다. 창 모드에서는 화면 회전을 하지 않습니다. 기체에서는 끄세요.",
                         "Applied on save. No display rotation in window mode. Keep it off on the cabinet."));

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(T("배경 이미지", "Background"));
    ImGui::SameLine(label_width_);
    const float buttons_w = 360.0f * scale;
    if (InputString("##background", background_, ImGui::GetContentRegionAvail().x - buttons_w)) {
        background_exists_ = FileExists(Resolve(background_));
    }
    ImGui::SameLine();
    if (ImGui::Button(T("찾아보기##bg", "Browse##bg"), ImVec2(180.0f * scale, 0)) &&
        Browse(owner, kImageFilter, background_)) {
        background_exists_ = FileExists(Resolve(background_));
    }
    ImGui::SameLine();
    if (ImGui::Button(T("지우기##bg", "Clear##bg"), ImVec2(-FLT_MIN, 0))) {
        background_.clear();
        background_exists_ = false;
    }
    ImGui::Indent(label_width_ - ImGui::GetStyle().WindowPadding.x);
    DrawImagePreview(renderer, background_, background_exists_, scale);
    ImGui::Unindent(label_width_ - ImGui::GetStyle().WindowPadding.x);
}

void SettingsScreen::DrawImagePreview(Renderer& renderer, const std::string& path, bool exists, float scale)
{
    if (Trim(Utf8ToWide(path)).empty()) {
        ImGui::TextColored(kHintColor, "%s", T("이미지 없음 (이름을 글자로 표시)", "No image (the name is shown as text)"));
        return;
    }
    if (!exists) {
        ImGui::TextColored(kErrorColor, "%s", T("파일 없음", "File not found"));
        return;
    }
    const Texture texture = renderer.GetImage(Resolve(path));
    if (!texture) {
        ImGui::TextColored(kErrorColor, "%s",
                           T("이미지를 읽을 수 없음 (이름을 글자로 표시)", "Cannot load image (the name is shown as text)"));
        return;
    }
    const Rect box{0, 0, 320.0f * scale, 180.0f * scale};
    const Rect fit = FitContain(static_cast<float>(texture.width), static_cast<float>(texture.height), box);
    ImGui::Image(texture.id, ImVec2(fit.Width(), fit.Height()));
    ImGui::SameLine();
    ImGui::TextColored(kHintColor, "%d x %d", texture.width, texture.height);
}

void SettingsScreen::DrawGames(HWND owner, Renderer& renderer, float scale)
{
    char header[64];
    std::snprintf(header, sizeof(header), T("게임 목록 (%d)", "Games (%d)"), static_cast<int>(games_.size()));
    ImGui::SeparatorText(header);

    int move_from = -1;
    int move_to = -1;
    int remove = -1;
    const float browse_w = 180.0f * scale;
    const float field_w = 600.0f * scale;

    for (int i = 0; i < static_cast<int>(games_.size()); ++i) {
        DraftGame& game = games_[static_cast<size_t>(i)];
        ImGui::PushID(i);
        ImGui::BeginChild("##game", ImVec2(0, 0), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY);

        // Row 1: order, name, remove.
        ImGui::AlignTextToFramePadding();
        ImGui::Text("%d", i + 1);
        ImGui::SameLine();
        ImGui::BeginDisabled(i == 0);
        if (ImGui::ArrowButton("##up", ImGuiDir_Up)) {
            move_from = i;
            move_to = i - 1;
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(i + 1 == static_cast<int>(games_.size()));
        if (ImGui::ArrowButton("##down", ImGuiDir_Down)) {
            move_from = i;
            move_to = i + 1;
        }
        ImGui::EndDisabled();
        ImGui::SameLine(label_width_);
        InputString("##name", game.name, ImGui::GetContentRegionAvail().x - browse_w - ImGui::GetStyle().ItemSpacing.x);
        ImGui::SameLine();
        if (ImGui::Button(T("삭제", "Remove"), ImVec2(-FLT_MIN, 0))) {
            remove = i;
        }

        // Row 2: launch path.
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(T("실행 파일", "Launch"));
        ImGui::SameLine(label_width_);
        if (InputString("##launch", game.launch,
                        ImGui::GetContentRegionAvail().x - browse_w - ImGui::GetStyle().ItemSpacing.x)) {
            Refresh(game);
        }
        ImGui::SameLine();
        if (ImGui::Button(T("찾아보기##launch", "Browse##launch"), ImVec2(-FLT_MIN, 0)) &&
            Browse(owner, kLaunchFilter, game.launch)) {
            Refresh(game);
        }
        if (!game.launch_exists) {
            ImGui::Indent(label_width_ - ImGui::GetStyle().WindowPadding.x);
            ImGui::TextColored(kErrorColor, "%s",
                               Trim(Utf8ToWide(game.launch)).empty() ? T("실행 파일을 지정하세요", "Set the launch file")
                                                                      : T("파일 없음", "File not found"));
            ImGui::Unindent(label_width_ - ImGui::GetStyle().WindowPadding.x);
        }

        // Row 3: title image.
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(T("타이틀 이미지", "Title image"));
        ImGui::SameLine(label_width_);
        if (InputString("##image", game.image,
                        ImGui::GetContentRegionAvail().x - browse_w * 2 - ImGui::GetStyle().ItemSpacing.x * 2)) {
            Refresh(game);
        }
        ImGui::SameLine();
        if (ImGui::Button(T("찾아보기##image", "Browse##image"), ImVec2(browse_w, 0)) &&
            Browse(owner, kImageFilter, game.image)) {
            Refresh(game);
        }
        ImGui::SameLine();
        if (ImGui::Button(T("지우기##image", "Clear##image"), ImVec2(-FLT_MIN, 0))) {
            game.image.clear();
            Refresh(game);
        }
        ImGui::Indent(label_width_ - ImGui::GetStyle().WindowPadding.x);
        DrawImagePreview(renderer, game.image, game.image_exists, scale);
        ImGui::Unindent(label_width_ - ImGui::GetStyle().WindowPadding.x);

        // Row 4: display orientation while the game runs.
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(T("게임 화면 회전", "Game rotation"));
        ImGui::SameLine(label_width_);
        OrientationCombo("##orientation", game.orientation, korean_, field_w);
        ImGui::SameLine();
        ImGui::TextColored(kHintColor, "%s",
                           T("spice2x -autoorientation 사용 시 '변경 안 함'",
                             "Use \"Don't change\" with spice2x -autoorientation"));

        ImGui::EndChild();
        ImGui::PopID();
    }

    if (ImGui::Button(T("+ 게임 추가", "+ Add game"), ImVec2(400.0f * scale, 0))) {
        DraftGame game;
        game.name = "Game " + std::to_string(games_.size() + 1);
        games_.push_back(game);
    }

    if (move_from >= 0) {
        std::swap(games_[static_cast<size_t>(move_from)], games_[static_cast<size_t>(move_to)]);
    }
    if (remove >= 0) {
        games_.erase(games_.begin() + remove);
    }
}
