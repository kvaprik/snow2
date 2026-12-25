#include <windows.h>
#include <commdlg.h>
#include <commctrl.h>
#include <dwmapi.h>
#pragma comment(lib, "dwmapi.lib")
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
    ID_NAV_ROOM,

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
    ID_BTN_OPEN_ROOM = 302,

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
    ID_TRK_WIDGET_SCALE_X,
    ID_TRK_WIDGET_SCALE_Y,
    ID_TRK_WIDGET_ALPHA,

    ID_ROOM_CMB_LIGHT = 501,
    ID_ROOM_CMB_WEATHER,
    ID_ROOM_CMB_SEASON,
    ID_ROOM_CMB_TOD,
    ID_ROOM_CMB_GARLAND_COLOR,
    ID_ROOM_BTN_GARLAND_TOGGLE,
    ID_ROOM_BTN_CLEAR_TOYS,
    ID_ROOM_TRK_ROT,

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
    TAB_WIDGET,
    TAB_ROOM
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

enum RoomLightMode {
    LIGHT_BULBS = 0,
    LIGHT_GARLAND_ONLY,
    LIGHT_BOTH,
    LIGHT_OFF
};

enum GarlandPalette {
    GARLAND_MULTI = 0,
    GARLAND_GOLD,
    GARLAND_ICE,
    GARLAND_NEON
};

enum RoomSeason {
    SEASON_WINTER = 0,
    SEASON_SPRING,
    SEASON_SUMMER,
    SEASON_AUTUMN
};

enum RoomTimeOfDay {
    TOD_MORNING = 0,
    TOD_DAY,
    TOD_SUNSET,
    TOD_NIGHT
};

enum RoomWeather {
    WEATHER_SUN = 0,
    WEATHER_RAIN,
    WEATHER_SNOW
};

enum ToyType {
    TOY_BALL_RED = 0,
    TOY_BALL_GOLD,
    TOY_BALL_BLUE,
    TOY_BELL,
    TOY_CANDY,
    TOY_STAR,
    TOY_GIFT
};

struct PlacedToy {
    float norm_x;
    float norm_y;
    ToyType type;
};

struct WeatherDrop {
    float x, y;
    float vx, vy;
    float size;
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
    int widget_scale_x = 65;
    int widget_scale_y = 65;
    int widget_alpha = 90;
    std::wstring widget_custom_path;
    std::unique_ptr<Image> widget_image;
    UINT widget_frame_count = 1;
    UINT widget_frame_index = 0;
    int widget_frame_tick = 0;
    GUID widget_frame_dim{};

    // комната
    HWND room_hwnd = nullptr;
    bool box_open = false;
    bool garland_on_tree = true;
    GarlandPalette garland_palette = GARLAND_MULTI;
    ToyType selected_toy = TOY_BALL_RED;
    RoomLightMode room_light = LIGHT_BOTH;
    RoomSeason room_season = SEASON_WINTER;
    RoomTimeOfDay room_tod = TOD_NIGHT;
    RoomWeather room_weather = WEATHER_SNOW;
    int room_rot_deg = 0;
    float room_phase = 0.0f;
    std::vector<PlacedToy> tree_toys;
    std::vector<WeatherDrop> weather_drops;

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
    HWND btn_open_room = nullptr;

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
    HWND trk_widget_scale_x = nullptr;
    HWND trk_widget_scale_y = nullptr;
    HWND trk_widget_alpha = nullptr;

    HWND chk_temp = nullptr;
    HWND chk_dns = nullptr;
    HWND chk_particles = nullptr;
    HWND chk_cursor = nullptr;
    HWND chk_widget = nullptr;
    HWND chk_overlay = nullptr;
    HWND chk_cursor_overlay = nullptr;
    HWND chk_game_mode = nullptr;

