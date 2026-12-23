#include <windows.h>
#include <commdlg.h>
#include <objidl.h>
#include <gdiplus.h>
#include <shellapi.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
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

    ID_CHK_TEMP = 201,
    ID_CHK_DNS,
    ID_CHK_PARTICLES,
    ID_CHK_CURSOR,
    ID_CHK_OVERLAY,

    ID_BTN_RUN_CLEAN = 301,
    ID_BTN_PICK_COLOR,
    ID_BTN_THEME_DARK,
    ID_BTN_THEME_BLUE,
    ID_BTN_THEME_PURPLE,

    ID_CMB_SHAPE = 401,
    ID_CHK_GRADIENT = 402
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
    bool en_gradient = true;

    ParticleShape shape = SHAPE_CIRCLE;
    float grad_phase = 0.0f;

    COLORREF bg_color = RGB(22, 24, 34);
    COLORREF sidebar_color = RGB(16, 17, 25);

    std::wstring status_text = L"Готово. Выбери раздел слева.";
    std::vector<Particle> bg_particles;
    std::vector<Particle> cursor_particles;
    std::vector<Particle> overlay_particles;

    ULONG_PTR gdiplus_token = 0;

    HBRUSH hbr_bg = nullptr;
    HBRUSH hbr_sidebar = nullptr;
    HFONT hfont_title = nullptr;
    HFONT hfont_normal = nullptr;
    HFONT hfont_small = nullptr;

    HWND main_hwnd = nullptr;
    HWND overlay_hwnd = nullptr;

    HWND btn_run_clean = nullptr;
    HWND btn_pick_color = nullptr;
    HWND btn_theme_dark = nullptr;
    HWND btn_theme_blue = nullptr;
    HWND btn_theme_purple = nullptr;

    HWND cmb_shape = nullptr;
    HWND chk_gradient = nullptr;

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

