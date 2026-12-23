/*
 * Pinned Windows x86-64 GUI envelope for zerolang-leaf-v1.
 *
 * Uses GDI+ (anti-aliased circles, rounded cards, and Lucide-style rounded-cap
 * vector icons) plus DWM immersive dark title bar on Windows 10/11.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define ID_EXPR   101
#define ID_RES    102
#define ID_THEME  103
#define ID_CLEAR  200
#define ID_BACK   201
#define ID_EVAL   202
#define ID_NEG    203
#define ID_BTN0   300
#define ID_LPAR   320
#define ID_RPAR   321
#define ID_DIV    322
#define ID_MOD    323

typedef int64_t (__attribute__((sysv_abi)) *zerolang_leaf_fn)(const uint8_t *buf, uint64_t len);

/* Fixed 16-byte magic header + 128-byte 0xCC-padded leaf slot inside .text (RX). */
__asm__(
    ".section .text\n"
    ".p2align 4\n"
    ".globl zerolang_leaf_slot\n"
    "zerolang_leaf_magic:\n"
    ".ascii \"ZEROLEAFV1_SLOT\\0\"\n"
    "zerolang_leaf_slot:\n"
    ".fill 1024, 1, 0xCC\n"
);

extern uint8_t zerolang_leaf_slot[];

/* --- Minimal GDI+ Flat C API declarations (built into Windows gdiplus.dll) --- */
typedef int GpStatus;
typedef void GpGraphics;
typedef void GpPen;
typedef void GpSolidFill;
typedef void GpPath;
typedef uint32_t ARGB;

typedef struct {
    uint32_t GdiplusVersion;
    void *DebugEventCallback;
    BOOL SuppressBackgroundThread;
    BOOL SuppressExternalCodecs;
} GdiplusStartupInput;

extern GpStatus WINAPI GdiplusStartup(ULONG_PTR *token, const GdiplusStartupInput *input, void *output);
extern void WINAPI GdiplusShutdown(ULONG_PTR token);
extern GpStatus WINAPI GdipCreateFromHDC(HDC hdc, GpGraphics **graphics);
extern GpStatus WINAPI GdipDeleteGraphics(GpGraphics *graphics);
extern GpStatus WINAPI GdipSetSmoothingMode(GpGraphics *graphics, int smoothingMode);
extern GpStatus WINAPI GdipCreateSolidFill(ARGB color, GpSolidFill **brush);
extern GpStatus WINAPI GdipDeleteBrush(void *brush);
extern GpStatus WINAPI GdipCreatePen1(ARGB color, float width, int unit, GpPen **pen);
extern GpStatus WINAPI GdipSetPenStartCap(GpPen *pen, int startCap);
extern GpStatus WINAPI GdipSetPenEndCap(GpPen *pen, int endCap);
extern GpStatus WINAPI GdipSetPenLineJoin(GpPen *pen, int lineJoin);
extern GpStatus WINAPI GdipDeletePen(GpPen *pen);
extern GpStatus WINAPI GdipFillEllipse(GpGraphics *g, void *brush, float x, float y, float w, float h);
extern GpStatus WINAPI GdipDrawEllipse(GpGraphics *g, GpPen *pen, float x, float y, float w, float h);
extern GpStatus WINAPI GdipDrawLine(GpGraphics *g, GpPen *pen, float x1, float y1, float x2, float y2);
extern GpStatus WINAPI GdipDrawArc(GpGraphics *g, GpPen *pen, float x, float y, float w, float h, float startAngle, float sweepAngle);
extern GpStatus WINAPI GdipCreatePath(int brushMode, GpPath **path);
extern GpStatus WINAPI GdipDeletePath(GpPath *path);
extern GpStatus WINAPI GdipAddPathArc(GpPath *path, float x, float y, float w, float h, float startAngle, float sweepAngle);
extern GpStatus WINAPI GdipClosePathFigure(GpPath *path);
extern GpStatus WINAPI GdipFillPath(GpGraphics *g, void *brush, GpPath *path);
extern GpStatus WINAPI GdipDrawPath(GpGraphics *g, GpPen *pen, GpPath *path);

extern HRESULT WINAPI DwmSetWindowAttribute(HWND hwnd, DWORD dwAttribute, LPCVOID pvAttribute, DWORD cbAttribute);

