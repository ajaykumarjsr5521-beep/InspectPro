#pragma once
#include <afxwin.h>
#include <string>
#include <vector>
#include "inspect/Inspection.h"
#include "resource.h"

// Add / edit one inspection. Shows PASS or FAIL as the user types the measurement,
// and refuses to close until the record passes validation.
class CInspectionDlg : public CDialog {
public:
    CInspectionDlg(const inspect::Inspection& initial, bool isNew, CWnd* parent = nullptr);

    const inspect::Inspection& Result() const { return m_item; }

    // Fills the record from the controls. Returns the list of problems (empty when valid).
    // Public so the smoke test can drive the dialog without clicks.
    std::vector<std::string> ReadControls(inspect::Inspection& out);

protected:
    BOOL OnInitDialog() override;
    void OnOK() override;
    afx_msg void OnNumbersChanged();
    DECLARE_MESSAGE_MAP()

private:
    void UpdateResultLabel();

    inspect::Inspection m_item;
    bool m_isNew;
    CComboBox m_defect;
};
