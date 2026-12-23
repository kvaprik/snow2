#include <windows.h>
#include <commdlg.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <objidl.h>
#include <gdiplus.h>
#include <shellapi.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;
using namespace Gdiplus;

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWA_BORDER_COLOR
#define DWMWA_BORDER_COLOR 34
#endif
#ifndef DWMWA_CAPTION_COLOR
#define DWMWA_CAPTION_COLOR 35
#endif
#ifndef DWMWCP_ROUND
#define DWMWCP_ROUND 2
#endif

enum ControlId {
    ID_NAV_TEMP = 101,
    ID_NAV_DNS,
    ID_NAV_PARTICLES,
    ID_NAV_CURSOR,
    ID_NAV_THEME,
    ID_NAV_WIDGET,

    ID_CHK_TEMP = 201,
    ID_CHK_DNS,
    ID_CHK_PARTICLES,
    ID_CHK_CURSOR,
    ID_CHK_WIDGET,
    ID_CHK_OVERLAY,
    ID_CHK_CURSOR_OVERLAY,
    ID_CHK_GAME_MODE,
    ID_CHK_WIDGET_MOTION,

    ID_BTN_RUN_CLEAN = 301,

    ID_CMB_SHAPE = 401,
    ID_TRK_BG_COUNT,
    ID_TRK_BG_INTENSITY,
    ID_TRK_BG_SPEED,
    ID_TRK_BG_WIND,
    ID_BTN_BG_PART_COLOR,

    ID_TRK_CUR_COUNT = 420,
    ID_TRK_CUR_INTENSITY,
    ID_TRK_CUR_SPEED,
    ID_BTN_CUR_COLOR,

    ID_CHK_GRADIENT = 450,
    ID_CHK_THREE_COLORS,
    ID_BTN_GRAD_C1,
    ID_BTN_GRAD_C2,
    ID_BTN_GRAD_C3,
    ID_BTN_TAB_COLOR,

    ID_BTN_WIDGET_BROWSE = 481,
    ID_TRK_WIDGET_X,
    ID_TRK_WIDGET_Y,
    ID_TRK_WIDGET_SCALE,
    ID_TRK_WIDGET_ALPHA,

    ID_HOTKEY_TOGGLE_OVERLAY = 900,
    ID_TRAY_ICON = 910,
    ID_TRAY_RESTORE = 911,
    ID_TRAY_EXIT = 912
};

enum TabId {
    TAB_TEMP = 0,
    TAB_DNS,
    TAB_PARTICLES,
    TAB_CURSOR,
    TAB_THEME,
    TAB_WIDGET
};

enum ParticleShape {
    SHAPE_CIRCLE = 0,
    SHAPE_SNOWFLAKE,
    SHAPE_STAR,
    SHAPE_DIAMOND,
    SHAPE_RING,
    SHAPE_SPARK,
    SHAPE_HEART,
    SHAPE_PIXEL
};

struct Particle {
    float x, y;
    float vx, vy;
    float life;
    float max_life;
    float size;
    float angle;
    float spin;
    BYTE alpha;
    COLORREF color;
};

struct AppState {
    TabId current_tab = TAB_TEMP;
    bool en_temp = true;
    bool en_dns = true;
    bool en_particles = true;
    bool en_cursor = true;
    bool en_widget = false;
    bool en_overlay = false;
    bool en_cursor_overlay = false;
    bool en_widget_motion = true;

    bool game_mode = false;
    bool saved_particles = true;
    bool saved_cursor = true;
    bool saved_widget = false;
    bool saved_overlay = false;
    bool saved_cursor_overlay = false;

    bool en_gradient = true;
    bool use_three_colors = true;
    COLORREF grad_c1 = RGB(24, 28, 54);
    COLORREF grad_c2 = RGB(48, 34, 86);
    COLORREF grad_c3 = RGB(18, 68, 92);
    COLORREF tab_color = RGB(42, 48, 82);

    ParticleShape shape = SHAPE_CIRCLE;
    int bg_count = 45;
    int bg_intensity = 65;
    int bg_speed = 40;
    int bg_wind = 15;
    COLORREF bg_part_color = RGB(147, 197, 253);

    int cur_count = 3;
    int cur_intensity = 85;
    int cur_speed = 50;
    COLORREF cur_color = RGB(196, 181, 253);

    int widget_x_pct = 78;
    int widget_y_pct = 62;
    int widget_scale = 65;
    int widget_alpha = 90;
    std::wstring widget_custom_path;
    std::unique_ptr<Image> widget_image;
    UINT widget_frame_count = 1;
    UINT widget_frame_index = 0;
    int widget_frame_tick = 0;
    GUID widget_frame_dim{};

    float anim_phase = 0.0f;
    POINT last_screen_cursor{ -9999, -9999 };
    std::wstring status_text = L"Готово. Ctrl+Alt+H — скрыть оверлей.";
    std::vector<Particle> bg_particles;
    std::vector<Particle> cursor_particles;
    std::vector<Particle> overlay_particles;
    std::vector<Particle> overlay_cursor_particles;

    ULONG_PTR gdiplus_token = 0;
    HFONT hfont_title = nullptr;
    HFONT hfont_normal = nullptr;
    HFONT hfont_small = nullptr;

    HWND main_hwnd = nullptr;
    HWND overlay_hwnd = nullptr;
    NOTIFYICONDATAW tray_nid{};
    bool tray_added = false;
    bool allow_close = false;

    HWND btn_run_clean = nullptr;

    HWND cmb_shape = nullptr;
    HWND trk_bg_count = nullptr;
    HWND trk_bg_intensity = nullptr;
    HWND trk_bg_speed = nullptr;
    HWND trk_bg_wind = nullptr;
    HWND btn_bg_part_color = nullptr;

    HWND trk_cur_count = nullptr;
    HWND trk_cur_intensity = nullptr;
    HWND trk_cur_speed = nullptr;
    HWND btn_cur_color = nullptr;