#define UnitPixel 2
#define SmoothingModeAntiAlias 4
#define LineCapRound 2
#define LineJoinRound 2
#define ARGB_C(a, r, g, b) (((uint32_t)(a) << 24) | ((uint32_t)(r) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(b))

static ULONG_PTR g_gdipToken = 0;
static HWND g_hExpr = NULL;
static HWND g_hRes = NULL;
static int g_nightMode = 1;

static HBRUSH g_bgBrush = NULL;
static HBRUSH g_dispBrush = NULL;
static HFONT g_fontExpr = NULL;
static HFONT g_fontRes = NULL;
static HFONT g_fontBtn = NULL;
static HFONT g_fontSmall = NULL;

static void update_titlebar_theme(HWND hwnd) {
    BOOL dark = g_nightMode ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark));
}

static void rebuild_brushes(void) {
    if (g_bgBrush) DeleteObject(g_bgBrush);
    if (g_dispBrush) DeleteObject(g_dispBrush);
    if (g_nightMode) {
        g_bgBrush = CreateSolidBrush(RGB(30, 30, 33));
        g_dispBrush = CreateSolidBrush(RGB(9, 9, 11));
    } else {
        g_bgBrush = CreateSolidBrush(RGB(242, 242, 245));
        g_dispBrush = CreateSolidBrush(RGB(255, 255, 255));
    }
}

static void eval_leaf(void) {
    char buf[4096];
    int len = GetWindowTextA(g_hExpr, buf, sizeof(buf));
    if (len < 0) len = 0;
    if (len > 4096) len = 4096;

    zerolang_leaf_fn fn = (zerolang_leaf_fn)(const void *)zerolang_leaf_slot;
    int64_t result = fn((const uint8_t *)buf, (uint64_t)len);

    char out[64];
    snprintf(out, sizeof(out), "%lld", (long long)result);
    SetWindowTextA(g_hRes, out);
}

static void append_char(char ch) {
    char buf[4096];
    int len = GetWindowTextA(g_hExpr, buf, sizeof(buf) - 2);
    if (len < 0) len = 0;
    buf[len] = ch;
    buf[len + 1] = '\0';
    SetWindowTextA(g_hExpr, buf);
    SendMessageA(g_hExpr, EM_SETSEL, (WPARAM)(len + 1), (LPARAM)(len + 1));
}

static void backspace_expr(void) {
    char buf[4096];
    int len = GetWindowTextA(g_hExpr, buf, sizeof(buf));
    if (len > 0) {
        buf[len - 1] = '\0';
        SetWindowTextA(g_hExpr, buf);
        SendMessageA(g_hExpr, EM_SETSEL, (WPARAM)(len - 1), (LPARAM)(len - 1));
    }
}

static void toggle_sign(void) {
    char buf[4096];
    int len = GetWindowTextA(g_hExpr, buf, sizeof(buf) - 2);
    if (len <= 0) return;
    if (buf[0] == '-') {
        memmove(buf, buf + 1, (size_t)len);
    } else {
        memmove(buf + 1, buf, (size_t)len + 1);
        buf[0] = '-';
    }
    SetWindowTextA(g_hExpr, buf);
}

static void add_round_rect_path(GpPath *p, float x, float y, float w, float h, float r) {
    float d = r * 2.0f;
    GdipAddPathArc(p, x, y, d, d, 180.0f, 90.0f);
    GdipAddPathArc(p, x + w - d, y, d, d, 270.0f, 90.0f);
    GdipAddPathArc(p, x + w - d, y + h - d, d, d, 0.0f, 90.0f);
    GdipAddPathArc(p, x, y + h - d, d, d, 90.0f, 90.0f);
    GdipClosePathFigure(p);
}

static GpPen *make_round_pen(ARGB color, float width) {
    GpPen *pen = NULL;
    GdipCreatePen1(color, width, UnitPixel, &pen);
    GdipSetPenStartCap(pen, LineCapRound);
    GdipSetPenEndCap(pen, LineCapRound);
    GdipSetPenLineJoin(pen, LineJoinRound);
    return pen;
}

