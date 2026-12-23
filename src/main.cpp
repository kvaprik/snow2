#include <windows.h>
#include <commdlg.h>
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

// Идентификаторы элементов управления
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

    ID_BTN_RUN_CLEAN = 301,
    ID_BTN_PICK_COLOR,
    ID_BTN_THEME_DARK,
    ID_BTN_THEME_BLUE,
    ID_BTN_THEME_PURPLE
};

enum TabId {
    TAB_TEMP = 0,
    TAB_DNS,
    TAB_PARTICLES,
    TAB_CURSOR,
    TAB_THEME
};

struct Particle {
    float x, y;
    float vx, vy;
    float life;
    float max_life;
    float size;
    COLORREF color;
};

struct AppState {
    TabId current_tab = TAB_TEMP;
    bool en_temp = true;
    bool en_dns = true;
    bool en_particles = true;
    bool en_cursor = true;

    COLORREF bg_color = RGB(22, 24, 34);
    COLORREF sidebar_color = RGB(16, 17, 25);
    COLORREF accent_color = RGB(99, 102, 241);

    std::wstring status_text = L"Готово. Выбери раздел слева.";
    std::vector<Particle> bg_particles;
    std::vector<Particle> cursor_particles;

    HBRUSH hbr_bg = nullptr;
    HBRUSH hbr_sidebar = nullptr;
    HFONT hfont_title = nullptr;
    HFONT hfont_normal = nullptr;
    HFONT hfont_small = nullptr;

    HWND btn_run_clean = nullptr;
    HWND btn_pick_color = nullptr;
    HWND btn_theme_dark = nullptr;
    HWND btn_theme_blue = nullptr;
    HWND btn_theme_purple = nullptr;

    HWND chk_temp = nullptr;
    HWND chk_dns = nullptr;
    HWND chk_particles = nullptr;
    HWND chk_cursor = nullptr;

    HWND nav_btns[5]{};
} g;

// --- Вспомогательные функции оптимизации ---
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

// --- Работа с частицами ---
void init_bg_particles(int width, int height) {
    g.bg_particles.clear();
    for (int i = 0; i < 45; ++i) {
        Particle p{};
        p.x = static_cast<float>(rand() % (width > 220 ? width - 220 : 600) + 220);
        p.y = static_cast<float>(rand() % (height > 0 ? height : 500));
        p.vx = ((rand() % 100) / 100.0f - 0.5f) * 1.4f;
        p.vy = ((rand() % 100) / 100.0f - 0.5f) * 1.4f;
        p.size = static_cast<float>((rand() % 3) + 2);
        p.life = 1.0f;
        p.max_life = 1.0f;
        p.color = RGB(129, 140, 248);
        g.bg_particles.push_back(p);
    }
}

void spawn_cursor_particle(int x, int y) {
    if (!g.en_cursor || x < 220) return;
    if (g.cursor_particles.size() > 140) return;
    for (int i = 0; i < 2; ++i) {
        Particle p{};
        p.x = static_cast<float>(x);
        p.y = static_cast<float>(y);
        p.vx = ((rand() % 100) / 100.0f - 0.5f) * 2.5f;
        p.vy = ((rand() % 100) / 100.0f - 0.5f) * 2.5f - 0.5f;
        p.size = static_cast<float>((rand() % 4) + 2);
        p.max_life = 35.0f;
        p.life = p.max_life;
        p.color = RGB(167, 139, 250);
        g.cursor_particles.push_back(p);
    }
}

void update_particles(int width, int height) {
    if (g.en_particles) {
        for (auto& p : g.bg_particles) {
            p.x += p.vx;
            p.y += p.vy;
            if (p.x < 220) { p.x = 220; p.vx = -p.vx; }
            if (p.x > width) { p.x = static_cast<float>(width); p.vx = -p.vx; }
            if (p.y < 0) { p.y = 0; p.vy = -p.vy; }
            if (p.y > height) { p.y = static_cast<float>(height); p.vy = -p.vy; }
        }
    }

    for (size_t i = 0; i < g.cursor_particles.size(); ) {
        auto& p = g.cursor_particles[i];
        p.x += p.vx;
        p.y += p.vy;
        p.life -= 1.0f;
        if (p.life <= 0.0f) {
            g.cursor_particles.erase(g.cursor_particles.begin() + i);
        } else {
            ++i;
        }
    }
}

void update_brushes() {
    if (g.hbr_bg) DeleteObject(g.hbr_bg);
    if (g.hbr_sidebar) DeleteObject(g.hbr_sidebar);
    g.hbr_bg = CreateSolidBrush(g.bg_color);
    g.hbr_sidebar = CreateSolidBrush(g.sidebar_color);
}

