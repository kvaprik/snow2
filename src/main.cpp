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
#include <string>
#include <system_error>
#include <vector>

#pragma comment(lib, "comctl32.lib")

namespace fs = std::filesystem;
using namespace Gdiplus;

enum ControlId {
    ID_NAV_TEMP = 101,
    ID_NAV_DNS,
    ID_NAV_PARTICLES,
    ID_NAV_CURSOR,
    ID_NAV_THEME,

    ID_CHK_TEMP = 201,
    ID_CHK_DNS,
    ID_CHK_PARTICLES,
    ID_CHK_CURSOR,
    ID_CHK_OVERLAY,

    ID_BTN_RUN_CLEAN = 301,

    // Вкладка частиц (фон)
    ID_CMB_SHAPE = 401,
    ID_TRK_BG_COUNT,
    ID_TRK_BG_INTENSITY,
    ID_TRK_BG_SPEED,
    ID_BTN_BG_PART_COLOR,

    // Вкладка частиц за курсором
    ID_TRK_CUR_COUNT = 420,
    ID_TRK_CUR_INTENSITY,
    ID_TRK_CUR_SPEED,
    ID_BTN_CUR_COLOR,

    // Вкладка градиента (2-3 постоянных цвета)
    ID_CHK_GRADIENT = 450,
    ID_CHK_THREE_COLORS,
    ID_BTN_GRAD_C1,
    ID_BTN_GRAD_C2,
    ID_BTN_GRAD_C3
};

enum TabId {
    TAB_TEMP = 0,
    TAB_DNS,
    TAB_PARTICLES,
    TAB_CURSOR,
    TAB_THEME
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
    bool en_overlay = false;

    // Градиент: постоянные 2 или 3 цвета без авто-переливания
    bool en_gradient = true;
    bool use_three_colors = true;
    COLORREF grad_c1 = RGB(24, 28, 54);
    COLORREF grad_c2 = RGB(48, 34, 86);
    COLORREF grad_c3 = RGB(18, 68, 92);
    COLORREF sidebar_color = RGB(16, 17, 25);

    // Настройки частиц фона
    ParticleShape shape = SHAPE_CIRCLE;
    int bg_count = 45;
    int bg_intensity = 65; // 10..100
    int bg_speed = 40;     // 5..100
    COLORREF bg_part_color = RGB(147, 197, 253);

    // Настройки частиц за курсором
    int cur_count = 3;      // 1..12 за движение
    int cur_intensity = 85; // 10..100
    int cur_speed = 50;     // 5..100
    COLORREF cur_color = RGB(196, 181, 253);

    std::wstring status_text = L"Готово. Выбери раздел слева.";
    std::vector<Particle> bg_particles;
    std::vector<Particle> cursor_particles;
    std::vector<Particle> overlay_particles;

    ULONG_PTR gdiplus_token = 0;
    HBRUSH hbr_sidebar = nullptr;
    HFONT hfont_title = nullptr;
    HFONT hfont_normal = nullptr;
    HFONT hfont_small = nullptr;

    HWND main_hwnd = nullptr;
    HWND overlay_hwnd = nullptr;

    HWND btn_run_clean = nullptr;

    // Элементы вкладки частиц (фон)
    HWND cmb_shape = nullptr;
    HWND trk_bg_count = nullptr;
    HWND trk_bg_intensity = nullptr;
    HWND trk_bg_speed = nullptr;
    HWND btn_bg_part_color = nullptr;

    // Элементы вкладки частиц за курсором
    HWND trk_cur_count = nullptr;
    HWND trk_cur_intensity = nullptr;
    HWND trk_cur_speed = nullptr;
    HWND btn_cur_color = nullptr;

    // Элементы вкладки градиента
    HWND chk_gradient = nullptr;
    HWND chk_three_colors = nullptr;
    HWND btn_grad_c1 = nullptr;
    HWND btn_grad_c2 = nullptr;
    HWND btn_grad_c3 = nullptr;

    // Сайдбар
    HWND chk_temp = nullptr;
    HWND chk_dns = nullptr;
    HWND chk_particles = nullptr;
    HWND chk_cursor = nullptr;
    HWND chk_overlay = nullptr;
    HWND nav_btns[5]{};
} g;