    HWND nav_btns[7]{};
    const wchar_t* nav_labels[7] = {
        L"Очистка TEMP",
        L"Сброс DNS",
        L"Частицы (фон)",
        L"След курсора",
        L"Цвет фона",
        L"Виджет на ПК",
        L"Уютная комната"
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

// --- Уютная комната (детальная 2.5D-ёлка, обои, мебель, гирлянда с цветами) ---
RectF get_room_window_rect(int w, int h) {
    return RectF(w * 0.05f, h * 0.19f, w * 0.31f, h * 0.42f);
}

RectF get_room_tree_rect(int w, int h) {
    return RectF(w * 0.45f, h * 0.20f, w * 0.32f, h * 0.63f);
}

RectF get_room_box_rect(int w, int h) {
    return RectF(w * 0.80f, h * 0.65f, w * 0.14f, h * 0.17f);
}

void get_garland_colors(GarlandPalette pal, COLORREF out[4]) {
    if (pal == GARLAND_GOLD) {
        out[0] = RGB(253, 224, 71);
        out[1] = RGB(251, 191, 36);
        out[2] = RGB(245, 158, 11);
        out[3] = RGB(254, 240, 138);
    } else if (pal == GARLAND_ICE) {
        out[0] = RGB(125, 211, 252);
        out[1] = RGB(56, 189, 248);
        out[2] = RGB(186, 230, 253);
        out[3] = RGB(224, 242, 254);
    } else if (pal == GARLAND_NEON) {
        out[0] = RGB(244, 114, 182);
        out[1] = RGB(168, 85, 247);
        out[2] = RGB(34, 211, 238);
        out[3] = RGB(74, 222, 128);
    } else {
        out[0] = RGB(248, 113, 113);
        out[1] = RGB(250, 204, 21);
        out[2] = RGB(56, 189, 248);
        out[3] = RGB(74, 222, 128);
    }
}

void init_room_weather(const RectF& win) {
    g.weather_drops.clear();
    int count = (g.room_weather == WEATHER_RAIN) ? 80 : (g.room_weather == WEATHER_SNOW ? 60 : 0);
    for (int i = 0; i < count; ++i) {
        WeatherDrop d{};
        d.x = win.X + static_cast<float>(rand() % std::max(1, static_cast<int>(win.Width)));
        d.y = win.Y + static_cast<float>(rand() % std::max(1, static_cast<int>(win.Height)));
        if (g.room_weather == WEATHER_RAIN) {
            d.vx = -1.6f;
            d.vy = 6.8f + (rand() % 40) / 10.0f;
            d.size = 11.0f + (rand() % 8);
        } else {
            d.vx = ((rand() % 100) / 100.0f - 0.5f) * 0.9f;
            d.vy = 0.85f + (rand() % 20) / 10.0f;
            d.size = 2.4f + (rand() % 3);
        }
        g.weather_drops.push_back(d);
    }
}

void draw_toy_icon(Graphics& gr, ToyType t, float cx, float cy, float r) {
    if (t == TOY_BALL_RED || t == TOY_BALL_GOLD || t == TOY_BALL_BLUE) {
        COLORREF c = (t == TOY_BALL_RED) ? RGB(239, 68, 68)
                     : (t == TOY_BALL_GOLD) ? RGB(250, 204, 21)
                                            : RGB(56, 189, 248);
        SolidBrush cap(Color(255, 226, 232, 240));
        gr.FillRectangle(&cap, cx - r * 0.25f, cy - r * 1.25f, r * 0.5f, r * 0.35f);

        LinearGradientBrush b(PointF(cx - r, cy - r), PointF(cx + r, cy + r),
                              to_gp(shift_color(c, 55), 255), to_gp(shift_color(c, -55), 255));
        gr.FillEllipse(&b, cx - r, cy - r, r * 2.0f, r * 2.0f);

        SolidBrush hi(Color(165, 255, 255, 255));
        gr.FillEllipse(&hi, cx - r * 0.55f, cy - r * 0.6f, r * 0.45f, r * 0.32f);
    } else if (t == TOY_BELL) {
        GraphicsPath p;
        p.AddBezier(cx, cy - r, cx - r * 0.9f, cy - r * 0.3f, cx - r * 0.9f, cy + r * 0.5f, cx - r * 1.15f, cy + r * 0.85f);
        p.AddLine(cx - r * 1.15f, cy + r * 0.85f, cx + r * 1.15f, cy + r * 0.85f);
        p.AddBezier(cx + r * 0.9f, cy + r * 0.5f, cx + r * 0.9f, cy - r * 0.3f, cx, cy - r, cx, cy - r);
        SolidBrush b(Color(255, 251, 191, 36));
        gr.FillPath(&b, &p);
        SolidBrush cl(Color(255, 180, 83, 9));
        gr.FillEllipse(&cl, cx - r * 0.25f, cy + r * 0.72f, r * 0.5f, r * 0.4f);
    } else if (t == TOY_CANDY) {
        Pen cane(Color(255, 248, 250, 252), r * 0.48f);
        cane.SetStartCap(LineCapRound);
        cane.SetEndCap(LineCapRound);
        gr.DrawLine(&cane, cx - r * 0.3f, cy + r, cx - r * 0.3f, cy - r * 0.2f);
        gr.DrawArc(&cane, cx - r * 0.3f, cy - r, r * 1.1f, r * 1.1f, 180.0f, 180.0f);
        Pen stripe(Color(255, 239, 68, 68), r * 0.2f);
        gr.DrawLine(&stripe, cx - r * 0.3f, cy + r * 0.55f, cx - r * 0.3f, cy + r * 0.1f);
    } else if (t == TOY_STAR) {
        PointF pts[10];
        for (int i = 0; i < 10; ++i) {
            float rad = (i % 2 == 0) ? r * 1.25f : r * 0.52f;
            float ang = (i * 36.0f - 90.0f) * 3.14159265f / 180.0f;
            pts[i] = PointF(cx + std::cos(ang) * rad, cy + std::sin(ang) * rad);
        }
        SolidBrush b(Color(255, 253, 224, 71));
        gr.FillPolygon(&b, pts, 10);
    } else {
        SolidBrush box(Color(255, 168, 85, 247));
        gr.FillRectangle(&box, cx - r, cy - r * 0.7f, r * 2.0f, r * 1.7f);
        SolidBrush rib(Color(255, 250, 204, 21));
        gr.FillRectangle(&rib, cx - r * 0.2f, cy - r * 0.7f, r * 0.4f, r * 1.7f);
        gr.FillRectangle(&rib, cx - r, cy - r * 0.05f, r * 2.0f, r * 0.35f);
    }
}

void draw_room_scene(Graphics& gr, int w, int h) {
    // Верхняя панель под компактные селекторы
    SolidBrush top_bar(Color(245, 18, 22, 42));
    gr.FillRectangle(&top_bar, 0, 0, w, 54);
    Pen top_line(Color(110, 148, 163, 184), 1.0f);
    gr.DrawLine(&top_line, 0, 54, w, 54);

    // Уютные полосатые обои
    float wall_h = h * 0.76f;
    COLORREF wall_base = (g.room_tod == TOD_NIGHT) ? RGB(30, 34, 58)
                         : (g.room_tod == TOD_SUNSET) ? RGB(88, 50, 68)
                         : (g.room_tod == TOD_MORNING) ? RGB(112, 98, 122)
                                                       : RGB(130, 118, 136);
    LinearGradientBrush wall_br(Point(0, 54), Point(0, static_cast<int>(wall_h)),
                              to_gp(wall_base, 255), to_gp(shift_color(wall_base, -18), 255));
    gr.FillRectangle(&wall_br, 0.0f, 54.0f, static_cast<float>(w), wall_h - 54.0f);

    Pen stripe_pen(Color(34, 255, 255, 255), 3.0f);
    for (int x = 0; x < w; x += 28) {
        gr.DrawLine(&stripe_pen, static_cast<float>(x), 54.0f, static_cast<float>(x), wall_h);
    }

    // Плинтус
    SolidBrush baseboard(Color(255, 46, 32, 26));
    gr.FillRectangle(&baseboard, 0.0f, wall_h - 14.0f, static_cast<float>(w), 14.0f);

    // Пол с досками
    COLORREF floor_c = (g.room_tod == TOD_NIGHT) ? RGB(38, 25, 20) : RGB(88, 56, 40);
    LinearGradientBrush floor_br(Point(0, static_cast<int>(wall_h)), Point(0, h),
                               to_gp(shift_color(floor_c, 10), 255), to_gp(shift_color(floor_c, -22), 255));
    gr.FillRectangle(&floor_br, 0.0f, wall_h, static_cast<float>(w), h - wall_h);
    Pen plank_pen(Color(65, 20, 12, 8));
    for (float y = wall_h + 18.0f; y < h; y += 22.0f) {
        gr.DrawLine(&plank_pen, 0.0f, y, static_cast<float>(w), y);
    }

    // Картина на стене справа от окна
    RectF pic(w * 0.385f, h * 0.22f, w * 0.11f, h * 0.18f);
    SolidBrush pic_frame(Color(255, 120, 78, 44));
    gr.FillRectangle(&pic_frame, pic.X - 5.0f, pic.Y - 5.0f, pic.Width + 10.0f, pic.Height + 10.0f);
    LinearGradientBrush pic_sky(PointF(pic.X, pic.Y), PointF(pic.X, pic.GetBottom()),
                              Color(255, 251, 146, 60), Color(255, 79, 70, 229));
    gr.FillRectangle(&pic_sky, pic);
    SolidBrush pic_hill(Color(255, 30, 41, 59));
    gr.FillEllipse(&pic_hill, pic.X - 10.0f, pic.GetBottom() - 28.0f, pic.Width + 20.0f, 36.0f);

    // Полка с книгами
    RectF shelf(w * 0.05f, h * 0.67f, w * 0.31f, 12.0f);
    SolidBrush shelf_br(Color(255, 110, 68, 38));
    gr.FillRectangle(&shelf_br, shelf);
    COLORREF book_cols[4] = { RGB(220, 38, 38), RGB(37, 99, 235), RGB(234, 179, 8), RGB(22, 163, 74) };
    for (int i = 0; i < 6; ++i) {
        float bh = 24.0f + (i % 3) * 7.0f;
        SolidBrush bb(to_gp(book_cols[i % 4], 235));
        gr.FillRectangle(&bb, shelf.X + 16.0f + i * 19.0f, shelf.Y - bh, 15.0f, bh);
    }

    // Торшер слева от ёлки
    float lamp_x = w * 0.395f;
    Pen stand_pen(Color(255, 212, 175, 55), 4.0f);
    gr.DrawLine(&stand_pen, lamp_x, wall_h, lamp_x, h * 0.42f);
    PointF shade[4] = {
        { lamp_x - 24.0f, h * 0.42f }, { lamp_x + 24.0f, h * 0.42f },
        { lamp_x + 36.0f, h * 0.50f }, { lamp_x - 36.0f, h * 0.50f }
    };
    SolidBrush shade_br(Color(245, 254, 240, 138));
    gr.FillPolygon(&shade_br, shade, 4);

    // Ковёр под ёлкой
    SolidBrush rug_shadow(Color(95, 0, 0, 0));
    gr.FillEllipse(&rug_shadow, w * 0.42f, h * 0.77f, w * 0.46f, h * 0.14f);
    SolidBrush rug(Color(200, 127, 29, 29));
    gr.FillEllipse(&rug, w * 0.43f, h * 0.76f, w * 0.42f, h * 0.12f);

    // Окно
    RectF win = get_room_window_rect(w, h);
    COLORREF sky1 = RGB(15, 23, 42), sky2 = RGB(30, 41, 59);
    if (g.room_tod == TOD_DAY) { sky1 = RGB(56, 189, 248); sky2 = RGB(186, 230, 253); }
    else if (g.room_tod == TOD_MORNING) { sky1 = RGB(251, 146, 60); sky2 = RGB(254, 215, 170); }
    else if (g.room_tod == TOD_SUNSET) { sky1 = RGB(190, 24, 93); sky2 = RGB(251, 146, 60); }

    LinearGradientBrush sky_br(PointF(win.X, win.Y), PointF(win.X, win.GetBottom()),
                             to_gp(sky1, 255), to_gp(sky2, 255));
    gr.FillRectangle(&sky_br, win);

    if (g.room_weather == WEATHER_SUN && g.room_tod != TOD_NIGHT) {
        SolidBrush sun(Color(235, 253, 224, 71));
        gr.FillEllipse(&sun, win.GetRight() - 72.0f, win.Y + 18.0f, 42.0f, 42.0f);
    } else if (g.room_tod == TOD_NIGHT) {
        SolidBrush moon(Color(225, 241, 245, 249));
        gr.FillEllipse(&moon, win.GetRight() - 66.0f, win.Y + 20.0f, 32.0f, 32.0f);
    }

    COLORREF ground_c = RGB(226, 232, 240);
    COLORREF tree_c = RGB(71, 85, 105);
    if (g.room_season == SEASON_SPRING) { ground_c = RGB(74, 222, 128); tree_c = RGB(134, 239, 172); }
    else if (g.room_season == SEASON_SUMMER) { ground_c = RGB(22, 163, 74); tree_c = RGB(21, 128, 61); }
    else if (g.room_season == SEASON_AUTUMN) { ground_c = RGB(217, 119, 6); tree_c = RGB(234, 88, 12); }

    SolidBrush gnd_br(to_gp(ground_c, 255));
    gr.FillRectangle(&gnd_br, win.X, win.GetBottom() - 44.0f, win.Width, 44.0f);
    SolidBrush hill_tree(to_gp(tree_c, 255));
    gr.FillEllipse(&hill_tree, win.X + 16.0f, win.GetBottom() - 80.0f, 74.0f, 48.0f);
    gr.FillEllipse(&hill_tree, win.X + 74.0f, win.GetBottom() - 70.0f, 62.0f, 40.0f);

    for (const auto& d : g.weather_drops) {
        if (g.room_weather == WEATHER_RAIN) {
            Pen rp(Color(185, 186, 230, 253), 1.6f);
            gr.DrawLine(&rp, d.x, d.y, d.x + d.vx * 2.5f, d.y + d.size);
        } else if (g.room_weather == WEATHER_SNOW) {
            SolidBrush sb(Color(230, 255, 255, 255));
            gr.FillEllipse(&sb, d.x, d.y, d.size, d.size);
        }
    }

    // Шторы по бокам окна
    SolidBrush curtain(Color(230, 153, 27, 27));
    gr.FillRectangle(&curtain, win.X - 18.0f, win.Y - 10.0f, 30.0f, win.Height + 16.0f);
    gr.FillRectangle(&curtain, win.GetRight() - 12.0f, win.Y - 10.0f, 30.0f, win.Height + 16.0f);

    Pen frame_pen(Color(255, 241, 245, 249), 7.0f);
    gr.DrawRectangle(&frame_pen, win);
    Pen cross_pen(Color(255, 241, 245, 249), 3.5f);
    gr.DrawLine(&cross_pen, win.X + win.Width * 0.5f, win.Y, win.X + win.Width * 0.5f, win.GetBottom());
    gr.DrawLine(&cross_pen, win.X, win.Y + win.Height * 0.5f, win.GetRight(), win.Y + win.Height * 0.5f);

    // Детальная 2.5D-ёлка (6 ярусов с зубчиками и тенью)
    RectF tr = get_room_tree_rect(w, h);
    float cx = tr.X + tr.Width * 0.5f;
    float rot_rad = g.room_rot_deg * 3.14159265f / 180.0f;
    float depth_scale = 0.70f + 0.30f * std::cos(rot_rad);

    SolidBrush trunk(Color(255, 86, 52, 28));
    gr.FillRectangle(&trunk, cx - tr.Width * 0.09f, tr.GetBottom() - 32.0f, tr.Width * 0.18f, 36.0f);

    const int tiers = 6;
    for (int i = 0; i < tiers; ++i) {
        float t0 = static_cast<float>(i) / tiers;
        float t1 = static_cast<float>(i + 1) / tiers;
        float top_y = tr.Y + t0 * (tr.Height - 54.0f);
        float bot_y = tr.Y + 46.0f + t1 * (tr.Height - 66.0f);
        float half_w = (tr.Width * (0.14f + 0.38f * t1)) * depth_scale;
        float ridge_x = cx + std::sin(rot_rad) * 16.0f;

        PointF left_poly[5] = {
            PointF(cx, top_y),
            PointF(cx - half_w * 0.65f, (top_y + bot_y) * 0.5f),
            PointF(cx - half_w, bot_y),
            PointF(cx - half_w * 0.35f, bot_y - 8.0f),
            PointF(ridge_x, bot_y - 4.0f)
        };
        PointF right_poly[5] = {
            PointF(cx, top_y),
            PointF(ridge_x, bot_y - 4.0f),
            PointF(cx + half_w * 0.35f, bot_y - 8.0f),
            PointF(cx + half_w, bot_y),
            PointF(cx + half_w * 0.65f, (top_y + bot_y) * 0.5f)
        };

        LinearGradientBrush l_br(PointF(cx - half_w, top_y), PointF(ridge_x, bot_y),
                                 Color(255, 22, 101, 52), Color(255, 34, 197, 94));
        LinearGradientBrush r_br(PointF(ridge_x, top_y), PointF(cx + half_w, bot_y),
                                 Color(255, 15, 76, 40), Color(255, 6, 78, 59));
        gr.FillPolygon(&l_br, left_poly, 5);
        gr.FillPolygon(&r_br, right_poly, 5);

        if (g.room_season == SEASON_WINTER) {
            Pen frost(Color(165, 241, 245, 249), 2.4f);
            gr.DrawLine(&frost, cx - half_w * 0.85f, bot_y - 2.0f, cx - half_w * 0.15f, bot_y - 6.0f);
            gr.DrawLine(&frost, cx + half_w * 0.15f, bot_y - 6.0f, cx + half_w * 0.85f, bot_y - 2.0f);
        }
    }

    draw_toy_icon(gr, TOY_STAR, cx, tr.Y + 6.0f, 15.0f);

    for (const auto& toy : g.tree_toys) {
        float half_w = (tr.Width * (0.14f + 0.36f * toy.norm_y)) * depth_scale;
        float tx = cx + toy.norm_x * half_w;
        float ty = tr.Y + 26.0f + toy.norm_y * (tr.Height - 70.0f);
        draw_toy_icon(gr, toy.type, tx, ty, 10.0f);
    }

    // Гирлянда на ёлке (с выбором цвета)
    bool show_garland = g.garland_on_tree && (g.room_light == LIGHT_GARLAND_ONLY || g.room_light == LIGHT_BOTH);
    if (show_garland) {
        COLORREF cols[4]{};
        get_garland_colors(g.garland_palette, cols);
        Pen wire(Color(120, 30, 41, 59), 1.6f);
        PointF prev{};
        for (int i = 0; i < 28; ++i) {
            float fy = tr.Y + 34.0f + (i / 27.0f) * (tr.Height - 80.0f);
            float span = (tr.Width * (0.14f + 0.35f * (i / 27.0f))) * depth_scale * 0.86f;
            float fx = cx + std::sin(i * 1.15f + g.room_phase * 0.35f) * span;
            if (i > 0) gr.DrawLine(&wire, prev.X, prev.Y, fx, fy);
            prev = PointF(fx, fy);

            int blink = static_cast<int>((std::sin(g.room_phase * 3.0f + i * 0.8f) + 1.0f) * 127.0f);
            BYTE a = static_cast<BYTE>(std::clamp(120 + blink / 2, 120, 255));
            SolidBrush glow(to_gp(cols[i % 4], static_cast<BYTE>(a / 3)));
            gr.FillEllipse(&glow, fx - 9.0f, fy - 9.0f, 18.0f, 18.0f);
            SolidBrush gb(to_gp(cols[i % 4], a));
            gr.FillEllipse(&gb, fx - 4.2f, fy - 4.2f, 8.4f, 8.4f);
        }
    }

    // Коробка с игрушками/подарками
    RectF box = get_room_box_rect(w, h);
    SolidBrush box_body(Color(255, 146, 64, 14));
    gr.FillRectangle(&box_body, box);
    Pen box_border(Color(255, 251, 191, 36), 2.2f);
    gr.DrawRectangle(&box_border, box);
    float lid_lift = g.box_open ? -16.0f : 0.0f;
    SolidBrush lid(Color(255, 180, 83, 9));
    gr.FillRectangle(&lid, box.X - 4.0f, box.Y + lid_lift - 12.0f, box.Width + 8.0f, 16.0f);

    FontFamily ff(L"Segoe UI");
    Font f_lbl(&ff, 11.0f, FontStyleBold, UnitPixel);
    SolidBrush lbl_br(Color(245, 254, 243, 199));
    gr.DrawString(g.box_open ? L"Коробка (открыта)" : L"Коробка игрушек", -1, &f_lbl,
                  PointF(box.X - 6.0f, box.GetBottom() + 6.0f), &lbl_br);

    // Освещение лампочек
    if (g.room_light == LIGHT_BULBS || g.room_light == LIGHT_BOTH) {
        SolidBrush lamp_glow(Color(245, 254, 240, 138));
        gr.FillEllipse(&lamp_glow,
                       static_cast<REAL>(lamp_x - 36.0f),
                       static_cast<REAL>(h * 0.42f - 6.0f),
                       static_cast<REAL>(72.0f),
                       static_cast<REAL>(16.0f));
        LinearGradientBrush warm(Point(0, 54), Point(0, h),
                               Color(52, 253, 224, 71), Color(6, 253, 224, 71));
        gr.FillRectangle(&warm, 0.0f, 54.0f, static_cast<float>(w), static_cast<float>(h - 54));
    }

    // Панель выбора игрушек при открытой коробке
    if (g.box_open) {
        RectF pal(w * 0.44f, 64.0f, w * 0.52f, 52.0f);
        GraphicsPath pp;
        add_rounded_rect_path(pp, pal.X, pal.Y, pal.Width, pal.Height, 10.0f);
        SolidBrush pbg(Color(230, 15, 23, 42));
        Pen ppen(Color(210, 196, 181, 253), 1.2f);
        gr.FillPath(&pbg, &pp);
        gr.DrawPath(&ppen, &pp);

        for (int i = 0; i < 7; ++i) {
            float ix = pal.X + 26.0f + i * 54.0f;
            float iy = pal.Y + 26.0f;
            if (static_cast<int>(g.selected_toy) == i) {
                Pen sel(Color(255, 250, 204, 21), 2.0f);
                gr.DrawEllipse(&sel, ix - 18.0f, iy - 18.0f, 36.0f, 36.0f);
            }
            draw_toy_icon(gr, static_cast<ToyType>(i), ix, iy, 9.5f);
        }
    }
}

void fill_combo(HWND hwnd, const wchar_t* const* items, int count, int sel) {
    for (int i = 0; i < count; ++i) SendMessageW(hwnd, CB_ADDSTRING, 0, (LPARAM)items[i]);
    SendMessageW(hwnd, CB_SETCURSEL, sel, 0);
    SendMessageW(hwnd, WM_SETFONT, (WPARAM)g.hfont_small, TRUE);
}

LRESULT CALLBACK RoomProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        init_room_weather(get_room_window_rect(910, 560));
        if (g.tree_toys.empty()) {
            g.tree_toys.push_back({ -0.35f, 0.35f, TOY_BALL_RED });
            g.tree_toys.push_back({ 0.40f, 0.55f, TOY_BALL_GOLD });
            g.tree_toys.push_back({ -0.15f, 0.78f, TOY_GIFT });
        }

        const wchar_t* light_items[] = { L"Свет: Лампочки", L"Свет: Гирлянда", L"Свет: Оба", L"Свет: Выкл" };
        const wchar_t* weather_items[] = { L"Погода: Солнце", L"Погода: Дождь", L"Погода: Снег" };
        const wchar_t* season_items[] = { L"Сезон: Зима", L"Сезон: Весна", L"Сезон: Лето", L"Сезон: Осень" };
        const wchar_t* tod_items[] = { L"Время: Утро", L"Время: День", L"Время: Закат", L"Время: Ночь" };
        const wchar_t* gar_items[] = { L"Гирлянда: Мульти", L"Гирлянда: Золото", L"Гирлянда: Лёд", L"Гирлянда: Неон" };

        HWND c1 = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST, 12, 12, 148, 180, hwnd, (HMENU)ID_ROOM_CMB_LIGHT, nullptr, nullptr);
        HWND c2 = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST, 166, 12, 142, 180, hwnd, (HMENU)ID_ROOM_CMB_WEATHER, nullptr, nullptr);
        HWND c3 = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST, 314, 12, 134, 180, hwnd, (HMENU)ID_ROOM_CMB_SEASON, nullptr, nullptr);
        HWND c4 = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST, 454, 12, 134, 180, hwnd, (HMENU)ID_ROOM_CMB_TOD, nullptr, nullptr);
        HWND c5 = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST, 594, 12, 156, 180, hwnd, (HMENU)ID_ROOM_CMB_GARLAND_COLOR, nullptr, nullptr);

        fill_combo(c1, light_items, 4, static_cast<int>(g.room_light));
        fill_combo(c2, weather_items, 3, static_cast<int>(g.room_weather));
        fill_combo(c3, season_items, 4, static_cast<int>(g.room_season));
        fill_combo(c4, tod_items, 4, static_cast<int>(g.room_tod));
        fill_combo(c5, gar_items, 4, static_cast<int>(g.garland_palette));

        HWND b_gar = CreateWindowW(L"BUTTON", L"Гирлянда: Вкл", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 756, 12, 132, 28, hwnd, (HMENU)ID_ROOM_BTN_GARLAND_TOGGLE, nullptr, nullptr);
        HWND b_clr = CreateWindowW(L"BUTTON", L"Снять игрушки", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 12, 502, 140, 30, hwnd, (HMENU)ID_ROOM_BTN_CLEAR_TOYS, nullptr, nullptr);
        (void)b_gar; (void)b_clr;

        HWND trk = CreateWindowW(TRACKBAR_CLASSW, L"", WS_CHILD | WS_VISIBLE | TBS_HORZ | TBS_NOTICKS, 725, 502, 162, 28, hwnd, (HMENU)ID_ROOM_TRK_ROT, nullptr, nullptr);
        SendMessageW(trk, TBM_SETRANGE, TRUE, MAKELPARAM(-45, 45));
        SendMessageW(trk, TBM_SETPOS, TRUE, g.room_rot_deg);

        SetTimer(hwnd, 2, 33, nullptr);
        return 0;
    }

    case WM_ERASEBKGND:
        return 1;

    case WM_DRAWITEM: {
        auto* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        int id = static_cast<int>(dis->CtlID);
        if (id != ID_ROOM_BTN_GARLAND_TOGGLE && id != ID_ROOM_BTN_CLEAR_TOYS) break;

        int bw = dis->rcItem.right - dis->rcItem.left;
        int bh = dis->rcItem.bottom - dis->rcItem.top;
        Graphics gr(dis->hDC);
        gr.SetSmoothingMode(SmoothingModeAntiAlias);

        GraphicsPath path;
        add_rounded_rect_path(path, 1.0f, 1.0f, static_cast<float>(bw - 2), static_cast<float>(bh - 2), 8.0f);
        bool active_gar = (id == ID_ROOM_BTN_GARLAND_TOGGLE && g.garland_on_tree);
        SolidBrush bg(active_gar ? Color(235, 124, 58, 237) : Color(220, 30, 41, 59));
        Pen border(Color(190, 196, 181, 253), 1.2f);
        gr.FillPath(&bg, &path);
        gr.DrawPath(&border, &path);

        const wchar_t* txt = (id == ID_ROOM_BTN_GARLAND_TOGGLE)
                             ? (g.garland_on_tree ? L"Гирлянда: Вкл" : L"Гирлянда: Выкл")
                             : L"Снять игрушки";
        SetBkMode(dis->hDC, TRANSPARENT);
        SetTextColor(dis->hDC, RGB(248, 250, 252));
        SelectObject(dis->hDC, g.hfont_small);
        RECT rc{ 0, 0, bw, bh };
        DrawTextW(dis->hDC, txt, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        return TRUE;
    }

    case WM_HSCROLL:
        if ((HWND)lp == GetDlgItem(hwnd, ID_ROOM_TRK_ROT)) {
            g.room_rot_deg = static_cast<int>(SendMessageW((HWND)lp, TBM_GETPOS, 0, 0));
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;

    case WM_COMMAND: {
        int id = LOWORD(wp);
        int code = HIWORD(wp);
        RECT rc{};
        GetClientRect(hwnd, &rc);
        RectF win = get_room_window_rect(static_cast<int>(rc.right), static_cast<int>(rc.bottom));

        if (id == ID_ROOM_CMB_LIGHT && code == CBN_SELCHANGE) {
            g.room_light = static_cast<RoomLightMode>(SendMessageW((HWND)lp, CB_GETCURSEL, 0, 0));
        } else if (id == ID_ROOM_CMB_WEATHER && code == CBN_SELCHANGE) {
            g.room_weather = static_cast<RoomWeather>(SendMessageW((HWND)lp, CB_GETCURSEL, 0, 0));
            init_room_weather(win);
        } else if (id == ID_ROOM_CMB_SEASON && code == CBN_SELCHANGE) {
            g.room_season = static_cast<RoomSeason>(SendMessageW((HWND)lp, CB_GETCURSEL, 0, 0));
        } else if (id == ID_ROOM_CMB_TOD && code == CBN_SELCHANGE) {
            g.room_tod = static_cast<RoomTimeOfDay>(SendMessageW((HWND)lp, CB_GETCURSEL, 0, 0));
        } else if (id == ID_ROOM_CMB_GARLAND_COLOR && code == CBN_SELCHANGE) {
            g.garland_palette = static_cast<GarlandPalette>(SendMessageW((HWND)lp, CB_GETCURSEL, 0, 0));
        } else if (id == ID_ROOM_BTN_GARLAND_TOGGLE) {
            g.garland_on_tree = !g.garland_on_tree;
            InvalidateRect(GetDlgItem(hwnd, ID_ROOM_BTN_GARLAND_TOGGLE), nullptr, FALSE);
        } else if (id == ID_ROOM_BTN_CLEAR_TOYS) {
            g.tree_toys.clear();
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }

    case WM_LBUTTONDOWN: {
        float mx = static_cast<float>(LOWORD(lp));
        float my = static_cast<float>(HIWORD(lp));
        RECT rc{};
        GetClientRect(hwnd, &rc);
        int w = static_cast<int>(rc.right), h = static_cast<int>(rc.bottom);

        RectF box = get_room_box_rect(w, h);
        if (mx >= box.X - 8 && mx <= box.GetRight() + 8 && my >= box.Y - 28 && my <= box.GetBottom() + 8) {
            g.box_open = !g.box_open;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }

        if (g.box_open) {
            RectF pal(w * 0.44f, 64.0f, w * 0.52f, 52.0f);
            if (mx >= pal.X && mx <= pal.GetRight() && my >= pal.Y && my <= pal.GetBottom()) {
                int idx = static_cast<int>((mx - pal.X - 4.0f) / 54.0f);
                if (idx >= 0 && idx < 7) {
                    g.selected_toy = static_cast<ToyType>(idx);
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                return 0;
            }
        }

        RectF tr = get_room_tree_rect(w, h);
        if (mx >= tr.X && mx <= tr.GetRight() && my >= tr.Y + 18 && my <= tr.GetBottom() - 20) {
            float cx = tr.X + tr.Width * 0.5f;
            float ny = std::clamp((my - (tr.Y + 26.0f)) / (tr.Height - 70.0f), 0.05f, 0.96f);
            float half_w = (std::max)(18.0f, tr.Width * (0.14f + 0.36f * ny));
            float nx = std::clamp((mx - cx) / half_w, -0.92f, 0.92f);
            g.tree_toys.push_back({ nx, ny, g.selected_toy });
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }

    case WM_RBUTTONDOWN: {
        if (!g.tree_toys.empty()) g.tree_toys.pop_back();
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }

    case WM_TIMER: {
        if (g.game_mode) return 0;
        RECT rc{};
        GetClientRect(hwnd, &rc);
        int w = static_cast<int>(rc.right), h = static_cast<int>(rc.bottom);
        RectF win = get_room_window_rect(w, h);
        g.room_phase += 0.08f;

        for (auto& d : g.weather_drops) {
            d.x += d.vx;
            d.y += d.vy;
            if (d.y > win.GetBottom() - 6.0f) {
                d.y = win.Y + 4.0f;
                d.x = win.X + static_cast<float>(rand() % std::max(1, static_cast<int>(win.Width)));
            }
            if (d.x < win.X) d.x = win.GetRight() - 4.0f;
        }
        RECT scene_rc{ 0, 55, w, h - 42 };
        InvalidateRect(hwnd, &scene_rc, FALSE);
        return 0;
    }

    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc{};
        GetClientRect(hwnd, &rc);
        int w = static_cast<int>(rc.right), h = static_cast<int>(rc.bottom);

        HDC mem_dc = CreateCompatibleDC(hdc);
        HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
        HGDIOBJ old = SelectObject(mem_dc, bmp);

        Graphics gr(mem_dc);
        gr.SetSmoothingMode(SmoothingModeAntiAlias);
        draw_room_scene(gr, w, h);

        BitBlt(hdc, 0, 0, w, h, mem_dc, 0, 0, SRCCOPY);
        SelectObject(mem_dc, old);
        DeleteObject(bmp);
        DeleteDC(mem_dc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_CLOSE:
        KillTimer(hwnd, 2);
        ShowWindow(hwnd, SW_HIDE);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void open_room_window(HWND owner) {
    if (g.game_mode) return;
    if (!g.room_hwnd) {
        WNDCLASSW rwc{};
        rwc.lpfnWndProc = RoomProc;
        rwc.hInstance = GetModuleHandleW(nullptr);
        rwc.lpszClassName = L"WinCleanCozyRoomWindow";
        rwc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        RegisterClassW(&rwc);

        g.room_hwnd = CreateWindowExW(
            0, L"WinCleanCozyRoomWindow", L"WinClean — Уютная комната",
            WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN,
            CW_USEDEFAULT, CW_USEDEFAULT, 912, 585,
            owner, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (g.room_hwnd) apply_modern_frame(g.room_hwnd);
    }
    if (g.room_hwnd) {
        SetTimer(g.room_hwnd, 2, 33, nullptr);
        ShowWindow(g.room_hwnd, SW_SHOW);
        SetForegroundWindow(g.room_hwnd);
    }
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
        float dpi_mul = sw / 1920.0f * 0.45f + 0.55f;
        float scale_x = (g.widget_scale_x / 100.0f) * dpi_mul * pulse;
        float scale_y = (g.widget_scale_y / 100.0f) * dpi_mul * pulse;
        float draw_w = (std::max)(48.0f, base_w * scale_x);
        float draw_h = (std::max)(48.0f, base_h * scale_y);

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
        if (g.room_hwnd) {
            KillTimer(g.room_hwnd, 2);
            ShowWindow(g.room_hwnd, SW_HIDE);
        }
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
    ShowWindow(g.btn_open_room, (g.current_tab == TAB_ROOM) ? SW_SHOW : SW_HIDE);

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
    ShowWindow(g.trk_widget_scale_x, w_tab ? SW_SHOW : SW_HIDE);
    ShowWindow(g.trk_widget_scale_y, w_tab ? SW_SHOW : SW_HIDE);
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
        short_desc = L"Своя картинка или GIF, размер по X/Y, пульс.";
        full_desc = L"Описание: выводит картинку/GIF поверх ПК с пропуском кликов. Ctrl+Alt+H скрывает оверлей.";
        break;
    case TAB_ROOM:
        title = L"Уютная комната";
        short_desc = L"Детальная 2.5D-ёлка, обои, мебель, гирлянда с цветами.";
        full_desc = L"Описание: компактные селекторы сверху, коробка игрушек, клик по ёлке вешает игрушку, ПКМ снимает.";
        break;
    }
}

std::wstring get_button_text(int ctl_id) {
    switch (ctl_id) {
    case ID_BTN_RUN_CLEAN: return L"Запустить";
    case ID_BTN_OPEN_ROOM: return L"Открыть комнату";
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

        int nav_ids[7] = {
            ID_NAV_TEMP, ID_NAV_DNS, ID_NAV_PARTICLES, ID_NAV_CURSOR, ID_NAV_THEME, ID_NAV_WIDGET, ID_NAV_ROOM
        };

        for (int i = 0; i < 7; ++i) {
            int y = 66 + i * 38;
            g.nav_btns[i] = CreateWindowW(
                L"BUTTON", g.nav_labels[i],
                WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                16, y, 162, 32, hwnd, (HMENU)(INT_PTR)nav_ids[i], nullptr, nullptr);
        }

        g.chk_temp = make_smooth_checkbox(hwnd, ID_CHK_TEMP, L"", 192, 70, 24, 24);
        g.chk_dns = make_smooth_checkbox(hwnd, ID_CHK_DNS, L"", 192, 108, 24, 24);
        g.chk_particles = make_smooth_checkbox(hwnd, ID_CHK_PARTICLES, L"", 192, 146, 24, 24);
        g.chk_cursor = make_smooth_checkbox(hwnd, ID_CHK_CURSOR, L"", 192, 184, 24, 24);
        g.chk_widget = make_smooth_checkbox(hwnd, ID_CHK_WIDGET, L"", 192, 260, 24, 24);

        g.chk_overlay = make_smooth_checkbox(hwnd, ID_CHK_OVERLAY, L"Оверлей частиц на ПК", 16, 344, 214, 26);
        g.chk_cursor_overlay = make_smooth_checkbox(hwnd, ID_CHK_CURSOR_OVERLAY, L"След курсора на ПК", 16, 374, 214, 26);
        g.chk_game_mode = make_smooth_checkbox(hwnd, ID_CHK_GAME_MODE, L"Игровой режим (в трей)", 16, 406, 214, 28);

        g.btn_run_clean = make_smooth_button(hwnd, ID_BTN_RUN_CLEAN, L"Запустить", 270, 175, 190, 42);
        g.btn_open_room = make_smooth_button(hwnd, ID_BTN_OPEN_ROOM, L"Открыть комнату", 270, 175, 230, 44);

        g.cmb_shape = CreateWindowW(
            L"COMBOBOX", L"", WS_CHILD | CBS_DROPDOWNLIST | WS_VSCROLL,
            270, 134, 230, 220, hwnd, (HMENU)ID_CMB_SHAPE, nullptr, nullptr);
        const wchar_t* shapes[] = {
            L"Кружочки", L"Снежинки", L"Звёздочки", L"Ромбы",
            L"Кольца", L"Искры", L"Сердца", L"Пиксели"
        };
        fill_combo(g.cmb_shape, shapes, 8, 0);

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

        g.trk_widget_x = make_trackbar(hwnd, ID_TRK_WIDGET_X, 180, 0, 100, g.widget_x_pct);
        g.trk_widget_y = make_trackbar(hwnd, ID_TRK_WIDGET_Y, 218, 0, 100, g.widget_y_pct);
        g.trk_widget_scale_x = make_trackbar(hwnd, ID_TRK_WIDGET_SCALE_X, 256, 20, 200, g.widget_scale_x);
        g.trk_widget_scale_y = make_trackbar(hwnd, ID_TRK_WIDGET_SCALE_Y, 294, 20, 200, g.widget_scale_y);
        g.trk_widget_alpha = make_trackbar(hwnd, ID_TRK_WIDGET_ALPHA, 332, 10, 100, g.widget_alpha);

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
        sync_bg_particles(static_cast<int>(rc.right), static_cast<int>(rc.bottom));
        update_tab_visibility();

        SetTimer(hwnd, 1, 16, nullptr);
        return 0;
    }

    case WM_HOTKEY:
        if (wp == ID_HOTKEY_TOGGLE_OVERLAY && !g.game_mode) {
            bool next = !(g.en_overlay || g.en_cursor_overlay || g.en_widget);
            g.en_overlay = next;
            g.en_widget = next ? (g.saved_widget || true) : false;
            refresh_all_controls();
            sync_overlay_visibility();
        }
        return 0;

    case WM_APP + 1:
        if (lp == WM_LBUTTONDBLCLK) {
            set_game_mode(hwnd, false);
        } else if (lp == WM_RBUTTONUP) {
            HMENU menu = CreatePopupMenu();
            AppendMenuW(menu, MF_STRING, ID_TRAY_RESTORE, L"Выйти из игрового режима");
            AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
            AppendMenuW(menu, MF_STRING, ID_TRAY_EXIT, L"Закрыть WinClean");
            POINT pt{};
            GetCursorPos(&pt);
            SetForegroundWindow(hwnd);
            TrackPopupMenu(menu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, nullptr);
            DestroyMenu(menu);
        }
        return 0;

    case WM_CLOSE:
        if (!g.allow_close && g.game_mode) {
            ShowWindow(hwnd, SW_HIDE);
            return 0;
        }
        break;

    case WM_ERASEBKGND:
        return 1;

    case WM_DRAWITEM: {
        auto* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        int id = static_cast<int>(dis->CtlID);

        bool is_nav = (id >= ID_NAV_TEMP && id <= ID_NAV_ROOM);
        bool is_btn = (id == ID_BTN_RUN_CLEAN ||
                       id == ID_BTN_OPEN_ROOM ||
                       id == ID_BTN_BG_PART_COLOR ||
                       id == ID_BTN_CUR_COLOR ||
                       (id >= ID_BTN_GRAD_C1 && id <= ID_BTN_TAB_COLOR) ||
                       id == ID_BTN_WIDGET_BROWSE);
        bool is_chk = ((id >= ID_CHK_TEMP && id <= ID_CHK_WIDGET_MOTION) ||
                       id == ID_CHK_GRADIENT || id == ID_CHK_THREE_COLORS);

        if (!is_nav && !is_btn && !is_chk) break;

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

        if (is_chk) {
            std::wstring label;
            bool checked = get_checkbox_state(id, label);
            float box_sz = 20.0f;
            float box_y = (bh - box_sz) * 0.5f;

            GraphicsPath box;
            add_rounded_rect_path(box, 1.0f, box_y, box_sz, box_sz, 6.0f);

            SolidBrush box_bg(checked ? Color(235, 139, 92, 246) : Color(140, 30, 36, 66));
            Pen box_pen(checked ? Color(255, 221, 214, 254) : Color(160, 148, 163, 184), 1.4f);
            gr.FillPath(&box_bg, &box);
            gr.DrawPath(&box_pen, &box);

            if (checked) {
                Pen check_pen(Color(255, 255, 255, 255), 2.4f);
                check_pen.SetStartCap(LineCapRound);
                check_pen.SetEndCap(LineCapRound);
                gr.DrawLine(&check_pen, 5.5f, box_y + 10.5f, 9.5f, box_y + 14.5f);
                gr.DrawLine(&check_pen, 9.5f, box_y + 14.5f, 16.5f, box_y + 6.5f);
            }

            BitBlt(dis->hDC, 0, 0, bw, bh, mem_dc, 0, 0, SRCCOPY);
            SelectObject(mem_dc, old_bmp);
            DeleteObject(bmp);
            DeleteDC(mem_dc);

            if (!label.empty()) {
                SetBkMode(dis->hDC, TRANSPARENT);
                SetTextColor(dis->hDC, (id == ID_CHK_GAME_MODE && checked) ? RGB(253, 224, 71) : RGB(241, 245, 249));
                SelectObject(dis->hDC, (id == ID_CHK_GRADIENT) ? g.hfont_normal : g.hfont_small);
                RECT txt_rc{ 28, 0, bw, bh };
                DrawTextW(dis->hDC, label.c_str(), -1, &txt_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            }
            return TRUE;
        }

        int idx = is_nav ? (id - ID_NAV_TEMP) : -1;
        bool active = is_nav && (static_cast<int>(g.current_tab) == idx);

        COLORREF base = active ? shift_color(g.tab_color, 44) : g.tab_color;
        if (dis->itemState & ODS_SELECTED) base = shift_color(g.tab_color, -14);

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

        std::wstring text = is_nav ? g.nav_labels[idx] : get_button_text(id);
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

    case WM_HSCROLL: {
        HWND src = (HWND)lp;
        RECT rc{};
        GetClientRect(hwnd, &rc);
        int w = static_cast<int>(rc.right);
        int h = static_cast<int>(rc.bottom);

        if (src == g.trk_bg_count) {
            g.bg_count = static_cast<int>(SendMessageW(g.trk_bg_count, TBM_GETPOS, 0, 0));
            if (!g.game_mode) {
                sync_bg_particles(w, h);
                if (g.en_overlay) init_overlay_particles();
            }
        } else if (src == g.trk_bg_intensity) {
            g.bg_intensity = static_cast<int>(SendMessageW(g.trk_bg_intensity, TBM_GETPOS, 0, 0));
            if (!g.game_mode) sync_bg_particles(w, h);
        } else if (src == g.trk_bg_speed) {
            g.bg_speed = static_cast<int>(SendMessageW(g.trk_bg_speed, TBM_GETPOS, 0, 0));
        } else if (src == g.trk_bg_wind) {
            g.bg_wind = static_cast<int>(SendMessageW(g.trk_bg_wind, TBM_GETPOS, 0, 0));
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
        } else if (src == g.trk_widget_scale_x) {
            g.widget_scale_x = static_cast<int>(SendMessageW(g.trk_widget_scale_x, TBM_GETPOS, 0, 0));
            if (g.en_widget) render_overlay();
        } else if (src == g.trk_widget_scale_y) {
            g.widget_scale_y = static_cast<int>(SendMessageW(g.trk_widget_scale_y, TBM_GETPOS, 0, 0));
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

        if (id == ID_TRAY_RESTORE) {
            set_game_mode(hwnd, false);
        } else if (id == ID_TRAY_EXIT) {
            g.allow_close = true;
            DestroyWindow(hwnd);
        } else if (id >= ID_NAV_TEMP && id <= ID_NAV_ROOM) {
            g.current_tab = static_cast<TabId>(id - ID_NAV_TEMP);
            update_tab_visibility();
            for (int i = 0; i < 7; ++i) InvalidateRect(g.nav_btns[i], nullptr, FALSE);
            RECT right_rc = { 240, 0, w, h };
            InvalidateRect(hwnd, &right_rc, FALSE);
        } else if (id == ID_BTN_OPEN_ROOM) {
            open_room_window(hwnd);
        } else if (id == ID_CHK_GAME_MODE) {
            set_game_mode(hwnd, !g.game_mode);
        } else if (id == ID_CHK_TEMP) {
            g.en_temp = !g.en_temp;
            InvalidateRect(g.chk_temp, nullptr, FALSE);
        } else if (id == ID_CHK_DNS) {
            g.en_dns = !g.en_dns;
            InvalidateRect(g.chk_dns, nullptr, FALSE);
        } else if (id == ID_CHK_PARTICLES) {
            g.en_particles = !g.en_particles;
            if (!g.en_particles) g.bg_particles.clear();
            else if (!g.game_mode) sync_bg_particles(w, h);
            InvalidateRect(g.chk_particles, nullptr, FALSE);
        } else if (id == ID_CHK_CURSOR) {
            g.en_cursor = !g.en_cursor;
            sync_overlay_visibility();
            InvalidateRect(g.chk_cursor, nullptr, FALSE);
        } else if (id == ID_CHK_WIDGET) {
            g.en_widget = !g.en_widget;
            if (g.en_widget && !g.widget_image) load_widget_image();
            sync_overlay_visibility();
            InvalidateRect(g.chk_widget, nullptr, FALSE);
            InvalidateRect(hwnd, nullptr, FALSE);
        } else if (id == ID_CHK_WIDGET_MOTION) {
            g.en_widget_motion = !g.en_widget_motion;
            InvalidateRect(g.chk_widget_motion, nullptr, FALSE);
        } else if (id == ID_CHK_OVERLAY) {
            g.en_overlay = !g.en_overlay;
            sync_overlay_visibility();
            InvalidateRect(g.chk_overlay, nullptr, FALSE);
        } else if (id == ID_CHK_CURSOR_OVERLAY) {
            g.en_cursor_overlay = !g.en_cursor_overlay;
            sync_overlay_visibility();
            InvalidateRect(g.chk_cursor_overlay, nullptr, FALSE);
        } else if (id == ID_CMB_SHAPE && code == CBN_SELCHANGE) {
            int sel = static_cast<int>(SendMessageW(g.cmb_shape, CB_GETCURSEL, 0, 0));
            if (sel >= 0 && sel <= 7) g.shape = static_cast<ParticleShape>(sel);
        } else if (id == ID_BTN_WIDGET_BROWSE) {
            browse_widget_image(hwnd);
            sync_overlay_visibility();
        } else if (id == ID_BTN_BG_PART_COLOR) {
            if (pick_color_dialog(hwnd, g.bg_part_color)) {
                if (!g.game_mode) sync_bg_particles(w, h);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        } else if (id == ID_BTN_CUR_COLOR) {
            pick_color_dialog(hwnd, g.cur_color);
        } else if (id == ID_CHK_GRADIENT) {
            g.en_gradient = !g.en_gradient;
            InvalidateRect(g.chk_gradient, nullptr, FALSE);
            InvalidateRect(hwnd, nullptr, FALSE);
        } else if (id == ID_CHK_THREE_COLORS) {
            g.use_three_colors = !g.use_three_colors;
            update_tab_visibility();
            InvalidateRect(g.chk_three_colors, nullptr, FALSE);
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

    case WM_LBUTTONDOWN:
        if (!g.game_mode && g.en_cursor) {
            spawn_cursor_particle_to(g.cursor_particles,
                                     static_cast<float>(LOWORD(lp)),
                                     static_cast<float>(HIWORD(lp)), 3);
        }
        return 0;

    case WM_MOUSEMOVE:
        if (!g.game_mode && g.en_cursor) {
            spawn_cursor_particle_to(g.cursor_particles,
                                     static_cast<float>(LOWORD(lp)),
                                     static_cast<float>(HIWORD(lp)));
        }
        return 0;

    case WM_TIMER: {
        if (g.game_mode) return 0;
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

        if (!g.game_mode && g.en_particles) {
            for (const auto& p : g.bg_particles) draw_shape(gr, p, g.shape, p.alpha);
        }

        if (!g.game_mode) {
            for (const auto& p : g.cursor_particles) {
                float t = p.life / p.max_life;
                BYTE a = static_cast<BYTE>(p.alpha * t);
                Particle scaled = p;
                scaled.size = (std::max)(1.5f, p.size * (0.4f + 0.6f * t));
                draw_shape(gr, scaled, g.shape, a);
            }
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
            std::wstring s4 = L"Ветер: " + std::to_wstring(g.bg_wind - 50);
            TextOutW(mem_dc, 535, 187, s1.c_str(), static_cast<int>(s1.size()));
            TextOutW(mem_dc, 535, 229, s2.c_str(), static_cast<int>(s2.size()));
            TextOutW(mem_dc, 535, 271, s3.c_str(), static_cast<int>(s3.size()));
            TextOutW(mem_dc, 535, 313, s4.c_str(), static_cast<int>(s4.size()));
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
            std::wstring s3 = L"Размер X (ширина): " + std::to_wstring(g.widget_scale_x) + L"%";
            std::wstring s4 = L"Размер Y (высота): " + std::to_wstring(g.widget_scale_y) + L"%";
            std::wstring s5 = L"Прозрачность: " + std::to_wstring(g.widget_alpha) + L"%";
            TextOutW(mem_dc, 535, 185, s1.c_str(), static_cast<int>(s1.size()));
            TextOutW(mem_dc, 535, 223, s2.c_str(), static_cast<int>(s2.size()));
            TextOutW(mem_dc, 535, 261, s3.c_str(), static_cast<int>(s3.size()));
            TextOutW(mem_dc, 535, 299, s4.c_str(), static_cast<int>(s4.size()));
            TextOutW(mem_dc, 535, 337, s5.c_str(), static_cast<int>(s5.size()));
        } else if (g.current_tab == TAB_ROOM) {
            std::wstring rinfo = L"Игрушек на ёлке: " + std::to_wstring(g.tree_toys.size());
            TextOutW(mem_dc, 270, 240, rinfo.c_str(), static_cast<int>(rinfo.size()));
        }

        RECT desc_rc = { 270, h - 98, w - 28, h - 46 };
        SetTextColor(mem_dc, RGB(203, 213, 225));
        DrawTextW(mem_dc, full_desc.c_str(), -1, &desc_rc, DT_LEFT | DT_TOP | DT_WORDBREAK);

        SetTextColor(mem_dc, g.game_mode ? RGB(253, 224, 71) : RGB(134, 239, 172));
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
        remove_tray_icon();
        UnregisterHotKey(hwnd, ID_HOTKEY_TOGGLE_OVERLAY);
        KillTimer(hwnd, 1);
        g.widget_image.reset();
        if (g.room_hwnd) DestroyWindow(g.room_hwnd);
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
    if (GdiplusStartup(&g.gdiplus_token, &gdi_input, nullptr) != Ok) return 0;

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