static void draw_vector_icon(GpGraphics *g, int id, float cx, float cy, ARGB fg) {
    GpPen *pen = make_round_pen(fg, 2.2f);
    if (id == ID_BTN0 + 10) { /* × */
        float d = 6.5f;
        GdipDrawLine(g, pen, cx - d, cy - d, cx + d, cy + d);
        GdipDrawLine(g, pen, cx + d, cy - d, cx - d, cy + d);
    } else if (id == ID_BTN0 + 11) { /* − */
        GdipDrawLine(g, pen, cx - 7.5f, cy, cx + 7.5f, cy);
    } else if (id == ID_BTN0 + 12) { /* + */
        GdipDrawLine(g, pen, cx - 7.5f, cy, cx + 7.5f, cy);
        GdipDrawLine(g, pen, cx, cy - 7.5f, cx, cy + 7.5f);
    } else if (id == ID_DIV) { /* / */
        GdipDrawLine(g, pen, cx - 5.0f, cy + 7.5f, cx + 5.0f, cy - 7.5f);
    } else if (id == ID_EVAL) { /* = */
        GdipDrawLine(g, pen, cx - 7.5f, cy - 3.2f, cx + 7.5f, cy - 3.2f);
        GdipDrawLine(g, pen, cx - 7.5f, cy + 3.2f, cx + 7.5f, cy + 3.2f);
    } else if (id == ID_NEG) { /* ± */
        GdipDrawLine(g, pen, cx - 6.0f, cy - 3.5f, cx + 6.0f, cy - 3.5f);
        GdipDrawLine(g, pen, cx, cy - 8.5f, cx, cy + 1.5f);
        GdipDrawLine(g, pen, cx - 6.0f, cy + 6.5f, cx + 6.0f, cy + 6.5f);
    } else if (id == ID_BACK) { /* Lucide delete */
        GpPen *p2 = make_round_pen(fg, 1.8f);
        GdipDrawLine(g, p2, cx - 4.0f, cy - 5.5f, cx + 7.0f, cy - 5.5f);
        GdipDrawLine(g, p2, cx + 7.0f, cy - 5.5f, cx + 7.0f, cy + 5.5f);
        GdipDrawLine(g, p2, cx + 7.0f, cy + 5.5f, cx - 4.0f, cy + 5.5f);
        GdipDrawLine(g, p2, cx - 4.0f, cy + 5.5f, cx - 9.0f, cy);
        GdipDrawLine(g, p2, cx - 9.0f, cy, cx - 4.0f, cy - 5.5f);
        GdipDrawLine(g, p2, cx - 0.5f, cy - 2.3f, cx + 4.0f, cy + 2.3f);
        GdipDrawLine(g, p2, cx + 4.0f, cy - 2.3f, cx - 0.5f, cy + 2.3f);
        GdipDeletePen(p2);
    } else if (id == ID_CLEAR) { /* Lucide rotate-ccw */
        GpPen *p2 = make_round_pen(fg, 2.0f);
        GdipDrawArc(g, p2, cx - 7.0f, cy - 7.0f, 14.0f, 14.0f, 195.0f, 300.0f);
        GdipDrawLine(g, p2, cx - 7.5f, cy - 6.5f, cx - 7.5f, cy - 2.0f);
        GdipDrawLine(g, p2, cx - 7.5f, cy - 2.0f, cx - 3.0f, cy - 2.0f);
        GdipDeletePen(p2);
    }
    GdipDeletePen(pen);
}

typedef struct {
    const wchar_t *label;
    int id;
    int x, y, w, h;
    int kind; /* 0 = circle num/op, 1 = coral eq circle, 2 = pill utility, 3 = switch */
    int vectorIcon;
} CalcBtn;

