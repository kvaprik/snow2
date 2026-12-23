#include <windows.h>
#include <commdlg.h>
#include <commctrl.h>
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

    ID_BTN_RUN_CLEAN = 301,

    ID_CMB_SHAPE = 401,
    ID_TRK_BG_COUNT,
    ID_TRK_BG_INTENSITY,
    ID_TRK_BG_SPEED,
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

    ID_CMB_WIDGET_PRESET = 480,
    ID_BTN_WIDGET_BROWSE,
    ID_TRK_WIDGET_X,
    ID_TRK_WIDGET_Y,
    ID_TRK_WIDGET_SCALE,
    ID_TRK_WIDGET_ALPHA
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
    SHAPE_DIAMOND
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
    COLORREF bg_part_color = RGB(147, 197, 253);

    int cur_count = 3;
    int cur_intensity = 85;
    int cur_speed = 50;
    COLORREF cur_color = RGB(196, 181, 253);

    int widget_preset = 1; // 0 = свой файл, 1..4 = assets/*.png
    int widget_x_pct = 78;
    int widget_y_pct = 62;
    int widget_scale = 65;
    int widget_alpha = 90;
    std::wstring widget_custom_path;
    std::unique_ptr<Image> widget_image;

    POINT last_screen_cursor{ -9999, -9999 };
    std::wstring status_text = L"Готово. Выбери раздел слева.";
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

    HWND btn_run_clean = nullptr;

    HWND cmb_shape = nullptr;
    HWND trk_bg_count = nullptr;
    HWND trk_bg_intensity = nullptr;
    HWND trk_bg_speed = nullptr;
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

    HWND cmb_widget_preset = nullptr;
    HWND btn_widget_browse = nullptr;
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

fs::path exe_dir() {
    wchar_t buf[MAX_PATH]{};
    if (GetModuleFileNameW(nullptr, buf, MAX_PATH) > 0) {
        return fs::path(buf).parent_path();
    }
    return fs::current_path();
}

bool load_widget_image() {
    fs::path target;
    if (g.widget_preset == 0) {
        if (g.widget_custom_path.empty()) return false;
        target = g.widget_custom_path;
    } else {
        const wchar_t* names[] = { L"", L"anime.png", L"cat.png", L"dog.png", L"fox.png" };
        fs::path base = exe_dir();
        std::vector<fs::path> candidates = {
            base / L"assets" / names[g.widget_preset],
            base.parent_path() / L"assets" / names[g.widget_preset],
            fs::current_path() / L"assets" / names[g.widget_preset]
        };
        std::error_code ec;
        for (const auto& c : candidates) {
            if (fs::exists(c, ec)) {
                target = c;
                break;
            }
        }
        if (target.empty()) {
            g.widget_image.reset();
            g.status_text = L"assets/*.png не найден — показан мягкий встроенный силуэт (или выбери свой файл).";
            return false;
        }
    }

    auto img = std::make_unique<Image>(target.c_str(), FALSE);
    if (!img || img->GetLastStatus() != Ok || img->GetWidth() == 0) {
        g.widget_image.reset();
        g.status_text = L"Не удалось загрузить картинку виджета.";
        return false;
    }
    g.widget_image = std::move(img);
    g.status_text = L"Загружен виджет: " + target.filename().wstring();
    return true;
}

