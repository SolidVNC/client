// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
//
// The connection manager. Without a computer in the command line, it shows
// the saved computers. With a computer, it opens only the viewer window.
#include "gui/manager_dialog.h"
#include "gui/viewer_app.h"

namespace solidvnc::gui {

/** The program. */
class ManagerApp : public ViewerApp {
protected:
    const char* programName() const override { return "solidvnc-manager"; }
    void runWindows(viewer::SavedConnection target) override {
        if (target.address.empty()) ManagerDialog(store(), computers()).DoModal();
        else connect(target);
    }
};

}  // namespace solidvnc::gui

solidvnc::gui::ManagerApp theApp;