// --- Переключение видимости элементов для выбранной вкладки ---
void update_tab_visibility() {
    ShowWindow(g.btn_run_clean, (g.current_tab == TAB_TEMP || g.current_tab == TAB_DNS) ? SW_SHOW : SW_HIDE);

    bool show_theme = (g.current_tab == TAB_THEME);
    ShowWindow(g.btn_pick_color, show_theme ? SW_SHOW : SW_HIDE);
    ShowWindow(g.btn_theme_dark, show_theme ? SW_SHOW : SW_HIDE);
    ShowWindow(g.btn_theme_blue, show_theme ? SW_SHOW : SW_HIDE);
    ShowWindow(g.btn_theme_purple, show_theme ? SW_SHOW : SW_HIDE);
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
                msg = L"Очистка TEMP завершена: удалено " + std::to_wstring(stats.files_deleted) +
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

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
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

        // Левая панель: кнопки навигации + галочки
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
                16, y, 150, 36, hwnd, (HMENU)(INT_PTR)nav_ids[i], nullptr, nullptr);
            SendMessageW(g.nav_btns[i], WM_SETFONT, (WPARAM)g.hfont_small, TRUE);
        }

        // Галочки напротив первых 4 функций
        g.chk_temp = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                   178, 83, 22, 22, hwnd, (HMENU)ID_CHK_TEMP, nullptr, nullptr);
        g.chk_dns = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                  178, 131, 22, 22, hwnd, (HMENU)ID_CHK_DNS, nullptr, nullptr);
        g.chk_particles = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                        178, 179, 22, 22, hwnd, (HMENU)ID_CHK_PARTICLES, nullptr, nullptr);
        g.chk_cursor = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                     178, 227, 22, 22, hwnd, (HMENU)ID_CHK_CURSOR, nullptr, nullptr);

        SendMessageW(g.chk_temp, BM_SETCHECK, BST_CHECKED, 0);
        SendMessageW(g.chk_dns, BM_SETCHECK, BST_CHECKED, 0);
        SendMessageW(g.chk_particles, BM_SETCHECK, BST_CHECKED, 0);
        SendMessageW(g.chk_cursor, BM_SETCHECK, BST_CHECKED, 0);

        // Кнопки правой рабочей области
        g.btn_run_clean = CreateWindowW(
            L"BUTTON", L"Запустить",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            260, 175, 190, 42, hwnd, (HMENU)ID_BTN_RUN_CLEAN, nullptr, nullptr);
        SendMessageW(g.btn_run_clean, WM_SETFONT, (WPARAM)g.hfont_normal, TRUE);

        g.btn_pick_color = CreateWindowW(
            L"BUTTON", L"Выбрать свой цвет...",
            WS_CHILD | BS_PUSHBUTTON,
            260, 175, 220, 40, hwnd, (HMENU)ID_BTN_PICK_COLOR, nullptr, nullptr);
        g.btn_theme_dark = CreateWindowW(
            L"BUTTON", L"Тёмный графит",
            WS_CHILD | BS_PUSHBUTTON,
            260, 230, 160, 36, hwnd, (HMENU)ID_BTN_THEME_DARK, nullptr, nullptr);
        g.btn_theme_blue = CreateWindowW(
            L"BUTTON", L"Глубокий синий",
            WS_CHILD | BS_PUSHBUTTON,
            435, 230, 160, 36, hwnd, (HMENU)ID_BTN_THEME_BLUE, nullptr, nullptr);
        g.btn_theme_purple = CreateWindowW(
            L"BUTTON", L"Фиолетовый неон",
            WS_CHILD | BS_PUSHBUTTON,
            260, 278, 160, 36, hwnd, (HMENU)ID_BTN_THEME_PURPLE, nullptr, nullptr);

        SendMessageW(g.btn_pick_color, WM_SETFONT, (WPARAM)g.hfont_normal, TRUE);
        SendMessageW(g.btn_theme_dark, WM_SETFONT, (WPARAM)g.hfont_small, TRUE);
        SendMessageW(g.btn_theme_blue, WM_SETFONT, (WPARAM)g.hfont_small, TRUE);
        SendMessageW(g.btn_theme_purple, WM_SETFONT, (WPARAM)g.hfont_small, TRUE);

        RECT rc{};
        GetClientRect(hwnd, &rc);
        init_bg_particles(rc.right, rc.bottom);
        update_tab_visibility();

        SetTimer(hwnd, 1, 16, nullptr); // ~60 FPS для частиц
        return 0;
    }

    case WM_COMMAND: {
        int id = LOWORD(wp);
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
        } else if (id == ID_BTN_RUN_CLEAN) {
            execute_optimization(hwnd);
        } else if (id == ID_BTN_PICK_COLOR) {
            pick_custom_color(hwnd);
        } else if (id == ID_BTN_THEME_DARK) {
            apply_color(RGB(22, 24, 34));
            InvalidateRect(hwnd, nullptr, TRUE);
        } else if (id == ID_BTN_THEME_BLUE) {
            apply_color(RGB(15, 29, 54));
            InvalidateRect(hwnd, nullptr, TRUE);
        } else if (id == ID_BTN_THEME_PURPLE) {
            apply_color(RGB(38, 19, 58));
            InvalidateRect(hwnd, nullptr, TRUE);
        }
        return 0;
    }

    case WM_MOUSEMOVE: {
        int x = LOWORD(lp);
        int y = HIWORD(lp);
        spawn_cursor_particle(x, y);
        return 0;
    }

    case WM_TIMER: {
        RECT rc{};
        GetClientRect(hwnd, &rc);
        update_particles(rc.right, rc.bottom);
        RECT right_area = { 220, 0, rc.right, rc.bottom };
        InvalidateRect(hwnd, &right_area, FALSE);
        return 0;
    }

    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wp;
        SetBkColor(hdc, g.sidebar_color);
        SetTextColor(hdc, RGB(230, 232, 240));
        return (INT_PTR)g.hbr_sidebar;
    }

    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc{};
        GetClientRect(hwnd, &rc);

        // Двойная буферизация, чтобы частицы не мерцали
        HDC mem_dc = CreateCompatibleDC(hdc);
        HBITMAP mem_bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
        HGDIOBJ old_bmp = SelectObject(mem_dc, mem_bmp);

        // Фон правой области
        RECT right_rc = { 220, 0, rc.right, rc.bottom };
        FillRect(mem_dc, &right_rc, g.hbr_bg);

        // Левый сайдбар
        RECT side_rc = { 0, 0, 220, rc.bottom };
        FillRect(mem_dc, &side_rc, g.hbr_sidebar);

        // Линия-разделитель
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(55, 60, 85));
        HGDIOBJ old_pen = SelectObject(mem_dc, pen);
        MoveToEx(mem_dc, 220, 0, nullptr);
        LineTo(mem_dc, 220, rc.bottom);
        SelectObject(mem_dc, old_pen);
        DeleteObject(pen);

        // Рисуем фоновые частицы
        if (g.en_particles) {
            HBRUSH p_brush = CreateSolidBrush(RGB(129, 140, 248));
            HGDIOBJ old_b = SelectObject(mem_dc, p_brush);
            HPEN null_pen = CreatePen(PS_NULL, 0, 0);
            HGDIOBJ old_p = SelectObject(mem_dc, null_pen);
            for (const auto& p : g.bg_particles) {
                int s = static_cast<int>(p.size);
                Ellipse(mem_dc, static_cast<int>(p.x - s), static_cast<int>(p.y - s),
                        static_cast<int>(p.x + s), static_cast<int>(p.y + s));
            }
            SelectObject(mem_dc, old_p);
            SelectObject(mem_dc, old_b);
            DeleteObject(null_pen);
            DeleteObject(p_brush);
        }

        // Рисуем частицы за курсором
        for (const auto& p : g.cursor_particles) {
            HBRUSH c_brush = CreateSolidBrush(p.color);
            HGDIOBJ old_b = SelectObject(mem_dc, c_brush);
            HPEN null_pen = CreatePen(PS_NULL, 0, 0);
            HGDIOBJ old_p = SelectObject(mem_dc, null_pen);
            float scale = p.life / p.max_life;
            int s = static_cast<int>(p.size * scale) + 1;
            Ellipse(mem_dc, static_cast<int>(p.x - s), static_cast<int>(p.y - s),
                    static_cast<int>(p.x + s), static_cast<int>(p.y + s));
            SelectObject(mem_dc, old_p);
            SelectObject(mem_dc, old_b);
            DeleteObject(null_pen);
            DeleteObject(c_brush);
        }

        // Текст в сайдбаре
        SetBkMode(mem_dc, TRANSPARENT);
        SetTextColor(mem_dc, RGB(240, 242, 250));
        SelectObject(mem_dc, g.hfont_title);
        TextOutW(mem_dc, 22, 24, L"WinClean", 8);

        // Заголовок и описание активной вкладки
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
            title = L"Частицы на фоне";
            desc = L"Включай или выключай анимацию галочкой напротив пункта слева.";
            break;
        case TAB_CURSOR:
            title = L"Частицы за курсором";
            desc = L"Подвигай мышкой в этой области — появятся плавные частицы.";
            break;
        case TAB_THEME:
            title = L"Цвет фона";
            desc = L"Выбери готовый пресет или открой палитру для своего цвета.";
            break;
        }

        SetTextColor(mem_dc, RGB(255, 255, 255));
        SelectObject(mem_dc, g.hfont_title);
        TextOutW(mem_dc, 260, 48, title.c_str(), static_cast<int>(title.size()));

        SetTextColor(mem_dc, RGB(180, 188, 210));
        SelectObject(mem_dc, g.hfont_normal);
        TextOutW(mem_dc, 260, 95, desc.c_str(), static_cast<int>(desc.size()));

        // Статус внизу
        SetTextColor(mem_dc, RGB(134, 239, 172));
        SelectObject(mem_dc, g.hfont_small);
        TextOutW(mem_dc, 260, rc.bottom - 48, g.status_text.c_str(),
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
        CW_USEDEFAULT, CW_USEDEFAULT, 820, 480,
        nullptr, nullptr, hInst, nullptr);

    if (!hwnd) return 0;
    ShowWindow(hwnd, nCmdShow);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
