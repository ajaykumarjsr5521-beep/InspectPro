#include "InspectionDlg.h"

#include "Convert.h"
#include "inspect/Validation.h"

BEGIN_MESSAGE_MAP(CInspectionDlg, CDialog)
    ON_EN_CHANGE(IDC_NOMINAL, &CInspectionDlg::OnNumbersChanged)
    ON_EN_CHANGE(IDC_TOLERANCE, &CInspectionDlg::OnNumbersChanged)
    ON_EN_CHANGE(IDC_MEASURED, &CInspectionDlg::OnNumbersChanged)
END_MESSAGE_MAP()

CInspectionDlg::CInspectionDlg(const inspect::Inspection& initial, bool isNew, CWnd* parent)
    : CDialog(IDD_INSPECTION, parent), m_item(initial), m_isNew(isNew) {}

BOOL CInspectionDlg::OnInitDialog() {
    CDialog::OnInitDialog();
    SetWindowText(m_isNew ? L"Add inspection" : L"Edit inspection");
    m_defect.SubclassDlgItem(IDC_DEFECT, this);

    m_defect.AddString(L"(none)");
    for (const auto& code : inspect::knownDefectCodes()) m_defect.AddString(FromUtf8(code));
    const int sel = m_item.defectCode.empty() ? 0 : m_defect.FindStringExact(-1, FromUtf8(m_item.defectCode));
    m_defect.SetCurSel(sel < 0 ? 0 : sel);

    SetDlgItemText(IDC_PART, FromUtf8(m_item.partNumber));
    SetDlgItemText(IDC_LOT, FromUtf8(m_item.lotNumber));
    SetDlgItemText(IDC_INSPECTOR, FromUtf8(m_item.inspector));
    SetDlgItemText(IDC_REMARKS, FromUtf8(m_item.remarks));
    if (!m_isNew) {
        SetDlgItemText(IDC_NOMINAL, FormatFixed(m_item.nominal, 3));
        SetDlgItemText(IDC_TOLERANCE, FormatFixed(m_item.tolerance, 3));
        SetDlgItemText(IDC_MEASURED, FormatFixed(m_item.measured, 3));
    }
    static_cast<CEdit*>(GetDlgItem(IDC_PART))->LimitText(20);
    static_cast<CEdit*>(GetDlgItem(IDC_LOT))->LimitText(30);
    static_cast<CEdit*>(GetDlgItem(IDC_INSPECTOR))->LimitText(50);
    static_cast<CEdit*>(GetDlgItem(IDC_REMARKS))->LimitText(200);
    UpdateResultLabel();
    return TRUE;
}

std::vector<std::string> CInspectionDlg::ReadControls(inspect::Inspection& out) {
    std::vector<std::string> problems;
    CString text;

    GetDlgItemText(IDC_PART, text);
    std::string part;
    out.partNumber = inspect::normalizePartNumber(ToUtf8(text), part) ? part : ToUtf8(text.Trim());

    GetDlgItemText(IDC_LOT, text);
    out.lotNumber = ToUtf8(text.Trim());
    GetDlgItemText(IDC_INSPECTOR, text);
    out.inspector = ToUtf8(text.Trim());
    GetDlgItemText(IDC_REMARKS, text);
    out.remarks = ToUtf8(text.Trim());

    struct { int id; double* field; const char* name; } numbers[] = {
        {IDC_NOMINAL, &out.nominal, "Nominal"},
        {IDC_TOLERANCE, &out.tolerance, "Tolerance"},
        {IDC_MEASURED, &out.measured, "Measured"}};
    for (auto& n : numbers) {
        GetDlgItemText(n.id, text);
        if (!ParseDouble(text, *n.field)) problems.push_back(std::string(n.name) + " must be a number.");
    }

    const int sel = m_defect.GetCurSel();
    out.defectCode.clear();
    if (sel > 0) {
        m_defect.GetLBText(sel, text);
        out.defectCode = ToUtf8(text);
    }
    if (problems.empty()) problems = inspect::validate(out);
    return problems;
}

void CInspectionDlg::OnOK() {
    inspect::Inspection edited = m_item;  // keeps id and timestamp
    const auto problems = ReadControls(edited);
    if (!problems.empty()) {
        CString message = L"Please fix the following:\n";
        for (const auto& p : problems) message += L"\n\x2022 " + FromUtf8(p);
        AfxMessageBox(message, MB_ICONWARNING);
        return;
    }
    m_item = edited;
    CDialog::OnOK();
}

void CInspectionDlg::OnNumbersChanged() { UpdateResultLabel(); }

void CInspectionDlg::UpdateResultLabel() {
    CString n, t, m;
    GetDlgItemText(IDC_NOMINAL, n);
    GetDlgItemText(IDC_TOLERANCE, t);
    GetDlgItemText(IDC_MEASURED, m);
    inspect::Inspection probe;
    if (!ParseDouble(n, probe.nominal) || !ParseDouble(t, probe.tolerance) || !ParseDouble(m, probe.measured)) {
        SetDlgItemText(IDC_RESULT, L"");
        return;
    }
    CString label;
    label.Format(L"%s  (deviation %+.3f mm)", probe.passed() ? L"PASS" : L"FAIL", probe.deviation());
    SetDlgItemText(IDC_RESULT, label);
}
