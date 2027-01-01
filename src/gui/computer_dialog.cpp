// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "gui/computer_dialog.h"

#include "gui/dialogs.h"
#include "gui/text.h"
#include "viewer/server_address.h"
#include "viewer/thumbnail.h"

namespace solidvnc::gui {
namespace {

/** The name, the address and the group of a computer. */
class ComputerPage : public CPropertyPage {
public:
    /**
     * Make the page.
     * @param computer   The computer that the page shows and changes.
     * @param computers  Has the groups to select from.
     */
    ComputerPage(viewer::SavedConnection& computer, const viewer::ComputerList& computers)
        : CPropertyPage(IDD_COMPUTER_PAGE), computer_(computer), computers_(computers) {}

protected:
    BOOL OnInitDialog() override {
        auto* list = static_cast<CComboBox*>(GetDlgItem(IDC_COMPUTER_GROUP));
        for (const std::string& group : computers_.groups()) list->AddString(toCString(group));
        SetDlgItemText(IDC_ADDRESS_EXAMPLES, toCString(viewer::addressExamples()));
        CPropertyPage::OnInitDialog();
        return TRUE;
    }

    void DoDataExchange(CDataExchange* exchange) override {
        CPropertyPage::DoDataExchange(exchange);
        exchangeText(exchange, IDC_COMPUTER_NAME, computer_.name);
        exchangeText(exchange, IDC_COMPUTER_ADDRESS, computer_.address);
        exchangeText(exchange, IDC_COMPUTER_GROUP, computer_.group);
    }

private:
    /**
     * Exchange the text of a control and a UTF-8 value.
     * @param exchange  The MFC data exchange.
     * @param control   The number of the control.
     * @param value     The value.
     */
    static void exchangeText(CDataExchange* exchange, int control, std::string& value) {
        CString text = toCString(value);
        DDX_Text(exchange, control, text);
        if (exchange->m_bSaveAndValidate) value = fromCString(text);
    }

    viewer::SavedConnection& computer_;
    const viewer::ComputerList& computers_;
};

}  // namespace

bool editComputer(viewer::SavedConnection& computer, viewer::ComputerList& computers,
                  const viewer::LockedSettings& locked, CWnd* parent) {
    locked.apply(computer.options);
    const viewer::SavedConnection* old = computers.find(computer.name);
    const std::string oldName = old == nullptr ? "" : old->name;
    const CString title = old == nullptr ? CString(_T("New computer")) : toCString(oldName);
    while (true) {
        ComputerPage general(computer, computers);
        DisplayPage display(computer.options, locked);
        ConnectionPage connection(computer.options, locked, nullptr);
        CPropertySheet sheet(title, parent);
        sheet.m_psh.dwFlags |= PSH_NOAPPLYNOW;
        sheet.AddPage(&general);
        sheet.AddPage(&display);
        sheet.AddPage(&connection);
        if (sheet.DoModal() != IDOK) return false;
        try {
            computer = computers.put(computer, oldName);
            if (!computer.options.preview) {
                viewer::ThumbnailStore(viewer::thumbnailDirectory()).remove(computer.address);
            }
            return true;
        } catch (const std::exception& error) {
            // Show the window again with the same values, so that the user can correct them.
            AfxMessageBox(toCString(error.what()));
        }
    }
}

}  // namespace solidvnc::gui
