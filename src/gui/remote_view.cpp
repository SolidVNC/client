// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "gui/remote_view.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

#include "gui/cursor.h"
#include "viewer/unicode.h"

#ifndef WM_MOUSEWHEEL
#define WM_MOUSEWHEEL 0x020A
#endif
#ifndef WM_MOUSEHWHEEL
#define WM_MOUSEHWHEEL 0x020E
#endif

namespace solidvnc::gui {
namespace {

constexpr COLORREF kBackground = RGB(0x17, 0x21, 0x5C);  // The navy of the brand
constexpr COLORREF kBorder = RGB(0x20, 0x20, 0x20);
constexpr UINT_PTR kResizeTimer = 1;
constexpr UINT kResizeDelay = 400;  // Milliseconds after the last change of the window size
constexpr int kLineScroll = 40;

/**
 * Change an MFC rectangle to a SolidVNC rectangle.
 * @param rect  The rectangle.
 */
Rect fromRect(const RECT& rect) {
    return {rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top};
}

/**
 * Change a SolidVNC rectangle to an MFC rectangle.
 * @param rect  The rectangle.
 */
CRect toRect(const Rect& rect) {
    return {rect.x, rect.y, rect.x + rect.width, rect.y + rect.height};
}

/**
 * Get the position from the data of a mouse message.
 * @param data  The data.
 */
Point messagePoint(LPARAM data) {
    // The position can be negative when the view has the mouse capture.
    return {static_cast<short>(LOWORD(data)), static_cast<short>(HIWORD(data))};
}

/**
 * Get the PointerButton values from the data of a mouse message.
 * @param data  The data.
 */
std::uint8_t messageButtons(WPARAM data) {
    unsigned buttons = 0;
    if (data & MK_LBUTTON) buttons |= kLeftButton;
    if (data & MK_MBUTTON) buttons |= kMiddleButton;
    if (data & MK_RBUTTON) buttons |= kRightButton;
    return static_cast<std::uint8_t>(buttons);
}

}  // namespace

BEGIN_MESSAGE_MAP(RemoteView, CWnd)
    ON_WM_PAINT()
    ON_WM_ERASEBKGND()
    ON_WM_SIZE()
    ON_WM_TIMER()
    ON_WM_KILLFOCUS()
    ON_WM_SETCURSOR()
    ON_WM_HSCROLL()
    ON_WM_VSCROLL()
END_MESSAGE_MAP()

RemoteView::RemoteView()
    : keys_([this](std::uint32_t keysym, bool down) {
          if (connection_ != nullptr) connection_->sendKey(keysym, down);
      }),
      defaultCursor_(makeDotCursor()) {}

RemoteView::~RemoteView() {
    if (remoteCursor_ != nullptr) DestroyCursor(remoteCursor_);
    if (defaultCursor_ != nullptr) DestroyCursor(defaultCursor_);
}

BOOL RemoteView::create(CWnd* parent) {
    return Create(nullptr, nullptr, WS_CHILD | WS_VISIBLE, CRect(0, 0, 0, 0), parent, AFX_IDW_PANE_FIRST);
}

BOOL RemoteView::PreCreateWindow(CREATESTRUCT& create) {
    // Windows must not clear or stretch the old picture when the size changes.
    create.lpszClass = AfxRegisterWndClass(CS_HREDRAW | CS_VREDRAW);
    return CWnd::PreCreateWindow(create);
}

void RemoteView::setConnection(viewer::ViewerConnection* connection) {
    connection_ = connection;
    buttons_ = 0;
}

void RemoteView::setMessage(const CString& text) {
    message_ = text;
    updateLayout();
}

void RemoteView::setRemoteSize(Size size) {
    remote_ = size;
    updateLayout();
}

void RemoteView::setScaling(viewer::ScaleMode mode) {
    scaling_ = mode;
    updateLayout();
    if (mode == viewer::ScaleMode::Resize) SetTimer(kResizeTimer, kResizeDelay, nullptr);
}

void RemoteView::setCursorImage(const CursorImage& cursor) {
    const HCURSOR old = remoteCursor_;
    remoteCursor_ = cursor.size.area() == 0 ? nullptr : makeCursor(cursor);
    // Show the new shape now if the mouse is over the view.
    CPoint position;
    GetCursorPos(&position);
    if (WindowFromPoint(position) == this) SetCursor(remoteCursor_ ? remoteCursor_ : defaultCursor_);
    if (old != nullptr) DestroyCursor(old);
}

void RemoteView::showDamage(const std::vector<Rect>& damage) {
    const Size window = clientSize();
    for (const Rect& area : damage) {
        const Rect visible = viewer::intersect(layout_.toWindow(area), {0, 0, window.width, window.height});
        if (!visible.empty()) InvalidateRect(toRect(visible), FALSE);
    }
}

Size RemoteView::clientSize() const {
    CRect client;
    GetClientRect(client);
    return {client.Width(), client.Height()};
}

Size RemoteView::fullSize() const {
    CRect window;
    GetWindowRect(window);
    return {window.Width(), window.Height()};
}

void RemoteView::updateLayout() {
    if (GetSafeHwnd() == nullptr) return;
    const bool showBars = scaling_ != viewer::ScaleMode::Fit && message_.IsEmpty();
    // Do not use the client area: it depends on the scroll bars that are shown now.
    const Size full = fullSize();
    const Size bars{GetSystemMetrics(SM_CXVSCROLL), GetSystemMetrics(SM_CYHSCROLL)};
    const Size window = showBars ? viewer::sizeInsideBars(remote_, full, bars) : full;
    layout_.update(remote_, window, scaling_);
    const auto setBar = [&](int bar, int remote, int page, int position) {
        SCROLLINFO info{};
        info.cbSize = sizeof info;
        info.fMask = SIF_ALL;
        info.nMax = showBars && remote > page ? remote - 1 : 0;
        info.nPage = static_cast<UINT>(page);
        info.nPos = position;
        SetScrollInfo(bar, &info);
    };
    setBar(SB_HORZ, remote_.width, window.width, layout_.scroll().x);
    setBar(SB_VERT, remote_.height, window.height, layout_.scroll().y);
    Invalidate(FALSE);
}

void RemoteView::OnSize(UINT type, int width, int height) {
    CWnd::OnSize(type, width, height);
    if (type == SIZE_MINIMIZED) return;
    updateLayout();
    if (scaling_ == viewer::ScaleMode::Resize) SetTimer(kResizeTimer, kResizeDelay, nullptr);
}

void RemoteView::OnTimer(UINT_PTR timer) {
    if (timer != kResizeTimer) return;
    // Each request makes the server start its screen again. Thus wait until
    // the user has the final window size.
    KillTimer(kResizeTimer);
    const Size window = fullSize();
    const bool wanted = scaling_ == viewer::ScaleMode::Resize && window.area() > 0 && window != remote_;
    if (connection_ != nullptr && wanted) connection_->requestSize(window);
}

void RemoteView::OnHScroll(UINT code, UINT, CScrollBar*) { scroll(SB_HORZ, code); }
void RemoteView::OnVScroll(UINT code, UINT, CScrollBar*) { scroll(SB_VERT, code); }

void RemoteView::scroll(int bar, UINT code) {
    SCROLLINFO info{};
    info.cbSize = sizeof info;
    // The message has only 16 bits of the position. This function gives 32 bits.
    GetScrollInfo(bar, &info, SIF_ALL);
    const int page = static_cast<int>(info.nPage);
    int position = info.nPos;
    switch (code) {
        case SB_LINEUP: position -= kLineScroll; break;
        case SB_LINEDOWN: position += kLineScroll; break;
        case SB_PAGEUP: position -= page; break;
        case SB_PAGEDOWN: position += page; break;
        case SB_THUMBTRACK:
        case SB_THUMBPOSITION: position = info.nTrackPos; break;
        case SB_TOP: position = 0; break;
        case SB_BOTTOM: position = info.nMax; break;
        default: return;
    }
    Point target = layout_.scroll();
    (bar == SB_HORZ ? target.x : target.y) = position;
    layout_.scrollTo(target);
    SetScrollPos(bar, bar == SB_HORZ ? layout_.scroll().x : layout_.scroll().y);
    Invalidate(FALSE);
}

BOOL RemoteView::OnEraseBkgnd(CDC*) {
    return TRUE;  // OnPaint() draws all pixels, thus the window does not flash.
}

void RemoteView::OnPaint() {
    CPaintDC dc(this);
    CRect client;
    GetClientRect(client);
    if (!message_.IsEmpty() || remote_.area() == 0) {
        dc.FillSolidRect(client, kBackground);
        dc.SetTextColor(RGB(0xFF, 0xFF, 0xFF));
        dc.SetBkMode(TRANSPARENT);
        CFont* oldFont = dc.SelectObject(CFont::FromHandle(static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT))));
        dc.DrawText(message_, client, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        dc.SelectObject(oldFont);
        return;
    }
    const CRect picture = toRect(layout_.picture());
    // Fill the four areas around the picture.
    const CRect borders[] = {{client.left, client.top, client.right, picture.top},
                             {client.left, picture.bottom, client.right, client.bottom},
                             {client.left, picture.top, picture.left, picture.bottom},
                             {picture.right, picture.top, client.right, picture.bottom}};
    for (const CRect& border : borders) {
        if (border.Width() > 0 && border.Height() > 0) dc.FillSolidRect(border, kBorder);
    }
    drawPicture(dc, viewer::intersect(fromRect(dc.m_ps.rcPaint), layout_.picture()));
}