    HWND chk_gradient = nullptr;
    HWND chk_three_colors = nullptr;
    HWND btn_grad_c1 = nullptr;
    HWND btn_grad_c2 = nullptr;
    HWND btn_grad_c3 = nullptr;
    HWND btn_tab_color = nullptr;

    HWND btn_widget_browse = nullptr;
    HWND chk_widget_motion = nullptr;
    HWND trk_widget_x = nullptr;
    HWND trk_widget_y = nullptr;
    HWND trk_widget_scale = nullptr;
    HWND trk_widget_alpha = nullptr;

    HWND chk_temp = nullptr;
    HWND chk_dns = nullptr;
    HWND chk_particles = nullptr;
    HWND chk_cursor = nullptr;
    HWND chk_widget = nullptr;
    HWND chk_overlay = nullptr;
    HWND chk_cursor_overlay = nullptr;
    HWND chk_game_mode = nullptr;

    HWND nav_btns[6]{};
    const wchar_t* nav_labels[6] = {
        L"Очистка TEMP",
        L"Сброс DNS",
        L"Частицы (фон)",
        L"След курсора",
        L"Цвет фона",
        L"Виджет на ПК"
    };
} g;

struct CleanStats {
    std::uintmax_t files_deleted = 0;
    std::uintmax_t bytes_freed = 0;
    std::uintmax_t skipped = 0;
};

CleanStats clean_temp_dir(const fs::path& dir) {
    CleanStats stats{};
    std::error_code ec;
    if (!fs::exists(dir, ec)) return stats;

    for (const auto& entry : fs::recursive_directory_iterator(
             dir, fs::directory_options::skip_permission_denied, ec)) {
        std::error_code item_ec;
        if (entry.is_regular_file(item_ec)) {
            const auto sz = entry.file_size(item_ec);
            const std::uintmax_t safe_sz = item_ec ? 0 : sz;
            if (fs::remove(entry.path(), item_ec)) {
                stats.files_deleted++;
                stats.bytes_freed += safe_sz;
            } else {
                stats.skipped++;
            }
        }
    }
    return stats;
}

int run_cmd(const std::wstring& cmd) {
    STARTUPINFOW si{};
    PROCESS_INFORMATION pi{};
    si.cb = sizeof(si);
    std::wstring mutable_cmd = cmd;
    if (!CreateProcessW(nullptr, mutable_cmd.data(), nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        return -1;
    }
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return static_cast<int>(code);
}

std::wstring format_mb(std::uintmax_t bytes) {
    double mb = static_cast<double>(bytes) / (1024.0 * 1024.0);
    wchar_t buf[64];
    std::swprintf(buf, 64, L"%.2f МБ", mb);
    return buf;
}

Color to_gp(COLORREF c, BYTE alpha) {
    return Color(alpha, GetRValue(c), GetGValue(c), GetBValue(c));
}

COLORREF shift_color(COLORREF c, int delta) {
    int r = std::clamp(static_cast<int>(GetRValue(c)) + delta, 0, 255);
    int gr = std::clamp(static_cast<int>(GetGValue(c)) + delta, 0, 255);
    int b = std::clamp(static_cast<int>(GetBValue(c)) + delta, 0, 255);
    return RGB(r, gr, b);
}

void apply_modern_frame(HWND hwnd) {
    BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    DWORD pref = DWMWCP_ROUND;
    DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &pref, sizeof(pref));
    COLORREF cap = RGB(24, 28, 54);
    DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR, &cap, sizeof(cap));
    COLORREF border = RGB(96, 108, 168);
    DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR, &border, sizeof(border));
}

void ensure_tray_icon(HWND hwnd) {
    if (g.tray_added) return;
    g.tray_nid.cbSize = sizeof(g.tray_nid);
    g.tray_nid.hWnd = hwnd;
    g.tray_nid.uID = ID_TRAY_ICON;
    g.tray_nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    g.tray_nid.uCallbackMessage = WM_APP + 1;
    g.tray_nid.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wcscpy_s(g.tray_nid.szTip, L"WinClean — Игровой режим (0% CPU)");
    g.tray_added = (Shell_NotifyIconW(NIM_ADD, &g.tray_nid) == TRUE);
}

void remove_tray_icon() {
    if (!g.tray_added) return;
    Shell_NotifyIconW(NIM_DELETE, &g.tray_nid);
    g.tray_added = false;
}

bool pick_color_dialog(HWND hwnd, COLORREF& target) {
    static COLORREF custom[16]{};
    CHOOSECOLORW cc{};
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = hwnd;
    cc.lpCustColors = custom;
    cc.rgbResult = target;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (ChooseColorW(&cc)) {
        target = cc.rgbResult;
        return true;
    }
    return false;
}

void detect_gif_frames() {
    g.widget_frame_count = 1;
    g.widget_frame_index = 0;
    g.widget_frame_tick = 0;
    g.widget_frame_dim = FrameDimensionTime;
    if (!g.widget_image) return;

    UINT count = g.widget_image->GetFrameDimensionsCount();
    if (count > 0) {
        std::vector<GUID> dims(count);
        g.widget_image->GetFrameDimensionsList(dims.data(), count);
        UINT frames = g.widget_image->GetFrameCount(&dims[0]);
        if (frames > 1) {
            g.widget_frame_dim = dims[0];
            g.widget_frame_count = frames;
        }
    }
}

bool load_widget_image() {
    if (g.widget_custom_path.empty()) {
        g.widget_image.reset();
        g.widget_frame_count = 1;
        g.status_text = L"Выбери свою картинку или GIF кнопкой «Выбрать картинку...».";
        return false;
    }

    auto img = std::make_unique<Image>(g.widget_custom_path.c_str(), FALSE);
    if (!img || img->GetLastStatus() != Ok || img->GetWidth() == 0) {
        g.widget_image.reset();
        g.widget_frame_count = 1;
        g.status_text = L"Не удалось загрузить выбранный файл.";
        return false;
    }
    g.widget_image = std::move(img);
    detect_gif_frames();
    g.status_text = L"Загружен виджет: " + fs::path(g.widget_custom_path).filename().wstring() +
                    (g.widget_frame_count > 1 ? L" (GIF)" : L"");
    return true;
}

