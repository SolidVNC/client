// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "gui/style.h"

#include <algorithm>
#include <cstring>

namespace solidvnc::gui {
namespace {

// The values are from tokens/colors.json in the brand repository.
constexpr COLORREF kPaleBlue = RGB(0xD3, 0xE4, 0xFF);
constexpr COLORREF kNavy = RGB(0x17, 0x21, 0x5C);
constexpr COLORREF kBlue = RGB(0x24, 0x59, 0xE0);
constexpr COLORREF kRed = RGB(0xD9, 0x14, 0x2B);
constexpr COLORREF kWhite = RGB(0xFF, 0xFF, 0xFF);

/** Tell if the user selected high contrast. */
bool highContrast() {
    HIGHCONTRAST contrast{};
    contrast.cbSize = sizeof contrast;
    return SystemParametersInfo(SPI_GETHIGHCONTRAST, sizeof contrast, &contrast, 0) != FALSE &&
           (contrast.dwFlags & HCF_HIGHCONTRASTON) != 0;
}

/** Get the empty space above and below the logo in a band. */
int logoMargin(int bandHeight) { return bandHeight / 5; }

/**
 * Find the end of a text or a number in a dialog resource.
 * @param at  The start.
 */
const WORD* skipText(const WORD* at) {
    if (*at == 0xFFFF) return at + 2;  // This is a number.
    while (*at != 0) ++at;
    return at + 1;
}

/**
 * Copy a dialog resource, and replace its font.
 * @param resource  The number of the resource. It must be a DIALOGEX resource.
 * @param font      The new font.
 */
std::vector<BYTE> dialogWithFont(UINT resource, const LOGFONT& font) {
    const LPCTSTR name = MAKEINTRESOURCE(resource);
    const HINSTANCE module = AfxFindResourceHandle(name, RT_DIALOG);
    const HRSRC found = FindResource(module, name, RT_DIALOG);
    if (found == nullptr) AfxThrowResourceException();
    const auto* start = static_cast<const BYTE*>(LockResource(LoadResource(module, found)));
    const std::size_t length = SizeofResource(module, found);

    // The fixed part has 26 bytes. The menu, the class and the title follow.
    // Then come the size, the weight, the style and the name of the font.
    constexpr std::size_t kFixedPart = 26;
    const auto* at = reinterpret_cast<const WORD*>(start + kFixedPart);
    for (int i = 0; i < 3; ++i) at = skipText(at);
    const auto aligned = [](std::size_t offset) { return (offset + 3) / 4 * 4; };
    const auto fontStart = static_cast<std::size_t>(reinterpret_cast<const BYTE*>(at) - start);
    const std::size_t oldItems =
        aligned(static_cast<std::size_t>(reinterpret_cast<const BYTE*>(skipText(at + 3)) - start));

    std::vector<BYTE> result(start, start + fontStart);
    const auto add = [&result](const void* data, std::size_t size) {
        const auto* bytes = static_cast<const BYTE*>(data);
        result.insert(result.end(), bytes, bytes + size);
    };
    const CClientDC screen(nullptr);
    const WORD points = static_cast<WORD>(MulDiv(-font.lfHeight, 72, screen.GetDeviceCaps(LOGPIXELSY)));
    const WORD header[] = {points, FW_NORMAL};
    add(header, sizeof header);
    const BYTE kind[] = {FALSE, font.lfCharSet};  // Not italic.
    add(kind, sizeof kind);
    // A dialog resource has two bytes for each character on all systems.
    const CStringW face(font.lfFaceName);
    for (int i = 0; i < face.GetLength(); ++i) {
        const WORD character = static_cast<WORD>(face[i]);
        add(&character, sizeof character);
    }
    result.resize(aligned(result.size() + sizeof(WORD)));
    if (oldItems < length) add(start + oldItems, length - oldItems);
    return result;
}

}  // namespace

Palette palette() {
    static CBrush white(kWhite);
    if (highContrast()) {
        const COLORREF text = GetSysColor(COLOR_WINDOWTEXT);
        return {kPaleBlue, kNavy, GetSysColor(COLOR_WINDOW), text, text, GetSysColor(COLOR_HOTLIGHT), text, text,
                GetSysColorBrush(COLOR_WINDOW)};
    }
    return {kPaleBlue, kNavy, kWhite, RGB(0, 0, 0), RGB(0x70, 0x74, 0x80), kBlue, RGB(0x9A, 0x9E, 0xA8), kRed,
            white};
}

LOGFONT messageFont() {
    // Older versions of Windows do not know the last member of the structure.
    NONCLIENTMETRICS metrics{};
    metrics.cbSize = sizeof metrics;
    if (!SystemParametersInfo(SPI_GETNONCLIENTMETRICS, sizeof metrics, &metrics, 0)) {
        LOGFONT font{};
        GetObject(GetStockObject(DEFAULT_GUI_FONT), sizeof font, &font);
        return font;
    }
    return metrics.lfMessageFont;
}

void Fonts::create(const LOGFONT& base) {
    const auto make = [](CFont& font, const LOGFONT& description) {
        font.DeleteObject();
        font.CreateFontIndirect(&description);
    };
    make(text, base);
    LOGFONT changed = base;
    changed.lfWeight = FW_BOLD;
    make(bold, changed);
    changed = base;
    changed.lfUnderline = TRUE;
    make(link, changed);
    changed = base;
    changed.lfHeight = base.lfHeight * 2;
    make(heading, changed);
}

int bandLogoWidth(int bandHeight) {
    const int margin = logoMargin(bandHeight);
    return margin + logoWidth(bandHeight - 2 * margin) + margin;
}

void paintBackground(CWnd& window, CDC& dc, const Band& band, Fonts& fonts) {
    const Palette colors = palette();
    CRect area;
    window.GetClientRect(area);
    CRect top = area;
    top.bottom = band.height;
    area.top = band.height;
    dc.FillSolidRect(area, colors.background);
    if (band.height == 0 || !dc.RectVisible(top)) return;

    dc.FillSolidRect(top, colors.band);
    const int margin = logoMargin(band.height);
    drawLogo(dc, {margin, margin}, band.height - 2 * margin, colors.band);
    if (band.subtitle.IsEmpty()) return;
    top.left = bandLogoWidth(band.height) + margin;
    CFont* const old = dc.SelectObject(&fonts.text);
    dc.SetTextColor(colors.bandText);
    dc.SetBkMode(TRANSPARENT);
    dc.DrawText(band.subtitle, top, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
    dc.SelectObject(old);
}

StyledDialog::StyledDialog(UINT resource, CWnd* parent)
    : template_(dialogWithFont(resource, messageFont())) {
    InitModalIndirect(reinterpret_cast<const DLGTEMPLATE*>(template_.data()), parent);
}

bool StyledDialog::createModeless(CWnd* parent) {
    return CreateIndirect(reinterpret_cast<const DLGTEMPLATE*>(template_.data()), parent) != FALSE;
}

BOOL StyledDialog::OnInitDialog() {
    CDialog::OnInitDialog();
    ModifyStyle(0, WS_CLIPCHILDREN);
    LOGFONT font{};
    GetFont()->GetLogFont(&font);
    fonts_.create(font);
    return TRUE;
}

void StyledDialog::showBand(int height, const CString& subtitle) {
    CRect area(0, 0, 0, height);
    MapDialogRect(area);
    band_ = {area.bottom, subtitle};
}

void StyledDialog::setFont(CFont& font, std::initializer_list<int> controls) {
    for (const int control : controls) GetDlgItem(control)->SetFont(&font);
}

void StyledDialog::removeMargins(std::initializer_list<int> controls) {
    for (const int control : controls) {
        SendDlgItemMessage(control, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
    }
}

BEGIN_MESSAGE_MAP(IconView, CStatic)
    ON_WM_PAINT()
END_MESSAGE_MAP()

void IconView::attach(int control, CWnd* parent, Icon icon, COLORREF color) {
    icon_ = icon;
    color_ = color;
    SubclassDlgItem(control, parent);
}

void IconView::OnPaint() {
    CPaintDC dc(this);
    CRect area;
    GetClientRect(area);
    drawIcon(dc, area, icon_, color_, palette().background);
}

BEGIN_MESSAGE_MAP(Divider, CStatic)
    ON_WM_PAINT()
END_MESSAGE_MAP()

void Divider::OnPaint() {
    CPaintDC dc(this);
    CRect area;
    GetClientRect(area);
    dc.FillSolidRect(area, palette().divider);
}

void FlatButton::DrawItem(DRAWITEMSTRUCT* item) {
    CDC& dc = *CDC::FromHandle(item->hDC);
    const CRect area(item->rcItem);
    dc.FillSolidRect(area, background_);
    paint(dc, area);
    if ((item->itemState & ODS_FOCUS) != 0) {
        dc.SetTextColor(RGB(0, 0, 0));
        dc.SetBkColor(RGB(0xFF, 0xFF, 0xFF));
        dc.DrawFocusRect(area);
    }
}

LRESULT FlatButton::WindowProc(UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case BM_SETSTYLE:
            // A dialog can make the button with the focus an ordinary button. Keep our appearance.
            wParam = BS_OWNERDRAW;
            break;
        case WM_GETDLGCODE: {
            // Without this, the Return key pushes the default button of the dialog.
            const auto* key = reinterpret_cast<const MSG*>(lParam);
            const LRESULT code = CButton::WindowProc(message, wParam, lParam);
            const bool isReturn = key != nullptr && key->message == WM_KEYDOWN && key->wParam == VK_RETURN;
            return isReturn ? code | DLGC_WANTMESSAGE : code;
        }
        case WM_KEYDOWN:
            if (wParam != VK_RETURN) break;
            GetParent()->SendMessage(WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(), BN_CLICKED),
                                     reinterpret_cast<LPARAM>(m_hWnd));
            return 0;
        case WM_SETCURSOR: {
            // Windows 95 does not have the hand.
            const HCURSOR hand = ::LoadCursor(nullptr, IDC_HAND);
            if (hand == nullptr) break;
            ::SetCursor(hand);
            return TRUE;
        }
        default: break;
    }
    return CButton::WindowProc(message, wParam, lParam);
}

void LinkButton::fitToText() {
    CString text;
    GetWindowText(text);
    CRect area;
    GetClientRect(area);
    CRect needed(area);
    CClientDC dc(this);
    CFont* const old = dc.SelectObject(GetFont());
    dc.DrawText(text, needed, DT_SINGLELINE | DT_CALCRECT);
    dc.SelectObject(old);
    SetWindowPos(nullptr, 0, 0, std::min(area.Width(), needed.Width() + 2), area.Height(),
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void LinkButton::paint(CDC& dc, const CRect& area) {
    CString text;
    GetWindowText(text);
    CFont* const old = dc.SelectObject(GetFont());
    dc.SetBkMode(TRANSPARENT);
    dc.SetTextColor(IsWindowEnabled() ? palette().link : GetSysColor(COLOR_GRAYTEXT));
    CRect place(area);
    // The line below the full text is sufficient, thus do not mark the shortcut letter.
    dc.DrawText(text, place, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_HIDEPREFIX);
    dc.SelectObject(old);
}

void IconButton::paint(CDC& dc, const CRect& area) {
    CRect inside(area);
    const int margin = area.Height() / 8;
    inside.DeflateRect(margin, margin);
    drawIcon(dc, inside, icon_, color_, background_);
}

}  // namespace solidvnc::gui