void RemoteView::drawPicture(CDC& dc, const Rect& area) {
    if (area.empty() || connection_ == nullptr) return;
    const Rect& place = layout_.picture();
    const Rect part{area.x - place.x, area.y - place.y, area.width, area.height};

    const auto blit = [&](const Framebuffer& picture) {
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof info.bmiHeader;
        info.bmiHeader.biWidth = picture.size().width;
        info.bmiHeader.biHeight = -part.height;  // The first row is at the top.
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        // Start at the first necessary row. Then the source position is 0,
        // and there are no different rules for a bitmap with its first row at the top.
        SetDIBitsToDevice(dc, area.x, area.y, static_cast<DWORD>(part.width),
                          static_cast<DWORD>(part.height), part.x, 0, 0,
                          static_cast<UINT>(part.height), picture.row(part.y), &info, DIB_RGB_COLORS);
    };
    connection_->picture().read([&](const Framebuffer& picture) {
        // The network thread can have a new size that this thread does not know yet.
        if (picture.size() != remote_) return;
        if (!layout_.scaled()) {
            blit(picture);
            return;
        }
        scaler_.setSizes(remote_, {place.width, place.height});
        scaler_.draw(picture, part);
    });
    if (layout_.scaled() && scaler_.result().size() == Size{place.width, place.height}) {
        blit(scaler_.result());
    }
}