void browse_widget_image(HWND hwnd) {
    wchar_t file_buf[MAX_PATH]{};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = L"Изображения и GIF (*.png;*.jpg;*.jpeg;*.bmp;*.gif)\0*.png;*.jpg;*.jpeg;*.bmp;*.gif\0Все файлы (*.*)\0*.*\0";
    ofn.lpstrFile = file_buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameW(&ofn)) {
        g.widget_custom_path = file_buf;
        load_widget_image();
        InvalidateRect(hwnd, nullptr, FALSE);
    }
}

void add_rounded_rect_path(GraphicsPath& path, float x, float y, float w, float h, float r) {
    float d = r * 2.0f;
    path.AddArc(x, y, d, d, 180.0f, 90.0f);
    path.AddArc(x + w - d, y, d, d, 270.0f, 90.0f);
    path.AddArc(x + w - d, y + h - d, d, d, 0.0f, 90.0f);
    path.AddArc(x, y + h - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

void draw_shape(Graphics& gr, const Particle& p, ParticleShape shape, BYTE alpha) {
    Color col = to_gp(p.color, alpha);
    SolidBrush brush(col);
    Pen pen(col, (std::max)(1.0f, p.size * 0.24f));
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);

    GraphicsState state = gr.Save();
    gr.TranslateTransform(p.x, p.y);
    gr.RotateTransform(p.angle);

    const float r = p.size;
    switch (shape) {
    case SHAPE_CIRCLE:
        gr.FillEllipse(&brush, -r, -r, r * 2.0f, r * 2.0f);
        break;
    case SHAPE_DIAMOND: {
        PointF pts[4] = { {0, -r * 1.35f}, {r * 1.1f, 0}, {0, r * 1.35f}, {-r * 1.1f, 0} };
        gr.FillPolygon(&brush, pts, 4);
        break;
    }
    case SHAPE_SNOWFLAKE: {
        for (int i = 0; i < 3; ++i) {
            float rad = i * 60.0f * 3.14159265f / 180.0f;
            float dx = std::cos(rad) * r * 1.4f;
            float dy = std::sin(rad) * r * 1.4f;
            gr.DrawLine(&pen, -dx, -dy, dx, dy);
        }
        break;
    }
    case SHAPE_STAR: {
        PointF pts[10];
        for (int i = 0; i < 10; ++i) {
            float rad = (i % 2 == 0) ? r * 1.45f : r * 0.6f;
            float ang = (i * 36.0f - 90.0f) * 3.14159265f / 180.0f;
            pts[i] = PointF(std::cos(ang) * rad, std::sin(ang) * rad);
        }
        gr.FillPolygon(&brush, pts, 10);
        break;
    }
    case SHAPE_RING:
        gr.DrawEllipse(&pen, -r, -r, r * 2.0f, r * 2.0f);
        break;
    case SHAPE_SPARK:
        gr.DrawLine(&pen, -r * 1.8f, 0.0f, r * 1.8f, 0.0f);
        break;
    case SHAPE_HEART: {
        GraphicsPath hp;
        hp.AddBezier(0.0f, r * 0.9f, -r * 1.6f, -r * 0.1f, -r * 0.8f, -r * 1.4f, 0.0f, -r * 0.5f);
        hp.AddBezier(0.0f, -r * 0.5f, r * 0.8f, -r * 1.4f, r * 1.6f, -r * 0.1f, 0.0f, r * 0.9f);
        gr.FillPath(&brush, &hp);
        break;
    }
    case SHAPE_PIXEL:
        gr.FillRectangle(&brush, -r, -r, r * 2.0f, r * 2.0f);
        break;
    }
    gr.Restore(state);
}

void draw_window_background(Graphics& gr, int w, int h) {
    if (g.en_gradient) {
        if (g.use_three_colors) {
            int mid = w / 2;
            LinearGradientBrush g1(Point(0, 0), Point(mid, h),
                                   to_gp(g.grad_c1, 255), to_gp(g.grad_c2, 255));
            LinearGradientBrush g2(Point(mid, 0), Point(w, h),
                                   to_gp(g.grad_c2, 255), to_gp(g.grad_c3, 255));
            gr.FillRectangle(&g1, 0, 0, mid, h);
            gr.FillRectangle(&g2, mid, 0, w - mid, h);
        } else {
            LinearGradientBrush g1(Point(0, 0), Point(w, h),
                                   to_gp(g.grad_c1, 255), to_gp(g.grad_c2, 255));
            gr.FillRectangle(&g1, 0, 0, w, h);
        }
    } else {
        SolidBrush solid(to_gp(g.grad_c1, 255));
        gr.FillRectangle(&solid, 0, 0, w, h);
    }
}

void draw_fallback_widget(Graphics& gr, float x, float y, float w, float h, BYTE alpha) {
    GraphicsPath card;
    add_rounded_rect_path(card, x, y, w, h, 24.0f);

    SolidBrush bg(Color(static_cast<BYTE>(alpha * 0.55f), 24, 28, 48));
    Pen border(Color(alpha, 196, 181, 253), 3.0f);
    gr.FillPath(&bg, &card);
    gr.DrawPath(&border, &card);

    SolidBrush face(Color(alpha, 248, 250, 252));
    gr.FillEllipse(&face, x + w * 0.24f, y + h * 0.24f, w * 0.52f, h * 0.44f);

    SolidBrush eye(Color(alpha, 30, 41, 59));
    gr.FillEllipse(&eye, x + w * 0.37f, y + h * 0.41f, w * 0.07f, h * 0.09f);
    gr.FillEllipse(&eye, x + w * 0.56f, y + h * 0.41f, w * 0.07f, h * 0.09f);
}

void sync_bg_particles(int width, int height) {
    int area_w = (std::max)(240, width);
    int area_h = (std::max)(200, height);
    float speed_factor = g.bg_speed / 40.0f;

    while (static_cast<int>(g.bg_particles.size()) < g.bg_count) {
        Particle p{};
        p.x = static_cast<float>(rand() % area_w);
        p.y = static_cast<float>(rand() % area_h);
        float dx = ((rand() % 100) / 100.0f - 0.5f) * 1.4f;
        float dy = ((rand() % 100) / 100.0f - 0.5f) * 1.4f;
        p.vx = dx * speed_factor;
        p.vy = dy * speed_factor;
        p.size = static_cast<float>((rand() % 4) + 3);
        p.angle = static_cast<float>(rand() % 360);
        p.spin = ((rand() % 100) / 100.0f - 0.5f) * 2.0f;
        p.color = g.bg_part_color;
        g.bg_particles.push_back(p);
    }
    if (static_cast<int>(g.bg_particles.size()) > g.bg_count) {
        g.bg_particles.resize(static_cast<size_t>(g.bg_count));
    }

    BYTE base_alpha = static_cast<BYTE>(std::clamp(g.bg_intensity * 2, 20, 230));
    for (auto& p : g.bg_particles) {
        p.color = g.bg_part_color;
        p.alpha = base_alpha;
    }
}

void init_overlay_particles() {
    int sw = (std::max)(800, static_cast<int>(GetSystemMetrics(SM_CXSCREEN)));
    int sh = (std::max)(600, static_cast<int>(GetSystemMetrics(SM_CYSCREEN)));
    g.overlay_particles.clear();
    int count = (std::max)(20, g.bg_count);
    for (int i = 0; i < count; ++i) {
        Particle p{};
        p.x = static_cast<float>(rand() % sw);
        p.y = static_cast<float>(rand() % sh);
        p.vx = ((rand() % 100) / 100.0f - 0.5f) * 0.8f;
        p.vy = 0.5f + ((rand() % 100) / 100.0f) * 1.0f;
        p.size = static_cast<float>((rand() % 4) + 3);
        p.angle = static_cast<float>(rand() % 360);
        p.spin = ((rand() % 100) / 100.0f - 0.5f) * 2.0f;
        p.alpha = static_cast<BYTE>(std::clamp(g.bg_intensity * 2, 25, 220));
        p.color = g.bg_part_color;
        g.overlay_particles.push_back(p);
    }
}

void spawn_cursor_particle_to(std::vector<Particle>& list, float x, float y, int burst_mult = 1) {
    if (list.size() > 360) return;

    float speed_factor = g.cur_speed / 45.0f;
    BYTE alpha = static_cast<BYTE>(std::clamp(static_cast<int>(g.cur_intensity * 2.4f), 30, 250));
    int total = g.cur_count * burst_mult;

    for (int i = 0; i < total; ++i) {
        Particle p{};
        p.x = x;
        p.y = y;
        float spread = burst_mult > 1 ? 5.2f : 2.6f;
        p.vx = (((rand() % 100) / 100.0f - 0.5f) * spread) * speed_factor;
        p.vy = (((rand() % 100) / 100.0f - 0.5f) * spread - 0.5f) * speed_factor;
        p.size = static_cast<float>((rand() % 4) + (burst_mult > 1 ? 3 : 2));
        p.angle = static_cast<float>(rand() % 360);
        p.spin = ((rand() % 100) / 100.0f - 0.5f) * 4.5f;
        p.max_life = burst_mult > 1 ? 52.0f : 40.0f;
        p.life = p.max_life;
        p.alpha = alpha;
        p.color = g.cur_color;
        list.push_back(p);
    }
}

void step_fading_particles(std::vector<Particle>& list) {
    for (size_t i = 0; i < list.size(); ) {
        auto& p = list[i];
        p.x += p.vx;
        p.y += p.vy;
        p.angle += p.spin;
        p.life -= 1.0f;
        if (p.life <= 0.0f) {
            list.erase(list.begin() + i);
        } else {
            ++i;
        }
    }
}

void update_particles(int width, int height) {
    if (g.game_mode) return;

    float bg_speed_factor = g.bg_speed / 40.0f;
    float wind_force = (g.bg_wind - 50) * 0.012f;
    g.anim_phase += 0.04f;

    if (g.widget_image && g.widget_frame_count > 1 && g.en_widget) {
        g.widget_frame_tick++;
        if (g.widget_frame_tick >= 6) {
            g.widget_frame_tick = 0;
            g.widget_frame_index = (g.widget_frame_index + 1) % g.widget_frame_count;
            g.widget_image->SelectActiveFrame(&g.widget_frame_dim, g.widget_frame_index);
        }
    }

    if (g.en_particles) {
        for (auto& p : g.bg_particles) {
            p.x += (p.vx + wind_force) * (0.35f + 0.65f * bg_speed_factor);
            p.y += p.vy * (0.35f + 0.65f * bg_speed_factor);
            p.angle += p.spin * bg_speed_factor;
            if (p.x < 0) p.x = static_cast<float>(width);
            if (p.x > width) p.x = 0.0f;
            if (p.y < 0) { p.y = 0.0f; p.vy = std::abs(p.vy); }
            if (p.y > height) { p.y = static_cast<float>(height); p.vy = -std::abs(p.vy); }
        }
    }

    step_fading_particles(g.cursor_particles);

    if (g.en_overlay || g.en_cursor_overlay || g.en_widget) {
        int sw = (std::max)(800, static_cast<int>(GetSystemMetrics(SM_CXSCREEN)));
        int sh = (std::max)(600, static_cast<int>(GetSystemMetrics(SM_CYSCREEN)));

        if (g.en_overlay) {
            for (auto& p : g.overlay_particles) {
                p.color = g.bg_part_color;
                p.alpha = static_cast<BYTE>(std::clamp(g.bg_intensity * 2, 25, 220));
                p.x += (p.vx + wind_force) * bg_speed_factor;
                p.y += p.vy * bg_speed_factor;
                p.angle += p.spin * bg_speed_factor;
                if (p.y > sh + 20) {
                    p.y = -15.0f;
                    p.x = static_cast<float>(rand() % sw);
                }
                if (p.x < 0) p.x = static_cast<float>(sw);
                if (p.x > sw) p.x = 0.0f;
            }
        }

        if (g.en_cursor_overlay && g.en_cursor) {
            POINT pt{};
            if (GetCursorPos(&pt)) {
                int dx = pt.x - g.last_screen_cursor.x;
                int dy = pt.y - g.last_screen_cursor.y;
                if (dx * dx + dy * dy >= 36) {
                    spawn_cursor_particle_to(g.overlay_cursor_particles,
                                             static_cast<float>(pt.x),
                                             static_cast<float>(pt.y));
                    g.last_screen_cursor = pt;
                }
            }
        }
        step_fading_particles(g.overlay_cursor_particles);
    }
}

void render_overlay() {
    if (g.game_mode) return;
    bool any_active = g.en_overlay || g.en_cursor_overlay || g.en_widget;
    if (!g.overlay_hwnd || !any_active) return;

    int sw = GetSystemMetrics(SM_CXSCREEN);
    int sh = GetSystemMetrics(SM_CYSCREEN);

    HDC screen_dc = GetDC(nullptr);
    HDC mem_dc = CreateCompatibleDC(screen_dc);

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = sw;
    bmi.bmiHeader.biHeight = -sh;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HBITMAP dib = CreateDIBSection(screen_dc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ old_bmp = SelectObject(mem_dc, dib);

    Graphics gr(mem_dc);
    gr.SetSmoothingMode(SmoothingModeAntiAlias);
    gr.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    gr.Clear(Color(0, 0, 0, 0));

    if (g.en_widget) {
        float opacity = std::clamp(g.widget_alpha / 100.0f, 0.05f, 1.0f);
        BYTE alpha_byte = static_cast<BYTE>(opacity * 255.0f);

        float pulse = g.en_widget_motion ? (1.0f + 0.025f * std::sin(g.anim_phase)) : 1.0f;
        float bob_y = g.en_widget_motion ? (6.0f * std::cos(g.anim_phase * 0.7f)) : 0.0f;

        float base_w = g.widget_image ? static_cast<float>(g.widget_image->GetWidth()) : 260.0f;
        float base_h = g.widget_image ? static_cast<float>(g.widget_image->GetHeight()) : 260.0f;
        float scale = (g.widget_scale / 100.0f) * (sw / 1920.0f * 0.45f + 0.55f) * pulse;
        float draw_w = (std::max)(48.0f, base_w * scale);
        float draw_h = (std::max)(48.0f, base_h * scale);

        float draw_x = (sw - draw_w) * (g.widget_x_pct / 100.0f);
        float draw_y = (sh - draw_h) * (g.widget_y_pct / 100.0f) + bob_y;

        if (g.widget_image) {
            ColorMatrix cm{
                1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                0.0f, 1.0f, 0.0f, 0.0f, 0.0f,
                0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
                0.0f, 0.0f, 0.0f, opacity, 0.0f,
                0.0f, 0.0f, 0.0f, 0.0f, 1.0f
            };
            ImageAttributes attrs;
            attrs.SetColorMatrix(&cm, ColorMatrixFlagsDefault, ColorAdjustTypeBitmap);
            RectF dst(draw_x, draw_y, draw_w, draw_h);
            gr.DrawImage(g.widget_image.get(), dst, 0, 0, base_w, base_h, UnitPixel, &attrs);
        } else {
            draw_fallback_widget(gr, draw_x, draw_y, draw_w, draw_h, alpha_byte);
        }
    }

    if (g.en_overlay) {
        for (const auto& p : g.overlay_particles) draw_shape(gr, p, g.shape, p.alpha);
    }

    if (g.en_cursor_overlay && g.en_cursor) {
        for (const auto& p : g.overlay_cursor_particles) {
            float t = p.life / p.max_life;
            BYTE a = static_cast<BYTE>(p.alpha * t);
            Particle scaled = p;
            scaled.size = (std::max)(1.5f, p.size * (0.4f + 0.6f * t));
            draw_shape(gr, scaled, g.shape, a);
        }
    }

    POINT pt_src{0, 0};
    POINT pt_dst{0, 0};
    SIZE sz{sw, sh};
    BLENDFUNCTION blend{};
    blend.BlendOp = AC_SRC_OVER;
    blend.SourceConstantAlpha = 255;
    blend.AlphaFormat = AC_SRC_ALPHA;

    UpdateLayeredWindow(g.overlay_hwnd, screen_dc, &pt_dst, &sz, mem_dc, &pt_src, 0, &blend, ULW_ALPHA);

    SelectObject(mem_dc, old_bmp);
    DeleteObject(dib);
    DeleteDC(mem_dc);
    ReleaseDC(nullptr, screen_dc);
}

void sync_overlay_visibility() {
    if (g.game_mode) {
        if (g.overlay_hwnd) ShowWindow(g.overlay_hwnd, SW_HIDE);
        return;
    }
    bool active = g.en_overlay || g.en_cursor_overlay || g.en_widget;
    if (active) {
        if (g.en_overlay && g.overlay_particles.empty()) init_overlay_particles();
        GetCursorPos(&g.last_screen_cursor);
        ShowWindow(g.overlay_hwnd, SW_SHOWNOACTIVATE);
        render_overlay();
    } else if (g.overlay_hwnd) {
        g.overlay_cursor_particles.clear();
        ShowWindow(g.overlay_hwnd, SW_HIDE);
    }
}

void refresh_all_controls() {
    HWND all[] = {
        g.chk_temp, g.chk_dns, g.chk_particles, g.chk_cursor, g.chk_widget,
        g.chk_overlay, g.chk_cursor_overlay, g.chk_game_mode, g.chk_widget_motion,
        g.chk_gradient, g.chk_three_colors
    };
    for (HWND h : all) {
        if (h) InvalidateRect(h, nullptr, FALSE);
    }
}

void set_game_mode(HWND hwnd, bool enable) {
    if (enable == g.game_mode) return;
    g.game_mode = enable;

    if (enable) {
        g.saved_particles = g.en_particles;
        g.saved_cursor = g.en_cursor;
        g.saved_widget = g.en_widget;
        g.saved_overlay = g.en_overlay;
        g.saved_cursor_overlay = g.en_cursor_overlay;

        g.en_particles = false;
        g.en_cursor = false;
        g.en_widget = false;
        g.en_overlay = false;
        g.en_cursor_overlay = false;

        g.bg_particles.clear();
        g.cursor_particles.clear();
        g.overlay_particles.clear();
        g.overlay_cursor_particles.clear();

        KillTimer(hwnd, 1);
        if (g.overlay_hwnd) ShowWindow(g.overlay_hwnd, SW_HIDE);
        ensure_tray_icon(hwnd);
        ShowWindow(hwnd, SW_HIDE);
        g.status_text = L"Игровой режим: эффекты отключены, окно в трее (0% CPU).";
    } else {
        g.en_particles = g.saved_particles;
        g.en_cursor = g.saved_cursor;
        g.en_widget = g.saved_widget;
        g.en_overlay = g.saved_overlay;
        g.en_cursor_overlay = g.saved_cursor_overlay;

        remove_tray_icon();
        ShowWindow(hwnd, SW_SHOW);
        SetForegroundWindow(hwnd);

        RECT rc{};
        GetClientRect(hwnd, &rc);
        sync_bg_particles(static_cast<int>(rc.right), static_cast<int>(rc.bottom));
        SetTimer(hwnd, 1, 16, nullptr);
        sync_overlay_visibility();
        g.status_text = L"Игровой режим выключен. Эффекты восстановлены.";
    }

    refresh_all_controls();
    InvalidateRect(hwnd, nullptr, FALSE);
}

void update_tab_visibility() {
    ShowWindow(g.btn_run_clean, (g.current_tab == TAB_TEMP || g.current_tab == TAB_DNS) ? SW_SHOW : SW_HIDE);

    bool p_tab = (g.current_tab == TAB_PARTICLES);
    ShowWindow(g.cmb_shape, p_tab ? SW_SHOW : SW_HIDE);
    ShowWindow(g.trk_bg_count, p_tab ? SW_SHOW : SW_HIDE);
    ShowWindow(g.trk_bg_intensity, p_tab ? SW_SHOW : SW_HIDE);
    ShowWindow(g.trk_bg_speed, p_tab ? SW_SHOW : SW_HIDE);
    ShowWindow(g.trk_bg_wind, p_tab ? SW_SHOW : SW_HIDE);
    ShowWindow(g.btn_bg_part_color, p_tab ? SW_SHOW : SW_HIDE);

    bool c_tab = (g.current_tab == TAB_CURSOR);
    ShowWindow(g.trk_cur_count, c_tab ? SW_SHOW : SW_HIDE);
    ShowWindow(g.trk_cur_intensity, c_tab ? SW_SHOW : SW_HIDE);
    ShowWindow(g.trk_cur_speed, c_tab ? SW_SHOW : SW_HIDE);
    ShowWindow(g.btn_cur_color, c_tab ? SW_SHOW : SW_HIDE);

    bool t_tab = (g.current_tab == TAB_THEME);
    ShowWindow(g.chk_gradient, t_tab ? SW_SHOW : SW_HIDE);
    ShowWindow(g.chk_three_colors, t_tab ? SW_SHOW : SW_HIDE);
    ShowWindow(g.btn_grad_c1, t_tab ? SW_SHOW : SW_HIDE);
    ShowWindow(g.btn_grad_c2, t_tab ? SW_SHOW : SW_HIDE);
    ShowWindow(g.btn_grad_c3, (t_tab && g.use_three_colors) ? SW_SHOW : SW_HIDE);
    ShowWindow(g.btn_tab_color, t_tab ? SW_SHOW : SW_HIDE);

    bool w_tab = (g.current_tab == TAB_WIDGET);
    ShowWindow(g.btn_widget_browse, w_tab ? SW_SHOW : SW_HIDE);
    ShowWindow(g.chk_widget_motion, w_tab ? SW_SHOW : SW_HIDE);
    ShowWindow(g.trk_widget_x, w_tab ? SW_SHOW : SW_HIDE);
    ShowWindow(g.trk_widget_y, w_tab ? SW_SHOW : SW_HIDE);
    ShowWindow(g.trk_widget_scale, w_tab ? SW_SHOW : SW_HIDE);
    ShowWindow(g.trk_widget_alpha, w_tab ? SW_SHOW : SW_HIDE);
}

void execute_optimization(HWND hwnd) {
    std::wstring msg;
    if (g.current_tab == TAB_TEMP) {
        if (!g.en_temp) {
            msg = L"Сначала включи галочку «Очистка TEMP» слева.";
        } else {
            wchar_t temp_buf[MAX_PATH]{};
            if (GetTempPathW(MAX_PATH, temp_buf) > 0) {
                auto stats = clean_temp_dir(fs::path(temp_buf));
                msg = L"Очистка TEMP: удалено " + std::to_wstring(stats.files_deleted) +
                      L" файлов (" + format_mb(stats.bytes_freed) + L"), пропущено " +
                      std::to_wstring(stats.skipped) + L".";
            }
        }
    } else if (g.current_tab == TAB_DNS) {
        if (!g.en_dns) {
            msg = L"Сначала включи галочку «Сброс DNS» слева.";
        } else {
            int rc = run_cmd(L"ipconfig /flushdns");
            msg = (rc == 0) ? L"DNS-кэш успешно сброшен." : L"Ошибка сброса DNS.";
        }
    }
    g.status_text = msg;
    InvalidateRect(hwnd, nullptr, FALSE);
}

HWND make_trackbar(HWND parent, int id, int y, int min_v, int max_v, int val) {
    HWND h = CreateWindowW(TRACKBAR_CLASSW, L"",
                           WS_CHILD | TBS_HORZ | TBS_NOTICKS,
                           270, y, 250, 28, parent, (HMENU)(INT_PTR)id, nullptr, nullptr);
    SendMessageW(h, TBM_SETRANGE, TRUE, MAKELPARAM(min_v, max_v));
    SendMessageW(h, TBM_SETPOS, TRUE, val);
    return h;
}

HWND make_smooth_button(HWND parent, int id, const wchar_t* text, int x, int y, int w, int h) {
    return CreateWindowW(L"BUTTON", text, WS_CHILD | BS_OWNERDRAW,
                         x, y, w, h, parent, (HMENU)(INT_PTR)id, nullptr, nullptr);
}

HWND make_smooth_checkbox(HWND parent, int id, const wchar_t* text, int x, int y, int w, int h, bool visible = true) {
    DWORD style = WS_CHILD | BS_OWNERDRAW | (visible ? WS_VISIBLE : 0);
    return CreateWindowW(L"BUTTON", text, style, x, y, w, h, parent, (HMENU)(INT_PTR)id, nullptr, nullptr);
}

bool get_checkbox_state(int id, std::wstring& label) {
    switch (id) {
    case ID_CHK_TEMP: label = L""; return g.en_temp;
    case ID_CHK_DNS: label = L""; return g.en_dns;
    case ID_CHK_PARTICLES: label = L""; return g.en_particles;
    case ID_CHK_CURSOR: label = L""; return g.en_cursor;
    case ID_CHK_WIDGET: label = L""; return g.en_widget;
    case ID_CHK_OVERLAY: label = L"Оверлей частиц на ПК"; return g.en_overlay;
    case ID_CHK_CURSOR_OVERLAY: label = L"След курсора на ПК"; return g.en_cursor_overlay;
    case ID_CHK_GAME_MODE: label = L"Игровой режим (в трей)"; return g.game_mode;
    case ID_CHK_WIDGET_MOTION: label = L"Пульс и покачивание"; return g.en_widget_motion;
    case ID_CHK_GRADIENT: label = L"Включить градиент"; return g.en_gradient;
    case ID_CHK_THREE_COLORS: label = L"3 цвета (иначе 2)"; return g.use_three_colors;
    default: label = L""; return false;
    }
}

void get_tab_details(TabId tab, std::wstring& title, std::wstring& short_desc, std::wstring& full_desc) {
    switch (tab) {
    case TAB_TEMP:
        title = L"Очистка TEMP";
        short_desc = L"Удаляет безопасные временные файлы текущего пользователя.";
        full_desc = L"Описание: сканирует каталог %TEMP% и удаляет неиспользуемые файлы кэша и установщиков.";
        break;
    case TAB_DNS:
        title = L"Сброс DNS-кэша";
        short_desc = L"Выполняет ipconfig /flushdns для обновления сетевого кэша.";
        full_desc = L"Описание: очищает локальный кэш доменных имён Windows.";
        break;
    case TAB_PARTICLES:
        title = L"Частицы (фон)";
        short_desc = L"8 форм, ветер, количество, скорость и цвет.";
        full_desc = L"Описание: фоновые частицы и клик-сквозной оверлей. В Игровом режиме уходит в трей.";
        break;
    case TAB_CURSOR:
        title = L"Частицы за курсором";
        short_desc = L"След и вспышка при клике в окне и на ПК.";
        full_desc = L"Описание: мягкий след за курсором и разлёт при клике.";
        break;
    case TAB_THEME:
        title = L"Градиент и вкладки";
        short_desc = L"Постоянный градиент из 2–3 цветов и цвет кнопок слева.";
        full_desc = L"Описание: задаёт единый фон окна и цвет кнопок навигации.";
        break;
    case TAB_WIDGET:
        title = L"Виджет на ПК";
        short_desc = L"Своя картинка или GIF, пульс и покачивание.";
        full_desc = L"Описание: выводит картинку/GIF поверх ПК с пропуском кликов. Ctrl+Alt+H скрывает оверлей.";
        break;
    }
}

std::wstring get_button_text(int ctl_id) {
    switch (ctl_id) {
    case ID_BTN_RUN_CLEAN: return L"Запустить";
    case ID_BTN_BG_PART_COLOR: return L"Цвет частиц...";
    case ID_BTN_CUR_COLOR: return L"Цвет следа...";
    case ID_BTN_GRAD_C1: return L"Цвет 1...";
    case ID_BTN_GRAD_C2: return L"Цвет 2...";
    case ID_BTN_GRAD_C3: return L"Цвет 3...";
    case ID_BTN_TAB_COLOR: return L"Цвет вкладок...";
    case ID_BTN_WIDGET_BROWSE: return L"Выбрать картинку...";
    default: return L"";
    }
}

LRESULT CALLBACK OverlayProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_DESTROY) return 0;
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        g.main_hwnd = hwnd;
        apply_modern_frame(hwnd);
        srand(static_cast<unsigned>(time(nullptr)));
        RegisterHotKey(hwnd, ID_HOTKEY_TOGGLE_OVERLAY, MOD_CONTROL | MOD_ALT, 'H');

        g.hfont_title = CreateFontW(26, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                    CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        g.hfont_normal = CreateFontW(18, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                     DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                     CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        g.hfont_small = CreateFontW(15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                    CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");

        int nav_ids[6] = {
            ID_NAV_TEMP, ID_NAV_DNS, ID_NAV_PARTICLES, ID_NAV_CURSOR, ID_NAV_THEME, ID_NAV_WIDGET
        };

        for (int i = 0; i < 6; ++i) {
            int y = 68 + i * 44;
            g.nav_btns[i] = CreateWindowW(
                L"BUTTON", g.nav_labels[i],
                WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                16, y, 162, 36, hwnd, (HMENU)(INT_PTR)nav_ids[i], nullptr, nullptr);
        }

        g.chk_temp = make_smooth_checkbox(hwnd, ID_CHK_TEMP, L"", 192, 75, 24, 24);
        g.chk_dns = make_smooth_checkbox(hwnd, ID_CHK_DNS, L"", 192, 119, 24, 24);
        g.chk_particles = make_smooth_checkbox(hwnd, ID_CHK_PARTICLES, L"", 192, 163, 24, 24);
        g.chk_cursor = make_smooth_checkbox(hwnd, ID_CHK_CURSOR, L"", 192, 207, 24, 24);
        g.chk_widget = make_smooth_checkbox(hwnd, ID_CHK_WIDGET, L"", 192, 295, 24, 24);

        g.chk_overlay = make_smooth_checkbox(hwnd, ID_CHK_OVERLAY, L"Оверлей частиц на ПК", 16, 344, 214, 26);
        g.chk_cursor_overlay = make_smooth_checkbox(hwnd, ID_CHK_CURSOR_OVERLAY, L"След курсора на ПК", 16, 374, 214, 26);
        g.chk_game_mode = make_smooth_checkbox(hwnd, ID_CHK_GAME_MODE, L"Игровой режим (в трей)", 16, 406, 214, 28);

        g.btn_run_clean = make_smooth_button(hwnd, ID_BTN_RUN_CLEAN, L"Запустить", 270, 175, 190, 42);

        g.cmb_shape = CreateWindowW(
            L"COMBOBOX", L"", WS_CHILD | CBS_DROPDOWNLIST | WS_VSCROLL,
            270, 134, 230, 220, hwnd, (HMENU)ID_CMB_SHAPE, nullptr, nullptr);
        const wchar_t* shapes[] = {
            L"Кружочки", L"Снежинки", L"Звёздочки", L"Ромбы",
            L"Кольца", L"Искры", L"Сердца", L"Пиксели"
        };
        for (const wchar_t* s : shapes) {
            SendMessageW(g.cmb_shape, CB_ADDSTRING, 0, (LPARAM)s);
        }
        SendMessageW(g.cmb_shape, CB_SETCURSEL, 0, 0);
        SendMessageW(g.cmb_shape, WM_SETFONT, (WPARAM)g.hfont_small, TRUE);

        g.trk_bg_count = make_trackbar(hwnd, ID_TRK_BG_COUNT, 182, 10, 140, g.bg_count);
        g.trk_bg_intensity = make_trackbar(hwnd, ID_TRK_BG_INTENSITY, 224, 10, 100, g.bg_intensity);
        g.trk_bg_speed = make_trackbar(hwnd, ID_TRK_BG_SPEED, 266, 5, 100, g.bg_speed);
        g.trk_bg_wind = make_trackbar(hwnd, ID_TRK_BG_WIND, 308, 0, 100, g.bg_wind);

        g.btn_bg_part_color = make_smooth_button(hwnd, ID_BTN_BG_PART_COLOR, L"Цвет частиц...", 270, 348, 180, 34);

        g.trk_cur_count = make_trackbar(hwnd, ID_TRK_CUR_COUNT, 165, 1, 12, g.cur_count);
        g.trk_cur_intensity = make_trackbar(hwnd, ID_TRK_CUR_INTENSITY, 218, 10, 100, g.cur_intensity);
        g.trk_cur_speed = make_trackbar(hwnd, ID_TRK_CUR_SPEED, 271, 5, 100, g.cur_speed);
        g.btn_cur_color = make_smooth_button(hwnd, ID_BTN_CUR_COLOR, L"Цвет следа...", 270, 325, 180, 34);

        g.chk_gradient = make_smooth_checkbox(hwnd, ID_CHK_GRADIENT, L"Включить градиент", 270, 145, 230, 30, false);
        g.chk_three_colors = make_smooth_checkbox(hwnd, ID_CHK_THREE_COLORS, L"3 цвета (иначе 2)", 270, 182, 230, 30, false);

        g.btn_grad_c1 = make_smooth_button(hwnd, ID_BTN_GRAD_C1, L"Цвет 1...", 270, 228, 150, 36);
        g.btn_grad_c2 = make_smooth_button(hwnd, ID_BTN_GRAD_C2, L"Цвет 2...", 435, 228, 150, 36);
        g.btn_grad_c3 = make_smooth_button(hwnd, ID_BTN_GRAD_C3, L"Цвет 3...", 270, 276, 150, 36);
        g.btn_tab_color = make_smooth_button(hwnd, ID_BTN_TAB_COLOR, L"Цвет вкладок...", 435, 276, 150, 36);

        g.btn_widget_browse = make_smooth_button(hwnd, ID_BTN_WIDGET_BROWSE, L"Выбрать картинку...", 270, 134, 220, 34);
        g.chk_widget_motion = make_smooth_checkbox(hwnd, ID_CHK_WIDGET_MOTION, L"Пульс и покачивание", 505, 136, 220, 30, false);

        g.trk_widget_x = make_trackbar(hwnd, ID_TRK_WIDGET_X, 185, 0, 100, g.widget_x_pct);
        g.trk_widget_y = make_trackbar(hwnd, ID_TRK_WIDGET_Y, 230, 0, 100, g.widget_y_pct);
        g.trk_widget_scale = make_trackbar(hwnd, ID_TRK_WIDGET_SCALE, 275, 20, 200, g.widget
