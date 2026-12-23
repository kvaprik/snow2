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

    ID_BTN_WIDGET_BROWSE = 481,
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

bool load_widget_image() {
    if (g.widget_custom_path.empty()) {
        g.widget_image.reset();
        g.status_text = L"Выбери свою картинку кнопкой «Выбрать картинку...».";
        return false;
    }

    auto img = std::make_unique<Image>(g.widget_custom_path.c_str(), FALSE);
    if (!img || img->GetLastStatus() != Ok || img->GetWidth() == 0) {
        g.widget_image.reset();
        g.status_text = L"Не удалось загрузить выбранную картинку.";
        return false;
    }
    g.widget_image = std::move(img);
    g.status_text = L"Загружен виджет: " + fs::path(g.widget_custom_path).filename().wstring();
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
        short_desc = L"Выбери свою картинку поверх рабочего стола.";
        full_desc = L"Описание: выводит выбранную пользователем PNG/JPG-картинку поверх экрана "
                    L"с пропуском кликов. Настрой позицию, размер и прозрачность ползунками.";
        break;
    }
}

std::wstring get_button_text(int ctl_id) {
    switch (ctl_id) {