// --- Утилиты очистки ---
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

Color to_gp_color(COLORREF c, BYTE alpha) {
    return Color(alpha, GetRValue(c), GetGValue(c), GetBValue(c));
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

// --- Отрисовка форм частиц ---
void draw_shape(Graphics& gr, const Particle& p, ParticleShape shape, BYTE alpha) {
    Color col = to_gp_color(p.color, alpha);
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

// --- Синхронизация фоновых частиц с параметрами ---
void sync_bg_particles(int width, int height) {
    int area_w = (std::max)(200, width - 240);
    int area_h = (std::max)(200, height);
    float speed_factor = g.bg_speed / 40.0f;

    while (static_cast<int>(g.bg_particles.size()) < g.bg_count) {
        Particle p{};
        p.x = static_cast<float>(rand() % area_w + 240);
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
    int sw = (std::max)(800, GetSystemMetrics(SM_CXSCREEN));
    int sh = (std::max)(600, GetSystemMetrics(SM_CYSCREEN));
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

void spawn_cursor_particle(int x, int y) {
    if (!g.en_cursor || x < 240) return;
    if (g.cursor_particles.size() > 260) return;

    float speed_factor = g.cur_speed / 45.0f;
    BYTE alpha = static_cast<BYTE>(std::clamp(g.cur_intensity * 2.4f, 30.0f, 250.0f));

    for (int i = 0; i < g.cur_count; ++i) {
        Particle p{};
        p.x = static_cast<float>(x);
        p.y = static_cast<float>(y);
        p.vx = (((rand() % 100) / 100.0f - 0.5f) * 2.6f) * speed_factor;
        p.vy = (((rand() % 100) / 100.0f - 0.5f) * 2.6f - 0.5f) * speed_factor;
        p.size = static_cast<float>((rand() % 4) + 2);
        p.angle = static_cast<float>(rand() % 360);
        p.spin = ((rand() % 100) / 100.0f - 0.5f) * 4.5f;
        p.max_life = 40.0f;
        p.life = p.max_life;
        p.alpha = alpha;
        p.color = g.cur_color;
        g.cursor_particles.push_back(p);
    }
}

void update_particles(int width, int height) {
    float bg_speed_factor = g.bg_speed / 40.0f;
    if (g.en_particles) {
        for (auto& p : g.bg_particles) {
            p.x += p.vx * (0.35f + 0.65f * bg_speed_factor);
            p.y += p.vy * (0.35f + 0.65f * bg_speed_factor);
            p.angle += p.spin * bg_speed_factor;
            if (p.x < 240) { p.x = 240.0f; p.vx = std::abs(p.vx); }
            if (p.x > width) { p.x = static_cast<float>(width); p.vx = -std::abs(p.vx); }
            if (p.y < 0) { p.y = 0.0f; p.vy = std::abs(p.vy); }
            if (p.y > height) { p.y = static_cast<float>(height); p.vy = -std::abs(p.vy); }
        }
    }

    for (size_t i = 0; i < g.cursor_particles.size(); ) {
        auto& p = g.cursor_particles[i];
        p.x += p.vx;
        p.y += p.vy;
        p.angle += p.spin;
        p.life -= 1.0f;
        if (p.life <= 0.0f) {
            g.cursor_particles.erase(g.cursor_particles.begin() + i);
        } else {
            ++i;
        }
    }

    if (g.en_overlay && g.overlay_hwnd) {
        int sw = (std::max)(800, GetSystemMetrics(SM_CXSCREEN));
        int sh = (std::max)(600, GetSystemMetrics(SM_CYSCREEN));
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
}

void render_overlay() {
    if (!g.overlay_hwnd || !g.en_overlay) return;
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
    gr.Clear(Color(0, 0, 0, 0));

    for (const auto& p : g.overlay_particles) {
        draw_shape(gr, p, g.shape, p.alpha);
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

void set_overlay_enabled(bool enabled) {
    g.en_overlay = enabled;
    if (enabled) {
        init_overlay_particles();
        ShowWindow(g.overlay_hwnd, SW_SHOWNOACTIVATE);
        render_overlay();
    } else if (g.overlay_hwnd) {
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
    InvalidateRect(hwnd, nullptr, TRUE);
}

HWND make_trackbar(HWND parent, int id, int y, int min_v, int max_v, int val) {
    HWND h = CreateWindowW(TRACKBAR_CLASSW, L"",
                           WS_CHILD | TBS_HORZ | TBS_NOTICKS,
                           270, y, 250, 28, parent, (HMENU)(INT_PTR)id, nullptr, nullptr);
    SendMessageW(h, TBM_SETRANGE, TRUE, MAKELPARAM(min_v, max_v));
    SendMessageW(h, TBM_SETPOS, TRUE, val);
    return h;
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
        g.hbr_sidebar = CreateSolidBrush(g.sidebar_color);

        g.hfont_title = CreateFontW(26, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                    CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        g.hfont_normal = CreateFontW(18, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                     DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                     CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        g.hfont_small = CreateFontW(15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                    CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");

        const wchar_t* labels[] = {
            L"Очистка TEMP",
            L"Сброс DNS",
            L"Частицы (фон)",
            L"След курсора",
            L"Цвет фона"
        };
        int nav_ids[] = { ID_NAV_TEMP, ID_NAV_DNS, ID_NAV_PARTICLES, ID_NAV_CURSOR, ID_NAV_THEME };

        for (int i = 0; i < 5; ++i) {
            int y = 75 + i * 48;
            g.nav_btns[i] = CreateWindowW(
                L"BUTTON", labels[i],
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                16, y, 162, 36, hwnd, (HMENU)(INT_PTR)nav_ids[i], nullptr, nullptr);
            SendMessageW(g.nav_btns[i], WM_SETFONT, (WPARAM)g.hfont_small, TRUE);
        }

        g.chk_temp = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                   192, 83, 22, 22, hwnd, (HMENU)ID_CHK_TEMP, nullptr, nullptr);
        g.chk_dns = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                  192, 131, 22, 22, hwnd, (HMENU)ID_CHK_DNS, nullptr, nullptr);
        g.chk_particles = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                        192, 179, 22, 22, hwnd, (HMENU)ID_CHK_PARTICLES, nullptr, nullptr);
        g.chk_cursor = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                     192, 227, 22, 22, hwnd, (HMENU)ID_CHK_CURSOR, nullptr, nullptr);
        g.chk_overlay = CreateWindowW(L"BUTTON", L"Оверлей на ПК", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                      16, 365, 195, 26, hwnd, (HMENU)ID_CHK_OVERLAY, nullptr, nullptr);

        SendMessageW(g.chk_temp, BM_SETCHECK, BST_CHECKED, 0);
        SendMessageW(g.chk_dns, BM_SETCHECK, BST_CHECKED, 0);
        SendMessageW(g.chk_particles, BM_SETCHECK, BST_CHECKED, 0);
        SendMessageW(g.chk_cursor, BM_SETCHECK, BST_CHECKED, 0);
        SendMessageW(g.chk_overlay, BM_SETCHECK, BST_UNCHECKED, 0);
        SendMessageW(g.chk_overlay, WM_SETFONT, (WPARAM)g.hfont_small, TRUE);

        g.btn_run_clean = CreateWindowW(
            L"BUTTON", L"Запустить",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            270, 175, 190, 42, hwnd, (HMENU)ID_BTN_RUN_CLEAN, nullptr, nullptr);
        SendMessageW(g.btn_run_clean, WM_SETFONT, (WPARAM)g.hfont_normal, TRUE);

        // Вкладка частиц (фон)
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

        g.btn_bg_part_color = CreateWindowW(
            L"BUTTON", L"Цвет частиц...", WS_CHILD | BS_PUSHBUTTON,
            270, 345, 180, 36, hwnd, (HMENU)ID_BTN_BG_PART_COLOR, nullptr, nullptr);
        SendMessageW(g.btn_bg_part_color, WM_SETFONT, (WPARAM)g.hfont_small, TRUE);

        // Вкладка частиц за курсором
        g.trk_cur_count = make_trackbar(hwnd, ID_TRK_CUR_COUNT, 165, 1, 12, g.cur_count);
        g.trk_cur_intensity = make_trackbar(hwnd, ID_TRK_CUR_INTENSITY, 218, 10, 100, g.cur_intensity);
        g.trk_cur_speed = make_trackbar(hwnd, ID_TRK_CUR_SPEED, 271, 5, 100, g.cur_speed);

        g.btn_cur_color = CreateWindowW(
            L"BUTTON", L"Цвет следа...", WS_CHILD | BS_PUSHBUTTON,
            270, 325, 180, 36, hwnd, (HMENU)ID_BTN_CUR_COLOR, nullptr, nullptr);
        SendMessageW(g.btn_cur_color, WM_SETFONT, (WPARAM)g.hfont_small, TRUE);

        // Вкладка градиента (постоянные 2-3 цвета)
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

        g.btn_grad_c1 = CreateWindowW(L"BUTTON", L"Цвет 1...", WS_CHILD | BS_PUSHBUTTON,
                                      270, 230, 150, 38, hwnd, (HMENU)ID_BTN_GRAD_C1, nullptr, nullptr);
        g.btn_grad_c2 = CreateWindowW(L"BUTTON", L"Цвет 2...", WS_CHILD | BS_PUSHBUTTON,
                                      435, 230, 150, 38, hwnd, (HMENU)ID_BTN_GRAD_C2, nullptr, nullptr);
        g.btn_grad_c3 = CreateWindowW(L"BUTTON", L"Цвет 3...", WS_CHILD | BS_PUSHBUTTON,
                                      270, 282, 150, 38, hwnd, (HMENU)ID_BTN_GRAD_C3, nullptr, nullptr);

        SendMessageW(g.btn_grad_c1, WM_SETFONT, (WPARAM)g.hfont_small, TRUE);
        SendMessageW(g.btn_grad_c2, WM_SETFONT, (WPARAM)g.hfont_small, TRUE);
        SendMessageW(g.btn_grad_c3, WM_SETFONT, (WPARAM)g.hfont_small, TRUE);

        // Оверлей на весь экран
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

        RECT rc{};
        GetClientRect(hwnd, &rc);
        sync_bg_particles(rc.right, rc.bottom);
        update_tab_visibility();

        SetTimer(hwnd, 1, 16, nullptr);
        return 0;
    }

    case WM_HSCROLL: {
        HWND src = (HWND)lp;
        RECT rc{};
        GetClientRect(hwnd, &rc);

        if (src == g.trk_bg_count) {
            g.bg_count = static_cast<int>(SendMessageW(g.trk_bg_count, TBM_GETPOS, 0, 0));
            sync_bg_particles(rc.right, rc.bottom);
            if (g.en_overlay) init_overlay_particles();
        } else if (src == g.trk_bg_intensity) {
            g.bg_intensity = static_cast<int>(SendMessageW(g.trk_bg_intensity, TBM_GETPOS, 0, 0));
            sync_bg_particles(rc.right, rc.bottom);
        } else if (src == g.trk_bg_speed) {
            g.bg_speed = static_cast<int>(SendMessageW(g.trk_bg_speed, TBM_GETPOS, 0, 0));
        } else if (src == g.trk_cur_count) {
            g.cur_count = static_cast<int>(SendMessageW(g.trk_cur_count, TBM_GETPOS, 0, 0));
        } else if (src == g.trk_cur_intensity) {
            g.cur_intensity = static_cast<int>(SendMessageW(g.trk_cur_intensity, TBM_GETPOS, 0, 0));
        } else if (src == g.trk_cur_speed) {
            g.cur_speed = static_cast<int>(SendMessageW(g.trk_cur_speed, TBM_GETPOS, 0, 0));
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }

    case WM_COMMAND: {
        int id = LOWORD(wp);
        int code = HIWORD(wp);
        RECT rc{};
        GetClientRect(hwnd, &rc);

        if (id >= ID_NAV_TEMP && id <= ID_NAV_THEME) {
            g.current_tab = static_cast<TabId>(id - ID_NAV_TEMP);
            update_tab_visibility();
            InvalidateRect(hwnd, nullptr, TRUE);
        } else if (id == ID_CHK_TEMP) {
            g.en_temp = (SendMessageW(g.chk_temp, BM_GETCHECK, 0, 0) == BST_CHECKED);
        } else if (id == ID_CHK_DNS) {
            g.en_dns = (SendMessageW(g.chk_dns, BM_GETCHECK, 0, 0) == BST_CHECKED);
        } else if (id == ID_CHK_PARTICLES) {
            g.en_particles = (SendMessageW(g.chk_particles, BM_GETCHECK, 0, 0) == BST_CHECKED);
        } else if (id == ID_CHK_CURSOR) {
            g.en_cursor = (SendMessageW(g.chk_cursor, BM_GETCHECK, 0, 0) == BST_CHECKED);
        } else if (id == ID_CHK_OVERLAY) {
            set_overlay_enabled(SendMessageW(g.chk_overlay, BM_GETCHECK, 0, 0) == BST_CHECKED);
        } else if (id == ID_CMB_SHAPE && code == CBN_SELCHANGE) {
            int sel = static_cast<int>(SendMessageW(g.cmb_shape, CB_GETCURSEL, 0, 0));
            if (sel >= 0 && sel <= 3) g.shape = static_cast<ParticleShape>(sel);
        } else if (id == ID_BTN_BG_PART_COLOR) {
            if (pick_color_dialog(hwnd, g.bg_part_color)) {
                sync_bg_particles(rc.right, rc.bottom);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        } else if (id == ID_BTN_CUR_COLOR) {
            pick_color_dialog(hwnd, g.cur_color);
        } else if (id == ID_CHK_GRADIENT) {
            g.en_gradient = (SendMessageW(g.chk_gradient, BM_GETCHECK, 0, 0) == BST_CHECKED);
            InvalidateRect(hwnd, nullptr, TRUE);
        } else if (id == ID_CHK_THREE_COLORS) {
            g.use_three_colors = (SendMessageW(g.chk_three_colors, BM_GETCHECK, 0, 0) == BST_CHECKED);
            update_tab_visibility();
            InvalidateRect(hwnd, nullptr, TRUE);
        } else if (id == ID_BTN_GRAD_C1) {
            if (pick_color_dialog(hwnd, g.grad_c1)) InvalidateRect(hwnd, nullptr, TRUE);
        } else if (id == ID_BTN_GRAD_C2) {
            if (pick_color_dialog(hwnd, g.grad_c2)) InvalidateRect(hwnd, nullptr, TRUE);
        } else if (id == ID_BTN_GRAD_C3) {
            if (pick_color_dialog(hwnd, g.grad_c3)) InvalidateRect(hwnd, nullptr, TRUE);
        } else if (id == ID_BTN_RUN_CLEAN) {
            execute_optimization(hwnd);
        }
        return 0;
    }

    case WM_MOUSEMOVE: {
        spawn_cursor_particle(LOWORD(lp), HIWORD(lp));
        return 0;
    }

    case WM_TIMER: {
        RECT rc{};
        GetClientRect(hwnd, &rc);
        update_particles(rc.right, rc.bottom);

        RECT right_area = { 240, 0, rc.right, rc.bottom };
        InvalidateRect(hwnd, &right_area, FALSE);

        if (g.en_overlay) {
            render_overlay();
        }
        return 0;
    }

    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc{};
        GetClientRect(hwnd, &rc);

        HDC mem_dc = CreateCompatibleDC(hdc);
        HBITMAP mem_bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
        HGDIOBJ old_bmp = SelectObject(mem_dc, mem_bmp);

        Graphics gr(mem_dc);
        gr.SetSmoothingMode(SmoothingModeAntiAlias);

        // Постоянный градиент из 2 или 3 цветов (без авто-переливания)
        int w_area = (std::max)(1, rc.right - 240);
        if (g.en_gradient) {
            if (g.use_three_colors) {
                int mid = 240 + w_area / 2;
                LinearGradientBrush g1(Point(240, 0), Point(mid, rc.bottom),
                                       to_gp_color(g.grad_c1, 255), to_gp_color(g.grad_c2, 255));
                LinearGradientBrush g2(Point(mid, 0), Point(rc.right, rc.bottom),
                                       to_gp