static const CalcBtn BUTTONS[] = {
    /* Utility bar matching inspiration */
    {L"",      ID_THEME,    20, 146, 56, 26, 3, 0},
    {L"(",     ID_LPAR,    156, 144, 34, 30, 2, 0},
    {L")",     ID_RPAR,    196, 144, 34, 30, 2, 0},
    {L"",      ID_BACK,    236, 144, 40, 30, 2, 1},
    {L"",      ID_CLEAR,   282, 144, 38, 30, 2, 1},

    /* 4x4 circular keypad */
    {L"7",     ID_BTN0+7,   20, 194, 64, 64, 0, 0},
    {L"8",     ID_BTN0+8,   98, 194, 64, 64, 0, 0},
    {L"9",     ID_BTN0+9,  176, 194, 64, 64, 0, 0},
    {L"",      ID_DIV,     254, 194, 64, 64, 0, 1},

    {L"4",     ID_BTN0+4,   20, 272, 64, 64, 0, 0},
    {L"5",     ID_BTN0+5,   98, 272, 64, 64, 0, 0},
    {L"6",     ID_BTN0+6,  176, 272, 64, 64, 0, 0},
    {L"",      ID_BTN0+10, 254, 272, 64, 64, 0, 1},

    {L"1",     ID_BTN0+1,   20, 350, 64, 64, 0, 0},
    {L"2",     ID_BTN0+2,   98, 350, 64, 64, 0, 0},
    {L"3",     ID_BTN0+3,  176, 350, 64, 64, 0, 0},
    {L"",      ID_BTN0+11, 254, 350, 64, 64, 0, 1},

    {L"0",     ID_BTN0+0,   20, 428, 64, 64, 0, 0},
    {L"%",     ID_MOD,      98, 428, 64, 64, 0, 0},
    {L"",      ID_EVAL,    176, 428, 64, 64, 1, 1},
    {L"",      ID_BTN0+12, 254, 428, 64, 64, 0, 1},
};