// --- Отрисовка форм частиц в GDI+ ---
void draw_shape(Graphics& gr, const Particle& p, ParticleShape shape, BYTE alpha) {
    Color col = to_gp_color(p.color, alpha);
    SolidBrush brush(col);
    Pen pen(col, max(1.0f, p.size * 0.22f));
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
            float deg = i * 60.0f * 3.14159265f / 180.0f;
            float dx = std::cos(deg) * r * 1.4f;
            float dy = std::sin(deg) * r * 1.4f;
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

// --- Частицы ---
void init_bg_particles(int width, int height) {
    g.bg_particles.clear();
    int area_w = (width > 240) ? (width - 240) : 560;
    int area_h = (height > 0) ? height : 480;
    for (int i = 0; i < 42; ++i) {
        Particle p{};
        p.x = static_cast<float>(rand() % area_w + 240);
        p.y = static_cast<float>(rand() % area_h);
        p.vx = ((rand() % 100) / 100.0f - 0.5f) * 0.9f;
        p.vy = ((rand() % 100) / 100.0f - 0.5f) * 0.9f;
        p.size = static_cast<float>((rand() % 4) + 3);
        p.angle = static_cast<float>(rand() % 360);
        p.spin = ((rand() % 100) / 100.0f - 0.5f) * 1.8f;
        p.alpha = static_cast<BYTE>(90 + rand() % 90);
        p.color = (i % 2 == 0) ? RGB(147, 197, 253) : RGB(196, 181, 253);
        g.bg_particles.push_back(p);
    }
}

void init_overlay_particles() {
    int sw = GetSystemMetrics(SM_CXSCREEN);
    int sh = GetSystemMetrics(SM_CYSCREEN);
    g.overlay_particles.clear();
    for (int i = 0; i < 55; ++i) {
        Particle p{};
        p.x = static_cast<float>(rand() % (sw > 0 ? sw : 1920));
        p.y = static_cast<float>(rand() % (sh > 0 ? sh : 1080));
        p.vx = ((rand() % 100) / 100.0f - 0.5f) * 0.6f;
        p.vy = 0.45f + ((rand() % 100) / 100.0f) * 0.9f;
        p.size = static_cast<float>((rand() % 4) + 3);
        p.angle = static_cast<float>(rand() % 360);
        p.spin = ((rand() % 100) / 100.0f - 0.5f) * 2.0f;
        p.alpha = static_cast<BYTE>(75 + rand() % 95);
        p.color = (i % 3 == 0) ? RGB(186, 230, 253) : RGB(221, 214, 254);
        g.overlay_particles.push_back(p);
    }
}

void spawn_cursor_particle(int x, int y) {
    if (!g.en_cursor || x < 240) return;
    if (g.cursor_particles.size() > 160) return;
    for (int i = 0; i < 2; ++i) {
        Particle p{};
        p.x = static_cast<float>(x);
        p.y = static_cast<float>(y);
        p.vx = ((rand() % 100) / 100.0f - 0.5f) * 2.0f;
        p.vy = ((rand() % 100) / 100.0f - 0.5f) * 2.0f - 0.4f;
        p.size = static_cast<float>((rand() % 4) + 3);
        p.angle = static_cast<float>(rand() % 360);
        p.spin = ((rand() % 100) / 100.0f - 0.5f) * 4.0f;
        p.max_life = 42.0f;
        p.life = p.max_life;
        p.alpha = 210;
        p.color = (rand() % 2 == 0) ? RGB(167, 139, 250) : RGB(103, 232, 249);
        g.cursor_particles.push_back(p);
    }
}

void update_particles(int width, int height) {
    if (g.en_gradient) {
        g.grad_phase += 0.012f;
    }

    if (g.en_particles) {
        for (auto& p : g.bg_particles) {
            p.x += p.vx;
            p.y += p.vy;
            p.angle += p.spin;
            if (p.x < 240) { p.x = 240.0f; p.vx = -p.vx; }
            if (p.x > width) { p.x = static_cast<float>(width); p.vx = -p.vx; }
            if (p.y < 0) { p.y = 0.0f; p.vy = -p.vy; }
            if (p.y > height) { p.y = static_cast<float>(height); p.vy = -p.vy; }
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
        int sw = GetSystemMetrics(SM_CXSCREEN);
        int sh = GetSystemMetrics(SM_CYSCREEN);
        for (auto& p : g.overlay_particles) {
            p.x += p.vx;
            p.y += p.vy;
            p.angle += p.spin;
            if (p.y > sh + 20) {
                p.y = -15.0f;
                p.x = static_cast<float>(rand() % (sw > 0 ? sw : 1920));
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
        if (g.overlay_particles.empty()) init_overlay_particles();
        ShowWindow(g.overlay_hwnd, SW_SHOWNOACTIVATE);
        render_overlay();
    } else if (g.overlay_hwnd) {
        ShowWindow(g.overlay_hwnd, SW_HIDE);
    }
}

void update_brushes() {
    if (g.hbr_bg) DeleteObject(g.hbr_bg);
    if (g.hbr_sidebar) DeleteObject(g.hbr_sidebar);
    g.hbr_bg = CreateSolidBrush(g.bg_color);
    g.hbr_sidebar = CreateSolidBrush(g.sidebar_color);
}

void update_tab_visibility() {
    ShowWindow(g.btn_run_clean, (g.current_tab == TAB_TEMP || g.current_tab == TAB_DNS) ? SW_SHOW : SW_HIDE);
    ShowWindow(g.cmb_shape, (g.current_tab == TAB_PARTICLES) ? SW_SHOW : SW_HIDE);

    bool show_theme = (g.current_tab == TAB_THEME);
    ShowWindow(g.btn_pick_color, show_theme ? SW_SHOW : SW_HIDE);
    ShowWindow(g.btn_theme_dark, show_theme ? SW_SHOW : SW_HIDE);
    ShowWindow(g.btn_theme_blue, show_theme ? SW_SHOW : SW_HIDE);
    ShowWindow(g.btn_theme_purple, show_theme ? SW_SHOW : SW_HIDE);
    ShowWindow(g.chk_gradient, show_theme ? SW_SHOW : SW_HIDE);
}

void apply_color(COLORREF bg) {
    g.bg_color = bg;
    int r = (GetRValue(bg) > 10) ? GetRValue(bg) - 8 : 0;
    int gr = (GetGValue(bg) > 10) ? GetGValue(bg) - 8 : 0;
    int b = (GetBValue(bg) > 10) ? GetBValue(bg) - 8 : 0;
    g.sidebar_color = RGB(r, gr, b);
    update_brushes();
}

void pick_custom_color(HWND hwnd) {
    static COLORREF custom[16]{};
    CHOOSECOLORW cc{};
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = hwnd;
    cc.lpCustColors = custom;
    cc.rgbResult = g.bg_color;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (ChooseColorW(&cc)) {
        g.en_gradient = false;
        SendMessageW(g.chk_gradient, BM_SETCHECK, BST_UNCHECKED, 0);
        apply_color(cc.rgbResult);
        InvalidateRect(hwnd, nullptr, TRUE);
    }
}

void execute_optimization(HWND hwnd) {
    std::wstring msg;
    if (g.current_tab == TAB_TEMP) {
        if (!g.en_temp) {
            msg = L"Сначала включи галочку «TEMP» слева.";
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
            msg = L"Сначала включи галочку «DNS» слева.";
        } else {
            int rc = run_cmd(L"ipconfig /flushdns");
            msg = (rc == 0) ? L"DNS-кэш успешно сброшен." : L"Ошибка сброса DNS.";
        }
    }
    g.status_text = msg;
    InvalidateRect(hwnd, nullptr, TRUE);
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
        update_brushes();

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
                                      16, 345, 195, 26, hwnd, (HMENU)ID_CHK_OVERLAY, nullptr, nullptr);

        SendMessageW(g.chk_temp, BM_SETCHECK, BST_CHECKED, 0);
        SendMessageW(g.chk_dns, BM_SETCHECK, BST_CHECKED, 0);
        SendMessageW(g.chk_particles, BM_SETCHECK, BST_CHECKED, 0);
        SendMessageW(g.chk_cursor, BM_SETCHECK, BST_CHECKED, 0);
        SendMessageW(g.chk_overlay, BM_SETCHECK, BST_UNCHECKED, 0);
        SendMessageW(g.chk_overlay, WM_SETFONT, (WPARAM)g.hfont_small, TRUE);

        g.cmb_shape = CreateWindowW(
            L"COMBOBOX", L"",
            WS_CHILD | CBS_DROPDOWNLIST | WS_VSCROLL,
            270, 165, 230, 160, hwnd, (HMENU)ID_CMB_SHAPE, nullptr, nullptr);
        SendMessageW(g.cmb_shape, CB_ADDSTRING, 0, (LPARAM)L"Кружочки");
        SendMessageW(g.cmb_shape, CB_ADDSTRING, 0, (LPARAM)L"Снежинки");
        SendMessageW(g.cmb_shape, CB_ADDSTRING, 0, (LPARAM)L"Звёздочки");
        SendMessageW(g.cmb_shape, CB_ADDSTRING, 0, (LPARAM)L"Ромбы");
        SendMessageW(g.cmb_shape, CB_SETCURSEL, 0, 0);
        SendMessageW(g.cmb_shape, WM_SETFONT, (WPARAM)g.hfont_normal, TRUE);

        g.btn_run_clean = CreateWindowW(
            L"BUTTON", L"Запустить",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            270, 175, 190, 42, hwnd, (HMENU)ID_BTN_RUN_CLEAN, nullptr, nullptr);
        SendMessageW(g.btn_run_clean, WM_SETFONT, (WPARAM)g.hfont_normal, TRUE);

        g.chk_gradient = CreateWindowW(
            L"BUTTON", L"Переливающийся градиент",
            WS_CHILD | BS_AUTOCHECKBOX,
            270, 152, 280, 28, hwnd, (HMENU)ID_CHK_GRADIENT, nullptr, nullptr);
        SendMessageW(g.chk_gradient, BM_SETCHECK, BST_CHECKED, 0);
        SendMessageW(g.chk_gradient, WM_SETFONT, (WPARAM)g.hfont_normal, TRUE);

        g.btn_pick_color = CreateWindowW(
            L"BUTTON", L"Выбрать свой цвет...",
            WS_CHILD | BS_PUSHBUTTON,
            270, 195, 220, 40, hwnd, (HMENU)ID_BTN_PICK_COLOR, nullptr, nullptr);
        g.btn_theme_dark = CreateWindowW(
            L"BUTTON", L"Тёмный графит",
            WS_CHILD | BS_PUSHBUTTON,
            270, 248, 160, 36, hwnd, (HMENU)ID_BTN_THEME_DARK, nullptr, nullptr);
        g.btn_theme_blue = CreateWindowW(
            L"BUTTON", L"Глубокий синий",
            WS_CHILD | BS_PUSHBUTTON,
            445, 248, 160, 36, hwnd, (HMENU)ID_BTN_THEME_BLUE, nullptr, nullptr);
        g.btn_theme_purple = CreateWindowW(
            L"BUTTON", L"Фиолетовый неон",
            WS_CHILD | BS_PUSHBUTTON,
            270, 294, 160, 36, hwnd, (HMENU)ID_BTN_THEME_PURPLE, nullptr, nullptr);

        SendMessageW(g.btn_pick_color, WM_SETFONT, (WPARAM)g.hfont_normal, TRUE);
        SendMessageW(g.btn_theme_dark, WM_SETFONT, (WPARAM)g.hfont_small, TRUE);
        SendMessageW(g.btn_theme_blue, WM_SETFONT, (WPARAM)g.hfont_small, TRUE);
        SendMessageW(g.btn_theme_purple, WM_SETFONT, (WPARAM)g.hfont_small, TRUE);

        // Создаём прозрачный оверлей поверх всего экрана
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
        init_bg_particles(rc.right, rc.bottom);
        update_tab_visibility();

        SetTimer(hwnd, 1, 16, nullptr);
        return 0;
    }

    case WM_COMMAND: {
        int id = LOWORD(wp);
        int code = HIWORD(wp);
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
            bool on = (SendMessageW(g.chk_overlay, BM_GETCHECK, 0, 0) == BST_CHECKED);
            set_overlay_enabled(on);
        } else if (id == ID_CMB_SHAPE && code == CBN_SELCHANGE) {
            int sel = static_cast<int>(SendMessageW(g.cmb_shape, CB_GETCURSEL, 0, 0));
            if (sel >= 0 && sel <= 3) g.shape = static_cast<ParticleShape>(sel);
        } else if (id == ID_CHK_GRADIENT) {
            g.en_gradient = (SendMessageW(g.chk_gradient, BM_GETCHECK, 0, 0) == BST_CHECKED);
        } else if (id == ID_BTN_RUN_CLEAN) {
            execute_optimization(hwnd);
        } else if (id == ID_BTN_PICK_COLOR) {
            pick_custom_color(hwnd);
        } else if (id == ID_BTN_THEME_DARK) {
            g.en_gradient = false;
            SendMessageW(g.chk_gradient, BM_SETCHECK, BST_UNCHECKED, 0);
            apply_color(RGB(22, 24, 34));
            InvalidateRect(hwnd, nullptr, TRUE);
        } else if (id == ID_BTN_THEME_BLUE) {
            g.en_gradient = false;
            SendMessageW(g.chk_gradient, BM_SETCHECK, BST_UNCHECKED, 0);
            apply_color(RGB(15, 29, 54));
            InvalidateRect(hwnd, nullptr, TRUE);
        } else if (id == ID_BTN_THEME_PURPLE) {
            g.en_gradient = false;
            SendMessageW(g.chk_gradient, BM_SETCHECK, BST_UNCHECKED, 0);
            apply_color(RGB(38, 19, 58));
            InvalidateRect(hwnd, nullptr, TRUE);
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

        // Фон правой области: переливающийся градиент или сплошной цвет
        if (g.en_gradient) {
            BYTE r1 = static_cast<BYTE>(35 + 25 * std::sin(g.grad_phase));
            BYTE g1 = static_cast<BYTE>(28 + 20 * std::sin(g.grad_phase + 2.0f));
            BYTE b1 = static_cast<BYTE>(68 + 35 * std::sin(g.grad_phase + 4.0f));

            BYTE r2 = static_cast<BYTE>(18 + 22 * std::cos(g.grad_phase + 1.0f));
            BYTE g2 = static_cast<BYTE>(55 + 30 * std::cos(g.grad_phase + 3.0f));
            BYTE b2 = static_cast<BYTE>(85 + 30 * std::cos(g.grad_phase));

            LinearGradientBrush grad(
                Point(240, 0),
                Point(rc.right, rc.bottom),
                Color(255, r1, g1, b1),
                Color(255, r2, g2, b2));
            gr.FillRectangle(&grad, 240, 0, rc.right - 240, rc.bottom);
        } else {
            RECT right_rc = { 240, 0, rc.right, rc.bottom };
            FillRect(mem_dc, &right_rc, g.hbr_bg);
        }

        // Левый сайдбар
        RECT side_rc = { 0, 0, 240, rc.bottom };
        FillRect(mem_dc, &side_rc, g.hbr_sidebar);

        // Мягкий разделитель
        Pen div_pen(Color(90, 148, 163, 184), 1.0f);
        gr.DrawLine(&div_pen, 240.0f, 0.0f, 240.0f, static_cast<float>(rc.bottom));

        // Фоновые частицы
        if (g.en_particles) {
            for (const auto& p : g.bg_particles) {
                draw_shape(gr, p, g.shape, p.alpha);
            }
        }

        // След за курсором
        for (const auto& p : g.cursor_particles) {
            float t = p.life / p.max_life;
            BYTE a = static_cast<BYTE>(p.alpha * t);
            Particle scaled = p;
            scaled.size = max(1.5f, p.size * (0.4f + 0.6f * t));
            draw_shape(gr, scaled, g.shape, a);
        }

        // Тексты
        SetBkMode(mem_dc, TRANSPARENT);
        SetTextColor(mem_dc, RGB(240, 242, 250));
        SelectObject(mem_dc, g.hfont_title);
        TextOutW(mem_dc, 22, 24, L"WinClean", 8);

        std::wstring title, desc;
        switch (g.current_tab) {
        case TAB_TEMP:
            title = L"Очистка TEMP";
            desc = L"Удаляет безопасные временные файлы текущего пользователя.";
            break;
        case TAB_DNS:
            title = L"Сброс DNS-кэша";
            desc = L"Выполняет ipconfig /flushdns для обновления сетевого кэша.";
            break;
        case TAB_PARTICLES:
            title = L"Частицы и форма";
            desc = L"Выбери форму частиц: кружочки, снежинки, звёздочки или ромбы.";
            break;
        case TAB_CURSOR:
            title = L"Частицы за курсором";
            desc = L"Мягкий след повторяет выбранную форму частиц.";
            break;
        case TAB_THEME:
            title = L"Фон и градиент";
            desc = L"Включи переливающийся градиент или задай свой цвет.";
            break;
        }

        SetTextColor(mem_dc, RGB(255, 255, 255));
        SelectObject(mem_dc, g.hfont_title);
        TextOutW(mem_dc, 270, 48, title.c_str(), static_cast<int>(title.size()));

        SetTextColor(mem_dc, RGB(203, 213, 225));
        SelectObject(mem_dc, g.hfont_normal);
        TextOutW(mem_dc, 270, 95, desc.c_str(), static_cast<int>(desc.size()));

        SetTextColor(mem_dc, RGB(134, 239, 172));
        SelectObject(mem_dc, g.hfont_small);
        TextOutW(mem_dc, 270, rc.bottom - 48, g.status_text.c_str(),
                 static_cast<int>(g.status_text.size()));

        BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem_dc, 0, 0, SRCCOPY);
        SelectObject(mem_dc, old_bmp);
        DeleteObject(mem_bmp);
        DeleteDC(mem_dc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_DESTROY:
        KillTimer(hwnd, 1);
        if (g.overlay_hwnd) DestroyWindow(g.overlay_hwnd);
        if (g.hbr_bg) DeleteObject(g.hbr_bg);
        if (g.hbr_sidebar) DeleteObject(g.hbr_sidebar);
        if (g.hfont_title) DeleteObject(g.hfont_title);
        if (g.hfont_normal) DeleteObject(g.hfont_normal);
        if (g.hfont_small) DeleteObject(g.hfont_small);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nCmdShow) {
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
        WS_OVERLAPPEDWINDOW & ~WS_MAXIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, 840, 490,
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
