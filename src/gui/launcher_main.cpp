// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
//
// The quick launcher. It asks for a computer, or gets it from the command
// line. Then it opens the viewer window.
#include "gui/dialogs.h"
#include "gui/viewer_app.h"

namespace solidvnc::gui {

/** The program. */
class LauncherApp : public ViewerApp {
protected:
    const char* programName() const override { return "solidvnc"; }
    void runWindows(viewer::SavedConnection target) override;
};

void LauncherApp::runWindows(viewer::SavedConnection target) {
    // With an address, connect immediately. After a failure, show the
    // launcher with the address, so that the user can correct it.
    if (!target.address.empty() && connect(target)) return;
    while (true) {
        LauncherDialog dialog(store(), computers(), target);
        if (dialog.DoModal() != IDOK) return;
        target = dialog.connection();
        if (connect(target)) return;
    }
}

}  // namespace solidvnc::gui

solidvnc::gui::LauncherApp theApp;