static void draw_button(LPDRAWITEMSTRUCT dis) {
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;
    int id = (int)dis->CtlID;
    int pressed = (dis->itemState & ODS_SELECTED) != 0;
    float w = (float)(rc.right - rc.left);
    float h = (float)(rc.bottom - rc.top);

    const CalcBtn *btn = NULL;
    for (size_t i = 0; i < sizeof(BUTTONS) / sizeof(BUTTONS[0]); i++) {
        if (BUTTONS[i].id == id && BUTTONS[i].w == (int)w) {
            btn = &BUTTONS[i];
            break;
        }
    }
    if (!btn) return;

    FillRect(hdc, &rc, g_bgBrush);

    GpGraphics *g = NULL;
    GdipCreateFromHDC(hdc, &g);
    GdipSetSmoothingMode(g, SmoothingModeAntiAlias);

    ARGB fill, border, fg;
    if (btn->kind == 1) {
        fill = pressed ? ARGB_C(255, 224, 144, 135) : ARGB_C(255, 244, 168, 159);
        border = ARGB_C(255, 210, 130, 120);
        fg = ARGB_C(255, 24, 24, 26);
    } else if (g_nightMode) {
        fill = pressed ? ARGB_C(255, 52, 52, 58) : ARGB_C(255, 38, 38, 42);
        border = ARGB_C(255, 18, 18, 20);
        fg = ARGB_C(255, 244, 168, 159);
    } else {
        fill = pressed ? ARGB_C(255, 216, 216, 224) : ARGB_C(255, 236, 236, 240);
        border = ARGB_C(255, 208, 208, 216);
        fg = ARGB_C(255, 30, 30, 33);
    }

    if (btn->kind == 3) {
        /* Hardware-style Night/Light toggle pill */
        GpSolidFill *trackBr = NULL;
        GdipCreateSolidFill(g_nightMode ? ARGB_C(255, 18, 18, 21) : ARGB_C(255, 218, 218, 224), &trackBr);
        GpPen *trackPen = make_round_pen(g_nightMode ? ARGB_C(255, 50, 50, 56) : ARGB_C(255, 185, 185, 195), 1.2f);
        GpPath *tp = NULL;
        GdipCreatePath(0, &tp);
        add_round_rect_path(tp, 1.5f, 1.5f, w - 3.0f, h - 3.0f, (h - 3.0f) * 0.5f);
        GdipFillPath(g, trackBr, tp);
        GdipDrawPath(g, trackPen, tp);
        GdipDeletePath(tp);
        GdipDeletePen(trackPen);
        GdipDeleteBrush(trackBr);

        float kx = g_nightMode ? 5.0f : (w - h + 3.0f);
        GpSolidFill *knobBr = NULL;
        GdipCreateSolidFill(g_nightMode ? ARGB_C(255, 42, 42, 46) : ARGB_C(255, 255, 255, 255), &knobBr);
        GdipFillEllipse(g, knobBr, kx, 4.0f, h - 8.0f, h - 8.0f);
        GdipDeleteBrush(knobBr);

        /* Coral indicator dot inside pill */
        GpSolidFill *dotBr = NULL;
        GdipCreateSolidFill(ARGB_C(255, 244, 168, 159), &dotBr);
        float dx = g_nightMode ? (w - 15.0f) : 9.0f;
        GdipFillEllipse(g, dotBr, dx, h * 0.5f - 2.5f, 5.0f, 5.0f);
        GdipDeleteBrush(dotBr);

        GdipDeleteGraphics(g);
        return;
    }

    GpSolidFill *br = NULL;
    GdipCreateSolidFill(fill, &br);
    GpPen *pen = make_round_pen(border, 1.4f);

    if (btn->kind == 2) {
        GpPath *p = NULL;
        GdipCreatePath(0, &p);
        add_round_rect_path(p, 1.5f, 1.5f, w - 3.0f, h - 3.0f, (h - 3.0f) * 0.5f);
        GdipFillPath(g, br, p);
        GdipDrawPath(g, pen, p);
        GdipDeletePath(p);
    } else {
        GdipFillEllipse(g, br, 1.5f, 1.5f, w - 3.0f, h - 3.0f);
        GdipDrawEllipse(g, pen, 1.5f, 1.5f, w - 3.0f, h - 3.0f);
    }

    GdipDeletePen(pen);
    GdipDeleteBrush(br);

    if (btn->vectorIcon) {
        draw_vector_icon(g, id, w * 0.5f, h * 0.5f, fg);
        GdipDeleteGraphics(g);
        return;
    }

    GdipDeleteGraphics(g);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB((fg >> 16) & 0xff, (fg >> 8) & 0xff, fg & 0xff));
    HFONT oldFont = SelectObject(hdc, g_fontBtn);
    DrawTextW(hdc, btn->label, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, oldFont);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE: {
            rebuild_brushes();
            update_titlebar_theme(hwnd);
            g_fontExpr = CreateFontW(18, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH, L"Consolas");
            g_fontRes = CreateFontW(42, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
            g_fontBtn = CreateFontW(24, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
            g_fontSmall = CreateFontW(12, 0, 0, 0, FW_MEDIUM, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");

            g_hExpr = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_RIGHT | ES_AUTOHSCROLL,
                                      28, 28, 280, 28, hwnd, (HMENU)ID_EXPR, NULL, NULL);
            SendMessageW(g_hExpr, WM_SETFONT, (WPARAM)g_fontExpr, TRUE);

            g_hRes = CreateWindowExW(0, L"STATIC", L"0", WS_CHILD | WS_VISIBLE | SS_RIGHT,
                                     28, 68, 280, 50, hwnd, (HMENU)ID_RES, NULL, NULL);
            SendMessageW(g_hRes, WM_SETFONT, (WPARAM)g_fontRes, TRUE);

            for (size_t i = 0; i < sizeof(BUTTONS) / sizeof(BUTTONS[0]); i++) {
                CreateWindowExW(0, L"BUTTON", BUTTONS[i].label,
                                WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                BUTTONS[i].x, BUTTONS[i].y, BUTTONS[i].w, BUTTONS[i].h,
                                hwnd, (HMENU)(intptr_t)BUTTONS[i].id, NULL, NULL);
            }
            return 0;
        }
        case WM_ERASEBKGND: {
            HDC hdc = (HDC)wp;
            RECT rc;
            GetClientRect(hwnd, &rc);
            FillRect(hdc, &rc, g_bgBrush);

            GpGraphics *g = NULL;
            GdipCreateFromHDC(hdc, &g);
            GdipSetSmoothingMode(g, SmoothingModeAntiAlias);

            /* Anti-aliased rounded display card */
            GpSolidFill *dispBr = NULL;
            GdipCreateSolidFill(g_nightMode ? ARGB_C(255, 9, 9, 11) : ARGB_C(255, 255, 255, 255), &dispBr);
            GpPen *dispPen = make_round_pen(g_nightMode ? ARGB_C(255, 22, 22, 26) : ARGB_C(255, 220, 220, 228), 1.2f);
            GpPath *dp = NULL;
            GdipCreatePath(0, &dp);
            add_round_rect_path(dp, 16.0f, 16.0f, 306.0f, 116.0f, 20.0f);
            GdipFillPath(g, dispBr, dp);
            GdipDrawPath(g, dispPen, dp);
            GdipDeletePath(dp);
            GdipDeletePen(dispPen);
            GdipDeleteBrush(dispBr);

            /* Subtle separator line inside display */
            GpPen *linePen = make_round_pen(g_nightMode ? ARGB_C(255, 58, 58, 66) : ARGB_C(255, 228, 228, 234), 1.0f);
            GdipDrawLine(g, linePen, 178.0f, 62.0f, 308.0f, 62.0f);
            GdipDeletePen(linePen);

            GdipDeleteGraphics(g);

            /* Label next to toggle */
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, g_nightMode ? RGB(130, 130, 140) : RGB(90, 90, 100));
            HFONT oldF = SelectObject(hdc, g_fontSmall);
            RECT tr = {84, 146, 150, 172};
            DrawTextW(hdc, g_nightMode ? L"Night mode" : L"Light mode", -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            SelectObject(hdc, oldF);
            return 1;
        }
        case WM_DRAWITEM:
            draw_button((LPDRAWITEMSTRUCT)lp);
            return TRUE;
        case WM_CTLCOLORSTATIC: {
            HDC hdc = (HDC)wp;
            SetTextColor(hdc, g_nightMode ? RGB(245, 245, 250) : RGB(24, 24, 28));
            SetBkColor(hdc, g_nightMode ? RGB(9, 9, 11) : RGB(255, 255, 255));
            return (LRESULT)g_dispBrush;
        }
        case WM_CTLCOLOREDIT: {
            HDC hdc = (HDC)wp;
            SetTextColor(hdc, g_nightMode ? RGB(145, 150, 165) : RGB(110, 115, 130));
            SetBkColor(hdc, g_nightMode ? RGB(9, 9, 11) : RGB(255, 255, 255));
            return (LRESULT)g_dispBrush;
        }
        case WM_COMMAND: {
            int id = LOWORD(wp);
            int code = HIWORD(wp);
            if (id == ID_EXPR || code != BN_CLICKED) {
                return 0;
            }
            if (id == ID_EVAL) {
                eval_leaf();
            } else if (id == ID_THEME) {
                g_nightMode = !g_nightMode;
                rebuild_brushes();
                update_titlebar_theme(hwnd);
                InvalidateRect(hwnd, NULL, TRUE);
            } else if (id == ID_CLEAR) {
                SetWindowTextA(g_hExpr, "");
                SetWindowTextA(g_hRes, "0");
            } else if (id == ID_BACK) {
                backspace_expr();
            } else if (id == ID_NEG) {
                toggle_sign();
            } else if (id >= ID_BTN0 && id <= ID_BTN0 + 9) {
                append_char((char)('0' + (id - ID_BTN0)));
            } else if (id == ID_BTN0 + 10) {
                append_char('*');
            } else if (id == ID_BTN0 + 11) {
                append_char('-');
            } else if (id == ID_BTN0 + 12) {
                append_char('+');
            } else if (id == ID_LPAR) {
                append_char('(');
            } else if (id == ID_RPAR) {
                append_char(')');
            } else if (id == ID_DIV) {
                append_char('/');
            } else if (id == ID_MOD) {
                append_char('%');
            }
            SetFocus(g_hExpr);
            return 0;
        }
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR cmd, int show) {
    (void)hPrev;
    (void)cmd;
    GdiplusStartupInput gdipIn = {1, NULL, FALSE, FALSE};
    GdiplusStartup(&g_gdipToken, &gdipIn, NULL);

    WNDCLASSW wc = {0};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"ZerolangCalcWnd";
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    RegisterClassW(&wc);

    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"Calculatrice - zerolang x86-64",
                                WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                                CW_USEDEFAULT, CW_USEDEFAULT, 354, 548,
                                NULL, NULL, hInst, NULL);
    ShowWindow(hwnd, show);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {
            eval_leaf();
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_gdipToken) GdiplusShutdown(g_gdipToken);
    return (int)msg.wParam;
}