BOOL RemoteView::OnSetCursor(CWnd* window, UINT hit, UINT message) {
    if (hit != HTCLIENT || connection_ == nullptr || !message_.IsEmpty()) {
        return CWnd::OnSetCursor(window, hit, message);
    }
    SetCursor(remoteCursor_ != nullptr ? remoteCursor_ : defaultCursor_);
    return TRUE;
}

void RemoteView::OnKillFocus(CWnd* next) {
    releaseInput();
    CWnd::OnKillFocus(next);
}

void RemoteView::releaseInput() {
    keys_.releaseAll();
    if (buttons_ != 0 && connection_ != nullptr) connection_->sendPointer(pointer_, 0);
    buttons_ = 0;
}

LRESULT RemoteView::WindowProc(UINT message, WPARAM wParam, LPARAM lParam) {
    if (connection_ == nullptr || !message_.IsEmpty()) return CWnd::WindowProc(message, wParam, lParam);
    // All keys go to the server, also Alt and F10. Thus the default function
    // must not see them, because it opens the menu of the window.
    switch (message) {
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN: onKeyDown(wParam, lParam); return 0;
        case WM_KEYUP:
        case WM_SYSKEYUP:
            keys_.keyUp({static_cast<unsigned>(wParam), static_cast<unsigned>(lParam >> 16) & 0xFF,
                         (lParam & (1 << 24)) != 0});
            return 0;
        case WM_CHAR:
        case WM_SYSCHAR:
            // This character has no key, for example from an input method.
            if (const char32_t character = decodeCharacter(wParam)) keys_.typeCharacter(character);
            return 0;
        case WM_DEADCHAR:
        case WM_SYSDEADCHAR: return 0;
        case WM_MOUSEWHEEL: onWheel(false, wParam, lParam); return 0;
        case WM_MOUSEHWHEEL: onWheel(true, wParam, lParam); return 0;
        case WM_MOUSEMOVE:
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_LBUTTONDBLCLK:
        case WM_MBUTTONDOWN:
        case WM_MBUTTONUP:
        case WM_MBUTTONDBLCLK:
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
        case WM_RBUTTONDBLCLK: onMouse(message, wParam, lParam); return 0;
        default: return CWnd::WindowProc(message, wParam, lParam);
    }
}

void RemoteView::onMouse(UINT message, WPARAM wParam, LPARAM lParam) {
    const std::uint8_t buttons = messageButtons(wParam);
    if (message != WM_MOUSEMOVE) {
        if (GetFocus() != this) SetFocus();
        // Get the movements outside of the window while a button is down.
        if (buttons != 0) SetCapture();
        else if (GetCapture() == this) ReleaseCapture();
    }
    const Point position = layout_.toRemote(messagePoint(lParam));
    if (position == pointer_ && buttons == buttons_) return;
    pointer_ = position;
    buttons_ = buttons;
    connection_->sendPointer(position, buttons);
}