void browse_widget_image(HWND hwnd) {
    wchar_t file_buf[MAX_PATH]{};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = L"Изображения (*.png;*.jpg;*.jpeg;*.bmp)\0*.png;*.jpg;*.jpeg;*.bmp\0Все файлы (*.*)\0*.*\0";
    ofn.lpstrFile = file_buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameW(&ofn)) {
        g.widget_custom_path = file_buf;
        g.widget_preset = 0;
        SendMessageW(g.cmb_widget_preset, CB_SETCURSEL, 0, 0);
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
    Pen pen(col, (std::max)(1.0f, p.size * 0.22f));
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

    COLORREF accent = (g.widget_preset == 1) ? RGB(244, 114, 182) :
                      (g.widget_preset == 2) ? RGB(125, 211, 252) :
                      (g.widget_preset == 3) ? RGB(251, 191, 36) : RGB(251, 146, 60);

    SolidBrush bg(Color(static_cast<BYTE>(alpha * 0.55f), 24, 28, 48));
    Pen border(to_gp(accent, alpha), 3.0f);
    gr.FillPath(&bg, &card);
    gr.DrawPath(&border, &card);

    // Ушки / силуэт для животного или аниме-девочки
    SolidBrush ear(to_gp(accent, static_cast<BYTE>(alpha * 0.85f)));
    PointF left_ear[3]  = { {x + w * 0.22f, y + h * 0.34f}, {x + w * 0.30f, y + h * 0.10f}, {x + w * 0.42f, y + h * 0.30f} };
    PointF right_ear[3] = { {x + w * 0.58f, y + h * 0.30f}, {x + w * 0.70f, y + h * 0.10f}, {x + w * 0.78f, y + h * 0.34f} };
    gr.FillPolygon(&ear, left_ear, 3);
    gr.FillPolygon(&ear, right_ear, 3);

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

void spawn_cursor_particle_to(std::vector<Particle>& list, float x, float y) {
    if (list.size() > 320) return;

    float speed_factor = g.cur_speed / 45.0f;
    BYTE alpha = static_cast<BYTE>(std::clamp(static_cast<int>(g.cur_intensity * 2.4f), 30, 250));

    for (int i = 0; i < g.cur_count; ++i) {
        Particle p{};
        p.x = x;
        p.y = y;
        p.vx = (((rand() % 100) / 100.0f - 0.5f) * 2.6f) * speed_factor;
        p.vy = (((rand() % 100) / 100.0f - 0.5f) * 2.6f - 0.5f) * speed_factor;
        p.size = static_cast<float>((rand() % 4) + 2);
        p.angle = static_cast<float>(rand() % 360);
        p.spin = ((rand() % 100) / 100.0f - 0.5f) * 4.5f;
        p.max_life = 40.0f;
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
    float bg_speed_factor = g.bg_speed / 40.0f;
    if (g.en_particles) {
        for (auto& p : g.bg_particles) {
            p.x += p.vx * (0.35f + 0.65f * bg_speed_factor);
            p.y += p.vy * (0.35f + 0.65f * bg_speed_factor);
            p.angle += p.spin * bg_speed_factor;
            if (p.x < 0) { p.x = 0.0f; p.vx = std::abs(p.vx); }
            if (p.x > width) { p.x = static_cast<float>(width); p.vx = -std::abs(p.vx); }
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
                p.x += p.vx * bg_speed_factor;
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

        float base_w = g.widget_image ? static_cast<float>(g.widget_image->GetWidth()) : 260.0f;
        float base_h = g.widget_image ? static_cast<float>(g.widget_image->GetHeight()) : 260.0f;
        float scale = (g.widget_scale / 100.0f) * (sw / 1920.0f * 0.45f + 0.55f);
        float draw_w = (std::max)(48.0f, base_w * scale);
        float draw_h = (std::max)(48.0f, base_h * scale);

        float draw_x = (sw - draw_w) * (g.widget_x_pct / 100.0f);
        float draw_y = (sh - draw_h) * (g.widget_y_pct / 100.0f);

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
        for (const auto& p : g.overlay_particles) {
            draw_shape(gr, p, g.shape, p.alpha);
        }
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
    bool active = g.en_overlay || g.en_cursor_overlay || g.en_widget;
    if (active) {
        if (g.en_overlay && g.overlay_particles.empty()) {
            init_overlay_particles();
        }
        GetCursorPos(&g.last_screen_cursor);
        ShowWindow(g.overlay_hwnd, SW_SHOWNOACTIVATE);
        render_overlay();
    } else if (g.overlay_hwnd) {
        g.overlay_cursor_particles.clear();
        ShowWindow(g.overlay_hwnd, SW_HIDE);
    }
}

void update_tab_visibility() {
    ShowWindow(g.btn_run_clean, (g.current_tab == TAB_TEMP || g.current_tab == TAB_DNS) ? SW_SHOW : SW_HIDE);

    bool p_tab = (g.current_tab == TAB_PARTICLES);
    ShowWindow(g.cmb_shape, p_tab ? SW_SHOW : SW_HIDE);
    ShowWindow(g.trk_bg_count, p_tab ? SW_SHOW : SW_HIDE);
    ShowWindow(g.trk_bg_intensity, p_tab ? SW_SHOW : SW_HIDE);
    ShowWindow(g.trk_bg_speed, p_tab ? SW_SHOW : SW_HIDE);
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
    ShowWindow(g.cmb_widget_preset, w_tab ? SW_SHOW : SW_HIDE);
    ShowWindow(g.btn_widget_browse, w_tab ? SW_SHOW : SW_HIDE);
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

void get_tab_details(TabId tab, std::wstring& title, std::wstring& short_desc, std::wstring& full_desc) {
    switch (tab) {
    case TAB_TEMP:
        title = L"Очистка TEMP";
        short_desc = L"Удаляет безопасные временные файлы текущего пользователя.";
        full_desc = L"Описание: сканирует каталог %TEMP% и удаляет неиспользуемые файлы кэша и установщиков. "
                    L"Открытые системой или программами файлы пропускаются без риска сбоя.";
        break;
    case TAB_DNS:
        title = L"Сброс DNS-кэша";
        short_desc = L"Выполняет ipconfig /flushdns для обновления сетевого кэша.";
        full_desc = L"Описание: очищает локальный кэш доменных имён Windows. Полезно, если сайты "
                    L"открываются со старым адресом или после смены DNS-сервера / VPN.";
        break;
    case TAB_PARTICLES:
        title = L"Частицы (фон)";
        short_desc = L"Форма, количество, интенсивность, скорость и цвет.";
        full_desc = L"Описание: настраивает фоновую анимацию внутри окна и (при включённом оверлее) "
                    L"поверх всего рабочего стола. Галочка слева включает или отключает эффект.";
        break;
    case TAB_CURSOR:
        title = L"Частицы за курсором";
        short_desc = L"След в окне и опция вывода поверх всего ПК.";
        full_desc = L"Описание: создаёт мягкий след за указателем мыши в выбранной форме. "
                    L"Оверлей курсора работает поверх других окон и не перехватывает клики.";
        break;
    case TAB_THEME:
        title = L"Градиент и вкладки";
        short_desc = L"Постоянный градиент из 2–3 цветов и цвет кнопок слева.";
        full_desc = L"Описание: задаёт единый фон для окна и боковой панели без авто-переливания, "
                    L"а также позволяет подобрать цвет для скруглённых кнопок навигации.";
        break;
    case TAB_WIDGET:
        title = L"Виджет на ПК";
        short_desc = L"Картинка персонажа или животного поверх рабочего стола.";
        full_desc = L"Описание: выводит PNG/JPG-картинку поверх экрана с пропуском кликов. "
                    L"Пресеты берутся из папки assets/ рядом с winclean.exe, либо выбери свой файл.";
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
        srand(static_cast<unsigned>(time(nullptr)));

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

        g.chk_temp = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                   192, 75, 22, 22, hwnd, (HMENU)ID_CHK_TEMP, nullptr, nullptr);
        g.chk_dns = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                  192, 119, 22, 22, hwnd, (HMENU)ID_CHK_DNS, nullptr, nullptr);
        g.chk_particles = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                        192, 163, 22, 22, hwnd, (HMENU)ID_CHK_PARTICLES, nullptr, nullptr);
        g.chk_cursor = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                     192, 207, 22, 22, hwnd, (HMENU)ID_CHK_CURSOR, nullptr, nullptr);
        g.chk_widget = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                     192, 295, 22, 22, hwnd, (HMENU)ID_CHK_WIDGET, nullptr, nullptr);

        g.chk_overlay = CreateWindowW(L"BUTTON", L"Оверлей частиц на ПК", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                      16, 354, 212, 24, hwnd, (HMENU)ID_CHK_OVERLAY, nullptr, nullptr);
        g.chk_cursor_overlay = CreateWindowW(L"BUTTON", L"След курсора на ПК", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                             16, 384, 212, 24, hwnd, (HMENU)ID_CHK_CURSOR_OVERLAY, nullptr, nullptr);

        SendMessageW(g.chk_temp, BM_SETCHECK, BST_CHECKED, 0);
        SendMessageW(g.chk_dns, BM_SETCHECK, BST_CHECKED, 0);
        SendMessageW(g.chk_particles, BM_SETCHECK, BST_CHECKED, 0);
        SendMessageW(g.chk_cursor, BM_SETCHECK, BST_CHECKED, 0);
        SendMessageW(g.chk_widget, BM_SETCHECK, BST_UNCHECKED, 0);
        SendMessageW(g.chk_overlay, BM_SETCHECK, BST_UNCHECKED, 0);
        SendMessageW(g.chk_cursor_overlay, BM_SETCHECK, BST_UNCHECKED, 0);

        SendMessageW(g.chk_overlay, WM_SETFONT, (WPARAM)g.hfont_small, TRUE);
        SendMessageW(g.chk_cursor_overlay, WM_SETFONT, (WPARAM)g.hfont_small, TRUE);

        g.btn_run_clean = make_smooth_button(hwnd, ID_BTN_RUN_CLEAN, L"Запустить", 270, 175, 190, 42);

        g.cmb_shape = CreateWindowW(
            L"COMBOBOX", L"", WS_CHILD | CBS_DROPDOWNLIST | WS_VSCROLL,
            270, 142, 230, 160, hwnd, (HMENU)ID_CMB_SHAPE, nullptr, nullptr);
        SendMessageW(g.cmb_shape, CB_ADDSTRING, 0, (LPARAM)L"Кружочки");
        SendMessageW(g.cmb_shape, CB_ADDSTRING, 0, (LPARAM)L"Снежинки");
        SendMessageW(g.cmb_shape, CB_ADDSTRING, 0, (LPARAM)L"Звёздочки");
        SendMessageW(g.cmb_shape, CB_ADDSTRING, 0, (LPARAM)L"Ромбы");
        SendMessageW(g.cmb_shape, CB_SETCURSEL, 0, 0);
        SendMessageW(g.cmb_shape, WM_SETFONT, (WPARAM)g.hfont_small, TRUE);

        g.trk_bg_count = make_trackbar(hwnd, ID_TRK_BG_COUNT, 195, 10, 140, g.bg_count);
        g.trk_bg_intensity = make_trackbar(hwnd, ID_TRK_BG_INTENSITY, 245, 10, 100, g.bg_intensity);
        g.trk_bg_speed = make_trackbar(hwnd, ID_TRK_BG_SPEED, 295, 5, 100, g.bg_speed);

        g.btn_bg_part_color = make_smooth_button(hwnd, ID_BTN_BG_PART_COLOR, L"Цвет частиц...", 270, 336, 180, 34);

        g.trk_cur_count = make_trackbar(hwnd, ID_TRK_CUR_COUNT, 165, 1, 12, g.cur_count);
        g.trk_cur_intensity = make_trackbar(hwnd, ID_TRK_CUR_INTENSITY, 218, 10, 100, g.cur_intensity);
        g.trk_cur_speed = make_trackbar(hwnd, ID_TRK_CUR_SPEED, 271, 5, 100, g.cur_speed);

        g.btn_cur_color = make_smooth_button(hwnd, ID_BTN_CUR_COLOR, L"Цвет следа...", 270, 325, 180, 34);

        g.chk_gradient = CreateWindowW(
            L"BUTTON", L"Включить градиент", WS_CHILD | BS_AUTOCHECKBOX,
            270, 145, 220, 28, hwnd, (HMENU)ID_CHK_GRADIENT, nullptr, nullptr);
        g.chk_three_colors = CreateWindowW(
            L"BUTTON", L"3 цвета (иначе 2)", WS_CHILD | BS_AUTOCHECKBOX,
            270, 180, 220, 28, hwnd, (HMENU)ID_CHK_THREE_COLORS, nullptr, nullptr);

        SendMessageW(g.chk_gradient, BM_SETCHECK, BST_CHECKED, 0);
        SendMessageW(g.chk_three_colors, BM_SETCHECK, BST_CHECKED, 0);
        SendMessageW(g.chk_gradient, WM_SETFONT, (WPARAM)g.hfont_normal, TRUE);
        SendMessageW(g.chk_three_colors, WM_SETFONT, (WPARAM)g.hfont_small, TRUE);

        g.btn_grad_c1 = make_smooth_button(hwnd, ID_BTN_GRAD_C1, L"Цвет 1...", 270, 228, 150, 36);
        g.btn_grad_c2 = make_smooth_button(hwnd, ID_BTN_GRAD_C2, L"Цвет 2...", 435, 228, 150, 36);
        g.btn_grad_c3 = make_smooth_button(hwnd, ID_BTN_GRAD_C3, L"Цвет 3...", 270, 276, 150, 36);
        g.btn_tab_color = make_smooth_button(hwnd, ID_BTN_TAB_COLOR, L"Цвет вкладок...", 435, 276, 150, 36);

        g.cmb_widget_preset = CreateWindowW(
            L"COMBOBOX", L"", WS_CHILD | CBS_DROPDOWNLIST | WS_VSCROLL,
            270, 138, 220, 160, hwnd, (HMENU)ID_CMB_WIDGET_PRESET, nullptr, nullptr);
        SendMessageW(g.cmb_widget_preset, CB_ADDSTRING, 0, (LPARAM)L"Своя картинка");
        SendMessageW(g.cmb_widget_preset, CB_ADDSTRING, 0, (LPARAM)L"Аниме-девочка (assets)");
        SendMessageW(g.cmb_widget_preset, CB_ADDSTRING, 0, (LPARAM)L"Кот (assets)");
        SendMessageW(g.cmb_widget_preset, CB_ADDSTRING, 0, (LPARAM)L"Пёс (assets)");
        SendMessageW(g.cmb_widget_preset, CB_ADDSTRING, 0, (LPARAM)L"Лиса (assets)");
        SendMessageW(g.cmb_widget_preset, CB_SETCURSEL, g.widget_preset, 0);
        SendMessageW(g.cmb_widget_preset, WM_SETFONT, (WPARAM)g.hfont_small, TRUE);

        g.btn_widget_browse = make_smooth_button(hwnd, ID_BTN_WIDGET_BROWSE, L"Выбрать картинку...", 502, 137, 175, 32);

        g.trk_widget_x = make_trackbar(hwnd, ID_TRK_WIDGET_X, 185, 0, 100, g.widget_x_pct);
        g.trk_widget_y = make_trackbar(hwnd, ID_TRK_WIDGET_Y, 230, 0, 100, g.widget_y_pct);
        g.trk_widget_scale = make_trackbar(hwnd, ID_TRK_WIDGET_SCALE, 275, 20, 200, g.widget_scale);
        g.trk_widget_alpha = make_trackbar(hwnd, ID_TRK_WIDGET_ALPHA, 320, 10, 100, g.widget_alpha);

        WNDCLASSW owc{};
        owc.lpfnWndProc = OverlayProc;
        owc.hInstance = GetModuleHandleW(nullptr);
        owc.lpszClassName = L"WinCleanScreenOverlay";
        RegisterClassW(&owc);

        g.overlay_hwnd = CreateWindowExW(
            WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
            L"WinCleanScreenOverlay", L"", WS_POPUP,
            0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN),
            nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);

        load_widget_image();

        RECT rc{};
        GetClientRect(hwnd, &rc);
        sync_bg_particles(static_cast<int>(rc.right), static_cast<int>(rc.bottom));
        update_tab_visibility();

        SetTimer(hwnd, 1, 16, nullptr);
        return 0;
    }

    case WM_ERASEBKGND:
        return 1;

    case WM_DRAWITEM: {
        auto* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        bool is_nav = (dis->CtlID >= ID_NAV_TEMP && dis->CtlID <= ID_NAV_WIDGET);
        bool is_btn = (dis->CtlID == ID_BTN_RUN_CLEAN ||
                       dis->CtlID == ID_BTN_BG_PART_COLOR ||
                       dis->CtlID == ID_BTN_CUR_COLOR ||
                       (dis->CtlID >= ID_BTN_GRAD_C1 && dis->CtlID <= ID_BTN_TAB_COLOR) ||
                       dis->CtlID == ID_BTN_WIDGET_BROWSE);

        if (is_nav || is_btn) {
            int idx = is_nav ? static_cast<int>(dis->CtlID - ID_NAV_TEMP) : -1;
            bool active = is_nav && (static_cast<int>(g.current_tab) == idx);

            RECT parent_rc{};
            GetClientRect(hwnd, &parent_rc);
            int pw = static_cast<int>(parent_rc.right);
            int ph = static_cast<int>(parent_rc.bottom);

            POINT top_left{ dis->rcItem.left, dis->rcItem.top };
            MapWindowPoints(dis->hwndItem, hwnd, &top_left, 1);

            int bw = dis->rcItem.right - dis->rcItem.left;
            int bh = dis->rcItem.bottom - dis->rcItem.top;

            HDC mem_dc = CreateCompatibleDC(dis->hDC);
            HBITMAP bmp = CreateCompatibleBitmap(dis->hDC, bw, bh);
            HGDIOBJ old_bmp = SelectObject(mem_dc, bmp);

            Graphics gr(mem_dc);
            gr.SetSmoothingMode(SmoothingModeAntiAlias);

            GraphicsState st = gr.Save();
            gr.TranslateTransform(-static_cast<float>(top_left.x), -static_cast<float>(top_left.y));
            draw_window_background(gr, pw, ph);
            gr.Restore(st);

            COLORREF base = active ? shift_color(g.tab_color, 44) : g.tab_color;
            if (dis->itemState & ODS_SELECTED) {
                base = shift_color(g.tab_color, -14);
            }

            GraphicsPath pill;
            add_rounded_rect_path(pill, 1.0f, 1.0f,
                                  static_cast<float>(bw - 2), static_cast<float>(bh - 2), 10.0f);

            SolidBrush pill_brush(to_gp(base, active ? 238 : 190));
            gr.FillPath(&pill_brush, &pill);

            if (active) {
                SolidBrush bar_brush(Color(255, 196, 181, 253));
                gr.FillRectangle(&bar_brush, 4.0f, 8.0f, 4.0f, static_cast<float>(bh - 16));
                Pen ring(Color(200, 221, 214, 254), 1.2f);
                gr.DrawPath(&ring, &pill);
            } else {
                Pen ring(Color(110, 226, 232, 240), 1.0f);
                gr.DrawPath(&ring, &pill);
            }

            BitBlt(dis->hDC, 0, 0, bw, bh, mem_dc, 0, 0, SRCCOPY);
            SelectObject(mem_dc, old_bmp);
            DeleteObject(bmp);
            DeleteDC(mem_dc);

            std::wstring text = is_nav ? g.nav_labels[idx] : get_button_text(static_cast<int>(dis->CtlID));
            SetBkMode(dis->hDC, TRANSPARENT);
            SetTextColor(dis->hDC, active ? RGB(255, 255, 255) : RGB(241, 245, 249));
            SelectObject(dis->hDC, is_nav ? g.hfont_small : g.hfont_normal);

            RECT txt_rc{ 0, 0, bw, bh };
            if (is_nav) {
                txt_rc.left += active ? 18 : 14;
                DrawTextW(dis->hDC, text.c_str(), -1, &txt_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            } else {
                DrawTextW(dis->hDC, text.c_str(), -1, &txt_rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }
            return TRUE;
        }
        break;
    }

    case WM_HSCROLL: {
        HWND src = (HWND)lp;
        RECT rc{};
        GetClientRect(hwnd, &rc);
        int w = static_cast<int>(rc.right);
        int h = static_cast<int>(rc.bottom);

        if (src == g.trk_bg_count) {
            g.bg_count = static_cast<int>(SendMessageW(g.trk_bg_count, TBM_GETPOS, 0, 0));
            sync_bg_particles(w, h);
            if (g.en_overlay) init_overlay_particles();
        } else if (src == g.trk_bg_intensity) {
            g.bg_intensity = static_cast<int>(SendMessageW(g.trk_bg_intensity, TBM_GETPOS, 0, 0));
            sync_bg_particles(w, h);
        } else if (src == g.trk_bg_speed) {
            g.bg_speed = static_cast<int>(SendMessageW(g.trk_bg_speed, TBM_GETPOS, 0, 0));
        } else if (src == g.trk_cur_count) {
            g.cur_count = static_cast<int>(SendMessageW(g.trk_cur_count, TBM_GETPOS, 0, 0));
        } else if (src == g.trk_cur_intensity) {
            g.cur_intensity = static_cast<int>(SendMessageW(g.trk_cur_intensity, TBM_GETPOS, 0, 0));
        } else if (src == g.trk_cur_speed) {
            g.cur_speed = static_cast<int>(SendMessageW(g.trk_cur_speed, TBM_GETPOS, 0, 0));
        } else if (src == g.trk_widget_x) {
            g.widget_x_pct = static_cast<int>(SendMessageW(g.trk_widget_x, TBM_GETPOS, 0, 0));
            if (g.en_widget) render_overlay();
        } else if (src == g.trk_widget_y) {
            g.widget_y_pct = static_cast<int>(SendMessageW(g.trk_widget_y, TBM_GETPOS, 0, 0));
            if (g.en_widget) render_overlay();
        } else if (src == g.trk_widget_scale) {
            g.widget_scale = static_cast<int>(SendMessageW(g.trk_widget_scale, TBM_GETPOS, 0, 0));
            if (g.en_widget) render_overlay();
        } else if (src == g.trk_widget_alpha) {
            g.widget_alpha = static_cast<int>(SendMessageW(g.trk_widget_alpha, TBM_GETPOS, 0, 0));
            if (g.en_widget) render_overlay();
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }

    case WM_COMMAND: {
        int id = LOWORD(wp);
        int code = HIWORD(wp);
        RECT rc{};
        GetClientRect(hwnd, &rc);
        int w = static_cast<int>(rc.right);
        int h = static_cast<int>(rc.bottom);

        if (id >= ID_NAV_TEMP && id <= ID_NAV_WIDGET) {
            g.current_tab = static_cast<TabId>(id - ID_NAV_TEMP);
            update_tab_visibility();
            for (int i = 0; i < 6; ++i) {
                InvalidateRect(g.nav_btns[i], nullptr, FALSE);
            }
            RECT right_rc = { 240, 0, w, h };
            InvalidateRect(hwnd, &right_rc, FALSE);
        } else if (id == ID_CHK_TEMP) {
            g.en_temp = (SendMessageW(g.chk_temp, BM_GETCHECK, 0, 0) == BST_CHECKED);
        } else if (id == ID_CHK_DNS) {
            g.en_dns = (SendMessageW(g.chk_dns, BM_GETCHECK, 0, 0) == BST_CHECKED);
        } else if (id == ID_CHK_PARTICLES) {
            g.en_particles = (SendMessageW(g.chk_particles, BM_GETCHECK, 0, 0) == BST_CHECKED);
        } else if (id == ID_CHK_CURSOR) {
            g.en_cursor = (SendMessageW(g.chk_cursor, BM_GETCHECK, 0, 0) == BST_CHECKED);
            sync_overlay_visibility();
        } else if (id == ID_CHK_WIDGET) {
            g.en_widget = (SendMessageW(g.chk_widget, BM_GETCHECK, 0, 0) == BST_CHECKED);
            if (g.en_widget && !g.widget_image) {
                load_widget_image();
            }
            sync_overlay_visibility();
            InvalidateRect(hwnd, nullptr, FALSE);
        } else if (id == ID_CHK_OVERLAY) {
            g.en_overlay = (SendMessageW(g.chk_overlay, BM_GETCHECK, 0, 0) == BST_CHECKED);
            sync_overlay_visibility();
        } else if (id == ID_CHK_CURSOR_OVERLAY) {
            g.en_cursor_overlay = (SendMessageW(g.chk_cursor_overlay, BM_GETCHECK, 0, 0) == BST_CHECKED);
            sync_overlay_visibility();
        } else if (id == ID_CMB_SHAPE && code == CBN_SELCHANGE) {
            int sel = static_cast<int>(SendMessageW(g.cmb_shape, CB_GETCURSEL, 0, 0));
            if (sel >= 0 && sel <= 3) g.shape = static_cast<ParticleShape>(sel);
        } else if (id == ID_CMB_WIDGET_PRESET && code == CBN_SELCHANGE) {
            int sel = static_cast<int>(SendMessageW(g.cmb_widget_preset, CB_GETCURSEL, 0, 0));
            if (sel >= 0 && sel <= 4) {
                g.widget_preset = sel;
                load_widget_image();
                sync_overlay_visibility();
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        } else if (id == ID_BTN_WIDGET_BROWSE) {
            browse_widget_image(hwnd);
            sync_overlay_visibility();
        } else if (id == ID_BTN_BG_PART_COLOR) {
            if (pick_color_dialog(hwnd, g.bg_part_color)) {
                sync_bg_particles(w, h);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        } else if (id == ID_BTN_CUR_COLOR) {
            pick_color_dialog(hwnd, g.cur_color);
        } else if (id == ID_CHK_GRADIENT) {
            g.en_gradient = (SendMessageW(g.chk_gradient, BM_GETCHECK, 0, 0) == BST_CHECKED);
            InvalidateRect(hwnd, nullptr, FALSE);
        } else if (id == ID_CHK_THREE_COLORS) {
            g.use_three_colors = (SendMessageW(g.chk_three_colors, BM_GETCHECK, 0, 0) == BST_CHECKED);
            update_tab_visibility();
            InvalidateRect(hwnd, nullptr, FALSE);
        } else if (id == ID_BTN_GRAD_C1) {
            if (pick_color_dialog(hwnd, g.grad_c1)) InvalidateRect(hwnd, nullptr, FALSE);
        } else if (id == ID_BTN_GRAD_C2) {
            if (pick_color_dialog(hwnd, g.grad_c2)) InvalidateRect(hwnd, nullptr, FALSE);
        } else if (id == ID_BTN_GRAD_C3) {
            if (pick_color_dialog(hwnd, g.grad_c3)) InvalidateRect(hwnd, nullptr, FALSE);
        } else if (id == ID_BTN_TAB_COLOR) {
            if (pick_color_dialog(hwnd, g.tab_color)) InvalidateRect(hwnd, nullptr, FALSE);
        } else if (id == ID_BTN_RUN_CLEAN) {
            execute_optimization(hwnd);
        }
        return 0;
    }

    case WM_MOUSEMOVE: {
        spawn_cursor_particle_to(g.cursor_particles,
                                 static_cast<float>(LOWORD(lp)),
                                 static_cast<float>(HIWORD(lp)));
        return 0;
    }

    case WM_TIMER: {
        RECT rc{};
        GetClientRect(hwnd, &rc);
        update_particles(static_cast<int>(rc.right), static_cast<int>(rc.bottom));

        RECT right_area = { 240, 0, rc.right, rc.bottom };
        InvalidateRect(hwnd, &right_area, FALSE);

        if (g.en_overlay || g.en_cursor_overlay || g.en_widget) {
            render_overlay();
        }
        return 0;
    }

    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc{};
        GetClientRect(hwnd, &rc);
        int w = static_cast<int>(rc.right);
        int h = static_cast<int>(rc.bottom);

        HDC mem_dc = CreateCompatibleDC(hdc);
        HBITMAP mem_bmp = CreateCompatibleBitmap(hdc, w, h);
        HGDIOBJ old_bmp = SelectObject(mem_dc, mem_bmp);

        Graphics gr(mem_dc);
        gr.SetSmoothingMode(SmoothingModeAntiAlias);

        draw_window_background(gr, w, h);

        Pen div_pen(Color(95, 226, 232, 240), 1.0f);
        gr.DrawLine(&div_pen, 240.0f, 0.0f, 240.0f, static_cast<float>(h));

        if (g.en_particles) {
            for (const auto& p : g.bg_particles) {
                draw_shape(gr, p, g.shape, p.alpha);
            }
        }

        for (const auto& p : g.cursor_particles) {
            float t = p.life / p.max_life;
            BYTE a = static_cast<BYTE>(p.alpha * t);
            Particle scaled = p;
            scaled.size = (std::max)(1.5f, p.size * (0.4f + 0.6f * t));
            draw_shape(gr, scaled, g.shape, a);
        }

        SetBkMode(mem_dc, TRANSPARENT);
        SetTextColor(mem_dc, RGB(248, 250, 252));
        SelectObject(mem_dc, g.hfont_title);
        TextOutW(mem_dc, 22, 24, L"WinClean", 8);

        std::wstring title, short_desc, full_desc;
        get_tab_details(g.current_tab, title, short_desc, full_desc);

        SetTextColor(mem_dc, RGB(255, 255, 255));
        SelectObject(mem_dc, g.hfont_title);
        TextOutW(mem_dc, 270, 38, title.c_str(), static_cast<int>(title.size()));

        SetTextColor(mem_dc, RGB(226, 232, 240));
        SelectObject(mem_dc, g.hfont_normal);
        TextOutW(mem_dc, 270, 82, short_desc.c_str(), static_cast<int>(short_desc.size()));

        SelectObject(mem_dc, g.hfont_small);
        if (g.current_tab == TAB_PARTICLES) {
            std::wstring s1 = L"Количество: " + std::to_wstring(g.bg_count);
            std::wstring s2 = L"Интенсивность: " + std::to_wstring(g.bg_intensity) + L"%";
            std::wstring s3 = L"Скорость: " + std::to_wstring(g.bg_speed);
            TextOutW(mem_dc, 535, 200, s1.c_str(), static_cast<int>(s1.size()));
            TextOutW(mem_dc, 535, 250, s2.c_str(), static_cast<int>(s2.size()));
            TextOutW(mem_dc, 535, 300, s3.c_str(), static_cast<int>(s3.size()));
        } else if (g.current_tab == TAB_CURSOR) {
            std::wstring s1 = L"Количество за раз: " + std::to_wstring(g.cur_count);
            std::wstring s2 = L"Интенсивность: " + std::to_wstring(g.cur_intensity) + L"%";
            std::wstring s3 = L"Скорость: " + std::to_wstring(g.cur_speed);
            TextOutW(mem_dc, 535, 170, s1.c_str(), static_cast<int>(s1.size()));
            TextOutW(mem_dc, 535, 223, s2.c_str(), static_cast<int>(s2.size()));
            TextOutW(mem_dc, 535, 276, s3.c_str(), static_cast<int>(s3.size()));
        } else if (g.current_tab == TAB_WIDGET) {
            std::wstring s1 = L"Позиция X (лево/право): " + std::to_wstring(g.widget_x_pct) + L"%";
            std::wstring s2 = L"Позиция Y (верх/низ): " + std::to_wstring(g.widget_y_pct) + L"%";
            std::wstring s3 = L"Размер: " + std::to_wstring(g.widget_scale) + L"%";
            std::wstring s4 = L"Прозрачность: " + std::to_wstring(g.widget_alpha) + L"%";
            TextOutW(mem_dc, 535, 190, s1.c_str(), static_cast<int>(s1.size()));
            TextOutW(mem_dc, 535, 235, s2.c_str(), static_cast<int>(s2.size()));
            TextOutW(mem_dc, 535, 280, s3.c_str(), static_cast<int>(s3.size()));
            TextOutW(mem_dc, 535, 325, s4.c_str(), static_cast<int>(s4.size()));
        }

        RECT desc_rc = { 270, h - 98, w - 28, h - 46 };
        SetTextColor(mem_dc, RGB(203, 213, 225));
        DrawTextW(mem_dc, full_desc.c_str(), -1, &desc_rc, DT_LEFT | DT_TOP | DT_WORDBREAK);

        SetTextColor(mem_dc, RGB(134, 239, 172));
        TextOutW(mem_dc, 270, h - 32, g.status_text.c_str(),
                 static_cast<int>(g.status_text.size()));

        BitBlt(hdc, 0, 0, w, h, mem_dc, 0, 0, SRCCOPY);
        SelectObject(mem_dc, old_bmp);
        DeleteObject(mem_bmp);
        DeleteDC(mem_dc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_DESTROY:
        KillTimer(hwnd, 1);
        g.widget_image.reset();
        if (g.overlay_hwnd) DestroyWindow(g.overlay_hwnd);
        if (g.hfont_title) DeleteObject(g.hfont_title);
        if (g.hfont_normal) DeleteObject(g.hfont_normal);
        if (g.hfont_small) DeleteObject(g.hfont_small);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nCmdShow) {
    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_BAR_CLASSES;
    InitCommonControlsEx(&icc);

    GdiplusStartupInput gdi_input{};
    if (GdiplusStartup(&g.gdiplus_token, &gdi_input, nullptr) != Ok) {
        return 0;
    }

    const wchar_t CLASS_NAME[] = L"WinCleanGuiWindow";
    WNDCLASSW wc{};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);

    HWND hwnd = CreateWindowExW(
        0, CLASS_NAME, L"WinClean — Safe PC Optimizer",
        (WS_OVERLAPPEDWINDOW & ~WS_MAXIMIZEBOX) | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, 880, 530,
        nullptr, nullptr, hInst, nullptr);

    if (!hwnd) {
        GdiplusShutdown(g.gdiplus_token);
        return 0;
    }
    ShowWindow(hwnd, nCmdShow);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    GdiplusShutdown(g.gdiplus_token);
    return 0;
}