void RemoteView::onWheel(bool horizontal, WPARAM wParam, LPARAM lParam) {
    const Point screen = messagePoint(lParam);
    CPoint local(screen.x, screen.y);
    ScreenToClient(&local);
    pointer_ = layout_.toRemote({local.x, local.y});
    // A touchpad sends small movements. Add them until there is a full step.
    wheel_ += static_cast<short>(HIWORD(wParam));
    const PointerButton up = horizontal ? kWheelRight : kWheelUp;
    const PointerButton down = horizontal ? kWheelLeft : kWheelDown;
    const auto step = static_cast<std::uint8_t>(buttons_ | (wheel_ > 0 ? up : down));
    for (int count = std::abs(wheel_ / WHEEL_DELTA); count > 0; --count) {
        connection_->sendPointer(pointer_, step);
        connection_->sendPointer(pointer_, buttons_);
    }
    wheel_ %= WHEEL_DELTA;
}

void RemoteView::onKeyDown(WPARAM wParam, LPARAM lParam) {
    const viewer::KeyMessage key{static_cast<unsigned>(wParam), static_cast<unsigned>(lParam >> 16) & 0xFF,
                                 (lParam & (1 << 24)) != 0};
    // Always read the text, because it must not stay in the message queue.
    const viewer::KeyText text = readKeyText(key);
    if (key.virtualKey == VK_F8) {
        GetParent()->PostMessage(kMenuKeyMessage);
        return;
    }
    keys_.keyDown(key, text);
}

viewer::KeyText RemoteView::readKeyText(const viewer::KeyMessage& key) {
    viewer::KeyText text;
    MSG message;
    // TranslateMessage() put the character in the queue before this window got the key.
    while (PeekMessage(&message, m_hWnd, WM_KEYFIRST, WM_KEYLAST, PM_NOREMOVE)) {
        const bool character = message.message == WM_CHAR || message.message == WM_SYSCHAR;
        const bool dead = message.message == WM_DEADCHAR || message.message == WM_SYSDEADCHAR;
        if (!character && !dead) break;
        // If there are two characters, the first one is a dead key that did
        // not join with this key. Send it by itself.
        if (text.typed != 0) keys_.typeCharacter(text.typed);
        PeekMessage(&message, m_hWnd, message.message, message.message, PM_REMOVE);
        if (dead) text.deadKey = true;
        else text.typed = decodeCharacter(message.wParam);
    }
    if ((key.virtualKey >= 'A' && key.virtualKey <= 'Z')) {
        const bool upper = GetKeyState(VK_SHIFT) < 0;
        text.plain = key.virtualKey + (upper ? 0 : 'a' - 'A');
    } else if (key.virtualKey >= '0' && key.virtualKey <= '9') {
        text.plain = key.virtualKey;
    } else {
#ifdef _WIN32
        // The high bit tells that the key is a dead key.
        constexpr UINT kKeyToCharacter = 2;
        text.plain = MapVirtualKey(key.virtualKey, kKeyToCharacter) & 0xFFFF;
#else
        // The keys with symbols, on a US keyboard.
        constexpr struct {
            unsigned key;
            char character;
        } kSymbols[] = {{VK_SPACE, ' '},     {VK_OEM_1, ';'},     {VK_OEM_PLUS, '='}, {VK_OEM_COMMA, ','},
                        {VK_OEM_MINUS, '-'}, {VK_OEM_PERIOD, '.'}, {VK_OEM_2, '/'},    {VK_OEM_3, '`'},
                        {VK_OEM_4, '['},     {VK_OEM_5, '\\'},     {VK_OEM_6, ']'},    {VK_OEM_7, '\''},
                        {VK_OEM_102, '<'}};
        for (const auto& symbol : kSymbols) {
            if (symbol.key == key.virtualKey) text.plain = static_cast<char32_t>(symbol.character);
        }
#endif
    }
    if (text.typed == 0 && !text.deadKey) text.typed = text.plain;
    return text;
}

char32_t RemoteView::decodeCharacter(WPARAM value) {
#ifdef UNICODE
    const auto code = static_cast<char32_t>(value);
    if (viewer::isHighSurrogate(code)) {
        highSurrogate_ = code;
        return 0;
    }
    if (viewer::isLowSurrogate(code) && highSurrogate_ != 0) {
        return viewer::joinSurrogates(std::exchange(highSurrogate_, 0), code);
    }
    return code;
#else
    const char byte = static_cast<char>(value);
    wchar_t wide = 0;
    MultiByteToWideChar(CP_ACP, 0, &byte, 1, &wide, 1);
    return static_cast<char32_t>(wide);
#endif
}

}  // namespace solidvnc::gui
